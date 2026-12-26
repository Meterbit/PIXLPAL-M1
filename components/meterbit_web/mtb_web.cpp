/**
 * @file mtb_web.cpp
 * @brief HTTP server and JSON API behind the control page.
 *
 *   GET  /                 The page
 *   GET  /timezones.json   Time zone names and rules
 *   GET  /api/hello        Whether this browser is allowed in (open to anyone)
 *   POST /api/pair/start   Show a PIN on the panel (open to anyone)
 *   POST /api/pair         {pin} -> {token} (open to anyone)
 *   GET  /api/state        Current settings and status
 *   POST /api/settings     Any of {brightness, name, tz + tzName}
 *   GET  /api/wifi/scan    Networks in range; add ?new=1 to search again
 *   POST /api/wifi         {ssid, pass}
 *   POST /api/forget       Unpair every browser
 *   POST /api/restart      Restart the M1
 *
 * The addresses for apps are in mtb_web_apps.cpp.
 *
 * Every request except the first two carries the X-Pixlpal-Token header. A
 * browser that has no token yet sends "none". Another website open in the same browser cannot add that header
 * to its requests, so it cannot control the M1.
 */
#include "mtb_web.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <atomic>
#include <string.h>
#include "esp_app_desc.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "lwip/sockets.h"
#include "nvs.h"
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_nvs.h"
#include "mtb_system.h"
#include "mtb_text_scroll.h"
#include "mtb_web_apps.h"
#include "mtb_web_auth.h"
#include "mtb_web_http.h"
#include "mtb_web_screen.h"
#include "mtb_wifi.h"

static const char* TAG = "MTB_WEB";
static const char HOSTNAME[] = "pixlpal";
static const char NVS_SPACE[] = "mtb_web";
static const size_t MAX_BODY = 4096;
static const int MIN_BRIGHTNESS = 5, MAX_BRIGHTNESS = 255;

extern const uint8_t pageStart[]  asm("_binary_index_html_gz_start");
extern const uint8_t pageEnd[]    asm("_binary_index_html_gz_end");
extern const uint8_t zonesStart[] asm("_binary_timezones_json_gz_start");
extern const uint8_t zonesEnd[]   asm("_binary_timezones_json_gz_end");

extern uint16_t currentStatusLEDcolor;

static httpd_handle_t server = NULL;
static char timeZoneName[48] = "";                    // For example "Africa/Lagos". Empty until it is chosen.
static std::atomic<uint32_t> brightnessChangedAt{0};  // Not saved yet if not 0
static std::atomic<uint32_t> restartAt{0};

//****************************************************************************************
// Helpers
static bool isIpv4(const sockaddr_storage& address, uint8_t* out) {
    if(address.ss_family == AF_INET) memcpy(out, &((const sockaddr_in*)&address)->sin_addr, 4);
#if CONFIG_LWIP_IPV6
    else if(address.ss_family == AF_INET6 && IN6_IS_ADDR_V4MAPPED(&((const sockaddr_in6*)&address)->sin6_addr)) memcpy(out, (const uint8_t*)&((const sockaddr_in6*)&address)->sin6_addr + 12, 4);
#endif
    else return false;
    return true;
}

// true if the request came through the M1's own hotspot
static bool fromHotspot(httpd_req_t* req) {
    if(!mtb_Wifi_Hotspot_Active()) return false;
    sockaddr_storage local = {}, peer = {};
    socklen_t localLen = sizeof(local), peerLen = sizeof(peer);
    int fd = httpd_req_to_sockfd(req);
    if(getsockname(fd, (sockaddr*)&local, &localLen) != 0 || getpeername(fd, (sockaddr*)&peer, &peerLen) != 0) return false;
    uint8_t to[4], from[4];
    if(!isIpv4(local, to) || !isIpv4(peer, from)) return false;
    IPAddress hotspot = mtb_Wifi_Hotspot_IP();
    return IPAddress(to[0], to[1], to[2], to[3]) == hotspot && from[0] == hotspot[0] && from[1] == hotspot[1] && from[2] == hotspot[2];
}

static bool readToken(httpd_req_t* req, char* token, size_t size) {
    return httpd_req_get_hdr_value_str(req, "X-Pixlpal-Token", token, size) == ESP_OK;
}

bool isAllowed(httpd_req_t* req) {
    char token[MTB_WEB_TOKEN_LEN + 1];
    if(!readToken(req, token, sizeof(token))) return false;
    if(!fromHotspot(req)) return mtb_Web_Auth_Check(token);
    mtb_Wifi_Note_Setup_Use();
    return true;
}

void setCommonHeaders(httpd_req_t* req) {
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
}

esp_err_t sendJson(httpd_req_t* req, const JsonDocument& doc, const char* status) {
    String body;
    serializeJson(doc, body);
    httpd_resp_set_status(req, status);
    httpd_resp_set_type(req, "application/json");
    setCommonHeaders(req);
    return httpd_resp_send(req, body.c_str(), body.length());
}

esp_err_t sendOk(httpd_req_t* req) {
    JsonDocument doc;
    doc["ok"] = true;
    return sendJson(req, doc);
}

esp_err_t sendError(httpd_req_t* req, const char* status, const char* message) {
    JsonDocument doc;
    doc["error"] = message;
    return sendJson(req, doc, status);
}

esp_err_t sendNotAllowed(httpd_req_t* req) { return sendError(req, "401 Unauthorized", "This browser is not paired."); }

bool readBody(httpd_req_t* req, JsonDocument& doc) {
    if(req->content_len == 0 || req->content_len > MAX_BODY){
        sendError(req, "400 Bad Request", "The request is empty or too long.");
        return false;
    }
    static char* body = (char*)heap_caps_malloc(MAX_BODY, MALLOC_CAP_SPIRAM);    // The server handles one request at a time
    if(!body) return false;
    size_t got = 0;
    while(got < req->content_len){
        int n = httpd_req_recv(req, body + got, req->content_len - got);
        if(n == HTTPD_SOCK_ERR_TIMEOUT) sendError(req, "408 Request Timeout", "The request took too long to arrive. Try again.");
        if(n <= 0) return false;
        got += n;
    }
    if(deserializeJson(doc, (const char*)body, got) || !doc.is<JsonObject>()){
        sendError(req, "400 Bad Request", "The request is not valid JSON.");
        return false;
    }
    return true;
}

static bool isPrintable(const char* text) {
    for(; *text; text++) if(*text < 32 || *text > 126) return false;
    return true;
}

//****************************************************************************************
// Page
static esp_err_t sendPacked(httpd_req_t* req, const char* type, const uint8_t* start, const uint8_t* end) {
    httpd_resp_set_type(req, type);
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
    httpd_resp_set_hdr(req, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(req, "X-Frame-Options", "DENY");
    return httpd_resp_send(req, (const char*)start, end - start);
}

static esp_err_t getPage(httpd_req_t* req)  { return sendPacked(req, "text/html; charset=utf-8", pageStart, pageEnd); }
static esp_err_t getZones(httpd_req_t* req) { return sendPacked(req, "application/json", zonesStart, zonesEnd); }

// Phones ask for a known address to find out if a network needs a sign-in page.
// Sending them to the M1 makes the setup page open by itself.
static esp_err_t handleNotFound(httpd_req_t* req, httpd_err_code_t) {
    if(!fromHotspot(req)) return sendError(req, "404 Not Found", "There is nothing at this address.");
    static const char location[] = "http://4.3.2.1/";
    httpd_resp_set_status(req, "302 Found");
    httpd_resp_set_hdr(req, "Location", location);
    httpd_resp_set_type(req, "text/html");
    setCommonHeaders(req);
    return httpd_resp_sendstr(req, "<a href=\"http://4.3.2.1/\">Set up PIXLPAL</a>");
}

//****************************************************************************************
// Pairing
static esp_err_t getHello(httpd_req_t* req) {
    JsonDocument doc;
    doc["allowed"] = isAllowed(req);
    doc["hotspot"] = fromHotspot(req);
    return sendJson(req, doc);
}

static esp_err_t postPairStart(httpd_req_t* req) {
    char token[MTB_WEB_TOKEN_LEN + 1];
    if(!readToken(req, token, sizeof(token))) return sendNotAllowed(req);
    if(!mtb_Web_Pair_Start()) return sendError(req, "429 Too Many Requests", "Too many wrong PINs. Wait 30 seconds, then try again.");
    return sendOk(req);
}

static esp_err_t postPair(httpd_req_t* req) {
    char token[MTB_WEB_TOKEN_LEN + 1];
    if(!readToken(req, token, sizeof(token))) return sendNotAllowed(req);
    JsonDocument doc;
    if(!readBody(req, doc)) return ESP_OK;
    switch(mtb_Web_Pair_Finish(doc["pin"] | "", token)){
    case PAIR_WRONG_PIN: return sendError(req, "403 Forbidden", "That PIN is not right. Check the panel and try again.");
    case PAIR_NO_PIN:    return sendError(req, "410 Gone", "That PIN has expired. Ask for a new one.");
    default: break;
    }
    JsonDocument answer;
    answer["token"] = token;
    return sendJson(req, answer);
}

static esp_err_t postForget(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    mtb_Web_Auth_Forget_All();
    return sendOk(req);
}

//****************************************************************************************
// Settings
static const char* joinName(Mtb_Wifi_Join_t join) {
    switch(join){
    case WIFI_JOIN_CONNECTING:   return "connecting";
    case WIFI_JOIN_CONNECTED:    return "connected";
    case WIFI_JOIN_BAD_PASSWORD: return "badPassword";
    case WIFI_JOIN_NOT_FOUND:    return "notFound";
    case WIFI_JOIN_FAILED:       return "failed";
    default:                     return "none";
    }
}

static esp_err_t getState(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    JsonDocument doc;
    doc["name"] = (const char*)pxp_BLE_Name;
    doc["brightness"] = panelBrightness;
    doc["tz"] = (const char*)ntp_TimeZone;
    doc["tzName"] = (const char*)timeZoneName;
    doc["version"] = esp_app_get_description()->version;
    doc["uptime"] = millis() / 1000;
    doc["freeRam"] = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    doc["minFreeRam"] = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL);
    JsonObject wifi = doc["wifi"].to<JsonObject>();
    bool connected = WiFi.status() == WL_CONNECTED;
    wifi["connected"] = connected;
    wifi["join"] = joinName(mtb_Wifi_Join_Status());
    wifi["hotspot"] = mtb_Wifi_Hotspot_Active();
    if(connected){
        wifi["ssid"] = WiFi.SSID();
        wifi["ip"] = WiFi.localIP().toString();
        wifi["rssi"] = WiFi.RSSI();
    }
    mtb_Web_Apps_Add_State(doc);
    return sendJson(req, doc);
}

static void saveTimeZoneName() {
    nvs_handle_t nvs;
    if(nvs_open(NVS_SPACE, NVS_READWRITE, &nvs) != ESP_OK) return;
    nvs_set_str(nvs, "tz_name", timeZoneName);
    nvs_commit(nvs);
    nvs_close(nvs);
}

static esp_err_t postSettings(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    JsonDocument doc;
    if(!readBody(req, doc)) return ESP_OK;

    // Check everything first, so that a bad value changes nothing
    JsonVariant brightness = doc["brightness"], name = doc["name"], tz = doc["tz"], tzName = doc["tzName"];
    if(!brightness.isNull() && (!brightness.is<int>() || brightness.as<int>() < MIN_BRIGHTNESS || brightness.as<int>() > MAX_BRIGHTNESS))
        return sendError(req, "400 Bad Request", "Brightness must be from 5 to 255.");
    if(!name.isNull()){
        const char* text = name | "";
        if(!text[0] || strlen(text) >= sizeof(pxp_BLE_Name) || !isPrintable(text)) return sendError(req, "400 Bad Request", "Use 1 to 19 plain letters, numbers or symbols for the name.");
    }
    if(!tz.isNull()){
        const char *rule = tz | "", *zone = tzName | "";
        if(!rule[0] || strlen(rule) >= sizeof(ntp_TimeZone) || !isPrintable(rule) || strlen(zone) >= sizeof(timeZoneName) || !isPrintable(zone)) return sendError(req, "400 Bad Request", "That time zone is not valid.");
    }

    if(!brightness.isNull()){
        panelBrightness = brightness.as<int>();
        mtb_Panel_Set_Brightness(panelBrightness);
        mtb_Set_Status_RGB_LED(currentStatusLEDcolor);
        brightnessChangedAt = millis();    // Saved once the slider stops moving, to spare the flash
    }
    if(!name.isNull()){
        strcpy(pxp_BLE_Name, name.as<const char*>());
        mtb_Write_Nvs_Struct("pxpBleDevName", pxp_BLE_Name, sizeof(pxp_BLE_Name));
    }
    if(!tz.isNull()){
        strcpy(ntp_TimeZone, tz.as<const char*>());
        strcpy(timeZoneName, tzName | "");
        setenv("TZ", ntp_TimeZone, 1);
        tzset();
        if(Mtb_Applications::currentRunningApp) Mtb_Applications::currentRunningApp->elementRefresh = true;
        mtb_Write_Nvs_Struct("ntp TimeZone", ntp_TimeZone, sizeof(ntp_TimeZone));
        saveTimeZoneName();
    }
    return sendOk(req);
}

static esp_err_t postRestart(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    restartAt = millis() + 1000;
    return sendOk(req);
}

//****************************************************************************************
// Wi-Fi
static esp_err_t getScan(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    char query[16];
    bool again = httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK && strcmp(query, "new=1") == 0;

    JsonDocument doc;
    int found = WiFi.scanComplete();
    if(mtb_Wifi_Join_Status() == WIFI_JOIN_CONNECTING) found = WIFI_SCAN_RUNNING;
    else if(found != WIFI_SCAN_RUNNING && (again || found < 0)){
        WiFi.scanDelete();
        WiFi.scanNetworks(true);
        found = WIFI_SCAN_RUNNING;
    }
    doc["scanning"] = found == WIFI_SCAN_RUNNING;
    JsonArray networks = doc["networks"].to<JsonArray>();
    for(int i = 0; i < found && networks.size() < 30; i++){
        String ssid = WiFi.SSID(i);
        if(ssid.length() == 0) continue;
        bool listed = false;
        for(JsonObject other : networks) if(ssid == other["ssid"].as<const char*>()) listed = true;
        if(listed) continue;                    // Results come strongest first, so keep the first one
        JsonObject network = networks.add<JsonObject>();
        network["ssid"] = ssid;
        network["rssi"] = WiFi.RSSI(i);
        network["open"] = WiFi.encryptionType(i) == WIFI_AUTH_OPEN;
    }
    return sendJson(req, doc);
}

static esp_err_t postWifi(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    JsonDocument doc;
    if(!readBody(req, doc)) return ESP_OK;
    if(mtb_Wifi_Join_Status() == WIFI_JOIN_CONNECTING) return sendError(req, "409 Conflict", "The M1 is already connecting. Wait a moment.");
    if(!mtb_Wifi_Join(doc["ssid"] | "", doc["pass"] | "")) return sendError(req, "400 Bad Request", "The network name must be 1 to 31 characters, and the password 8 to 63.");
    return sendOk(req);
}

//****************************************************************************************
void addHandler(const char* path, httpd_method_t method, esp_err_t (*handler)(httpd_req_t*)) {
    httpd_uri_t uri = {};
    uri.uri = path;
    uri.method = method;
    uri.handler = handler;
    ESP_ERROR_CHECK_WITHOUT_ABORT(httpd_register_uri_handler(server, &uri));
}

void mtb_Web_Init(void) {
    mtb_Read_Nvs_Struct("pxpBleDevName", pxp_BLE_Name, sizeof(pxp_BLE_Name));
    nvs_handle_t nvs;
    if(nvs_open(NVS_SPACE, NVS_READONLY, &nvs) == ESP_OK){
        size_t size = sizeof(timeZoneName);
        if(nvs_get_str(nvs, "tz_name", timeZoneName, &size) != ESP_OK) timeZoneName[0] = 0;
        nvs_close(nvs);
    }
    mtb_Web_Auth_Init();
    mtb_Web_Apps_Init();

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 6144;
    config.max_open_sockets = 5;
    config.max_uri_handlers = 24;
    config.lru_purge_enable = true;
    config.task_priority = 3;
    if(httpd_start(&server, &config) != ESP_OK){
        ESP_LOGE(TAG, "The web server could not start");
        return;
    }
    addHandler("/", HTTP_GET, getPage);
    addHandler("/timezones.json", HTTP_GET, getZones);
    addHandler("/api/hello", HTTP_GET, getHello);
    addHandler("/api/pair/start", HTTP_POST, postPairStart);
    addHandler("/api/pair", HTTP_POST, postPair);
    addHandler("/api/forget", HTTP_POST, postForget);
    addHandler("/api/state", HTTP_GET, getState);
    addHandler("/api/settings", HTTP_POST, postSettings);
    addHandler("/api/restart", HTTP_POST, postRestart);
    addHandler("/api/wifi/scan", HTTP_GET, getScan);
    addHandler("/api/wifi", HTTP_POST, postWifi);
    mtb_Web_Apps_Add_Handlers();
    httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, handleNotFound);
}

void mtb_Web_Loop(void) {
    static bool announced = false;
    uint32_t now = millis();

    if(!mtb_Web_Apps_Busy()) mtb_Web_Screen_Loop();
    mtb_Web_Apps_Loop();

    if(!announced && WiFi.status() == WL_CONNECTED){
        announced = true;
        if(MDNS.begin(HOSTNAME)) MDNS.addService("http", "tcp", 80);
        ESP_LOGI(TAG, "Control page: http://%s.local or http://%s", HOSTNAME, WiFi.localIP().toString().c_str());
        statusBarNotif.mtb_Scroll_This_Text(String("CONTROL PAGE:  pixlpal.local  OR  ") + WiFi.localIP().toString(), SKY_BLUE_CRAYOLA);
    }

    uint32_t changed = brightnessChangedAt, restart = restartAt;
    bool restarting = restart != 0 && (int32_t)(now - restart) >= 0;
    if(changed != 0 && (restarting || (int32_t)(now - changed) > 1500)){
        brightnessChangedAt = 0;
        mtb_Write_Nvs_Struct("pan_brghnss", &panelBrightness, sizeof(uint8_t));
    }
    if(restarting) device_SD_RS(TEMP_RS);
}

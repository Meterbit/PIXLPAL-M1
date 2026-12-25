/**
 * @file mtb_wifi.cpp
 * @brief Wi-Fi station and setup-hotspot management.
 *
 * The event handlers only record what happened and update the status icons.
 * Every connect, disconnect and hotspot change is made by mtb_Wifi_Loop(), so
 * the Wi-Fi driver is controlled from a single task.
 */
#include "mtb_wifi.h"
#include <DNSServer.h>
#include <atomic>
#include <string.h>
#include <esp_wifi.h>
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_random.h"
#include "mtb_mqtt.h"
#include "mtb_ntp.h"
#include "mtb_nvs.h"
#include "mtb_graphics.h"
#include "mtb_engine.h"

static const char* TAG = "MTB_WIFI";

// Older firmware saved this placeholder network when none had been set.
static const char OLD_PLACEHOLDER_SSID[] = "MTB_TEST";

static const uint32_t RETRY_MS             = 5000;   // After an attempt at the saved network fails
static const uint32_t ATTEMPT_MS           = 20000;  // How long an attempt may take before it is started again
static const uint32_t RETRY_HOTSPOT_MS     = 30000;  // Between attempts while the hotspot is open
static const uint32_t OPEN_HOTSPOT_MS      = 60000;  // Offline this long before the hotspot opens
static const uint32_t CLOSE_HOTSPOT_MS     = 60000;  // Online this long before the hotspot closes
static const uint32_t JOIN_TIMEOUT_MS      = 25000;
static const uint32_t REPLY_MS             = 1000;   // Lets the web page get its answer before the network changes
static const uint32_t SETUP_IDLE_MS        = 60000;  // Setup counts as abandoned after this long without a request

EXT_RAM_BSS_ATTR Wifi_Credentials last_Successful_Wifi;
EXT_RAM_BSS_ATTR static Wifi_Credentials pendingWifi;

// Written by the event handlers, read by mtb_Wifi_Loop()
static std::atomic<bool>    hasIp{false};
static std::atomic<bool>    dropped{false};
static std::atomic<uint8_t> dropReason{0};

// Written by mtb_Wifi_Join(), read by mtb_Wifi_Loop()
static std::atomic<bool> joinRequested{false};
static std::atomic<uint32_t> joinRequestedAt{0};
static std::atomic<Mtb_Wifi_Join_t> joinStatus{WIFI_JOIN_NONE};

static std::atomic<bool> hotspotActive{false};
static std::atomic<bool> setupUsed{false};
static std::atomic<uint32_t> setupUsedAt{0};
static char hotspotName[16];
static char hotspotPass[9];
static const IPAddress hotspotIp(4, 3, 2, 1);        // Some phones only show the setup page for a public-looking address
static DNSServer dnsServer;

//****************************************************************************************
// Event handlers
static void handle_wifi_connected(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    ESP_LOGI(TAG, "Connected to the access point");
    Mtb_Applications::pxpWifiConnectStatus = true;
}

static void handle_ip_address_obtained(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    hasIp = true;
    mtb_Show_Status_Bar_Icon({"/batIcons/sta_mode.png", 1, 1});
    mtb_Set_Status_RGB_LED(GREEN);
    mtb_Launch_This_Service(mtb_Mqtt_Client_Sv);
}

static void handle_wifi_disconnected(void* arg, esp_event_base_t event_base, int32_t event_id, void* event_data) {
    dropReason = ((wifi_event_sta_disconnected_t*)event_data)->reason;
    hasIp = false;
    dropped = true;
    mtb_Kill_This_Service(mtb_Mqtt_Client_Sv);
    Mtb_Applications::internetConnectStatus = false;
    if(Mtb_Applications::pxpWifiConnectStatus == true){
        ESP_LOGI(TAG, "Disconnected, reason %u", dropReason.load());
        mtb_Show_Status_Bar_Icon({"/batIcons/wipe7x7.png", 1, 1});
        mtb_Show_Status_Bar_Icon({"/batIcons/wipe7x7.png", 10, 1});
        Mtb_Applications::pxpWifiConnectStatus = false;
        mtb_Set_Status_RGB_LED(YELLOW);
    }
}

//****************************************************************************************
// Hotspot
static void hotspotOpen() {
    WiFi.softAPConfig(hotspotIp, hotspotIp, IPAddress(255, 255, 255, 0), IPAddress(4, 3, 2, 2), hotspotIp);
    if(!WiFi.softAP(hotspotName, hotspotPass, 1, 0, 4)){
        ESP_LOGE(TAG, "The setup hotspot could not be opened");
        return;
    }
    dnsServer.start(53, "*", hotspotIp);   // Send every address to the setup page
    hotspotActive = true;
    ESP_LOGI(TAG, "Setup hotspot \"%s\" is open", hotspotName);
}

static void hotspotClose() {
    hotspotActive = false;
    dnsServer.stop();
    WiFi.softAPdisconnect(true);
    ESP_LOGI(TAG, "Setup hotspot closed");
}

//****************************************************************************************
static void startConnecting(const Wifi_Credentials& network) {
    WiFi.disconnect();
    delay(100);
    hasIp = false;
    dropped = false;
    WiFi.begin(network.ssid, network.pass);
}

static bool isPasswordReason(uint8_t reason) {
    return reason == WIFI_REASON_AUTH_FAIL || reason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
           reason == WIFI_REASON_HANDSHAKE_TIMEOUT || reason == WIFI_REASON_MIC_FAILURE;
}

static bool isNotFoundReason(uint8_t reason) {
    return reason == WIFI_REASON_NO_AP_FOUND || reason == WIFI_REASON_NO_AP_FOUND_W_COMPATIBLE_SECURITY ||
           reason == WIFI_REASON_NO_AP_FOUND_IN_AUTHMODE_THRESHOLD || reason == WIFI_REASON_NO_AP_FOUND_IN_RSSI_THRESHOLD;
}

// A router can answer a wrong password with different reasons from one attempt to
// the next, so two refusals are enough whatever the last reason was.
static Mtb_Wifi_Join_t joinFailure(uint8_t passwordRefusals, uint8_t lastReason) {
    if(passwordRefusals >= 2 || isPasswordReason(lastReason)) return WIFI_JOIN_BAD_PASSWORD;
    return isNotFoundReason(lastReason) ? WIFI_JOIN_NOT_FOUND : WIFI_JOIN_FAILED;
}

void mtb_Wifi_Loop() {
    static bool joining = false, triedSaved = false;
    static uint8_t joinDrops = 0;
    static uint32_t joinStart = 0, lastAttempt = 0, offlineSince = 0, onlineSince = 0;
    static uint8_t passwordRefusals = 0;
    uint32_t now = millis();   // Never 0 here, so 0 can mean "not set"

    if(joinRequested && (int32_t)(now - joinRequestedAt) > (int32_t)REPLY_MS){
        joinRequested = false;
        joining = true;
        joinDrops = passwordRefusals = 0;
        joinStart = now;
        startConnecting(pendingWifi);
        return;
    }

    if(joining){
        Mtb_Wifi_Join_t result = WIFI_JOIN_CONNECTING;
        if(hasIp) result = WIFI_JOIN_CONNECTED;
        else if(dropped.exchange(false) && dropReason != WIFI_REASON_ASSOC_LEAVE){
            uint8_t reason = dropReason;
            ESP_LOGI(TAG, "Join attempt %u ended, reason %u", joinDrops + 1, reason);
            if(isPasswordReason(reason)) passwordRefusals++;
            if(++joinDrops >= 3) result = joinFailure(passwordRefusals, reason);
            else startConnecting(pendingWifi);
        }
        if(result == WIFI_JOIN_CONNECTING && now - joinStart > JOIN_TIMEOUT_MS){
            result = joinFailure(passwordRefusals, dropReason);
        }
        if(result == WIFI_JOIN_CONNECTING) return;

        joining = false;
        offlineSince = onlineSince = 0;
        if(result == WIFI_JOIN_CONNECTED){
            snprintf(pendingWifi.ipAdr, sizeof(pendingWifi.ipAdr), "%s", WiFi.localIP().toString().c_str());
            last_Successful_Wifi = pendingWifi;
            mtb_Write_Nvs_Struct("Wifi Cred", &last_Successful_Wifi, sizeof(Wifi_Credentials));
        } else {
            WiFi.disconnect();
            triedSaved = false;   // Go straight back to the saved network
        }
        memset(pendingWifi.pass, 0, sizeof(pendingWifi.pass));
        joinStatus = result;
        return;
    }

    if(hasIp){
        offlineSince = 0;
        if(onlineSince == 0) onlineSince = now;
        if(hotspotActive && now - onlineSince > CLOSE_HOTSPOT_MS) hotspotClose();
        return;
    }

    onlineSince = 0;
    if(offlineSince == 0) offlineSince = now;
    if(!hotspotActive && (!mtb_Wifi_Has_Saved_Network() || now - offlineSince > OPEN_HOTSPOT_MS)) hotspotOpen();

    // Connecting makes the radio change channel, which drops anyone using the
    // hotspot. So leave the saved network alone while someone is setting up. A
    // phone that is only joined doesn't count: phones rejoin hotspots by themselves.
    if(!mtb_Wifi_Has_Saved_Network() || WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
    if(hotspotActive && setupUsed && millis() - setupUsedAt < SETUP_IDLE_MS) return;
    uint32_t wait = hotspotActive ? RETRY_HOTSPOT_MS : dropped ? RETRY_MS : ATTEMPT_MS;
    if(!triedSaved || now - lastAttempt > wait){
        triedSaved = true;
        lastAttempt = now;
        startConnecting(last_Successful_Wifi);
    }
}

//****************************************************************************************
bool mtb_Wifi_Join(const char* ssid, const char* pass) {
    size_t ssidLen = strlen(ssid), passLen = strlen(pass);
    if(ssidLen == 0 || ssidLen >= sizeof(pendingWifi.ssid)) return false;
    if(passLen != 0 && (passLen < 8 || passLen >= sizeof(pendingWifi.pass))) return false;
    if(joinStatus == WIFI_JOIN_CONNECTING) return false;

    memset(&pendingWifi, 0, sizeof(pendingWifi));
    memcpy(pendingWifi.ssid, ssid, ssidLen);
    memcpy(pendingWifi.pass, pass, passLen);
    joinStatus = WIFI_JOIN_CONNECTING;
    joinRequestedAt = millis();
    joinRequested = true;
    return true;
}

void mtb_Wifi_Note_Setup_Use() {
    setupUsedAt = millis();
    setupUsed = true;
}

Mtb_Wifi_Join_t mtb_Wifi_Join_Status()   { return joinStatus; }
bool mtb_Wifi_Has_Saved_Network()        { return last_Successful_Wifi.ssid[0] != 0; }
bool mtb_Wifi_Hotspot_Active()           { return hotspotActive; }
const char* mtb_Wifi_Hotspot_Name()      { return hotspotName; }
const char* mtb_Wifi_Hotspot_Password()  { return hotspotPass; }
IPAddress mtb_Wifi_Hotspot_IP()          { return hotspotIp; }

//****************************************************************************************
void mtb_Wifi_Init() {
    memset(&last_Successful_Wifi, 0, sizeof(last_Successful_Wifi));
    mtb_Read_Nvs_Struct("Wifi Cred", &last_Successful_Wifi, sizeof(Wifi_Credentials));
    last_Successful_Wifi.ssid[sizeof(last_Successful_Wifi.ssid) - 1] = 0;
    last_Successful_Wifi.pass[sizeof(last_Successful_Wifi.pass) - 1] = 0;
    if(strcmp(last_Successful_Wifi.ssid, OLD_PLACEHOLDER_SSID) == 0) memset(&last_Successful_Wifi, 0, sizeof(last_Successful_Wifi));

    WiFi.persistent(false);          // The credentials are saved here, not by the Wi-Fi driver
    WiFi.setAutoReconnect(false);    // mtb_Wifi_Loop() does the retrying
    WiFi.setSleep(false);            // The M1 runs on mains power, and power saving makes the web page slow
    WiFi.enableIPv6();               // Without an IPv6 address, computers wait 5 seconds when looking up pixlpal.local
    WiFi.mode(WIFI_MODE_STA);
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_CONNECTED, &handle_wifi_connected, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &handle_ip_address_obtained, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, &handle_wifi_disconnected, NULL, NULL));

    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(hotspotName, sizeof(hotspotName), "PIXLPAL-%02X%02X", mac[4], mac[5]);
    static const char letters[] = "abcdefghjkmnpqrstuvwxyz23456789";   // No look-alikes such as l, 1, o and 0
    for(int i = 0; i < 8; i++) hotspotPass[i] = letters[esp_random() % (sizeof(letters) - 1)];

    mtb_Launch_This_Service(mtb_Sntp_Time_Sv);
}

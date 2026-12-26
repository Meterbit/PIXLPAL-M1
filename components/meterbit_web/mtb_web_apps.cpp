/**
 * @file mtb_web_apps.cpp
 * @brief The Apps part of the web API.
 *
 *   GET  /api/apps                 Every app in this firmware
 *   GET  /api/app/ui?id=11/0       The app's controls, exactly as its author wrote them
 *   GET  /api/app/data?id=11/0     The lists its controls offer, also as written
 *   GET  /api/app/state?id=11/0    {version, state}: the current values of its controls
 *   POST /api/app/launch           {id}
 *   POST /api/app/command          {id, command: {app_command, ...}}
 *   POST /api/cycle                {active, seconds, apps: ["0/0", ...]}
 *
 * The web server never starts or stops apps itself: that can take seconds. It leaves
 * a request for mtb_Web_Apps_Loop(). Commands run one at a time in their own service.
 */
#include "mtb_web_apps.h"
#include <Arduino.h>
#include <string.h>
#include "esp_log.h"
#include "mtb_engine.h"
#include "mtb_web_http.h"
#include "mtb_web_screen.h"
#include "mtb_wifi.h"

static const char* TAG = "MTB_WEB_APPS";
static const int COMMAND_QUEUE_SIZE = 5;
static const int COMMAND_FNS = sizeof(Mtb_Applications::bleAppComServiceFns) / sizeof(Mtb_Applications::bleAppComServiceFns[0]);
static const uint32_t COMMAND_IDLE_MS = 5000;      // The command service stops after this long without work
static const uint32_t SETTLE_MS = 5000;            // Longest wait for the running app to finish starting
static const uint32_t STEP_TIMEOUT_MS = 30000;
static const int MIN_CYCLE_SECONDS = 5, MAX_CYCLE_SECONDS = 600;

struct Command_t {
    Mtb_User_AppID_t app;
    JsonDocument json;
};

enum Request_Type_t : uint8_t { REQUEST_NONE, REQUEST_LAUNCH, REQUEST_CYCLE };

struct Request_t {
    Request_Type_t type;
    Mtb_User_AppID_t app;                       // For REQUEST_LAUNCH
    bool active;                                // The rest is for REQUEST_CYCLE
    uint16_t seconds;
    uint8_t count;
    Mtb_User_AppID_t apps[CYCLING_APP_SLOTS];
};

enum Step_t : uint8_t { STEP_IDLE, STEP_STOP_CYCLING, STEP_SETTLE, STEP_STARTING };

static SemaphoreHandle_t requestLock = NULL;    // Only the web server and the main task use it
static Request_t waiting = {};                  // The newest request replaces an older one that has not begun
static Request_t job = {};                      // The one being carried out
static Step_t step = STEP_IDLE;

static QueueHandle_t commandQueue = NULL;
static TaskHandle_t command_Task_H = NULL;
static void commandTask(void* dService);
static Mtb_Services* command_Sv = nullptr;

//****************************************************************************************
// Helpers
static bool sameApp(Mtb_User_AppID_t a, Mtb_User_AppID_t b) { return a.GenApp == b.GenApp && a.SpeApp == b.SpeApp; }

static String idText(Mtb_User_AppID_t id) { return String(id.GenApp) + "/" + String(id.SpeApp); }

static Mtb_App_Registry_Entry* findApp(const char* id) {
    unsigned gen, spe;
    char extra;
    if(!id || sscanf(id, "%u/%u%c", &gen, &spe, &extra) != 2 || gen > UINT16_MAX || spe > UINT16_MAX) return nullptr;
    return mtb_Find_App({(uint16_t)gen, (uint16_t)spe});
}

// The app named in "?id=". On failure it has already sent the answer.
static Mtb_App_Registry_Entry* requestedApp(httpd_req_t* req) {
    char query[32], id[16];
    Mtb_App_Registry_Entry* app = nullptr;
    if(httpd_req_get_url_query_str(req, query, sizeof(query)) == ESP_OK && httpd_query_key_value(query, "id", id, sizeof(id)) == ESP_OK) app = findApp(id);
    if(!app) sendError(req, "404 Not Found", "This M1 has no such app.");
    return app;
}

static bool isRunning(Mtb_User_AppID_t id) {
    Mtb_Applications* app = Mtb_Applications::currentRunningApp;
    return app && app->app_is_Running == pdTRUE && sameApp(app->appID, id);
}

// An app gives its texts when it registers, or later with mtb_App_Set_Mobile_UI()
static const char* textOf(Mtb_App_Registry_Entry* app, const char* registered, const char* Mtb_Applications::* later) {
    if(registered) return registered;
    Mtb_Applications* instance = app->getRaw();
    return instance ? instance->*later : nullptr;
}
static const char* manifestOf(Mtb_App_Registry_Entry* app) { return textOf(app, app->manifest, &Mtb_Applications::appMobile_Manifest); }
static const char* uiOf(Mtb_App_Registry_Entry* app)       { return textOf(app, app->uiApi, &Mtb_Applications::appMobile_UiApi); }
static const char* dataOf(Mtb_App_Registry_Entry* app)     { return textOf(app, app->uiData, &Mtb_Applications::appMobile_Data); }

// "worldClock_App" -> "World Clock", for apps that have no manifest
static String nameFromCode(const char* code) {
    String in = code, out;
    if(in.endsWith("App")) in.remove(in.length() - 3);
    for(size_t i = 0; i < in.length(); i++){
        char c = in[i];
        bool newWord = i > 0 && isupper(c) && islower(in[i - 1]);
        if(c == '_') newWord = true;
        if(newWord && out.length() && !out.endsWith(" ")) out += ' ';
        if(c != '_') out += (out.length() == 0 || out.endsWith(" ")) ? (char)toupper(c) : c;
    }
    out.trim();
    return out;
}

// Without a saved network the panel has to keep showing how to join the hotspot
static bool panelIsForSetup() {
    return mtb_Wifi_Hotspot_Active() && !mtb_Wifi_Has_Saved_Network() && !Mtb_Applications::pxpWifiConnectStatus;
}

static esp_err_t sendSetupFirst(httpd_req_t* req) { return sendError(req, "409 Conflict", "Connect the M1 to Wi-Fi first. Until then its panel shows the setup screen."); }

static void leaveRequest(const Request_t& request) {
    xSemaphoreTake(requestLock, portMAX_DELAY);
    waiting = request;
    xSemaphoreGive(requestLock);
}

//****************************************************************************************
// Reading
static esp_err_t getApps(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    JsonDocument doc;
    JsonArray list = doc["apps"].to<JsonArray>();
    for(Mtb_App_Registry_Entry* app = mtb_App_Registry_Head; app; app = app->next){
        JsonObject item = list.add<JsonObject>();
        item["id"] = idText(app->appID);
        item["name"] = nameFromCode(app->codeName);
        item["controls"] = uiOf(app) != nullptr;
        const char* text = manifestOf(app);
        if(!text) continue;
        JsonDocument manifest;
        DeserializationError error = deserializeJson(manifest, text);
        if(error || !manifest.is<JsonObject>()){
            item["problem"] = String("The app's manifest is not valid JSON: ") + (error ? error.c_str() : "it must be an object") + ".";
            continue;
        }
        if(manifest["name"].is<const char*>()) item["name"] = manifest["name"];
        for(const char* key : {"about", "author", "version"}) if(manifest[key].is<const char*>()) item[key] = manifest[key];
    }
    return sendJson(req, doc);
}

static esp_err_t sendText(httpd_req_t* req, const char* text) {
    httpd_resp_set_type(req, "application/json");
    setCommonHeaders(req);
    return httpd_resp_sendstr(req, text ? text : "{}");
}

static esp_err_t getUi(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    Mtb_App_Registry_Entry* app = requestedApp(req);
    return app ? sendText(req, uiOf(app)) : ESP_OK;
}

static esp_err_t getData(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    Mtb_App_Registry_Entry* app = requestedApp(req);
    return app ? sendText(req, dataOf(app)) : ESP_OK;
}

static esp_err_t getAppState(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    Mtb_App_Registry_Entry* app = requestedApp(req);
    if(!app) return ESP_OK;
    Mtb_Applications* instance = app->getRaw();
    String values = "{}";
    uint32_t version = 0;
    if(instance && !instance->mtb_App_Get_State_Json(values, version)) return sendError(req, "503 Service Unavailable", "The app is busy. Try again.");
    return sendText(req, (String("{\"version\":") + version + ",\"state\":" + values + "}").c_str());
}

void mtb_Web_Apps_Add_State(JsonDocument& doc) {
    xSemaphoreTake(requestLock, portMAX_DELAY);
    Request_t next = waiting, now = job;
    xSemaphoreGive(requestLock);
    if(next.type == REQUEST_LAUNCH) doc["starting"] = idText(next.app);
    else if(now.type == REQUEST_LAUNCH) doc["starting"] = idText(now.app);
    doc["changing"] = next.type != REQUEST_NONE || now.type != REQUEST_NONE;

    Mtb_Applications* app = Mtb_Applications::currentRunningApp;
    if(app && app->app_is_Running == pdTRUE && mtb_Find_App(app->appID)){
        doc["app"] = idText(app->appID);
        doc["appVersion"] = app->mtb_App_State_Version();
    }
    JsonObject cycle = doc["cycle"].to<JsonObject>();
    cycle["active"] = cycling_Apps.appsCycleActive;
    cycle["seconds"] = cycling_Apps.appCycleDuration;
    JsonArray apps = cycle["apps"].to<JsonArray>();
    for(int i = 0; i < cycling_Apps.appsNoInCycle && i < CYCLING_APP_SLOTS; i++) if(mtb_Find_App(cycling_Apps.appsCycling[i])) apps.add(idText(cycling_Apps.appsCycling[i]));
}

//****************************************************************************************
// Launching and cycling
static esp_err_t postLaunch(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    JsonDocument doc;
    if(!readBody(req, doc)) return ESP_OK;
    Mtb_App_Registry_Entry* app = findApp(doc["id"]);
    if(!app) return sendError(req, "404 Not Found", "This M1 has no such app.");
    if(panelIsForSetup()) return sendSetupFirst(req);
    Request_t request = {};
    request.type = REQUEST_LAUNCH;
    request.app = app->appID;
    leaveRequest(request);
    return sendOk(req);
}

static esp_err_t postCycle(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    JsonDocument doc;
    if(!readBody(req, doc)) return ESP_OK;
    int seconds = doc["seconds"] | 0;
    if(!doc["active"].is<bool>() || !doc["apps"].is<JsonArray>()) return sendError(req, "400 Bad Request", "The request needs active, seconds and apps.");
    if(seconds < MIN_CYCLE_SECONDS || seconds > MAX_CYCLE_SECONDS) return sendError(req, "400 Bad Request", "Show each app for 5 to 600 seconds.");

    Request_t request = {};
    request.type = REQUEST_CYCLE;
    request.active = doc["active"];
    request.seconds = seconds;
    for(JsonVariant id : doc["apps"].as<JsonArray>()){
        Mtb_App_Registry_Entry* app = findApp(id);
        if(!app) return sendError(req, "400 Bad Request", "One of the apps is not in this M1.");
        for(int i = 0; i < request.count; i++) if(sameApp(request.apps[i], app->appID)) return sendError(req, "400 Bad Request", "Choose each app only once.");
        if(request.count >= CYCLING_APP_SLOTS) return sendError(req, "400 Bad Request", "Choose up to 5 apps.");
        request.apps[request.count++] = app->appID;
    }
    if(request.active && request.count == 0) return sendError(req, "400 Bad Request", "Choose at least one app.");
    if(request.active && panelIsForSetup()) return sendSetupFirst(req);
    leaveRequest(request);
    return sendOk(req);
}

static void finishJob() {
    xSemaphoreTake(requestLock, portMAX_DELAY);
    job = {};
    xSemaphoreGive(requestLock);
    step = STEP_IDLE;
}

bool mtb_Web_Apps_Busy(void) { return step != STEP_IDLE; }

static void runJob() {
    static uint32_t stepSince = 0;
    static bool panelFree = false;              // Cycling has stopped its apps, so no app is running
    uint32_t now = millis();
    bool cyclingRuns = *(mtb_App_Cycling_Sv->serviceT_Handle_ptr) != NULL;
    Mtb_Applications* current = Mtb_Applications::currentRunningApp;

    switch(step){
    case STEP_IDLE:
        xSemaphoreTake(requestLock, portMAX_DELAY);
        if(waiting.type != REQUEST_NONE && !mtb_Web_Screen_Visible()){
            job = waiting;
            waiting = {};
        }
        xSemaphoreGive(requestLock);
        if(job.type == REQUEST_NONE){
            if(waiting.type != REQUEST_NONE) mtb_Web_Screen_Dismiss();
            return;
        }
        // Left on, cycling stops without bringing an app back. That is only wanted when it is turned off.
        if(job.type == REQUEST_CYCLE && !job.active) cycling_Apps.appsCycleActive = false;
        panelFree = cyclingRuns && cycling_Apps.appsCycleActive;
        if(cyclingRuns) mtb_Kill_This_Service(mtb_App_Cycling_Sv);
        step = STEP_STOP_CYCLING;
        stepSince = now;
        break;

    case STEP_STOP_CYCLING:
        if(cyclingRuns){
            if(now - stepSince > STEP_TIMEOUT_MS){
                ESP_LOGE(TAG, "App cycling did not stop");
                finishJob();
            }
            return;
        }
        if(job.type == REQUEST_CYCLE){
            cycling_Apps.appsCycleActive = job.active;
            cycling_Apps.appCycleDuration = job.seconds;
            cycling_Apps.appsNoInCycle = job.count;
            memcpy(cycling_Apps.appsCycling, job.apps, sizeof(job.apps));
            mtb_Save_Cycle_Settings();
            if(!job.active) return finishJob();
        } else if(cycling_Apps.appsCycleActive){
            cycling_Apps.appsCycleActive = false;
            mtb_Save_Cycle_Settings();
        }
        step = STEP_SETTLE;
        stepSince = now;
        break;

    case STEP_SETTLE: {
        // An app that is still starting cannot be told to stop yet
        bool settled = panelFree || (current && *(current->appHandle_ptr) != NULL && current->app_is_Running == pdTRUE);
        if(uxQueueMessagesWaiting(appLauncherQueue) != 0 || (!settled && now - stepSince < SETTLE_MS)) return;
        if(job.type == REQUEST_CYCLE){
            mtb_Launch_This_Service(mtb_App_Cycling_Sv);
            return finishJob();
        }
        if(isRunning(job.app) && !panelFree) return finishJob();
        mtb_Identify_App_By_ID(job.app, LAUNCH_PXP_APP);
        step = STEP_STARTING;
        stepSince = now;
        break;
    }

    case STEP_STARTING:
        if(isRunning(job.app)) return finishJob();
        if(now - stepSince > STEP_TIMEOUT_MS){
            ESP_LOGE(TAG, "App %s did not start", idText(job.app).c_str());
            finishJob();
        }
        break;
    }
}

//****************************************************************************************
// Commands
static void startCommandService() {
    static SemaphoreHandle_t lock = xSemaphoreCreateMutex();     // The web server and the main task could both start it
    xSemaphoreTake(lock, portMAX_DELAY);
    mtb_Launch_This_Service(command_Sv);
    xSemaphoreGive(lock);
}

static void commandTask(void* dService) {
    Mtb_Services* THIS_SERV = (Mtb_Services*)dService;
    Command_t* command;
    while(xQueueReceive(commandQueue, &command, pdMS_TO_TICKS(COMMAND_IDLE_MS)) == pdTRUE){
        int number = command->json["app_command"];
        // The app may have been replaced while the command waited
        if(isRunning(command->app)) Mtb_Applications::currentRunningApp->bleAppComServiceFns[number](command->json);
        delete command;
    }
    mtb_Delete_This_Service(THIS_SERV);
}

static esp_err_t postCommand(httpd_req_t* req) {
    if(!isAllowed(req)) return sendNotAllowed(req);
    JsonDocument doc;
    if(!readBody(req, doc)) return ESP_OK;
    Mtb_App_Registry_Entry* app = findApp(doc["id"]);
    JsonVariant json = doc["command"], number = json["app_command"];
    if(!app) return sendError(req, "404 Not Found", "This M1 has no such app.");
    if(!isRunning(app->appID)) return sendError(req, "409 Conflict", "Show this app on the panel first.");
    if(!number.is<int>() || number.as<int>() < 0 || number.as<int>() >= COMMAND_FNS) return sendError(req, "400 Bad Request", "The control's app_command must be a number from 0 to 11.");
    if(app->getRaw()->bleAppComServiceFns[number.as<int>()] == nullptr){
        char message[64];
        snprintf(message, sizeof(message), "The app has no function for app_command %d.", number.as<int>());
        return sendError(req, "501 Not Implemented", message);
    }

    Command_t* command = new Command_t{app->appID, JsonDocument()};
    command->json.set(json);
    if(xQueueSend(commandQueue, &command, 0) != pdTRUE){
        delete command;
        return sendError(req, "503 Service Unavailable", "The app is still busy with earlier changes. Try again.");
    }
    startCommandService();
    return sendOk(req);
}

//****************************************************************************************
void mtb_Web_Apps_Init(void) {
    requestLock = xSemaphoreCreateMutex();
    commandQueue = xQueueCreate(COMMAND_QUEUE_SIZE, sizeof(Command_t*));
    command_Sv = new Mtb_Services(commandTask, &command_Task_H, "App Commands", 10240, 1);
}

void mtb_Web_Apps_Add_Handlers(void) {
    addHandler("/api/apps", HTTP_GET, getApps);
    addHandler("/api/app/ui", HTTP_GET, getUi);
    addHandler("/api/app/data", HTTP_GET, getData);
    addHandler("/api/app/state", HTTP_GET, getAppState);
    addHandler("/api/app/launch", HTTP_POST, postLaunch);
    addHandler("/api/app/command", HTTP_POST, postCommand);
    addHandler("/api/cycle", HTTP_POST, postCycle);
}

void mtb_Web_Apps_Loop(void) {
    // The service may have been stopping, for lack of work, just as a command arrived
    if(command_Task_H == NULL && uxQueueMessagesWaiting(commandQueue) != 0) startCommandService();
    runJob();
}

#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_app_tools.h"
#include "my_secret_keys.h"
#include "googleNews_ui.h"

struct GNews_Settings_t {
    char key[100];
    char language[8];
    uint16_t minutes;       // Between requests. Free keys allow about 100 requests a day.
};

EXT_RAM_BSS_ATTR static GNews_Settings_t settings;

EXT_RAM_BSS_ATTR TaskHandle_t googleNews_Task_H = NULL;
void googleNews_App_Task(void *);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *googleNews_App;
Mtb_Applications* googleNews_App_GetInstance() {
    if (!googleNews_App) googleNews_App = new Mtb_Applications_StatusBar(googleNews_App_Task, &googleNews_Task_H, "Google News", {1,0}, 6144);
    return googleNews_App;
}
MTB_REGISTER_APP_WITH_UI(googleNews_App, 1, 0, manifest, ui_api, ui_data)

//****************************************************************************************
static void showSettingsOnPage() {
    googleNews_App->mtb_App_Set_State("minutes", settings.minutes);
    googleNews_App->mtb_App_Set_State("language", String(settings.language));
    googleNews_App->mtb_App_Set_State("hasKey", mtb_Key_Is_Set(settings.key));     // Never send a key back to the page
}

static void settingsChanged() {
    mtb_Write_Nvs_Struct("gnewsSet", &settings, sizeof(settings));
    showSettingsOnPage();
    googleNews_App->elementRefresh = true;
}

static void getAgain(JsonDocument&) {                           // app_command 0
    googleNews_App->elementRefresh = true;
}

static void setMinutes(JsonDocument& command) {                 // app_command 1
    settings.minutes = constrain(command["minutes"] | 30, 15, 240);
    settingsChanged();
}

static void setKey(JsonDocument& command) {                     // app_command 2
    mtb_Copy_Key(settings.key, sizeof(settings.key), command["key"] | "");
    settingsChanged();
}

static void setLanguage(JsonDocument& command) {                 // app_command 3
    const char* language = command["language"] | "";
    if(!language[0]) return;
    for(const char* c = language; *c; c++) if(!islower((uint8_t)*c)) return;      // It becomes part of a web address
    strlcpy(settings.language, language, sizeof(settings.language));
    settingsChanged();
}

static void onButton(button_event_t button_Data) {
    if(button_Data.type == BUTTON_PRESSED) googleNews_App->elementRefresh = true;
}

//****************************************************************************************
void googleNews_App_Task(void* dApplication) {
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;

    settings = (GNews_Settings_t){"", "en", 30};
    mtb_Read_Nvs_Struct("gnewsSet", &settings, sizeof(settings));
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_EC11_Cb_Fns(onButton, mtb_Brightness_Control);
    THIS_APP->mtb_App_Set_Command_Fns(getAgain, setMinutes, setKey, setLanguage);
    THIS_APP->mtb_App_Init();

    JsonDocument doc;
    std::vector<String> headlines;
    while (THIS_APP_IS_ACTIVE == pdTRUE) {
        THIS_APP->elementRefresh = false;
        const char* key = mtb_Choose_Key(settings.key, GNewsAPIKey);
        if(!key[0]){
            mtb_App_Show_Message(THIS_APP, "GNEWS NEEDS A KEY", "ADD IT ON WEB PAGE");
            THIS_APP->mtb_App_Set_State("status", "Add a GNews key below to start.");
            mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);
            continue;
        }
        mtb_App_Show_Message(THIS_APP, "GETTING THE NEWS");
        if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;

        char url[250];                                          // Holds the key, so never log it
        snprintf(url, sizeof(url), "https://gnews.io/api/v4/top-headlines?lang=%s&apikey=%s", settings.language, key);
        int status = mtb_Get_Json(url, doc);
        if(status == 200){
            headlines.clear();
            for(JsonVariant article : doc["articles"].as<JsonArray>()){
                const char* title = article["title"] | "";
                if(title[0]) headlines.push_back(title);
            }
            doc.clear();
            THIS_APP->mtb_App_Set_State("status", headlines.empty() ? String("No headlines for this choice.") : "Showing " + String(headlines.size()) + " headlines.");
        } else THIS_APP->mtb_App_Set_State("status", mtb_Http_Problem(status));

        if(status == 200 && !headlines.empty()) mtb_App_Show_Headlines(THIS_APP, headlines, settings.minutes * 60000UL);
        else {
            mtb_App_Show_Message(THIS_APP, status == 200 ? "NO HEADLINES" : status == 401 || status == 403 ? "KEY REFUSED" : "NO ANSWER YET", "", ORANGE);
            mtb_App_Wait(THIS_APP, status < 0 ? 30000 : settings.minutes * 60000UL);
        }
    }
    mtb_Delete_This_App(THIS_APP);
}

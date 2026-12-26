#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_app_tools.h"
#include "newsAPI_ui.h"

struct NewsAPI_Settings_t {
    char key[100];
    char category[20];
    uint16_t minutes;       // Between requests. Free keys allow about 100 requests a day.
};

EXT_RAM_BSS_ATTR static NewsAPI_Settings_t settings;

EXT_RAM_BSS_ATTR TaskHandle_t newsAPI_Task_H = NULL;
void newsAPI_App_Task(void *);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *newsAPI_App;
Mtb_Applications* newsAPI_App_GetInstance() {
    if (!newsAPI_App) newsAPI_App = new Mtb_Applications_StatusBar(newsAPI_App_Task, &newsAPI_Task_H, "NewsAPI App", {1,2}, 6144);
    return newsAPI_App;
}
MTB_REGISTER_APP_WITH_UI(newsAPI_App, 1, 2, manifest, ui_api, ui_data)

//****************************************************************************************
static void showSettingsOnPage() {
    newsAPI_App->mtb_App_Set_State("minutes", settings.minutes);
    newsAPI_App->mtb_App_Set_State("category", String(settings.category));
    newsAPI_App->mtb_App_Set_State("hasKey", mtb_Key_Is_Set(settings.key));     // Never send a key back to the page
}

static void settingsChanged() {
    mtb_Write_Nvs_Struct("newsApiSet", &settings, sizeof(settings));
    showSettingsOnPage();
    newsAPI_App->elementRefresh = true;
}

static void getAgain(JsonDocument&) {                           // app_command 0
    newsAPI_App->elementRefresh = true;
}

static void setMinutes(JsonDocument& command) {                 // app_command 1
    settings.minutes = constrain(command["minutes"] | 30, 15, 240);
    settingsChanged();
}

static void setKey(JsonDocument& command) {                     // app_command 2
    mtb_Copy_Key(settings.key, sizeof(settings.key), command["key"] | "");
    settingsChanged();
}

static void setCategory(JsonDocument& command) {                 // app_command 3
    const char* category = command["category"] | "";
    if(!category[0]) return;
    for(const char* c = category; *c; c++) if(!islower((uint8_t)*c)) return;      // It becomes part of a web address
    strlcpy(settings.category, category, sizeof(settings.category));
    settingsChanged();
}

static void onButton(button_event_t button_Data) {
    if(button_Data.type == BUTTON_PRESSED) newsAPI_App->elementRefresh = true;
}

//****************************************************************************************
void newsAPI_App_Task(void* dApplication) {
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;

    settings = (NewsAPI_Settings_t){"", "general", 30};
    mtb_Read_Nvs_Struct("newsApiSet", &settings, sizeof(settings));
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_EC11_Cb_Fns(onButton, mtb_Brightness_Control);
    THIS_APP->mtb_App_Set_Command_Fns(getAgain, setMinutes, setKey, setCategory);
    THIS_APP->mtb_App_Init();

    JsonDocument doc;
    std::vector<String> headlines;
    while (THIS_APP_IS_ACTIVE == pdTRUE) {
        THIS_APP->elementRefresh = false;
        const char* key = mtb_Key_Is_Set(settings.key) ? settings.key : "";
        if(!key[0]){
            mtb_App_Show_Message(THIS_APP, "NEWSAPI NEEDS A KEY", "ADD IT ON WEB PAGE");
            THIS_APP->mtb_App_Set_State("status", "Add a NewsAPI key below to start.");
            mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);
            continue;
        }
        mtb_App_Show_Message(THIS_APP, "GETTING THE NEWS");
        if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;

        char url[250];                                          // Holds the key, so never log it
        snprintf(url, sizeof(url), "https://newsapi.org/v2/top-headlines?country=us&category=%s&apiKey=%s", settings.category, key);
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

#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_app_tools.h"
#include "my_secret_keys.h"
#include "polygonFX_ui.h"

#ifndef POLYGON_API_KEY
#define POLYGON_API_KEY
static const char polygon_token[] = "place your Polygon API key here"; // Set yours in my_secret_keys.h or on the web page
#endif

struct PolygonFX_t {
    char pair[20];
    char apiToken[100];
    int16_t updateInterval;     // In seconds
};

EXT_RAM_BSS_ATTR static PolygonFX_t polygonFX;
static volatile bool liveAllowed = true;    // false once the service says that the key only gets closing rates

EXT_RAM_BSS_ATTR TaskHandle_t polygonFX_Task_H = NULL;
void polygonFX_App_Task(void *);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *polygonFX_App;
Mtb_Applications* polygonFX_App_GetInstance() {
    if (!polygonFX_App) polygonFX_App = new Mtb_Applications_StatusBar(polygonFX_App_Task, &polygonFX_Task_H, "Polygon FX", {4,3}, 6144);
    return polygonFX_App;
}
MTB_REGISTER_APP_WITH_UI(polygonFX_App, 4, 3, manifest, ui_api, ui_data)

//****************************************************************************************
static void showSettingsOnPage() {
    polygonFX_App->mtb_App_Set_State("pair", String(polygonFX.pair));
    polygonFX_App->mtb_App_Set_State("seconds", polygonFX.updateInterval);
    polygonFX_App->mtb_App_Set_State("hasKey", mtb_Key_Is_Set(polygonFX.apiToken));    // Never send a key back to the page
}

static void settingsChanged() {
    mtb_Write_Nvs_Struct("polygonFX", &polygonFX, sizeof(polygonFX));
    showSettingsOnPage();
    polygonFX_App->elementRefresh = true;
}

// A pair is two codes of three letters: "EUR/USD"
static bool isPair(const char* pair) {
    if(strlen(pair) != 7 || pair[3] != '/') return false;
    for(int i = 0; i < 7; i++) if(i != 3 && !isalpha((uint8_t)pair[i])) return false;
    return true;
}

static void setPair(JsonDocument& command) {                    // app_command 0
    const char* pair = command["pair"] | "";
    if(!isPair(pair)){
        polygonFX_App->mtb_App_Set_State("status", "Type two currency codes of three letters, for example EUR/CHF.");
        return;
    }
    for(int i = 0; i <= 7; i++) polygonFX.pair[i] = toupper((uint8_t)pair[i]);
    settingsChanged();
}

static void setSeconds(JsonDocument& command) {                 // app_command 1
    polygonFX.updateInterval = constrain(command["seconds"] | 60, 30, 900);
    settingsChanged();
}

static void setKey(JsonDocument& command) {                     // app_command 2
    liveAllowed = true;
    mtb_Copy_Key(polygonFX.apiToken, sizeof(polygonFX.apiToken), command["key"] | "");
    settingsChanged();
}

//****************************************************************************************
void polygonFX_App_Task(void *dApplication){
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;

    polygonFX = (PolygonFX_t){"EUR/USD", "", 60};
    mtb_Read_Nvs_Struct("polygonFX", &polygonFX, sizeof(polygonFX));
    if(!isPair(polygonFX.pair)) strcpy(polygonFX.pair, "EUR/USD");
    if(polygonFX.updateInterval < 30) polygonFX.updateInterval = 30;
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_EC11_Cb_Fns();
    THIS_APP->mtb_App_Set_Command_Fns(setPair, setSeconds, setKey);
    THIS_APP->mtb_App_Init();

    JsonDocument doc;
    char shownPair[20] = "";
    while(THIS_APP_IS_ACTIVE == pdTRUE){
        THIS_APP->elementRefresh = false;
        const char* key = mtb_Choose_Key(polygonFX.apiToken, polygon_token);
        if(!key[0]){
            shownPair[0] = 0;
            mtb_App_Show_Message(THIS_APP, "POLYGON NEEDS A KEY", "ADD IT ON WEB PAGE");
            THIS_APP->mtb_App_Set_State("status", "Add a Polygon key below to start.");
            mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);
            continue;
        }
        char pair[20];
        strlcpy(pair, polygonFX.pair, sizeof(pair));
        if(strcmp(pair, shownPair) != 0) mtb_App_Show_Message(THIS_APP, pair, "...");
        if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;

        char url[250];                                          // Holds the key, so never log it
        snprintf(url, sizeof(url), "https://api.polygon.io/v1/conversion/%.3s/%.3s?amount=1&precision=4&apiKey=%s", pair, pair + 4, key);
        int status = liveAllowed ? mtb_Get_Json(url, doc) : 403;
        double rate = doc["converted"] | 0.0;
        if(status == 403){                                      // Free keys only get the last closing rate
            liveAllowed = false;
            snprintf(url, sizeof(url), "https://api.polygon.io/v2/aggs/ticker/C:%.3s%.3s/prev?apiKey=%s", pair, pair + 4, key);
            status = mtb_Get_Json(url, doc);
            rate = doc["results"][0]["c"] | 0.0;
        }
        if(status == 200 && rate > 0){
            strcpy(shownPair, pair);
            mtb_Panel_Fill_Rect(0, 10, 127, 63, BLACK);
            Mtb_CentreText_t pairText(63, 22, Terminal8x12, YELLOW), rateText(63, 44, Terminal10x16, CYAN);
            pairText.mtb_Write_String(pair);
            rateText.mtb_Write_String(String(rate, 4));
            THIS_APP->mtb_App_Set_State("status", "1 " + String(pair).substring(0, 3) + " is " + String(rate, 4) + " " + String(pair + 4) + (liveAllowed ? "." : " (last closing rate)."));
        } else {
            THIS_APP->mtb_App_Set_State("status", status == 200 || status == 404 ? "Polygon has no rate for " + String(pair) + "." : mtb_Http_Problem(status));
            if(strcmp(pair, shownPair) != 0) mtb_App_Show_Message(THIS_APP, pair, status == 401 || status == 403 ? "KEY REFUSED" : "NO RATE", ORANGE);
        }
        mtb_App_Wait(THIS_APP, polygonFX.updateInterval * 1000UL);
    }

    mtb_Delete_This_App(THIS_APP);
}

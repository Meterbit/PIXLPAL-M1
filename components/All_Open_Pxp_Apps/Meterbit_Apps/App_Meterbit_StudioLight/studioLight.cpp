#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_nvs.h"
#include "mtb_app_tools.h"
#include "studioLight_ui.h"

#define FULLSCREEN_MODE     0
#define HALFSCREEN_MODE     1
#define CYCLE_MODE          2
#define COLORS              5

struct StudioLight_Data_t {
    uint16_t studioLightColor[COLORS];
    uint8_t studioLightColorMode;
    uint16_t studioLightDuration;       // In tenths of a second
};

EXT_RAM_BSS_ATTR static StudioLight_Data_t studioLightsInfo;

EXT_RAM_BSS_ATTR TaskHandle_t studioLight_Task_H = NULL;
void studioLight_App_Task(void *);

EXT_RAM_BSS_ATTR Mtb_Applications_FullScreen *studioLight_App;
Mtb_Applications* studioLight_App_GetInstance() {
    if (!studioLight_App) studioLight_App = new Mtb_Applications_FullScreen(studioLight_App_Task, &studioLight_Task_H, "studioLight", {6,0}, 3072);
    return studioLight_App;
}
MTB_REGISTER_APP_WITH_UI(studioLight_App, 6, 0, manifest, ui_api, nullptr)

//****************************************************************************************
static void showSettingsOnPage() {
    for(int i = 0; i < COLORS; i++){
        char id[4];
        snprintf(id, sizeof(id), "%d", i);
        studioLight_App->mtb_App_Set_State("colors", id, mtb_Panel_Color565_To_Text(studioLightsInfo.studioLightColor[i]));
    }
    studioLight_App->mtb_App_Set_State("mode", studioLightsInfo.studioLightColorMode);
    studioLight_App->mtb_App_Set_State("seconds", studioLightsInfo.studioLightDuration / 10);
}

static void settingsChanged() {
    mtb_Write_Nvs_Struct("studioLight", &studioLightsInfo, sizeof(studioLightsInfo));
    showSettingsOnPage();
    studioLight_App->elementRefresh = true;
}

static void setColor(JsonDocument& command) {                   // app_command 0
    int index = atoi(command["id"] | "-1");
    if(index < 0 || index >= COLORS) return;
    studioLightsInfo.studioLightColor[index] = mtb_Command_Color(command);
    settingsChanged();
}

static void setBrightness(JsonDocument& command) {              // app_command 1
    panelBrightness = constrain(command["value"] | 50, 2, 100) * 255 / 100;
    mtb_Panel_Set_Brightness(panelBrightness);
    mtb_Set_Status_RGB_LED(currentStatusLEDcolor);
    mtb_Write_Nvs_Struct("pan_brghnss", &panelBrightness, sizeof(uint8_t));
}

static void setMode(JsonDocument& command) {                    // app_command 2
    studioLightsInfo.studioLightColorMode = constrain(command["lightMode"] | 0, FULLSCREEN_MODE, CYCLE_MODE);
    settingsChanged();
}

static void setSeconds(JsonDocument& command) {                 // app_command 3
    studioLightsInfo.studioLightDuration = constrain(command["seconds"] | 10, 1, 120) * 10;
    settingsChanged();
}

//****************************************************************************************
void studioLight_App_Task(void* dApplication){
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;

    studioLightsInfo = (StudioLight_Data_t){{WHITE, PURPLE, GREEN, YELLOW, BLUE}, FULLSCREEN_MODE, 100};
    mtb_Read_Nvs_Struct("studioLight", &studioLightsInfo, sizeof(studioLightsInfo));
    if(studioLightsInfo.studioLightDuration < 10) studioLightsInfo.studioLightDuration = 10;
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_EC11_Cb_Fns();
    THIS_APP->mtb_App_Set_Command_Fns(setColor, setBrightness, setMode, setSeconds);
    THIS_APP->mtb_App_Init();

    uint8_t cycleIndex = 0;
    int shownBrightness = -1;
    uint32_t shownAt = millis();
    THIS_APP->elementRefresh = true;

    while(THIS_APP_IS_ACTIVE == pdTRUE){
        const uint16_t* colors = studioLightsInfo.studioLightColor;
        bool nextColor = studioLightsInfo.studioLightColorMode == CYCLE_MODE && millis() - shownAt >= studioLightsInfo.studioLightDuration * 100UL;
        if(nextColor) cycleIndex = (cycleIndex + 1) % COLORS;

        if(THIS_APP->elementRefresh || nextColor){
            THIS_APP->elementRefresh = false;
            shownAt = millis();
            if(studioLightsInfo.studioLightColorMode == HALFSCREEN_MODE){
                mtb_Panel_Fill_Rect(0, 0, 63, 63, colors[0]);
                mtb_Panel_Fill_Rect(64, 0, 127, 63, colors[1]);
            } else mtb_Panel_Fill_Screen(colors[studioLightsInfo.studioLightColorMode == CYCLE_MODE ? cycleIndex : 0]);
        }

        if(panelBrightness != shownBrightness){                 // The knob changes it too
            shownBrightness = panelBrightness;
            THIS_APP->mtb_App_Set_State("brightness", (shownBrightness * 100 + 254) / 255);
        }
        mtb_App_Wait(THIS_APP, 100);
    }

    mtb_Delete_This_App(THIS_APP);
}

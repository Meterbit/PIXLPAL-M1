#include <Arduino.h>
#include <string>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_app_tools.h"
#include "workerWorldFlagsFns.h"
#include "worldFlags_ui.h"

#define NAME_SECONDS 10         // How long the name shows after each flag

struct WorldFlags_Data_t {
    char countryName[100];
    uint8_t flagChangeIntv;     // In seconds
    bool cycleAllFlags;
    bool showCountryName;
};

EXT_RAM_BSS_ATTR static WorldFlags_Data_t worldFlagsInfo;

EXT_RAM_BSS_ATTR TaskHandle_t worldFlags_Task_H = NULL;
void worldFlags_App_Task(void *);

EXT_RAM_BSS_ATTR Mtb_Applications_FullScreen *worldFlags_App;
Mtb_Applications* worldFlags_App_GetInstance() {
    if (!worldFlags_App) worldFlags_App = new Mtb_Applications_FullScreen(worldFlags_App_Task, &worldFlags_Task_H, "worldFlagsApp", {6,1}, 4096);
    return worldFlags_App;
}
MTB_REGISTER_APP_WITH_UI(worldFlags_App, 6, 1, manifest, ui_api, ui_data)

//****************************************************************************************
static void showSettingsOnPage() {
    worldFlags_App->mtb_App_Set_State("country", String(worldFlagsInfo.countryName));
    worldFlags_App->mtb_App_Set_State("cycle", worldFlagsInfo.cycleAllFlags);
    worldFlags_App->mtb_App_Set_State("seconds", worldFlagsInfo.flagChangeIntv);
    worldFlags_App->mtb_App_Set_State("showName", worldFlagsInfo.showCountryName);
}

static void settingsChanged() {
    mtb_Write_Nvs_Struct("worldFlagsData", &worldFlagsInfo, sizeof(worldFlagsInfo));
    showSettingsOnPage();
    worldFlags_App->elementRefresh = true;
}

static void setCountry(JsonDocument& command) {                 // app_command 0
    const char* country = command["country"] | "";
    if(!country[0]) return;
    strlcpy(worldFlagsInfo.countryName, country, sizeof(worldFlagsInfo.countryName));
    worldFlagsInfo.cycleAllFlags = false;
    settingsChanged();
}

static void setCycle(JsonDocument& command) {                   // app_command 1
    worldFlagsInfo.cycleAllFlags = command["cycle"] | true;
    settingsChanged();
}

static void setSeconds(JsonDocument& command) {                 // app_command 2
    worldFlagsInfo.flagChangeIntv = constrain(command["seconds"] | 100, 10, 250);
    settingsChanged();
}

static void setShowName(JsonDocument& command) {                // app_command 3
    worldFlagsInfo.showCountryName = command["showName"] | false;
    settingsChanged();
}

//****************************************************************************************
static void wipeFlagBackground(void){
    mtb_Panel_Fill_Screen(mtb_Panel_Color565(0, 0, 16));
}

static bool drawFlag(const std::string& link, uint16_t x, uint16_t y, int8_t scale) {
    Mtb_OnlineImage_t flag{link.c_str(), x, y, scale};
    return mtb_Draw_Online_Svg(&flag, 1, wipeFlagBackground);
}

void worldFlags_App_Task(void* dApplication){
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;

    worldFlagsInfo = (WorldFlags_Data_t){"Nigeria", 100, true, false};
    mtb_Read_Nvs_Struct("worldFlagsData", &worldFlagsInfo, sizeof(worldFlagsInfo));
    if(worldFlagsInfo.flagChangeIntv < 10) worldFlagsInfo.flagChangeIntv = 10;
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_EC11_Cb_Fns();
    THIS_APP->mtb_App_Set_Command_Fns(setCountry, setCycle, setSeconds, setShowName);
    THIS_APP->mtb_App_Init();

    std::string country, link;
    bool pickNext = true;
    while(THIS_APP_IS_ACTIVE == pdTRUE){
        THIS_APP->elementRefresh = false;
        if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;

        const bool cycle = worldFlagsInfo.cycleAllFlags;
        if(!cycle){
            country = worldFlagsInfo.countryName;
            link = getFlag4x3ByCountry(worldFlagsInfo.countryName);
        } else if(pickNext || country.empty()) getRandomCountryAndFlag4x3(country, link);
        pickNext = false;
        if(link.empty()){
            mtb_App_Show_Message(THIS_APP, "NO SUCH FLAG", "CHOOSE ANOTHER");
            mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);
            continue;
        }
        THIS_APP->mtb_App_Set_State("showing", String(country.c_str()));

        // The full flag. If the name is wanted, it follows, and it stays if this is the only flag.
        if(!drawFlag(link, 16, 0, 1)){
            mtb_App_Wait(THIS_APP, 5000);
            continue;
        }
        if(cycle || worldFlagsInfo.showCountryName)
            if(!mtb_App_Wait(THIS_APP, (cycle ? worldFlagsInfo.flagChangeIntv : NAME_SECONDS / 2) * 1000UL)) continue;

        if(worldFlagsInfo.showCountryName && drawFlag(link, 40, 10, 2)){
            Mtb_CentreText_t name(65, 57, country.length() > 15 ? Terminal6x8 : Terminal8x12, WHITE, mtb_Panel_Color565(0, 0, 16));
            name.mtb_Write_String(String(country.c_str()).substring(0, 21));
        }
        if(cycle) pickNext = !worldFlagsInfo.showCountryName || mtb_App_Wait(THIS_APP, NAME_SECONDS * 1000UL);
        else mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);
    }

    mtb_Delete_This_App(THIS_APP);
}

#include <Arduino.h>
#include <string>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_app_tools.h"
#include "workerWorldFlagsFns.h"
#include "mtb_PosixTZtoLocalTime.h"
#include "worldClock_ui.h"

#define SINGLE_CLOCK_MODE   0
#define FIVE_CLOCK_MODE     1
#define CITIES              5

struct WorldClock_Settings_t {
    char cities[CITIES][24];
    char countries[CITIES][50];
    char timeZones[CITIES][TZ_STRING_MAX_LEN];
    uint16_t colors[CITIES];
    uint8_t mode;
};

EXT_RAM_BSS_ATTR static WorldClock_Settings_t settings;

EXT_RAM_BSS_ATTR TaskHandle_t worldClock_Task_H = NULL;
void worldClock_App_Task(void *);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *worldClock_App;
Mtb_Applications* worldClock_App_GetInstance() {
    if (!worldClock_App) worldClock_App = new Mtb_Applications_StatusBar(worldClock_App_Task, &worldClock_Task_H, "world Clock", {0,2}, 4096, WEEKDAY_STATUS_BAR);
    return worldClock_App;
}
MTB_REGISTER_APP_WITH_UI(worldClock_App, 0, 2, manifest, ui_api, ui_data)

//****************************************************************************************
static void showSettingsOnPage() {
    for(int i = 0; i < CITIES; i++){
        char name[8];
        snprintf(name, sizeof(name), "city%d", i);
        worldClock_App->mtb_App_Set_State(name, String(settings.cities[i]) + "|" + settings.countries[i] + "|" + settings.timeZones[i]);
        snprintf(name, sizeof(name), "%d", i);
        worldClock_App->mtb_App_Set_State("colors", name, mtb_Panel_Color565_To_Text(settings.colors[i]));
    }
    worldClock_App->mtb_App_Set_State("mode", settings.mode);
}

static void settingsChanged() {
    mtb_Write_Nvs_Struct("worldClock2", &settings, sizeof(settings));
    showSettingsOnPage();
    worldClock_App->elementRefresh = true;
}

// Commands 0 to 4, one for each city. The value is "City|Country|time zone rule".
static void setCity(int index, const char* value) {
    const char* country = strchr(value, '|');
    const char* timeZone = country ? strchr(country + 1, '|') : nullptr;
    if(!timeZone || strlen(timeZone + 1) >= sizeof(settings.timeZones[0])) return;
    strlcpy(settings.cities[index], value, min<size_t>(country - value + 1, sizeof(settings.cities[0])));
    strlcpy(settings.countries[index], country + 1, min<size_t>(timeZone - country, sizeof(settings.countries[0])));
    strlcpy(settings.timeZones[index], timeZone + 1, sizeof(settings.timeZones[0]));
    settingsChanged();
}

template <int INDEX>
static void setCityNumber(JsonDocument& command) { setCity(INDEX, command["city"] | ""); }

static void setMode(JsonDocument& command) {                    // app_command 5
    settings.mode = constrain(command["mode"] | 0, SINGLE_CLOCK_MODE, FIVE_CLOCK_MODE);
    settingsChanged();
}

static void setColor(JsonDocument& command) {                   // app_command 6
    int index = atoi(command["id"] | "-1");
    if(index < 0 || index >= CITIES) return;
    settings.colors[index] = mtb_Command_Color(command);
    settingsChanged();
}

//****************************************************************************************
static void showOneCity(Mtb_Applications* THIS_APP) {
    mtb_Draw_Local_Png({"/batIcons/worldClk.png", 59, 14});
    Mtb_FixedText_t time(70, 21, Terminal10x17, settings.colors[0]);
    Mtb_CentreText_t name(65, 57, Terminal8x12, WHITE);
    name.mtb_Write_String(String(settings.cities[0]).substring(0, 16));

    if(!mtb_App_Wait_For_Internet(THIS_APP)) return;
    std::string flagUrl = getFlag4x3ByCountry(settings.countries[0]);
    if(flagUrl.length()){
        Mtb_OnlineImage_t flag{flagUrl.c_str(), 3, 14, 2};
        mtb_Draw_Online_Svg(&flag);
    }

    cacheTimezone(settings.timeZones[0]);
    char text[10] = {0};
    do time.mtb_Write_String(getCityLocalTime(settings.timeZones[0], text)); while(mtb_App_Wait(THIS_APP, 1000));
}

static void showFiveCities(Mtb_Applications* THIS_APP) {
    uint16_t lineColor = mtb_Panel_Color565(35, 35, 35);
    for(int i = 0; i < CITIES; i++){
        if(i) mtb_Panel_Draw_HLine(9 + i * 11, 0, 128, lineColor);
        Mtb_FixedText_t name(3, 12 + i * 11, Terminal6x8, settings.colors[i]);
        name.mtb_Write_String(String(settings.cities[i]).substring(0, 15));
    }

    if(!mtb_App_Wait_For_Internet(THIS_APP)) return;
    for(int i = 0; i < CITIES; i++) cacheTimezone(settings.timeZones[i]);

    char shown[CITIES][10] = {};
    do {
        for(int i = 0; i < CITIES; i++){
            char text[10] = {0};
            getCityLocalTime(settings.timeZones[i], text);
            if(strcmp(text, shown[i]) == 0) continue;
            strcpy(shown[i], text);
            Mtb_FixedText_t time(98, 12 + i * 11, Terminal6x8, settings.colors[i]);
            time.mtb_Write_String(text);
        }
    } while(mtb_App_Wait(THIS_APP, 1000));
}

void worldClock_App_Task(void* dApplication){
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;

    settings = (WorldClock_Settings_t){
        {"New York", "London", "Tokyo", "Sydney", "Moscow"},
        {"United States of America", "United Kingdom", "Japan", "Australia", "Russia"},
        {"EST5EDT,M3.2.0,M11.1.0", "GMT0BST,M3.5.0/1,M10.5.0", "JST-9", "AEST-10AEDT,M10.1.0,M4.1.0/3", "MSK-3"},
        {GREEN, WHITE, YELLOW, CYAN, MAGENTA},
        SINGLE_CLOCK_MODE
    };
    mtb_Read_Nvs_Struct("worldClock2", &settings, sizeof(settings));
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_EC11_Cb_Fns();
    THIS_APP->mtb_App_Set_Command_Fns(setCityNumber<0>, setCityNumber<1>, setCityNumber<2>, setCityNumber<3>, setCityNumber<4>, setMode, setColor);
    THIS_APP->mtb_App_Init();

    while(THIS_APP_IS_ACTIVE == pdTRUE){
        THIS_APP->elementRefresh = false;
        clearTimezoneCache();
        mtb_Panel_Fill_Rect(0, 10, 127, 63, BLACK);
        if(settings.mode == FIVE_CLOCK_MODE) showFiveCities(THIS_APP);
        else showOneCity(THIS_APP);
    }

    mtb_Delete_This_App(THIS_APP);
}

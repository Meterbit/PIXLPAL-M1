/**
 * @file bigClock.cpp
 * @brief A clock that fills the panel, with the day and the date below.
 */
#include <Arduino.h>
#include <sys/time.h>
#include "mtb_nvs.h"
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_app_tools.h"
#include "bigClock_ui.h"

struct Settings_t {
    bool hours24;
    bool secondsLine;
};

EXT_RAM_BSS_ATTR static Settings_t settings;

static void bigClock_Task(void* dApplication);
MTB_DEFINE_APP(bigClock_App, Mtb_Applications_FullScreen, bigClock_Task, 0, 3, 4096, manifest, ui_api, nullptr)

//****************************************************************************************
static void showSettingsOnPage() {
    bigClock_App->mtb_App_Set_State("hours24", settings.hours24);
    bigClock_App->mtb_App_Set_State("secondsLine", settings.secondsLine);
}

static void settingsChanged() {
    mtb_Write_Nvs_Struct("bigClock", &settings, sizeof(settings));
    showSettingsOnPage();
    bigClock_App->elementRefresh = true;
}

static void setHours24(JsonDocument& command) {                 // app_command 0
    settings.hours24 = command["hours24"] | false;
    settingsChanged();
}

static void setSecondsLine(JsonDocument& command) {             // app_command 1
    settings.secondsLine = command["secondsLine"] | false;
    settingsChanged();
}

static void setColor(JsonDocument& command) {                   // app_command 2
    mtb_Set_Clock_Color(command);
    bigClock_App->elementRefresh = true;
}

static void onButton(button_event_t button) {
    if(button.type != BUTTON_CLICKED) return;
    settings.hours24 = !settings.hours24;
    settingsChanged();
}

//****************************************************************************************
// How wide a text is, as mtb_Write_String() draws it
static int textWidth(const char* text, const uint8_t* font) {
    int width = 0;
    for(; *text; text++) width += font[(*text - 32) * 4 + 8] + font[0] + (*text == ' ' ? font[1] : 0);
    return width;
}

static void drawDate(const struct tm& now) {
    static const char* days[] = {"SUNDAY", "MONDAY", "TUESDAY", "WEDNESDAY", "THURSDAY", "FRIDAY", "SATURDAY"};
    static const char* months[] = {"JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"};
    char day[12], date[12];
    // AM or PM needs some room, so the day is shorter then
    snprintf(day, sizeof(day), settings.hours24 ? "%s" : "%.3s", days[now.tm_wday]);
    snprintf(date, sizeof(date), "%02d %s %02d", now.tm_mday, months[now.tm_mon], now.tm_year % 100);
    const char* amPm = settings.hours24 ? "" : now.tm_hour < 12 ? "AM" : "PM";

    mtb_Panel_Fill_Rect(0, 55, 127, 63, BLACK);
    int dateX = settings.hours24 ? 125 - textWidth(date, Terminal6x8) : 64 - textWidth(date, Terminal6x8) / 2;
    Mtb_FixedText_t dayText(4, 55, Terminal6x8, clk_Updt.weekDayColour), dateText(dateX, 55, Terminal6x8, clk_Updt.dateColour);
    Mtb_FixedText_t amPmText(125 - textWidth(amPm, Terminal6x8), 55, Terminal6x8, clk_Updt.meridiemColor);
    dayText.mtb_Write_String(day);
    dateText.mtb_Write_String(date);
    if(amPm[0]) amPmText.mtb_Write_String(amPm);
}

static void bigClock_Task(void* dApplication) {
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;

    settings = {false, true};
    mtb_Read_Nvs_Struct("bigClock", &settings, sizeof(settings));
    mtb_Read_Nvs_Struct("Clock Cols", &clk_Updt, sizeof(clk_Updt));
    showSettingsOnPage();
    mtb_Show_Clock_Colors_On_Page(THIS_APP);

    THIS_APP->mtb_App_Set_Command_Fns(setHours24, setSecondsLine, setColor);
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(onButton);
    THIS_APP->mtb_App_Init();

    static const uint8_t digitX[] = {4, 33, 70, 99};
    char shown[4] = {0};                                        // What the panel shows now, to draw only what changes
    int shownHour = -1, shownDay = -1, shownLine = 0;
    bool waiting = false, drawAll = true;

    while(THIS_APP_IS_ACTIVE == pdTRUE){
        if(THIS_APP->elementRefresh) drawAll = true;
        THIS_APP->elementRefresh = false;
        while(clock_Update_Q && xQueueReceive(clock_Update_Q, &clk_Updt, 0) == pdTRUE) drawAll = true;    // New colours

        struct timeval clock;
        struct tm now;
        gettimeofday(&clock, nullptr);
        localtime_r(&clock.tv_sec, &now);
        if(now.tm_year < 124){                                  // Before 2024: the time has not arrived yet
            if(!waiting) mtb_App_Show_Message(THIS_APP, "WAITING FOR THE TIME", "IT NEEDS WI-FI");
            waiting = true;
            mtb_App_Wait(THIS_APP, 500);
            continue;
        }

        if(waiting || drawAll){
            if(waiting) mtb_Panel_Fill_Rect(0, 0, 127, 63, BLACK);
            waiting = drawAll = false;
            memset(shown, 0, sizeof(shown));
            shownHour = shownDay = -1;
            shownLine = 0;
            mtb_Panel_Fill_Rect(0, 50, 127, 51, BLACK);
            for(int y : {14, 29}) mtb_Panel_Fill_Rect(62, y, 66, y + 4, clk_Updt.hourMinColour);
        }

        int hour = settings.hours24 ? now.tm_hour : (now.tm_hour + 11) % 12 + 1;
        char digits[4] = {(char)('0' + hour / 10), (char)('0' + hour % 10), (char)('0' + now.tm_min / 10), (char)('0' + now.tm_min % 10)};
        if(!settings.hours24 && digits[0] == '0') digits[0] = ' ';
        for(int i = 0; i < 4; i++){
            if(digits[i] == shown[i]) continue;
            mtb_Draw_Big_Digit(digitX[i], 1, 26, 47, 7, digits[i], clk_Updt.hourMinColour);
            shown[i] = digits[i];
        }

        if(now.tm_yday != shownDay || now.tm_hour != shownHour) drawDate(now);
        shownDay = now.tm_yday;
        shownHour = now.tm_hour;

        int line = settings.secondsLine ? (min(now.tm_sec, 59) + 1) * 2 : 0;
        if(line < shownLine) mtb_Panel_Fill_Rect(0, 50, 127, 51, BLACK);
        if(line && line != shownLine) mtb_Panel_Fill_Rect(4, 50, 4 + line, 51, clk_Updt.secColor);
        shownLine = line;

        mtb_App_Wait(THIS_APP, 1005 - clock.tv_usec / 1000);     // Until just after the next second begins
    }

    mtb_Delete_This_App(THIS_APP);
}

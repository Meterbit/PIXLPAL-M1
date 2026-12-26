/**
 * @file stopwatch.cpp
 * @brief A stopwatch with laps, for the knob and the web page.
 */
#include <Arduino.h>
#include "esp_timer.h"
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_buzzer.h"
#include "mtb_app_tools.h"
#include "stopwatch_ui.h"

#define LAPS_KEPT       10
#define LONGEST_MS      (100 * 3600000LL - 1)                   // 99:59:59
#define LAP_PAUSE_MS    700                                     // One turn of the knob gives several steps, but is one lap

struct Settings_t {
    uint16_t color;
    bool sound;
};

struct Lap_t {
    int64_t length, total;                                      // In milliseconds
};

struct Stopwatch_t {
    bool running;
    int64_t startedAt;                                          // When it was last started
    int64_t before;                                             // What had been measured before that
    uint16_t laps;
    Lap_t lap[LAPS_KEPT];                                       // Lap number n is at (n - 1) % LAPS_KEPT
};

EXT_RAM_BSS_ATTR static Settings_t settings;
static Stopwatch_t watch;                                       // Stays as it is while another app is on the panel
static portMUX_TYPE watchLock = portMUX_INITIALIZER_UNLOCKED;   // The knob, the web page and the app use it at the same time

static void stopwatch_Task(void* dApplication);
MTB_DEFINE_APP(stopwatch_App, Mtb_Applications_StatusBar, stopwatch_Task, 0, 4, 6144, manifest, ui_api, nullptr)

//****************************************************************************************
// Measuring
static int64_t nowMs() { return esp_timer_get_time() / 1000; }

static int64_t measured(const Stopwatch_t& w, int64_t now) {
    return min<int64_t>(w.before + (w.running ? now - w.startedAt : 0), LONGEST_MS);
}

static void changed() {
    if(settings.sound) mtb_Do_Beep(CLICK_BEEP);
    stopwatch_App->elementRefresh = true;
}

static void startOrPause() {
    int64_t now = nowMs();
    portENTER_CRITICAL(&watchLock);
    watch.before = measured(watch, now);
    watch.startedAt = now;
    watch.running = !watch.running;
    portEXIT_CRITICAL(&watchLock);
    changed();
}

static void takeLap() {
    int64_t now = nowMs();
    portENTER_CRITICAL(&watchLock);
    int64_t total = measured(watch, now), last = watch.laps ? watch.lap[(watch.laps - 1) % LAPS_KEPT].total : 0;
    bool taken = watch.running && total - last >= LAP_PAUSE_MS && watch.laps < 999;
    if(taken) watch.lap[watch.laps++ % LAPS_KEPT] = {total - last, total};
    portEXIT_CRITICAL(&watchLock);
    if(taken) changed();
}

static void backToZero() {
    portENTER_CRITICAL(&watchLock);
    watch = {};
    portEXIT_CRITICAL(&watchLock);
    changed();
}

static Stopwatch_t copyOfWatch() {
    portENTER_CRITICAL(&watchLock);
    Stopwatch_t copy = watch;
    portEXIT_CRITICAL(&watchLock);
    return copy;
}

//****************************************************************************************
// The web page and the knob
static void showSettingsOnPage() {
    stopwatch_App->mtb_App_Set_State("colors", "digits", mtb_Panel_Color565_To_Text(settings.color));
    stopwatch_App->mtb_App_Set_State("sound", settings.sound);
}

static void settingsChanged() {
    mtb_Write_Nvs_Struct("stopwatch", &settings, sizeof(settings));
    showSettingsOnPage();
    stopwatch_App->elementRefresh = true;
}

static void onStartOrPause(JsonDocument&) { startOrPause(); }   // app_command 0
static void onLap(JsonDocument&) { takeLap(); }                 // app_command 1
static void onBackToZero(JsonDocument&) { backToZero(); }       // app_command 2

static void setColor(JsonDocument& command) {                   // app_command 3
    settings.color = mtb_Command_Color(command);
    settingsChanged();
}

static void setSound(JsonDocument& command) {                   // app_command 4
    settings.sound = command["sound"] | false;
    settingsChanged();
}

// BUTTON_CLICKED comes a moment after the click, so a stopwatch must use BUTTON_PRESSED
static void onButton(button_event_t button) {
    if(button.type == BUTTON_PRESSED) startOrPause();
    else if(button.type == BUTTON_PRESSED_LONG) backToZero();
}

static void onTurn(rotary_encoder_rotation_t) { takeLap(); }

//****************************************************************************************
// Showing
static String asText(int64_t ms) {
    char text[20];
    int seconds = ms / 1000;
    if(seconds < 3600) snprintf(text, sizeof(text), "%d:%02d.%d", seconds / 60, seconds % 60, (int)(ms / 100 % 10));
    else snprintf(text, sizeof(text), "%d:%02d:%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
    return text;
}

static void showTimeOnPage(const Stopwatch_t& w, int64_t time) {
    String text = w.running ? asText(time / 1000 * 1000) : asText(time);
    if(w.running && time < 3600000) text.remove(text.length() - 2);     // The page is too slow for tenths that run
    stopwatch_App->mtb_App_Set_State("time", text + (w.running ? " and running" : time ? " (paused)" : ""));
}

static void showLapsOnPage(const Stopwatch_t& w) {
    String text;
    for(int n = w.laps; n > 0 && n > w.laps - LAPS_KEPT; n--){
        const Lap_t& lap = w.lap[(n - 1) % LAPS_KEPT];
        text += "Lap " + String(n) + ": " + asText(lap.length) + ", at " + asText(lap.total) + "\n";
    }
    stopwatch_App->mtb_App_Set_State("laps", text.length() ? text : String("No laps yet."));
}

// Draws the characters that differ from what the panel shows
static void drawTime(int64_t time, char* shown) {
    struct Place_t { uint8_t x, y, width, height, thickness; };
    // Up to an hour "MM SS t", then "HH MM SS". The points between them are drawn below.
    static const Place_t minutesFirst[] = {{8, 13, 20, 29, 5}, {31, 13, 20, 29, 5}, {61, 13, 20, 29, 5}, {84, 13, 20, 29, 5}, {111, 26, 11, 16, 3}, {0, 0, 0, 0, 0}};
    static const Place_t hoursFirst[] = {{5, 14, 16, 27, 5}, {23, 14, 16, 27, 5}, {47, 14, 16, 27, 5}, {65, 14, 16, 27, 5}, {89, 14, 16, 27, 5}, {107, 14, 16, 27, 5}};
    const bool hours = time >= 3600000;
    const int seconds = time / 1000;
    char digits[24];
    if(hours) snprintf(digits, sizeof(digits), "%2d%02d%02d", seconds / 3600, seconds / 60 % 60, seconds % 60);
    else snprintf(digits, sizeof(digits), "%2d%02d%d ", seconds / 60, seconds % 60, (int)(time / 100 % 10));

    if(shown[6] != (hours ? 'H' : 'M')){                        // The first time, or the other arrangement
        memset(shown, 0, 6);
        shown[6] = hours ? 'H' : 'M';
        mtb_Panel_Fill_Rect(0, 11, 127, 43, BLACK);
        if(hours) for(int x : {42, 84}) for(int y : {21, 31}) mtb_Panel_Fill_Rect(x, y, x + 2, y + 2, settings.color);
        else {
            for(int y : {20, 31}) mtb_Panel_Fill_Rect(54, y, 57, y + 3, settings.color);
            mtb_Panel_Fill_Rect(106, 39, 108, 41, settings.color);
        }
    }
    for(int i = 0; i < (hours ? 6 : 5); i++){
        if(digits[i] == shown[i]) continue;
        const Place_t& p = hours ? hoursFirst[i] : minutesFirst[i];
        mtb_Draw_Big_Digit(p.x, p.y, p.width, p.height, p.thickness, digits[i], settings.color);
        shown[i] = digits[i];
    }
}

static void stopwatch_Task(void* dApplication) {
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;

    settings = {CYAN, true};
    mtb_Read_Nvs_Struct("stopwatch", &settings, sizeof(settings));
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_Command_Fns(onStartOrPause, onLap, onBackToZero, setColor, setSound);
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(onButton, onTurn);
    THIS_APP->mtb_App_Init();

    Mtb_CentreText_t lapText(63, 49, Terminal6x8, YELLOW), helpText(63, 59, Terminal6x8, WHITE);
    char shown[7] = {0};
    int64_t shownSecond = -1;
    THIS_APP->elementRefresh = true;

    while(THIS_APP_IS_ACTIVE == pdTRUE){
        const bool something = THIS_APP->elementRefresh;        // Something other than the time changed
        THIS_APP->elementRefresh = false;
        const Stopwatch_t w = copyOfWatch();
        const int64_t time = measured(w, nowMs());

        if(something){
            memset(shown, 0, sizeof(shown));                    // The colour may be new
            const Lap_t& last = w.lap[(w.laps + LAPS_KEPT - 1) % LAPS_KEPT];
            lapText.mtb_Write_String(w.laps ? "LAP " + String(w.laps) + "  " + asText(last.length) : String(""));
            helpText.mtb_Write_String(w.running ? "TURN FOR A LAP" : time ? "PAUSED" : "PRESS TO START");
            showLapsOnPage(w);
        }
        drawTime(time, shown);
        if(something || time / 1000 != shownSecond) showTimeOnPage(w, time);
        shownSecond = time / 1000;

        mtb_App_Wait(THIS_APP, w.running ? 100 - time % 100 + 1 : MTB_WAIT_FOR_CHANGE);
    }

    mtb_Delete_This_App(THIS_APP);
}

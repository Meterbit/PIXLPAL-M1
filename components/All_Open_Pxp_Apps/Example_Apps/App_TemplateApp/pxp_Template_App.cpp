/**
 * @file pxp_Template_App.cpp
 * @brief A small but complete app to copy: saved settings, controls on the web page, the knob's button and a drawing loop.
 *
 * To make your own app, copy the folder App_TemplateApp, rename the files, and change the marked places (CHANGE).
 * docs/make-an-app.md explains each step.
 */
#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_app_tools.h"
#include "pxp_Template_ui.h"                                    // CHANGE: your file with the controls

// CHANGE: what your app remembers when the power is off
struct Settings_t {
    char text[21];
    uint16_t color;
    uint8_t seconds;
};

EXT_RAM_BSS_ATTR static Settings_t settings;
static uint32_t count = 0;

static void myApp_Task(void* dApplication);

// CHANGE: 11, 1 is this app's ID. Every app needs its own. Use 100 or more as the first number for yours.
// Mtb_Applications_StatusBar keeps the clock at the top. Mtb_Applications_FullScreen gives you the whole panel.
MTB_DEFINE_APP(myApp, Mtb_Applications_StatusBar, myApp_Task, 11, 1, 6144, manifest, ui_api, nullptr)

//****************************************************************************************
// Tell the web page what its controls should show. The names are the "state" names in the controls' JSON.
static void showSettingsOnPage() {
    myApp->mtb_App_Set_State("title", "text", String(settings.text));
    myApp->mtb_App_Set_State("title", "color", mtb_Panel_Color565_To_Text(settings.color));
    myApp->mtb_App_Set_State("seconds", settings.seconds);
}

static void settingsChanged() {
    mtb_Write_Nvs_Struct("templateApp", &settings, sizeof(settings));   // CHANGE: a name of up to 15 letters that no other app uses
    showSettingsOnPage();
    myApp->elementRefresh = true;                               // Ask the loop below to draw again
}

//****************************************************************************************
// Commands from the web page. They run outside the app's task, so they change settings and never draw.
// The values come from the network: give each one a default and keep it within its limits.
static void setText(JsonDocument& command) {                    // app_command 0
    strlcpy(settings.text, command["text"] | "", sizeof(settings.text));
    settings.color = mtb_Command_Color(command, "color");
    settingsChanged();
}

static void setSeconds(JsonDocument& command) {                 // app_command 1
    settings.seconds = constrain(command["seconds"] | 1, 1, 30);
    settingsChanged();
}

static void startAgain(JsonDocument&) {                         // app_command 2
    count = 0;
    myApp->elementRefresh = true;
}

// The knob's button. Turning the knob changes the brightness, unless you give your own function for it.
static void onButton(button_event_t button) {
    if(button.type == BUTTON_CLICKED){
        count = 0;
        myApp->elementRefresh = true;
    }
}

//****************************************************************************************
// CHANGE: draw what your app shows. The panel is 128 wide and 64 high, and the status bar takes the top 10 rows.
static void draw(Mtb_Applications* THIS_APP) {
    mtb_App_Show_Message(THIS_APP, settings.text, String(count).c_str(), settings.color);
    THIS_APP->mtb_App_Set_State("count", String(count));
}

static void myApp_Task(void* dApplication) {
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;

    // The defaults, then what was saved. If nothing was saved, the defaults stay.
    settings = {"MY FIRST APP", YELLOW, 1};
    mtb_Read_Nvs_Struct("templateApp", &settings, sizeof(settings));
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_Command_Fns(setText, setSeconds, startAgain);  // In the order of app_command 0, 1, 2
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(onButton);
    THIS_APP->mtb_App_Init();                                   // From here on, the panel belongs to this app

    while(THIS_APP_IS_ACTIVE == pdTRUE){
        THIS_APP->elementRefresh = false;
        draw(THIS_APP);
        // Waits, but returns false at once if a setting changes or another app is chosen. Do not use delay() for long waits.
        if(mtb_App_Wait(THIS_APP, settings.seconds * 1000UL)) count++;
    }

    mtb_Delete_This_App(THIS_APP);                              // Always the last line
}

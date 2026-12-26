/**
 * @file exampleUseEncoderBeepApp.cpp
 * @brief The knob, its button, the buzzer and the status light.
 */
#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_buzzer.h"
#include "mtb_app_tools.h"

static const char* manifest = R"json(
{
  "name": "Example: Knob and sound",
  "about": "Turn the knob or press it, and watch the panel.",
  "author": "Meterbit",
  "version": "1.0"
}
)json";

static void knob_Task(void* dApplication);
MTB_DEFINE_APP(knob_App, Mtb_Applications_FullScreen, knob_Task, 11, 6, 4096, manifest, nullptr, nullptr)

static int number = 0;
static const char* lastPress = "TURN OR PRESS";

// These run outside the app's task: change something here, and draw it in the loop below
static void onTurn(rotary_encoder_rotation_t direction) {
    number += direction == ROT_CLOCKWISE ? 1 : -1;
    mtb_Do_Beep(CLICK_BEEP);
    mtb_Set_Status_RGB_LED(direction == ROT_CLOCKWISE ? GREEN : PURPLE);
    knob_App->elementRefresh = true;
}

static void onButton(button_event_t button) {
    if(button.type == BUTTON_PRESSED_LONG){
        lastPress = "LONG PRESS";
        mtb_Do_Beep(BEEP_1);
    } else if(button.type == BUTTON_CLICKED){                   // Comes shortly after the last click
        lastPress = button.count == 1 ? "ONE CLICK" : button.count == 2 ? "TWO CLICKS" : "MANY CLICKS";
        mtb_Do_Beep(button.count == 1 ? BEEP_0 : button.count == 2 ? BEEP_2 : BEEP_3);
    } else return;                                              // BUTTON_PRESSED and BUTTON_RELEASED also arrive here
    knob_App->elementRefresh = true;
}

static void knob_Task(void* dApplication) {
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(onButton, onTurn);
    THIS_APP->mtb_App_Init();

    while(THIS_APP_IS_ACTIVE == pdTRUE){
        THIS_APP->elementRefresh = false;
        mtb_App_Show_Message(THIS_APP, lastPress, String(number).c_str());
        mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);
    }

    mtb_Delete_This_App(THIS_APP);
}

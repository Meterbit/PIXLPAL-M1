/**
 * @file exampleDrawOnlineImageApp.cpp
 * @brief Pictures from the internet: one flag, then two at the same time.
 *
 * mtb_Draw_Online_Png() and mtb_Download_Multi_Png() do the same for PNG pictures.
 */
#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_app_tools.h"

static const char* manifest = R"json(
{
  "name": "Example: Online pictures",
  "about": "Downloads flags and shows them. Needs the internet.",
  "author": "Meterbit",
  "version": "1.0"
}
)json";

#define FLAGS "https://raw.githubusercontent.com/lipis/flag-icons/main/flags/4x3/"

static void onlineImage_Task(void* dApplication);
MTB_DEFINE_APP(onlineImage_App, Mtb_Applications_FullScreen, onlineImage_Task, 11, 5, 8192, manifest, nullptr, nullptr)

static void onlineImage_Task(void* dApplication) {
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns();                        // Turning the knob changes the brightness
    THIS_APP->mtb_App_Init();

    // Address, left, top, scale. A larger scale makes the picture smaller.
    const Mtb_OnlineImage_t one = {FLAGS "ng.svg", 16, 0, 1};
    const Mtb_OnlineImage_t two[2] = {{FLAGS "gh.svg", 8, 12, 2}, {FLAGS "jp.svg", 72, 12, 2}};

    while(THIS_APP_IS_ACTIVE == pdTRUE){
        if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;

        // The function at the end runs when the picture has arrived, just before it is drawn
        if(!mtb_Draw_Online_Svg(&one, 1, mtb_Panel_Clear_Screen)) mtb_App_Show_Message(THIS_APP, "NO PICTURE", "TRYING AGAIN SOON");
        if(!mtb_App_Wait(THIS_APP, 8000)) continue;

        mtb_Download_Multi_Svg(two, 2);                         // Download both first, so that they appear together
        mtb_Draw_Multi_Svg(2, mtb_Panel_Clear_Screen);
        mtb_App_Wait(THIS_APP, 8000);
    }

    mtb_Delete_This_App(THIS_APP);
}

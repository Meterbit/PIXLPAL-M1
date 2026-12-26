/**
 * @file exampleDrawLocalImageApp.cpp
 * @brief Pictures that are stored on the device: PNG, SVG and an animated GIF.
 *
 * Put your files in the folder main/sysLitFs. The path below starts from that folder.
 */
#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_app_tools.h"

static const char* manifest = R"json(
{
  "name": "Example: Stored pictures",
  "about": "A PNG, an SVG and an animated GIF from the device's memory.",
  "author": "Meterbit",
  "version": "1.0"
}
)json";

static void localImage_Task(void* dApplication);
MTB_DEFINE_APP(localImage_App, Mtb_Applications_FullScreen, localImage_Task, 11, 4, 8192, manifest, nullptr, nullptr)

static void localImage_Task(void* dApplication) {
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns();                        // Turning the knob changes the brightness
    THIS_APP->mtb_App_Init();

    // Each picture: path, left, top, scale. For the GIF, the last number is how many times it plays (-1 = for ever).
    while(THIS_APP_IS_ACTIVE == pdTRUE){
        mtb_Panel_Clear_Screen();
        mtb_Draw_Local_Png({"/appAssets/mechanic.png", 0, 0, 1});
        if(!mtb_App_Wait(THIS_APP, 5000)) continue;

        mtb_Panel_Clear_Screen();
        mtb_Draw_Local_Svg({"/appAssets/spain.svg", 0, 0, 1});
        if(!mtb_App_Wait(THIS_APP, 5000)) continue;

        mtb_Panel_Clear_Screen();
        mtb_Draw_Local_Gif({"/clkgif/clk00.gif", 48, 16, -1});  // It plays by itself in the background...
        mtb_App_Wait(THIS_APP, 5000);
        mtb_Stop_Local_Gif();                                   // ...so stop it before anything else is drawn
    }

    mtb_Delete_This_App(THIS_APP);
}

/**
 * @file exampleDrawShapesApp.cpp
 * @brief Pixels, lines and shapes, and a ball that moves. mtb_graphics.h lists all drawing functions.
 */
#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_app_tools.h"

static const char* manifest = R"json(
{
  "name": "Example: Shapes",
  "about": "Lines, circles, triangles and a moving ball.",
  "author": "Meterbit",
  "version": "1.0"
}
)json";

static void drawShapes_Task(void* dApplication);
MTB_DEFINE_APP(drawShapes_App, Mtb_Applications_FullScreen, drawShapes_Task, 11, 3, 4096, manifest, nullptr, nullptr)

static void drawShapes_Task(void* dApplication) {
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns();                        // Turning the knob changes the brightness
    THIS_APP->mtb_App_Init();

    // x goes from 0 (left) to 127, y from 0 (top) to 63
    mtb_Panel_Draw_Rect(0, 0, 127, 63, WHITE);                  // Left, top, right, bottom
    mtb_Panel_Draw_Circle(20, 18, 12, GREEN);                   // Middle x and y, radius
    mtb_Panel_Fill_Circle(20, 18, 6, ORANGE);
    mtb_Panel_Fill_Triangle(64, 6, 48, 30, 80, 30, CYAN);       // Its three corners
    mtb_Panel_Draw_Round_Rect(94, 6, 24, 24, 5, PINK);          // Left, top, width, height, corner radius
    mtb_Panel_Draw_Line(4, 36, 123, 36, YELLOW);                // From x, y to x, y
    for(int x = 6; x < 124; x += 4) mtb_Panel_Draw_PixelRGB565(x, 40, WHITE);

    // To move something, paint over it in black and draw it again at its new place
    int x = 8, step = 1;
    while(THIS_APP_IS_ACTIVE == pdTRUE){
        mtb_Panel_Fill_Circle(x, 52, 5, RED);
        delay(30);
        mtb_Panel_Fill_Circle(x, 52, 5, BLACK);
        x += step;
        if(x <= 8 || x >= 119) step = -step;
    }

    mtb_Delete_This_App(THIS_APP);
}

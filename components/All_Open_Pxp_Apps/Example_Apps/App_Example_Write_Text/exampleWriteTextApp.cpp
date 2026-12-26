/**
 * @file exampleWriteTextApp.cpp
 * @brief Text on the panel: at a fixed place, centred, in several colours, and scrolling.
 *
 * Fonts, from small to large: Terminal4x6, Terminal6x8, Terminal8x12, Terminal10x16. Colours are in mtb_colors.h.
 */
#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_text_scroll.h"
#include "mtb_app_tools.h"

static const char* manifest = R"json(
{
  "name": "Example: Text",
  "about": "Fixed, centred, coloured and scrolling text.",
  "author": "Meterbit",
  "version": "1.0"
}
)json";

static void writeText_Task(void* dApplication);
MTB_DEFINE_APP(writeText_App, Mtb_Applications_FullScreen, writeText_Task, 11, 2, 6144, manifest, nullptr, nullptr)

static void writeText_Task(void* dApplication) {
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns();                        // Turning the knob changes the brightness
    THIS_APP->mtb_App_Init();

    {   // These end at the closing bracket. mtb_Delete_This_App() would not clean them up.
        Mtb_CentreText_t title(63, 10, Terminal8x12, YELLOW);   // The text's middle: 63 from the left, 10 from the top
        Mtb_FixedText_t line(4, 24, Terminal6x8, GREEN);        // The text's top left corner
        Mtb_ScrollText_t news(0, 46, 128, Terminal8x12, CYAN, 20, 1);   // Left, top, width, font, colour, speed, times

        title.mtb_Write_String("PIXLPAL");
        bool first = true;
        while(THIS_APP_IS_ACTIVE == pdTRUE){
            // Writing with the same object again replaces its old text
            if(first) line.mtb_Write_Colored_String("Hello World", GREEN);
            else line.mtb_Write_Colored_String("In other colors", WHITE, PURPLE);
            first = !first;

            if(!news.mtb_Scroll_Active()) news.mtb_Scroll_This_Text("This text is too long for the panel, so it scrolls.");
            mtb_App_Wait(THIS_APP, 3000);
        }
        news.mtb_Scroll_Active(STOP_SCROLL);
    }

    mtb_Delete_This_App(THIS_APP);
}

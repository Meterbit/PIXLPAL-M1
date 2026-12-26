/**
 * @file exampleNVS_Storage.cpp
 * @brief Remembers values when the power is off: it counts how often it was started.
 *
 * Put everything that your app must remember in one struct, and save the whole struct at once. The flash
 * memory wears out, so save when something changes and not again and again in a loop.
 */
#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_app_tools.h"

static const char* manifest = R"json(
{
  "name": "Example: Saved values",
  "about": "Counts how often it was started, also after the power was off.",
  "author": "Meterbit",
  "version": "1.0"
}
)json";

struct Saved_t {
    uint32_t starts;
    char note[20];
};

EXT_RAM_BSS_ATTR static Saved_t saved;

static void storage_Task(void* dApplication);
MTB_DEFINE_APP(storage_App, Mtb_Applications_StatusBar, storage_Task, 11, 7, 4096, manifest, nullptr, nullptr)

static void storage_Task(void* dApplication) {
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns();                        // Turning the knob changes the brightness
    THIS_APP->mtb_App_Init();

    // First the defaults, then the saved values. If nothing was saved yet, the defaults stay.
    // The name can have up to 15 letters and must differ from the names that other apps use. If you change
    // the struct later, use a new name too.
    saved = {0, "TIMES STARTED"};
    mtb_Read_Nvs_Struct("exSavedValues", &saved, sizeof(saved));

    saved.starts++;
    mtb_Write_Nvs_Struct("exSavedValues", &saved, sizeof(saved));

    mtb_App_Show_Message(THIS_APP, saved.note, String(saved.starts).c_str());
    while(THIS_APP_IS_ACTIVE == pdTRUE) mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);

    mtb_Delete_This_App(THIS_APP);
}

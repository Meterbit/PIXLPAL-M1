#include "Arduino.h"
#include "mtb_system.h"
#include "mtb_engine.h"
#include "mtb_wifi.h"
#include "mtb_web.h"
#include "mtb_littleFs.h"
#include "esp_heap_caps.h"
#include <HardwareSerial.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include "my_secret_keys.h"

// MTB_CHECK 

using namespace std;

extern Mtb_Applications_StatusBar *example_Nvs_Storage_App;

static const char TAG[] = "PXP-MAIN";

extern "C" void app_main(){
    // Initialize Pixlpal System
    Serial.begin(115200);
    mtb_LittleFS_Init();
    mtb_RotaryEncoder_Init();
    mtb_System_Init();
    mtb_Wifi_Init();
    mtb_Web_Init();

    // Cycling through a number of user selected apps, or Launch the Last Executed App or Launch a particular App after boot-up
    if (cycling_Apps.appsCycleActive == true) mtb_Launch_This_Service(mtb_App_Cycling_Sv);
    else {
        if(!mtb_Find_App(lastSavedApp)) lastSavedApp = mtb_App_Registry_Head->appID;    // The app is not in this firmware any more
        mtb_Identify_App_By_ID(lastSavedApp, LAUNCH_PXP_APP);
    }

    //mtb_Launch_This_App(example_Nvs_Storage_App);

    // Keep Wi-Fi connected and run the web page's slower jobs
    while (1){
        mtb_Wifi_Loop();
        mtb_Web_Loop();
        delay(100);
    }
}

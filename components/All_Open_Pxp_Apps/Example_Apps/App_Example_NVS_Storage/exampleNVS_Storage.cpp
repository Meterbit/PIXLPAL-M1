#include "Arduino.h"
#include "mtb_engine.h"

static const char TAG[] = "Example_Nvs_Storage_App";

struct NVS_Storage_Data_t {
    int16_t exampleInt;
    char exampleString[50];
};

EXT_RAM_BSS_ATTR NVS_Storage_Data_t nvsStorageData;

EXT_RAM_BSS_ATTR TaskHandle_t example_Nvs_Storage_App_Task_H = NULL;
void example_Nvs_Storage_App_Task(void *dApplication);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *example_Nvs_Storage_App = new Mtb_Applications_StatusBar(example_Nvs_Storage_App_Task, &example_Nvs_Storage_App_Task_H, "example_Nvs_Storage_App");

void example_Nvs_Storage_App_Task(void* dApplication){
// ****** Initialize the App Parameters
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;
    THIS_APP->mtb_App_Init();
    
    // Default values for the NVS storage data
    nvsStorageData = (NVS_Storage_Data_t){
        .exampleInt = 5,
        .exampleString = "Hello, NVS!"
    };

    mtb_Read_Nvs_Struct("ex_Nvs_Store", &nvsStorageData, sizeof(NVS_Storage_Data_t)); // Read the NVS storage data from NVS

    while (THIS_APP_IS_ACTIVE == pdTRUE){
        uint16_t countDown = 3000; // Countdown timer in milliseconds (3 seconds)
        // ****** App loop code goes here ******

        ESP_LOGI(TAG, "\n Value stored in NVS is: %d\n", nvsStorageData.exampleInt);

        ++nvsStorageData.exampleInt; // Increment the exampleInt value
        
        mtb_Write_Nvs_Struct("ex_Nvs_Store", &nvsStorageData, sizeof(NVS_Storage_Data_t)); // Write the updated NVS storage data to NVS

        while(countDown --> 0 && THIS_APP_IS_ACTIVE == pdTRUE) delay(1); // Delay for 3 seconds before printing the message again
        // ****** End of App loop code ******
    }

    // ****** Clean up and delete the task when the app is no longer active ******
    printf("Exiting NVS Storage Ex App...\n");

    mtb_Delete_This_App(THIS_APP);
}
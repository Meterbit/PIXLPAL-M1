/**
 * @file mtb_engine.cpp
 * @brief Application and service lifecycle engine implementation.
 *
 * Defines global app/service handles, implements the Mtb_Applications constructor,
 * mtb_Launch_This_App (posts to appLauncherQueue), appLauncherTask, appCyclingTask,
 * nvsAccessTask, and all utility functions (mtb_Unix_Time_To_Readable,
 * mtb_Format_Large_Number, etc.). Also owns Mtb_Applications static member storage.
 */
#include "Arduino.h"
#include <stdlib.h>
#include <assert.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "encoder.h"
#include "mtb_nvs.h"
#include "mtb_system.h"
#include "mtb_wifi.h"
#include "ArduinoJson.h"
#include "mtb_audio.h"
#include "mtb_buzzer.h"
#include "mtb_engine.h"
#include <ctime>
#include <string>
#include "mtb_usb_ota.h"
//#include "esp_heap_caps.h"

static const char TAG[] = "METERBIT_ENGINE";

EXT_RAM_BSS_ATTR Mtb_User_AppID_t lastSavedApp = {0,1}; // Default to Calendar Clock App.
EXT_RAM_BSS_ATTR Mtb_Apps_To_Cycle_t cycling_Apps;

EXT_RAM_BSS_ATTR QueueHandle_t clock_Update_Q = NULL;
EXT_RAM_BSS_ATTR TaskHandle_t appCycling_Task_H = NULL;
EXT_RAM_BSS_ATTR TaskHandle_t appLauncher_Task_H = NULL;
EXT_RAM_BSS_ATTR TaskHandle_t nvsAccess_Task_Handle = NULL;
EXT_RAM_BSS_ATTR QueueHandle_t appLauncherQueue = NULL;
EXT_RAM_BSS_ATTR QueueHandle_t nvsAccessQueue = NULL;

void (*mtb_Common_EncoderFn_ptr)(rotary_encoder_rotation_t) = encoderDoNothing;
void (*mtb_Common_ButtonFn_Ptr)(button_event_t) = buttonDoNothing;

EXT_RAM_BSS_ATTR Mtb_Services *mtb_App_Cycling_Sv = new Mtb_Services(appCyclingTask, &appCycling_Task_H, "App Cycling Task", 3072, 3);
EXT_RAM_BSS_ATTR Mtb_Services *mtb_App_Launcher_Sv = new Mtb_Services(appLauncherTask, &appLauncher_Task_H, "App Launcher Task", 2560, 3);
EXT_RAM_BSS_ATTR Mtb_Services *mtb_Read_Write_NVS_Sv = new Mtb_Services(nvsAccessTask, &nvsAccess_Task_Handle, "NVS Access Tsk", 2560, 3);

EXT_RAM_BSS_ATTR Mtb_Applications* Mtb_Applications::otaAppHolder = nullptr;
EXT_RAM_BSS_ATTR Mtb_Applications* Mtb_Applications::currentRunningApp = nullptr;
EXT_RAM_BSS_ATTR Mtb_Applications* Mtb_Applications::previousRunningApp = nullptr;

// Device Status Flags
bool Mtb_Applications::internetConnectStatus = false;
bool Mtb_Applications::usbPenDriveConnectStatus = false;
bool Mtb_Applications::usbPenDriveMounted = false;
bool Mtb_Applications::pxpWifiConnectStatus = false;
bool Mtb_Applications::bleAdvertisingStatus = false;
bool Mtb_Applications::bleCentralContd = false;
uint16_t Mtb_Applications::bleCentralNegotiatedMtu = 512;  // Default to 512, can be updated based on actual negotiation results
uint8_t Mtb_Applications::firmwareOTA_Status = 6;
uint8_t Mtb_Applications::spiffsOTA_Status = 6;
Mtb_Action_On_App_t Mtb_Applications::actionOnApp = LAUNCH_PXP_APP;

// Keeps the values of the apps' controls out of the scarce internal RAM
struct PsramAllocator : ArduinoJson::Allocator {
    void* allocate(size_t size) override { return heap_caps_malloc(size, MALLOC_CAP_SPIRAM); }
    void deallocate(void* ptr) override { heap_caps_free(ptr); }
    void* reallocate(void* ptr, size_t size) override { return heap_caps_realloc(ptr, size, MALLOC_CAP_SPIRAM); }
    static PsramAllocator* instance() { static PsramAllocator allocator; return &allocator; }
};

Mtb_Applications::Mtb_Applications(void (*dApplication)(void *), TaskHandle_t* dAppHandle_ptr, const char* dAppName, Mtb_User_AppID_t applicationID, uint32_t dStackSize, Mtb_Status_Bar_t statusBarType)
    : appState(PsramAllocator::instance()), appStateLock(xSemaphoreCreateMutex()) {
    application = dApplication;
    appHandle_ptr = dAppHandle_ptr;
    strcpy(appName, dAppName);
    appID = applicationID;
    stackSize = dStackSize;
    appPriority = 1;
    if(dAppHandle_ptr == (&usbFirmwareUpdate_H)) appCore = 1;
    else appCore = 0;
    appStatusBarType = statusBarType;
    elementRefresh = true;
}

Mtb_Applications* mtb_Launch_This_App(Mtb_Applications *dApp, Mtb_Action_On_App_t action, Mtb_Do_Prev_App_t do_Prv_App){
        Mtb_Applications::actionOnApp = action;
        if (*(dApp->appHandle_ptr) != NULL && eTaskGetState(*(dApp->appHandle_ptr)) == eSuspended){
        Mtb_Applications::appSuspend(Mtb_Applications::currentRunningApp);
        Mtb_Applications::appResume(dApp);
        } else {
        if(cycling_Apps.appsCycleActive == true && do_Prv_App != IGNORE_PREVIOUS_APP) dApp->action_On_Prev_App = SUSPEND_PREVIOUS_APP;
        else dApp->action_On_Prev_App = do_Prv_App;
        xQueueSend(appLauncherQueue, &dApp, portMAX_DELAY);
        mtb_Launch_This_Service(mtb_App_Launcher_Sv);
        }
        return dApp;
}

// A service runs inside this function. Its own function returns first, so that C++ releases
// everything it still holds (texts, lists, JSON), and only then the task ends.
static void serviceRunner(void* dService){
    Mtb_Services* THIS_SERV = (Mtb_Services*)dService;
    THIS_SERV->service(THIS_SERV);
    THIS_SERV->service_is_Running = pdFALSE;
    *(THIS_SERV->serviceT_Handle_ptr) = NULL;                   // Now it can be launched again
    vTaskDelete(NULL);
}

void mtb_Launch_This_Service(Mtb_Services* THIS_SERV){
    //ESP_LOGI(TAG, "Attempting to start service: %s\n", THIS_SERV->serviceName);
    BaseType_t result;

    // mtb_Kill_This_Service() only clears service_is_Running; the task itself doesn't
    // null its handle until it notices the flag and unwinds to mtb_Delete_This_Service().
    // If a kill and a relaunch land close together (e.g. Wi-Fi drops and reconnects
    // quickly), the handle can still be non-NULL here even though a teardown is already
    // in progress, causing the launch below to silently no-op and leave the service dead.
    // Detect that in-progress-teardown case (flag already cleared, handle not yet NULL)
    // and wait briefly for the old task to actually exit before deciding whether to launch.
    if(THIS_SERV->service_is_Running == pdFALSE) {
        const uint32_t pollMs = 10;
        const uint32_t maxWaitMs = 2000;
        uint32_t waitedMs = 0;
        while(*(THIS_SERV->serviceT_Handle_ptr) != NULL && waitedMs < maxWaitMs) {
            vTaskDelay(pdMS_TO_TICKS(pollMs));
            waitedMs += pollMs;
        }
        if(*(THIS_SERV->serviceT_Handle_ptr) != NULL) {
            ESP_LOGE(TAG, "Service %s still tearing down after %ums; relaunch skipped this cycle\n", THIS_SERV->serviceName, maxWaitMs);
        }
    }

    if(*(THIS_SERV->serviceT_Handle_ptr) == NULL) {  // Prevents the service from being started multiple times
        MTB_SERV_IS_ACTIVE = pdTRUE;
        result = xTaskCreatePinnedToCore(serviceRunner, THIS_SERV->serviceName, THIS_SERV->stackSize, THIS_SERV, THIS_SERV->servicePriority, THIS_SERV->serviceT_Handle_ptr, THIS_SERV->serviceCore);
        //if(result == pdPASS) ESP_LOGI(TAG, "Task %s successfully launched\n", THIS_SERV->serviceName);
        if(result != pdPASS) ESP_LOGE(TAG, "Task %s failed to launch with error code: %d\n", THIS_SERV->serviceName, result);
    }
}

void mtb_Resume_This_Service(Mtb_Services* THIS_SERV){
    vTaskResume(*(THIS_SERV->serviceT_Handle_ptr));
}

void mtb_Suspend_This_Service(Mtb_Services* THIS_SERV){
    vTaskSuspend(*(THIS_SERV->serviceT_Handle_ptr));
}

static void waitUntilStarted(Mtb_Applications* dApp){
    for(int i = 0; i < 3000 && *(dApp->appHandle_ptr) != NULL && dApp->app_is_Running != pdTRUE; i++) delay(1);
}

void appLauncherTask(void * dService){
    Mtb_Services *THIS_SERV = (Mtb_Services *)dService;
    Mtb_Applications *appLaunchHolder = nullptr;
    while (xQueueReceive(appLauncherQueue, &appLaunchHolder, pdMS_TO_TICKS(500))){
    if (Mtb_Applications::currentRunningApp != nullptr && Mtb_Applications::actionOnApp == LAUNCH_PXP_APP){
        Mtb_Applications::previousRunningApp = Mtb_Applications::currentRunningApp;
        Mtb_Applications::actionOnPreviousApp(appLaunchHolder->action_On_Prev_App);
    }
        // Let the app start before handling the next launch. Until then it does not count as the running app, so nothing would stop it.
        if(appLaunchHolder->appRunner()) waitUntilStarted(appLaunchHolder);
    }
    mtb_Delete_This_Service(THIS_SERV);
}

void appCyclingTask(void* dService){
    Mtb_Services *THIS_SERV = (Mtb_Services *)dService;
    Mtb_Applications *appCyclingHolder = nullptr;
    uint16_t appDurationCounter = 0;
    mtb_Show_Status_Bar_Icon({"/batIcons/appCycle.png", 27, 1});
    mtb_Identify_App_By_ID(Mtb_Applications::currentRunningApp->appID, KILL_PXP_APP);

        uint32_t p = 0;
        for(uint8_t i = 0; MTB_SERV_IS_ACTIVE == pdTRUE; ++p, i = p % cycling_Apps.appsNoInCycle){
            if(cycling_Apps.appsNoInCycle == 0) break;
            if (cycling_Apps.appsCycling[i].GenApp != 255 && cycling_Apps.appsCycling[i].SpeApp != 255){
                if(cycling_Apps.appsNoInCycle > 1 || p == 0){
                    appCyclingHolder = mtb_Identify_App_By_ID(cycling_Apps.appsCycling[i], LAUNCH_PXP_APP);
                    if(p >= cycling_Apps.appsNoInCycle) mtb_Panel_Draw_FullScreen_RGB565(cycling_Apps.app_Frame_Buffers[i]);
                }
                if(cycling_Apps.appsNoInCycle > 1){
                    appDurationCounter = cycling_Apps.appCycleDuration * 100;
                    while(appDurationCounter --> 0 && MTB_SERV_IS_ACTIVE == pdTRUE) delay(10);
                    memcpy(cycling_Apps.app_Frame_Buffers[i], mtb_Panel_Frame_Buffer, sizeof(mtb_Panel_Frame_Buffer));
                } else {
                    while(MTB_SERV_IS_ACTIVE == pdTRUE && cycling_Apps.appsNoInCycle <= 1) delay(10);
                }
            } else continue;
        }

        Mtb_User_AppID_t shownApp = Mtb_Applications::currentRunningApp->appID;     // Stopping the paused apps below changes currentRunningApp
        for(uint8_t i = 0; i < cycling_Apps.appsNoInCycle; i++){
            if (cycling_Apps.appsCycling[i].GenApp != 255 && cycling_Apps.appsCycling[i].SpeApp != 255){
                appCyclingHolder = mtb_Identify_App_By_ID(cycling_Apps.appsCycling[i], KILL_PXP_APP);
                //printf("^^^^^^^ Killing app %s in slot %d: GenApp %d, SpeApp %d\n", appCyclingHolder->appName, i, cycling_Apps.appsCycling[i].GenApp, cycling_Apps.appsCycling[i].SpeApp);
            } else continue;
        }

    if(cycling_Apps.appsCycleActive == false){    
    mtb_Identify_App_By_ID(shownApp, LAUNCH_PXP_APP);
    mtb_Show_Status_Bar_Icon({"/batIcons/wipe7x7.png", 27, 1});
}
    mtb_Delete_This_Service(THIS_SERV);
}


void nvsAccessTask(void* dService){
    Mtb_Services *THIS_SERV = (Mtb_Services *)dService;
    NvsAccessParams_t nvsAccessObjHolder;
    while (xQueueReceive(nvsAccessQueue, &nvsAccessObjHolder, pdMS_TO_TICKS(500))){     // the pdMS_TO_TICKS(500) here waits for another nvs read/write command to be added before killing the task
        if(nvsAccessObjHolder.read_OR_Write == NVS_MEM_READ){
            nvs_handle read_nvs_handle;
            esp_err_t err = nvs_open("hx_list", NVS_READWRITE, &read_nvs_handle);
            size_t required_size = nvsAccessObjHolder.struct_size;
            esp_err_t error1 = nvs_get_blob(read_nvs_handle, nvsAccessObjHolder.key, nvsAccessObjHolder.struct_ptr, &required_size);
            nvs_close(read_nvs_handle);
            if(error1 == ESP_ERR_NVS_NOT_FOUND){
                nvs_handle write_nvs_handle;
                esp_err_t err = nvs_open("hx_list", NVS_READWRITE, &write_nvs_handle);
                error1 = nvs_set_blob(write_nvs_handle, nvsAccessObjHolder.key, nvsAccessObjHolder.struct_ptr, nvsAccessObjHolder.struct_size);
                err = nvs_commit(write_nvs_handle);
                nvs_close(write_nvs_handle);
            }
            if(error1 != ESP_OK){
                ESP_LOGI(TAG, "Error reading NVS: %s\n", esp_err_to_name(error1));
            }
            xSemaphoreGive(nvsAccessObjHolder.done);
        } else if(nvsAccessObjHolder.read_OR_Write == NVS_MEM_WRITE){
                nvs_handle write_nvs_handle;
                esp_err_t err = nvs_open("hx_list", NVS_READWRITE, &write_nvs_handle);
                esp_err_t error1 = nvs_set_blob(write_nvs_handle, nvsAccessObjHolder.key, nvsAccessObjHolder.struct_ptr, nvsAccessObjHolder.struct_size);
                err = nvs_commit(write_nvs_handle);
                nvs_close(write_nvs_handle);
                if(error1 != ESP_OK){
                ESP_LOGI(TAG, "Error writing NVS: %s\n", esp_err_to_name(error1));
            }
                xSemaphoreGive(nvsAccessObjHolder.done);
        }
    }
        mtb_Delete_This_Service(THIS_SERV);
}

// Apps end in the same way as services: see serviceRunner().
static void endAppTask(Mtb_Applications* dApp){
    dApp->app_is_Running = pdFALSE;
    *(dApp->appHandle_ptr) = NULL;                              // From here on, the next app may start
    vTaskDelete(NULL);
}

static void appTaskRunner(void* dApplication){
    Mtb_Applications* dApp = (Mtb_Applications*)dApplication;
    dApp->application(dApp);
    endAppTask(dApp);
}

bool Mtb_Applications::appRunner(){
    // Dynamic task creation
    if (xTaskCreatePinnedToCore(appTaskRunner, appName, stackSize, this, appPriority, appHandle_ptr, appCore) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create application task in INTERNAL DRAM: %s\n", appName);
        return false; 
    }
    //ESP_LOGI(TAG, "App \"%s\" Launched on core %d\n", appName, xPortGetCoreID());
    return true; 
}

void Mtb_Applications::appResume(Mtb_Applications* dApp){
    //ESP_LOGI(TAG, "App Resume on \"%s\" Called.\n", dApp->appName);

    previousRunningApp = currentRunningApp;

    if(dApp->appStatusBarType == CLOCK_STATUS_BAR){
        mtb_Draw_Status_Bar();
        mtb_Launch_This_Service(mtb_Status_Bar_Clock_Sv);
    } else if(dApp->appStatusBarType == WEEKDAY_STATUS_BAR){
        mtb_Draw_Status_Bar();
        mtb_Launch_This_Service(mtb_Status_Bar_Calendar_Sv);
    } else if(dApp->appStatusBarType == ICONS_ONLY_STATUS_BAR){
        mtb_Draw_Status_Bar();
    }

    if(litFS_Ready){
    vTaskResume(*(dApp->appHandle_ptr));
    for (Mtb_Services* THIS_SERV : dApp->appServices) if (THIS_SERV != nullptr) mtb_Resume_This_Service(THIS_SERV);
    }

    mtb_Common_EncoderFn_ptr = dApp->mtb_App_EncoderFn_ptr; 
    mtb_Common_ButtonFn_Ptr = dApp->mtb_App_ButtonFn_Ptr;

    // dApp->mtb_App_Set_Ble_Comm_Fns(clock_Color_Change, get_NTP_Local_Time);
    
    currentRunningApp = dApp;
    dApp->elementRefresh = true;
}

void Mtb_Applications::appSuspend(Mtb_Applications* dApp){
    //ESP_LOGI(TAG, "App Suspend on \"%s\" Called.\n", dApp->appName);

    if(*(dApp->appHandle_ptr) == NULL) return;

    for (Mtb_Services* servElement : dApp->appServices) if (servElement != nullptr) mtb_Suspend_This_Service(servElement);
    vTaskSuspend(*(dApp->appHandle_ptr));

    if(dApp->appStatusBarType == CLOCK_STATUS_BAR) mtb_Status_Bar_Clock_Sv->service_is_Running = pdFALSE;
    if(dApp->appStatusBarType == WEEKDAY_STATUS_BAR) mtb_Status_Bar_Calendar_Sv->service_is_Running = pdFALSE;
}

void Mtb_Applications::appDestroy(Mtb_Applications* dApp){
    waitUntilStarted(dApp);

    if(*(dApp->appHandle_ptr) != NULL && dApp->app_is_Running == pdTRUE){
        dApp->app_is_Running = pdFALSE;
        while(*(dApp->appHandle_ptr) != NULL) delay(1);
    }

    for (Mtb_Services *servElement : dApp->appServices){
    if(servElement != nullptr && servElement->service_is_Running == pdTRUE){
        servElement->service_is_Running = pdFALSE;
        while(*(servElement->serviceT_Handle_ptr) != NULL) delay(1);
        }
    }

    if(dApp->appStatusBarType == CLOCK_STATUS_BAR) mtb_Status_Bar_Clock_Sv->service_is_Running = pdFALSE;
    else if(dApp->appStatusBarType == WEEKDAY_STATUS_BAR) mtb_Status_Bar_Calendar_Sv->service_is_Running = pdFALSE;

    for (uint8_t i = 0; i < 5; i++){
    if((scrollText_Handles[i]) != NULL){
        Mtb_ScrollText_t holder;           
        while (xQueuePeek(scroll_Q[i], &holder, pdMS_TO_TICKS(1)) == pdTRUE){
                Mtb_ScrollText_t::scrollTask_HolderPointers[i]->scroll_Quit = pdTRUE;
                delay(1);
            } 
        }
    }

    //ESP_LOGW(TAG, "App Destroy on \"%s\" Called.\n", dApp->appName);
}

void Mtb_Applications::mtb_App_Show_Mobile_UI(void){
    char applicationID[20];
    String mobileUICommand;
    snprintf(applicationID, sizeof(applicationID), "%u/%u", appID.GenApp, appID.SpeApp);

    if(appMobile_Data == nullptr) mobileUICommand = "{\"app_command\": 252, \"manifest\": " + String(appMobile_Manifest) + ", \"ui_api\": " + String(appMobile_UiApi) + "}";
    else mobileUICommand = "{\"app_command\": 252, \"manifest\": " + String(appMobile_Manifest) + ", \"ui_api\": " + String(appMobile_UiApi) + ", \"data\": " + String(appMobile_Data) + "}";

    // ESP_LOGI(TAG, "Mobile UI Command: %s\n", mobileUICommand.c_str());
    
    //MTB_CHECK bleApplicationComSend(applicationID, mobileUICommand);
}

void Mtb_Applications::actionOnPreviousApp(Mtb_Do_Prev_App_t dAction){
    if(litFS_Ready){
        switch (dAction){
        case SUSPEND_PREVIOUS_APP: Mtb_Applications::appSuspend(currentRunningApp);
            break;
        case DESTROY_PREVIOUS_APP: Mtb_Applications::appDestroy(currentRunningApp);
            break;
        case IGNORE_PREVIOUS_APP:
            ESP_LOGI(TAG, "Ignoring action on previous App.\n");
            break;
        default:
            ESP_LOGI(TAG, "No action on previous App specified.\n");
            break;
        }
    }
}

void Mtb_Applications::mtb_App_Set_EC11_Cb_Fns(mtb_Common_ButtonFn_Ptr_t but_Fn, encoderFn_ptr_t enc_Fn){
    mtb_App_EncoderFn_ptr = enc_Fn;
    mtb_App_ButtonFn_Ptr = but_Fn;
}

void Mtb_Applications::mtb_App_Set_Mobile_UI(const char* manifest, const char* ui_api, const char* data){
    appMobile_Manifest = manifest;
    appMobile_UiApi = ui_api;
    appMobile_Data = data;
}

bool Mtb_Applications::mtb_App_Get_State_Json(String& json, uint32_t& version){
    if(!lockState(pdMS_TO_TICKS(200))) return false;
    version = appStateVersion;
    if(appState.isNull()) json = "{}";
    else serializeJson(appState, json);
    unlockState();
    return true;
}

// This function deletes an App task and frees its resources. IMPORTANT:Only call from within a App task.
void mtb_Delete_This_App(Mtb_Applications* dApp){
    dApp->app_is_Running = pdFALSE;     // The task ends in appTaskRunner(), after the app's function has returned
}

// This function deletes a service task and frees its resources. Call from outside the service task.
Mtb_Applications* mtb_Kill_This_App(Mtb_Applications* dApp){
    if (*(dApp->appHandle_ptr) != NULL && eTaskGetState(*(dApp->appHandle_ptr)) == eSuspended){
        Mtb_Applications::appResume(dApp);
        Mtb_Applications::appDestroy(dApp);
        } else if (*(dApp->appHandle_ptr) != NULL && eTaskGetState(*(dApp->appHandle_ptr)) != eSuspended){
        Mtb_Applications::appDestroy(dApp);
        } else ESP_LOGW(TAG, "The \"%s\" is not active, app handler is NULL.\n", dApp->appName);
    return dApp;
}

// This function deletes a service task and frees its resources. IMPORTANT:Only call from within a service task.
void mtb_Delete_This_Service(Mtb_Services* dService){
    dService->service_is_Running = pdFALSE;     // The task ends in serviceRunner(), after the service's function has returned
}

// This function deletes a service task and frees its resources. Call from outside the service task.
void mtb_Kill_This_Service(Mtb_Services* dService){
    dService->service_is_Running = pdFALSE;
    //ESP_LOGI(TAG, "THIS SERVICE HAS BEEN KILLED: %s \n", dService->serviceName);
}

void encoderDoNothing(rotary_encoder_rotation_t){}
void buttonDoNothing(button_event_t){}

void mtb_Brightness_Control(rotary_encoder_rotation_t direction){
    if (direction == ROT_CLOCKWISE){
        if(panelBrightness <= 250){ 
        panelBrightness += 5;
        mtb_Panel_Set_Brightness(panelBrightness); // 0-255
        mtb_Set_Status_RGB_LED(currentStatusLEDcolor);
        mtb_Write_Nvs_Struct("pan_brghnss", &panelBrightness, sizeof(uint8_t));
        }
        if(panelBrightness >= 255) mtb_Do_Beep(CLICK_BEEP);
    } else if(direction == ROT_COUNTERCLOCKWISE){
        if(panelBrightness >= 7){
        panelBrightness -= 5;
        mtb_Panel_Set_Brightness(panelBrightness); //0-255
        mtb_Set_Status_RGB_LED(currentStatusLEDcolor);
        mtb_Write_Nvs_Struct("pan_brghnss", &panelBrightness, sizeof(uint8_t));
        }
        if(panelBrightness <= 6) mtb_Do_Beep(CLICK_BEEP);
    }
}

void mtb_Vol_Control_Encoder(rotary_encoder_rotation_t direction){
if (direction == ROT_CLOCKWISE){
    if(deviceVolume <= 20){ 
    ++deviceVolume;
    if(audio != nullptr) audio->setVolume(deviceVolume);
    mtb_Write_Nvs_Struct("dev_Volume", &deviceVolume, sizeof(uint8_t));
    } else if(deviceVolume >= 21) mtb_Do_Beep(CLICK_BEEP);
    } else if(direction == ROT_COUNTERCLOCKWISE){
    if(deviceVolume >= 1){
    --deviceVolume;
    if(audio != nullptr) audio->setVolume(deviceVolume);
    mtb_Write_Nvs_Struct("dev_Volume", &deviceVolume, sizeof(uint8_t));
    } else if(deviceVolume <= 0) mtb_Do_Beep(CLICK_BEEP);
    }
    //ESP_LOGI(TAG, "Device Volume is: %d\n", deviceVolume);
}

void randomButtonControl(button_event_t button_Data){
            switch (button_Data.type){
            case BUTTON_RELEASED:
            break;

            case BUTTON_PRESSED:
            break;

            case BUTTON_PRESSED_LONG:
            break;

            case BUTTON_CLICKED:
            //ESP_LOGI(TAG, "Button Clicked: %d Times\n",button_Data.count);
            switch (button_Data.count){
            case 1:
                break;
            case 2:
                break;
            case 3:
                break;
            default:
                break;
            }
                break;
            default:
            break;
			}
}
//*************************************************************************************************************************************************************
void Mtb_Applications::mtb_App_Init(Mtb_Services* pointer_0, Mtb_Services* pointer_1,
    Mtb_Services* pointer_2, Mtb_Services* pointer_3, Mtb_Services* pointer_4,
    Mtb_Services* pointer_5, Mtb_Services* pointer_6, Mtb_Services* pointer_7, 
    Mtb_Services* pointer_8, Mtb_Services* pointer_9){

    if(actionOnApp == SHOW_PXP_APP_UI){
        mtb_App_Show_Mobile_UI();
        endAppTask(this);
    }

    currentRunningApp = this;

    mtb_Common_ButtonFn_Ptr = mtb_App_ButtonFn_Ptr;
    mtb_Common_EncoderFn_ptr = mtb_App_EncoderFn_ptr;

    appServices[0] = pointer_0;
    appServices[1] = pointer_1;
    appServices[2] = pointer_2;
    appServices[3] = pointer_3;
    appServices[4] = pointer_4;
    appServices[5] = pointer_5;
    appServices[6] = pointer_6;
    appServices[7] = pointer_7;
    appServices[8] = pointer_8;
    appServices[9] = pointer_9;

    delay(250);

    mtb_Panel_Clear_Screen();

    for (Mtb_Services *THIS_SERV : appServices) if (THIS_SERV != nullptr) mtb_Launch_This_Service(THIS_SERV);

    switch(appStatusBarType){
        case CLOCK_STATUS_BAR:
            mtb_Launch_This_Service(mtb_Status_Bar_Clock_Sv);  
            break;
        case WEEKDAY_STATUS_BAR:
            mtb_Launch_This_Service(mtb_Status_Bar_Calendar_Sv);
            break;
        default:
            break;
    }

    if(mtb_App_ButtonFn_Ptr != buttonDoNothing) mtb_Launch_This_Service(mtb_Button_Task_Sv);

    if(mtb_App_EncoderFn_ptr != encoderDoNothing) mtb_Launch_This_Service(mtb_Encoder_Task_Sv);

    if(fullScreen == false) mtb_Draw_Status_Bar();

    if(Mtb_Applications::currentRunningApp->appID.GenApp <= 11) mtb_Write_Nvs_Struct("mtbNvsUserApp", &Mtb_Applications::currentRunningApp->appID, sizeof(Mtb_User_AppID_t));

    app_is_Running = pdTRUE;

    //ESP_LOGI(TAG, "THIS APPLICATION HAS BEEN STARTED: %s \n", Mtb_Applications::currentRunningApp->appName);
}

//*************************************************************************************************************************************************************

void mtb_Ble_App_Cmd_Respond_Success(const char* appID, uint8_t commandNumber, uint8_t response ){
    String jsonString;
    JsonDocument doc;
    doc["app_command"] = commandNumber;
    doc["response"] = response;
    serializeJson(doc, jsonString);
    //MTB_CHECK bleApplicationComSend(appID, jsonString);
}

void Mtb_Applications::mtb_App_Set_Ble_Comm_Fns(bleCom_Parser_Fns_Ptr Fn_0, bleCom_Parser_Fns_Ptr Fn_1, bleCom_Parser_Fns_Ptr Fn_2 , bleCom_Parser_Fns_Ptr Fn_3, bleCom_Parser_Fns_Ptr Fn_4, bleCom_Parser_Fns_Ptr Fn_5, bleCom_Parser_Fns_Ptr Fn_6, bleCom_Parser_Fns_Ptr Fn_7, bleCom_Parser_Fns_Ptr Fn_8, bleCom_Parser_Fns_Ptr Fn_9, bleCom_Parser_Fns_Ptr Fn_10, bleCom_Parser_Fns_Ptr Fn_11){
    bleAppComServiceFns[0] = Fn_0;
    bleAppComServiceFns[1] = Fn_1;
    bleAppComServiceFns[2] = Fn_2;
    bleAppComServiceFns[3] = Fn_3;
    bleAppComServiceFns[4] = Fn_4;
    bleAppComServiceFns[5] = Fn_5;
    bleAppComServiceFns[6] = Fn_6;
    bleAppComServiceFns[7] = Fn_7;
    bleAppComServiceFns[8] = Fn_8;
    bleAppComServiceFns[9] = Fn_9;
    bleAppComServiceFns[10] = Fn_10;
    bleAppComServiceFns[11] = Fn_11;
}

 uint8_t mtb_Add_App_To_Cycle_App_List( Mtb_User_AppID_t appToAdd){
    if(cycling_Apps.appsNoInCycle >= CYCLING_APP_SLOTS) return 0;
    cycling_Apps.appsCycling[cycling_Apps.appsNoInCycle] = appToAdd;
    cycling_Apps.appsNoInCycle++;
    return 1;
}

 uint8_t mtb_Remove_App_From_Cycle_App_List(Mtb_User_AppID_t appToRemove){
    for(uint8_t i = 0; i < cycling_Apps.appsNoInCycle; i++){
        if(cycling_Apps.appsCycling[i].GenApp == appToRemove.GenApp && cycling_Apps.appsCycling[i].SpeApp == appToRemove.SpeApp){
            bool wasActive = cycling_Apps.appsCycleActive;
            if(wasActive){
                mtb_Kill_This_Service(mtb_App_Cycling_Sv);
                uint16_t timeout = 500;  // 5 s max (500 × 10 ms)
                while(*(mtb_App_Cycling_Sv->serviceT_Handle_ptr) != NULL && timeout-- > 0) delay(10);
            }

            for(uint8_t j = i; j < cycling_Apps.appsNoInCycle - 1; j++){
                cycling_Apps.appsCycling[j] = cycling_Apps.appsCycling[j + 1];
                memcpy(cycling_Apps.app_Frame_Buffers[j], cycling_Apps.app_Frame_Buffers[j + 1], sizeof(cycling_Apps.app_Frame_Buffers[0]));
            }
            cycling_Apps.appsNoInCycle--;
            cycling_Apps.appsCycling[cycling_Apps.appsNoInCycle] = {255, 255};
            memset(cycling_Apps.app_Frame_Buffers[cycling_Apps.appsNoInCycle], 0, sizeof(cycling_Apps.app_Frame_Buffers[0]));

            if(wasActive && cycling_Apps.appsNoInCycle > 0) mtb_Launch_This_Service(mtb_App_Cycling_Sv);
            return 1;
        }
    }
    return 0;
}

//****************************************************************************************
// The cached pictures of the cycled apps fill the last 80 KB of the struct. Only the part before them is saved.
static const char CYCLE_KEY[] = "appCycle";
static const char OLD_CYCLE_KEY[] = "testCycling";     // Older firmware saved the whole struct
static const size_t CYCLE_SAVED_SIZE = offsetof(Mtb_Apps_To_Cycle_t, app_Frame_Buffers);

void mtb_Save_Cycle_Settings(void){
    mtb_Write_Nvs_Struct(CYCLE_KEY, &cycling_Apps, CYCLE_SAVED_SIZE);
}

void mtb_Load_Cycle_Settings(void){
    bool loaded = false;
    nvs_handle_t nvs;
    if(nvs_open("hx_list", NVS_READWRITE, &nvs) == ESP_OK){
        size_t size = CYCLE_SAVED_SIZE;
        loaded = nvs_get_blob(nvs, CYCLE_KEY, &cycling_Apps, &size) == ESP_OK && size == CYCLE_SAVED_SIZE;
        size_t oldSize = 0;
        if(nvs_get_blob(nvs, OLD_CYCLE_KEY, NULL, &oldSize) == ESP_OK){
            if(!loaded && oldSize == sizeof(cycling_Apps)){
                loaded = nvs_get_blob(nvs, OLD_CYCLE_KEY, &cycling_Apps, &oldSize) == ESP_OK;
                if(loaded) nvs_set_blob(nvs, CYCLE_KEY, &cycling_Apps, CYCLE_SAVED_SIZE);
            }
            nvs_erase_key(nvs, OLD_CYCLE_KEY);
            nvs_commit(nvs);
        }
        nvs_close(nvs);
    }
    bool valid = loaded && cycling_Apps.appsNoInCycle <= CYCLING_APP_SLOTS && cycling_Apps.appCycleDuration >= 5 && cycling_Apps.appCycleDuration <= 600;
    if(!valid){
        const Mtb_User_AppID_t defaults[CYCLING_APP_SLOTS] = {{0,0},{0,1},{0,2},{4,0},{6,1}};
        cycling_Apps.appsCycleActive = false;
        cycling_Apps.appsNoInCycle = CYCLING_APP_SLOTS;
        cycling_Apps.appCycleDuration = 15;
        memcpy(cycling_Apps.appsCycling, defaults, sizeof(defaults));
    }
    if(cycling_Apps.appsNoInCycle == 0) cycling_Apps.appsCycleActive = false;
    memset(cycling_Apps.app_Frame_Buffers, 0, sizeof(cycling_Apps.app_Frame_Buffers));
}

Mtb_App_Registry_Entry* mtb_App_Registry_Head = nullptr;

Mtb_App_Registry_Entry* mtb_Find_App(Mtb_User_AppID_t id) {
    for (Mtb_App_Registry_Entry* e = mtb_App_Registry_Head; e; e = e->next) {
        if (e->appID.GenApp == id.GenApp && e->appID.SpeApp == id.SpeApp)
            return e;
    }
    return nullptr;
}

Mtb_Applications* mtb_Identify_App_By_ID(Mtb_User_AppID_t dAppID, Mtb_Action_On_App_t action) {
    Mtb_Applications::actionOnApp = action;
    Mtb_App_Registry_Entry* entry = mtb_Find_App(dAppID);
    if (!entry) {
        ESP_LOGE(TAG, "No app registered for ID {%d,%d}", dAppID.GenApp, dAppID.SpeApp);
        return nullptr;
    }
    if (action == LAUNCH_PXP_APP || action == SHOW_PXP_APP_UI)
        return mtb_Launch_This_App(entry->getInstance(), action);
    if (action == KILL_PXP_APP) {
        Mtb_Applications* raw = entry->getRaw();
        return raw ? mtb_Kill_This_App(raw) : nullptr;
    }
    if (action == IDENTIFY_PXP_APP)
        return entry->getRaw();
    return nullptr;
}

// Each request carries its own completion signal, so tasks can make requests at the same
// time. A shared lock would not be safe: app cycling can suspend a task that holds it.
static void requestNvsAccess(bool readOrWrite, const char* key, void* struct_ptr, size_t struct_size) {
    StaticSemaphore_t doneStorage;
    NvsAccessParams_t request{
        .read_OR_Write = readOrWrite,
        .key = key,
        .struct_ptr = struct_ptr,
        .struct_size = struct_size,
        .done = xSemaphoreCreateBinaryStatic(&doneStorage)
    };
    // Wait for room in the queue: giving up would mean waiting below for a request that was never made
    while(xQueueSend(nvsAccessQueue, &request, pdMS_TO_TICKS(1000)) != pdTRUE) mtb_Launch_This_Service(mtb_Read_Write_NVS_Sv);
    mtb_Launch_This_Service(mtb_Read_Write_NVS_Sv);
    // The NVS task stops itself when idle. Start it again if it stopped just as this request arrived.
    while(xSemaphoreTake(request.done, pdMS_TO_TICKS(1000)) != pdTRUE) mtb_Launch_This_Service(mtb_Read_Write_NVS_Sv);
}

esp_err_t mtb_Write_Nvs_Struct(const char* keyIdentifier, void* struct_pointer, size_t struct_sized) {
    requestNvsAccess(NVS_MEM_WRITE, keyIdentifier, struct_pointer, struct_sized);
    return 0;
}

esp_err_t mtb_Read_Nvs_Struct(const char* keyIdentifier, void* struct_pointer, size_t struct_sized) {
    requestNvsAccess(NVS_MEM_READ, keyIdentifier, struct_pointer, struct_sized);
    return 0;
}

String mtb_Unix_Time_To_Readable(time_t unixTime, int timezoneOffsetHours) {
    struct tm *tm_info;
    char buffer[26];

    // Adjust the UNIX time by the timezone offset (in seconds)
    time_t adjustedTime = unixTime + timezoneOffsetHours * 3600;

    // Convert adjusted UNIX time to a tm structure (UTC)
    tm_info = gmtime(&adjustedTime);

    // Format time as "YYYY-MM-DD HH:MM:SS"
    strftime(buffer, 26, "%Y-%m-%d %H:%M:%S", tm_info);

    // Convert char array to String and return
    return String(buffer);
}

// Function to format large numbers
String mtb_Format_Large_Number(double number) {
  const char* suffixes[] = {"", "k", "m", "b", "t", "q"}; // Add more suffixes if needed
  int suffixIndex = 0;

  // Reduce the number and find the appropriate suffix
  while (number >= 1000.0 && suffixIndex < 5) {
    number /= 1000.0;
    suffixIndex++;
  }

  // Round to two decimal places
  number = round(number * 100) / 100;

  // Convert to string with suffix
  return String(number, 2) + suffixes[suffixIndex];
}

String mtb_Format_Iso_Date(const String& input) {
  struct tm timeinfo = {0};
  time_t parsedTime;
  bool hasTime = input.indexOf('T') != -1;

  if (hasTime) {
    // Format: "2025-06-10T10:25:00-07:00"
    int year, month, day, hour, min, sec, tzHour, tzMin;
    char tzSign;

    if (sscanf(input.c_str(), "%d-%d-%dT%d:%d:%d%c%d:%d",
               &year, &month, &day, &hour, &min, &sec,
               &tzSign, &tzHour, &tzMin) != 9) {
      return "Invalid dateTime";
    }

    timeinfo.tm_year = year - 1900;
    timeinfo.tm_mon  = month - 1;
    timeinfo.tm_mday = day;
    timeinfo.tm_hour = hour;
    timeinfo.tm_min  = min;
    timeinfo.tm_sec  = sec;

    int offset = (tzHour * 3600 + tzMin * 60) * (tzSign == '-' ? 1 : -1);
    parsedTime = mktime(&timeinfo) + offset;
  } else {
    // Format: "2025-06-10"
    int year, month, day;
    if (sscanf(input.c_str(), "%d-%d-%d", &year, &month, &day) != 3) {
      return "Invalid date";
    }

    timeinfo.tm_year = year - 1900;
    timeinfo.tm_mon  = month - 1;
    timeinfo.tm_mday = day;
    timeinfo.tm_hour = 0;
    timeinfo.tm_min  = 0;
    timeinfo.tm_sec  = 0;

    parsedTime = mktime(&timeinfo);
  }

  // Adjust to Nigeria time zone (UTC+1)
  parsedTime += 3600;
  struct tm* local = gmtime(&parsedTime);

  char buffer[32];
  strftime(buffer, sizeof(buffer), "%a %d %b", local);  // e.g., "Tue 10 Jun"
  return String(buffer);
}


String mtb_Format_Iso_Time(const String& input) {
  struct tm timeinfo = {0};
  time_t parsedTime;

  bool hasTime = input.indexOf('T') != -1;

  if (hasTime) {
    // Example: "2025-06-08T23:30:00+01:00"
    int year, month, day, hour, min, sec, tzHour, tzMin;
    char tzSign;

    if (sscanf(input.c_str(), "%d-%d-%dT%d:%d:%d%c%d:%d",
               &year, &month, &day, &hour, &min, &sec,
               &tzSign, &tzHour, &tzMin) != 9) {
      return "Invalid time";
    }

    timeinfo.tm_year = year - 1900;
    timeinfo.tm_mon = month - 1;
    timeinfo.tm_mday = day;
    timeinfo.tm_hour = hour;
    timeinfo.tm_min = min;
    timeinfo.tm_sec = sec;

    // Apply timezone offset from the input itself
    int offsetSeconds = (tzHour * 3600 + tzMin * 60) * (tzSign == '-' ? 1 : -1);
    parsedTime = mktime(&timeinfo) - offsetSeconds;
  } else {
    return "All day";
  }

  // No manual timezone correction needed here — input already handled it
  struct tm* local = gmtime(&parsedTime);

  char buffer[16];
  strftime(buffer, sizeof(buffer), "%I:%M %p", local);
  if (buffer[0] == '0') {
    memmove(buffer, buffer + 1, strlen(buffer));  // Remove leading zero
  }

  return String(buffer);
}

String mtb_Format_Date_From_Timestamp(time_t timestamp) {
  // Adjust to Nigeria time zone (UTC+1)
  timestamp += 3600;

  struct tm* local = localtime(&timestamp);
  char buffer[32];
  strftime(buffer, sizeof(buffer), "%a %d %b", local);  // e.g., "Tue 10 Jun"

  return String(buffer);
}

String mtb_Format_Time_From_Timestamp(time_t timestamp) {
  struct tm* local = localtime(&timestamp);
  char buffer[6];  // "HH:MM" + null terminator
  strftime(buffer, sizeof(buffer), "%H:%M", local);  // 24-hour format
  return String(buffer);
}



String mtb_Url_Encode(const char* str) {
    String encoded = "";
    char c;
    while ((c = *str++)) {
      if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
        encoded += c;
      } else {
        char buf[4];
        snprintf(buf, sizeof(buf), "%%%02X", (unsigned char)c);
        encoded += buf;
      }
    }
    return encoded;
  }

String mtb_Get_Current_Time_RFC3339() {
    struct tm timeinfo;
    if (!getLocalTime(&timeinfo)) {
      ESP_LOGI(TAG, "Failed to obtain time from NTP\n");
      return "";
    }

    char buffer[32];
    strftime(buffer, sizeof(buffer), "%Y-%m-%dT%H:%M:%SZ", &timeinfo);
    return String(buffer);
  }
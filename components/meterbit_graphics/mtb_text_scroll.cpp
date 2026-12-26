/**
 * @file mtb_text_scroll.cpp
 * @brief Implementation of the horizontal text scroll subsystem.
 * Defines the scroll task pool, pixel buffer allocations, Mtb_ScrollText_t
 * constructors and methods, and the status-bar notification scroll object.
 */

#include <stdio.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "Arduino.h"
#include "mtb_graphics.h"
#include "mtb_text_scroll.h"
#include "mtb_nvs.h"
#include "mtb_buzzer.h"
#include "mtb_engine.h"
#include "mtb_app_tools.h"

EXT_RAM_BSS_ATTR StaticQueue_t xQueueStorage_Scrolls[5] = {NULL};;
EXT_RAM_BSS_ATTR TaskHandle_t scrollText_Handles[5] = {NULL};
EXT_RAM_BSS_ATTR QueueHandle_t scroll_Q[5] = {NULL};
EXT_RAM_BSS_ATTR Mtb_Services* mtb_Scroll_Tasks_Sv[5];

EXT_RAM_BSS_ATTR Mtb_ScrollText_t* Mtb_ScrollText_t::scrollTask_HolderPointers[5] = {nullptr};
//**************************************************************************************
EXT_RAM_BSS_ATTR Mtb_ScrollText_t statusBarNotif (PINK_FLAMINGO);

//**************************************************************************************
Mtb_ScrollText_t::Mtb_ScrollText_t(uint16_t c, uint16_t p, uint8_t makeBeep){
    xPos = 0;
    yPos = 1;
    width = 128;
    color = c;
    speed = 25;
    pass = p;
    font = (uint8_t*)Terminal6x8;
    beep = makeBeep;
    height = font[6];
}

// Mtb_ScrollText_t::Mtb_ScrollText_t(uint16_t xAxis, uint16_t yAxis, uint16_t width, uint16_t color){
//     xPos = xAxis;
//     yPos = yAxis;
//     width = width;
//     color = color;
//     speed = 30;
//     pass = 1;
//     font = (uint8_t*)Terminal6x8;
//     beep = 0;
//     height = font[6];
// }

//**************************************************************************************
Mtb_ScrollText_t::Mtb_ScrollText_t(uint16_t x, uint16_t y, uint16_t w, const uint8_t * f, uint16_t c, uint16_t s, uint16_t p, uint64_t scr_hld, uint8_t makeBeep){
    xPos = x;
    yPos = y;
    width = w;
    color = c;
    speed = s;
    pass = p;
    scroll_Hold = scr_hld;
    beep = makeBeep;
    font = (uint8_t*)f;
    height = font[6];
}
//**************************************************************************************
int countCharOccurrences(const char *str, char ch) {
    int count = 0;
    const char *ptr = str;

    while ((ptr = strchr(ptr, ch)) != NULL) {
        count++;
        ptr++;  // Move past the found character to search the rest of the string
    }

    return count;
}
//**************************************************************************************
void Mtb_ScrollText_t::mtb_Scroll_String(TaskHandle_t& dAppTaskHandle){
    uint32_t scroll_Length = span + width;
    uint8_t yPos2 = font[6] + yPos;
    uint8_t xPos2 = width + xPos;
    uint64_t scroll_Hold_Counter = 0;

    UBaseType_t uxNumberOfMessages;

    if(beep) mtb_Do_Beep(beep,0);

    for (uint16_t b = 0; b < pass; b++){
        uxNumberOfMessages = uxQueueMessagesWaiting(scroll_Q[this->scrollTaskHandling]); //Know how many items are waiting to be processed.
        if(uxNumberOfMessages > 1 && pass > 1) break;
            for (uint32_t xPix = 0; xPix < scroll_Length; xPix++){
                if(scroll_Quit == pdTRUE) return; //if scroll_Quit is made True, scrolling stops and the function returns.
                for (uint16_t i = xPos, p = xPix; i < xPos2; i++, p++){
                    for (uint16_t j = yPos, q = 0; j < yPos2; j++, q++){
                        while(dAppTaskHandle != NULL && eTaskGetState(dAppTaskHandle) == eSuspended && scroll_Quit == pdFALSE) delay(10); // while the app is suspended, pause the scrolling until the app is resumed.
                        if (dText_Raw[p][q]) mtb_Panel_Draw_PixelRGB565(i, j, color); // update color.
                        else mtb_Panel_Draw_PixelRGB565(i, j, backgroundColor);         // update background color.
                    }
                }
                
                if(xPix == width){
                scroll_Hold_Counter = scroll_Hold;
                if(scroll_Hold == SCROLL_HOLD) break;
                else if(scroll_Hold > SCROLL_HOLD) while((scroll_Hold_Counter-->0) && (scroll_Quit == pdFALSE)) delay(1);
                } else delay(speed);
            }
    }
}
//**************************************************************************************
void mtb_Scroll_Text_0_Task(void* dService){
    Mtb_Services *THIS_SERVICE = (Mtb_Services*) dService;
    if(Mtb_Applications::currentRunningApp->appStatusBarType == CLOCK_STATUS_BAR) mtb_Status_Bar_Clock_Sv->service_is_Running = pdFALSE;      // End the status bar clock service.
    if(Mtb_Applications::currentRunningApp->appStatusBarType == WEEKDAY_STATUS_BAR) mtb_Status_Bar_Calendar_Sv->service_is_Running = pdFALSE;      // End the status bar calendar service.

    Mtb_ScrollText_t holder;
    Mtb_ScrollText_t::scrollTask_HolderPointers[0] = &holder;

    while ((xQueuePeek(scroll_Q[0], &holder, pdMS_TO_TICKS(100)) == pdTRUE)){
        if(Mtb_Applications::currentRunningApp->fullScreen == false) holder.mtb_Scroll_String(*(Mtb_Applications::currentRunningApp->appHandle_ptr));
            xQueueReceive(scroll_Q[0], &holder, pdMS_TO_TICKS(100));
            for(int i = 0; i < holder.stretch; i++) free(holder.dText_Raw[i]);
            free(holder.dText_Raw);
        }
    mtb_Draw_Status_Bar();
    if(Mtb_Applications::currentRunningApp->appStatusBarType == CLOCK_STATUS_BAR) mtb_Launch_This_Service(mtb_Status_Bar_Clock_Sv);
    if(Mtb_Applications::currentRunningApp->appStatusBarType == WEEKDAY_STATUS_BAR) mtb_Launch_This_Service(mtb_Status_Bar_Calendar_Sv);
    //delay(1000); // Wait for 1 second before killing the service.
    mtb_Delete_This_Service(THIS_SERVICE);
}
//**************************************************************************************
void scrollText_1_Task(void* dService){
    Mtb_Services *THIS_SERVICE = (Mtb_Services*) dService;
    Mtb_ScrollText_t holder;
    Mtb_ScrollText_t::scrollTask_HolderPointers[1] = &holder;
    
    while(xQueuePeek(scroll_Q[1], &holder, pdMS_TO_TICKS(100)) == pdTRUE){
    holder.mtb_Scroll_String(*(Mtb_Applications::currentRunningApp->appHandle_ptr));
    xQueueReceive(scroll_Q[1], &holder, pdMS_TO_TICKS(100));
    for(int i = 0; i < holder.stretch; i++) free(holder.dText_Raw[i]);
    free(holder.dText_Raw);
    }
    mtb_Delete_This_Service(THIS_SERVICE);
}
//**************************************************************************************
void scrollText_2_Task(void* dService){
    Mtb_Services *THIS_SERVICE = (Mtb_Services*) dService;
    Mtb_ScrollText_t holder;
    Mtb_ScrollText_t::scrollTask_HolderPointers[2] = &holder;

    while(xQueuePeek(scroll_Q[2], &holder, pdMS_TO_TICKS(100)) == pdTRUE){
        holder.mtb_Scroll_String(*(Mtb_Applications::currentRunningApp->appHandle_ptr));
        xQueueReceive(scroll_Q[2], &holder, pdMS_TO_TICKS(100));
    for(int i = 0; i < holder.stretch; i++) free(holder.dText_Raw[i]);
    free(holder.dText_Raw);
    }
    mtb_Delete_This_Service(THIS_SERVICE);
}
//**************************************************************************************
void scrollText_3_Task(void* dService){
    Mtb_Services *THIS_SERVICE = (Mtb_Services*) dService;
    Mtb_ScrollText_t holder;
    Mtb_ScrollText_t::scrollTask_HolderPointers[3] = &holder;

    while(xQueuePeek(scroll_Q[3], &holder, pdMS_TO_TICKS(100)) == pdTRUE){
        holder.mtb_Scroll_String(*(Mtb_Applications::currentRunningApp->appHandle_ptr));
        xQueueReceive(scroll_Q[3], &holder, pdMS_TO_TICKS(100));
    for(int i = 0; i < holder.stretch; i++) free(holder.dText_Raw[i]);
    free(holder.dText_Raw);
    }

    mtb_Delete_This_Service(THIS_SERVICE);
}
//**************************************************************************************
void scrollText_4_Task(void* dService){
    Mtb_Services *THIS_SERVICE = (Mtb_Services*) dService;
    Mtb_ScrollText_t holder;
    Mtb_ScrollText_t::scrollTask_HolderPointers[4] = &holder;

    while(xQueuePeek(scroll_Q[4], &holder, pdMS_TO_TICKS(100)) == pdTRUE){
        holder.mtb_Scroll_String(*(Mtb_Applications::currentRunningApp->appHandle_ptr));
        xQueueReceive(scroll_Q[4], &holder, pdMS_TO_TICKS(100));
    for(int i = 0; i < holder.stretch; i++) free(holder.dText_Raw[i]);
    free(holder.dText_Raw);
    }

    mtb_Delete_This_Service(THIS_SERVICE);
}
//**************************************************************************************
void  mtb_Text_Scrolls_Init(void){
    for (uint8_t i = 0; i < 5; i++){
    uint8_t *scrollQueues_buffer = (uint8_t *)heap_caps_malloc(40 * sizeof(Mtb_ScrollText_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    scroll_Q[i] = xQueueCreateStatic(10, sizeof(Mtb_ScrollText_t), scrollQueues_buffer, &xQueueStorage_Scrolls[i]); // These Queues live forever on device startup.
    mtb_Scroll_Tasks_Sv[i] = (Mtb_Services*) new Mtb_Services();
    }
    for (uint8_t v = 0; v < 5; v++){
        mtb_Scroll_Tasks_Sv[v]->serviceT_Handle_ptr = &scrollText_Handles[v];
        mtb_Scroll_Tasks_Sv[v]->serviceCore = 0;
        mtb_Scroll_Tasks_Sv[v]->servicePriority = 3;
        mtb_Scroll_Tasks_Sv[v]->stackSize = 2560;
        snprintf(mtb_Scroll_Tasks_Sv[v]->serviceName, 50, "%d", v);
        strcat(mtb_Scroll_Tasks_Sv[v]->serviceName, " Scrl Txt Tsk");
    }
    mtb_Scroll_Tasks_Sv[0]->service = mtb_Scroll_Text_0_Task;
    mtb_Scroll_Tasks_Sv[1]->service = scrollText_1_Task;
    mtb_Scroll_Tasks_Sv[2]->service = scrollText_2_Task;
    mtb_Scroll_Tasks_Sv[3]->service = scrollText_3_Task;
    mtb_Scroll_Tasks_Sv[4]->service = scrollText_4_Task;
}
//**************************************************************************************
void Mtb_ScrollText_t::mtb_Scroll_This_Text(const char* originalText){
    String plainText = mtb_Plain_Text(originalText);        // The fonts only have plain letters.
    const char* dText = plainText.c_str();
    int spaceCount = countCharOccurrences(dText, ' ');
    Mtb_ScrollText_t scroller;
    uint32_t charCount = strlen(dText);
    uint16_t fontHeight = font[6];
    uint8_t charSpacing = font[0];
    ScrollTextHelper_t scroll_ObjHolder(width, 0, font);
    span = 0;

    for (uint32_t i = 0; i < charCount; span += font[(dText[i] - 32) * 4 + 8] + charSpacing, ++i);
    span += spaceCount * font[1];
    stretch = span + (2 * width);

    // Create the 2D array
    dText_Raw = (uint8_t**)heap_caps_calloc(stretch, sizeof(uint8_t*), MALLOC_CAP_SPIRAM);
    for (int i = 0; i < stretch; i++) dText_Raw[i] = (uint8_t*)heap_caps_calloc(fontHeight, sizeof(uint8_t), MALLOC_CAP_SPIRAM);
        
    scroll_ObjHolder.scrollBuffer = dText_Raw;
    scroll_ObjHolder.mtb_Write_String(dText);

    for (int8_t i = 0, response = 0 ; i < 5; i++){         //This codeblock checks if the item to be scrolled matches the position of an item already scrolling. If yes, place
        response = xQueuePeek(scroll_Q[i], &scroller, pdMS_TO_TICKS(100));  //this new item in the queue same as the scrolling item so that it waits for the scrolling item to finish scrolling.
        if(response && (scroller.xPos == this->xPos) && (scroller.yPos == this->yPos)){
            this->scrollTaskHandling = i;
            xQueueSend(scroll_Q[i], this, portMAX_DELAY);
            return;
    }    
    }

    if(this == (&statusBarNotif)){
        xQueueSend(scroll_Q[0], this, portMAX_DELAY);
        mtb_Launch_This_Service(mtb_Scroll_Tasks_Sv[0]);
    }else {
        for (uint8_t i = 1; i < 5; i++){
        if((scrollText_Handles[i]) == NULL){
            this->scrollTaskHandling = i;
            xQueueSend(scroll_Q[i], this, portMAX_DELAY);
            mtb_Launch_This_Service(mtb_Scroll_Tasks_Sv[i]);
            return;
            }
        }
        for (int i = 0; i < stretch; i++) free(dText_Raw[i]);     // All the scrollers are busy, so this text is not shown.
        free(dText_Raw);
    }
}
//**************************************************************************************
void Mtb_ScrollText_t::mtb_Scroll_This_Text(const char* dText, uint16_t dcolor){
    color = dcolor;
    mtb_Scroll_This_Text(dText);
}
//**************************************************************************************
void Mtb_ScrollText_t::mtb_Scroll_This_Text(const char* dText, uint16_t dcolor, uint16_t dPass){
    color = dcolor;
    pass = dPass;
    mtb_Scroll_This_Text(dText);
}
//**************************************************************************************
void Mtb_ScrollText_t::mtb_Scroll_This_Text(const char* dText, uint16_t dcolor, uint16_t dPass, uint8_t dBeep){
    color = dcolor;
    pass = dPass;
    beep = dBeep;
    mtb_Scroll_This_Text(dText);
}
//**************************************************************************************
//**************************************************************************************
void Mtb_ScrollText_t::mtb_Scroll_This_Text(String dText){
    mtb_Scroll_This_Text(dText.c_str());
}
//**************************************************************************************
void Mtb_ScrollText_t::mtb_Scroll_This_Text(String dText, uint16_t dcolor){
    color = dcolor;
    mtb_Scroll_This_Text(dText.c_str());
}
//**************************************************************************************
void Mtb_ScrollText_t::mtb_Scroll_This_Text(String dText, uint16_t dcolor, uint16_t dPass){
    color = dcolor;
    pass = dPass;
    mtb_Scroll_This_Text(dText.c_str());
}
//**************************************************************************************
void Mtb_ScrollText_t::mtb_Scroll_This_Text(String dText, uint16_t dcolor, uint16_t dPass, uint8_t dBeep){
    color = dcolor;
    pass = dPass;
    beep = dBeep;
    mtb_Scroll_This_Text(dText.c_str());
}
//**************************************************************************************
uint8_t Mtb_ScrollText_t::mtb_Scroll_Active(uint8_t check_or_stop){
    Mtb_ScrollText_t holder;
        for (uint8_t i = 1; i < 5; i++){
        if((scrollText_Handles[i]) != NULL){
            xQueuePeek(scroll_Q[i], &holder, pdMS_TO_TICKS(10));
            if(*this == holder){
                if(check_or_stop == STOP_SCROLL){
                while (xQueuePeek(scroll_Q[i], &holder, pdMS_TO_TICKS(10)) == pdTRUE){
                   Mtb_ScrollText_t::scrollTask_HolderPointers[i]->scroll_Quit = pdTRUE;
                   delay(1);
                } 
                    mtb_Panel_Fill_Rect(holder.xPos, holder.yPos, holder.xPos + holder.width - 1, holder.yPos + holder.height - 1, holder.backgroundColor);
                }
                return 1;
                }
            }
        }
    return 0;
}

//**************************************************************************************
// uint8_t Mtb_ScrollText_t::clear(){
//     Mtb_ScrollText_t holder;
//         for (uint8_t i = 1; i < 5; i++){
//         if((scrollText_Handles[i]) != NULL){
//             xQueuePeek(scroll_Q[i], &holder, pdMS_TO_TICKS(10));
//             if(*this == holder){
                
//                 while (xQueuePeek(scroll_Q[i], &holder, pdMS_TO_TICKS(10)) == pdTRUE){
//                    Mtb_ScrollText_t::scrollTask_HolderPointers[i]->scroll_Quit = pdTRUE;
//                    delay(1);
//                 } 
//                 mtb_Panel_Fill_Rect(holder.xPos, holder.yPos, holder.width, holder.height, holder.backgroundColor);
                
//                 return 1;
//                 }
//             }
//         }
//     return 0;
// }

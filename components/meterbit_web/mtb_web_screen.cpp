/**
 * @file mtb_web_screen.cpp
 * @brief Panel screens for Wi-Fi setup and PIN pairing.
 *
 * The screens are one full-screen system app. It takes over from the running
 * app (or from app cycling) and hands the panel back when it is done.
 */
#include "mtb_web_screen.h"
#include <atomic>
#include <string.h>
#include "esp_log.h"
#include "qrcode.h"
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_nvs.h"
#include "mtb_text_scroll.h"
#include "mtb_web_auth.h"
#include "mtb_wifi.h"

enum Screen_t : uint8_t { SCREEN_NONE, SCREEN_SETUP, SCREEN_JOINING, SCREEN_CONNECTED, SCREEN_PIN };

static const uint32_t CONNECTED_SCREEN_MS = 25000;   // How long "connected" stays up
static const uint32_t OFFLINE_SCREEN_MS   = 30000;   // How long the hotspot details show when a saved network is lost
static const uint32_t OFFLINE_NOTICE_MS   = 60000;   // Then a scrolling reminder this often

static std::atomic<Screen_t> screenWanted{SCREEN_NONE};
static uint32_t joinedAt = 0;                        // When the "connected" screen began, or 0
static bool offlineScreenDone = false;               // The hotspot details were shown for long enough

static void webScreen_App_Task(void* dApplication);
EXT_RAM_BSS_ATTR static TaskHandle_t webScreen_Task_H;
static Mtb_Applications* webScreen_App = nullptr;

//****************************************************************************************
static void drawQr(esp_qrcode_handle_t qr) {
    int size = esp_qrcode_get_size(qr), scale = 2, margin = (64 - size * scale) / 2;
    mtb_Panel_Fill_Rect(0, 0, 63, 63, WHITE);
    for(int y = 0; y < size * scale; y++)
        for(int x = 0; x < size * scale; x++)
            if(esp_qrcode_get_module(qr, x / scale, y / scale)) mtb_Panel_Draw_PixelRGB565(margin + x, margin + y, BLACK);
}

static void writeAt(uint16_t x, uint16_t y, const String& text, uint16_t color) {
    Mtb_FixedText_t line(x, y, Terminal6x8, color);
    line.mtb_Write_String(text);
}

static void writeCentred(uint16_t y, const String& text, uint16_t color) {
    writeAt((128 - text.length() * 6) / 2, y, text, color);
}

static void drawSetup() {
    char wifiCode[64];
    String name = mtb_Wifi_Hotspot_Name();
    snprintf(wifiCode, sizeof(wifiCode), "WIFI:T:WPA;S:%s;P:%s;;", name.c_str(), mtb_Wifi_Hotspot_Password());
    esp_qrcode_config_t config = {.display_func = drawQr, .max_qrcode_version = 3, .qrcode_ecc_level = ESP_QRCODE_ECC_LOW};
    esp_log_level_set("QRCODE", ESP_LOG_WARN);   // It would print the hotspot password to the serial log
    esp_qrcode_generate(&config, wifiCode);

    int split = name.indexOf('-') + 1;
    writeAt(67, 0, "JOIN WIFI", YELLOW);
    writeAt(67, 10, name.substring(0, split), WHITE);
    writeAt(67, 19, name.substring(split), WHITE);
    writeAt(67, 30, "PASSWORD", YELLOW);
    writeAt(67, 39, mtb_Wifi_Hotspot_Password(), WHITE);
    writeAt(67, 52, mtb_Wifi_Hotspot_IP().toString(), CYAN);
}

static void draw(Screen_t screen) {
    mtb_Panel_Clear_Screen();
    char pin[7];
    switch(screen){
    case SCREEN_SETUP:
        drawSetup();
        break;
    case SCREEN_JOINING:
        writeCentred(28, "CONNECTING...", YELLOW);
        break;
    case SCREEN_CONNECTED:
        writeCentred(4, "CONNECTED", GREEN);
        writeCentred(22, "OPEN IN A BROWSER", WHITE);
        writeCentred(34, "pixlpal.local", CYAN);
        writeCentred(50, WiFi.localIP().toString(), CYAN);
        break;
    case SCREEN_PIN:
        if(!mtb_Web_Pair_Get_Pin(pin)) break;
        writeCentred(6, "ENTER THIS PIN", YELLOW);
        {
            Mtb_FixedText_t digits(34, 25, Terminal10x16, WHITE);
            digits.mtb_Write_String(pin);
        }
        writeCentred(52, "IN YOUR BROWSER", YELLOW);
        break;
    default:
        break;
    }
}

static void webScreen_App_Task(void* dApplication) {
    Mtb_Applications* THIS_APP = (Mtb_Applications*)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(buttonDoNothing, mtb_Brightness_Control);
    THIS_APP->mtb_App_Init();

    Screen_t shown = SCREEN_NONE;
    while(THIS_APP_IS_ACTIVE == pdTRUE){
        Screen_t wanted = screenWanted;
        if(wanted != shown){
            draw(wanted);
            shown = wanted;
        }
        delay(100);
    }
    mtb_Delete_This_App(THIS_APP);
}

//****************************************************************************************
static Screen_t chooseScreen() {
    static Mtb_Wifi_Join_t lastJoin = WIFI_JOIN_NONE;
    static uint32_t hotspotSince = 0;
    uint32_t now = millis();

    Mtb_Wifi_Join_t join = mtb_Wifi_Join_Status();
    if(join == WIFI_JOIN_CONNECTED && lastJoin != join) joinedAt = now;
    lastJoin = join;

    char pin[7];
    if(mtb_Web_Pair_Get_Pin(pin)) return SCREEN_PIN;
    if(join == WIFI_JOIN_CONNECTING) return SCREEN_JOINING;
    if(join == WIFI_JOIN_CONNECTED && joinedAt != 0){
        if(now - joinedAt < CONNECTED_SCREEN_MS) return SCREEN_CONNECTED;
        joinedAt = 0;
    }

    if(!mtb_Wifi_Hotspot_Active() || Mtb_Applications::pxpWifiConnectStatus){
        hotspotSince = 0;
        offlineScreenDone = false;
        return SCREEN_NONE;
    }
    if(hotspotSince == 0) hotspotSince = now;
    if(now - hotspotSince > OFFLINE_SCREEN_MS) offlineScreenDone = true;
    if(!mtb_Wifi_Has_Saved_Network() || !offlineScreenDone) return SCREEN_SETUP;
    return SCREEN_NONE;
}

static void showScreenApp(bool& resumeCycling, Mtb_Applications*& interrupted) {
    interrupted = Mtb_Applications::currentRunningApp;
    resumeCycling = *(mtb_App_Cycling_Sv->serviceT_Handle_ptr) != NULL;
    if(resumeCycling){
        mtb_Kill_This_Service(mtb_App_Cycling_Sv);
        for(int i = 0; i < 750 && *(mtb_App_Cycling_Sv->serviceT_Handle_ptr) != NULL; i++) delay(20);   // 15 s at most
    }
    if(!webScreen_App) webScreen_App = new Mtb_Applications_FullScreen(webScreen_App_Task, &webScreen_Task_H, "Web Screen", {12, 4}, 4096);
    mtb_Launch_This_App(webScreen_App);
}

static void hideScreenApp(bool resumeCycling, Mtb_Applications* interrupted) {
    if(resumeCycling){
        mtb_Kill_This_App(webScreen_App);
        mtb_Launch_This_Service(mtb_App_Cycling_Sv);
    } else mtb_Launch_This_App(interrupted);
}

bool mtb_Web_Screen_Visible(void) {
    return screenWanted != SCREEN_NONE || (webScreen_App && Mtb_Applications::currentRunningApp == webScreen_App && webScreen_Task_H != NULL);
}

void mtb_Web_Screen_Dismiss(void) {
    joinedAt = 0;
    offlineScreenDone = true;
}

void mtb_Web_Screen_Loop(void) {
    static bool resumeCycling = false;
    static Mtb_Applications* interrupted = nullptr;
    static uint32_t lastNotice = 0;

    // At boot, let the first app finish starting before taking the panel from it
    Mtb_Applications* current = Mtb_Applications::currentRunningApp;
    if(current == nullptr || (current->app_is_Running != pdTRUE && screenWanted == SCREEN_NONE)) return;

    Screen_t next = chooseScreen(), before = screenWanted;
    if(next != before){
        screenWanted = next;
        if(before == SCREEN_NONE) showScreenApp(resumeCycling, interrupted);
        else if(next == SCREEN_NONE) hideScreenApp(resumeCycling, interrupted);
    }

    if(next == SCREEN_NONE && mtb_Wifi_Hotspot_Active() && !Mtb_Applications::pxpWifiConnectStatus){
        if(millis() - lastNotice > OFFLINE_NOTICE_MS){
            lastNotice = millis();
            statusBarNotif.mtb_Scroll_This_Text(String("NO WIFI. TO FIX IT, JOIN ") + mtb_Wifi_Hotspot_Name() + "  PASSWORD: " + mtb_Wifi_Hotspot_Password(), YELLOW);
        }
    }
}

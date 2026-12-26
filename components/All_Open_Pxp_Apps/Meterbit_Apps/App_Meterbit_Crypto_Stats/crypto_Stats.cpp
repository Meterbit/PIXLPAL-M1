#include <Arduino.h>
#include <LittleFS.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_github.h"
#include "mtb_text_scroll.h"
#include "mtb_app_tools.h"
#include "cryptoStats_ui.h"

#define MAX_COINS 30
#define COIN_LENGTH 40
#define UPDATE_SECONDS 60           // How often the price is asked for. A free key has a monthly limit.

struct Crypto_Settings_t {
    char coin[COIN_LENGTH];         // The one shown first, as "CoinCap id:symbol", for example "bitcoin:BTC"
    char key[100];
    bool cycle;
    uint16_t seconds;               // Time for each coin while they change by themselves
};

EXT_RAM_BSS_ATTR static Crypto_Settings_t settings;
EXT_RAM_BSS_ATTR static char coins[MAX_COINS][COIN_LENGTH];
EXT_RAM_BSS_ATTR static char shown[COIN_LENGTH];
static uint8_t coinCount = 0;
static const char listPath[] = "/crypto/coins.csv";

EXT_RAM_BSS_ATTR TaskHandle_t cryptoStats_Task_H = NULL;
void cryptoStats_App_Task(void *);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *coinCap_Stats_App;
Mtb_Applications* coinCap_Stats_App_GetInstance() {
    if (!coinCap_Stats_App) coinCap_Stats_App = new Mtb_Applications_StatusBar(cryptoStats_App_Task, &cryptoStats_Task_H, "Crypto Data", {4,1}, 6144);
    return coinCap_Stats_App;
}
MTB_REGISTER_APP_WITH_UI(coinCap_Stats_App, 4, 1, manifest, ui_api, ui_data)

//****************************************************************************************
static void showSettingsOnPage() {
    JsonDocument list;
    list.to<JsonArray>();
    for(int i = 0; i < coinCount; i++) list.add(String(coins[i]));
    coinCap_Stats_App->mtb_App_Set_State("list", list);
    coinCap_Stats_App->mtb_App_Set_State("cycle", settings.cycle);
    coinCap_Stats_App->mtb_App_Set_State("seconds", settings.seconds);
    coinCap_Stats_App->mtb_App_Set_State("hasKey", mtb_Key_Is_Set(settings.key));      // Never send a key back to the page
}

static void saveSettings() {
    mtb_Write_Nvs_Struct("cryptoSet", &settings, sizeof(settings));
    showSettingsOnPage();
}

// Both parts are needed, and they become part of a web address and of a file name
static bool copyCoin(char* coin, const char* text) {
    size_t length = 0;
    bool inSymbol = false;
    for(; *text && length + 1 < COIN_LENGTH; text++){
        if(*text == ':' && !inSymbol && length){ inSymbol = true; coin[length++] = ':'; }
        else if(isalnum((uint8_t)*text) || (*text == '-' && !inSymbol)) coin[length++] = inSymbol ? toupper((uint8_t)*text) : tolower((uint8_t)*text);
    }
    coin[length] = 0;
    return inSymbol && coin[length - 1] != ':';
}

static void showNext() {
    if(!coinCount) return;
    int index = 0;
    while(index < coinCount && strcmp(coins[index], shown) != 0) index++;
    strcpy(shown, coins[index + 1 < coinCount ? index + 1 : 0]);
}

static void showCoin(JsonDocument& command) {                  // app_command 0
    char coin[COIN_LENGTH];
    if(!copyCoin(coin, command["coin"] | "")) return;
    strcpy(shown, coin);
    strcpy(settings.coin, coin);
    saveSettings();
    coinCap_Stats_App->elementRefresh = true;
}

static void setList(JsonDocument& command) {                    // app_command 1
    uint8_t count = 0;
    for(JsonVariant coin : command["list"].as<JsonArray>()) if(count < MAX_COINS && copyCoin(coins[count], coin | "")) count++;
    coinCount = count;
    mtb_Save_List(listPath, coins[0], COIN_LENGTH, coinCount);
    showSettingsOnPage();
}

static void setCycle(JsonDocument& command) {                   // app_command 2
    settings.cycle = command["cycle"] | false;
    saveSettings();
}

static void setSeconds(JsonDocument& command) {                 // app_command 3
    settings.seconds = constrain(command["seconds"] | 30, 10, 300);
    saveSettings();
}

static void setKey(JsonDocument& command) {                     // app_command 4
    mtb_Copy_Key(settings.key, sizeof(settings.key), command["key"] | "");
    saveSettings();
    coinCap_Stats_App->elementRefresh = true;
}

static void onButton(button_event_t button_Data) {
    if(button_Data.type == BUTTON_PRESSED){
        showNext();
        coinCap_Stats_App->elementRefresh = true;
    } else if(button_Data.type == BUTTON_PRESSED_LONG){
        settings.cycle = !settings.cycle;
        saveSettings();
    }
}

//****************************************************************************************
static void drawCoin(JsonDocument& doc, Mtb_ScrollText_t& more) {
    JsonVariant data = doc["data"];                             // The numbers arrive as text
    double price = atof(data["priceUsd"] | "0"), percent = atof(data["changePercent24Hr"] | "0"), average = atof(data["vwap24Hr"] | "0");
    String symbol = data["symbol"] | "";
    uint16_t percentColor = percent < 0 ? RED : GREEN;
    struct { const char* tag; String value; uint16_t color; } rows[] = {
        {"SYM:", symbol, YELLOW},
        {"PRC:", String(price, price < 100 ? 4 : 2), CYAN},
        {"D24:", String(percent) + "%", percentColor},
        {"VWA:", String(average, average < 100 ? 4 : 2), MAGENTA}
    };
    for(int i = 0; i < 4; i++){
        Mtb_FixedText_t tag(38, 13 + i * 10, Terminal6x8, rows[i].color), value(63, 13 + i * 10, Terminal6x8, rows[i].color);
        mtb_Panel_Fill_Rect(63, 13 + i * 10, i == 1 || i == 2 ? 102 : 127, 20 + i * 10, BLACK);
        tag.mtb_Write_String(rows[i].tag);
        value.mtb_Write_String(rows[i].value);
    }
    if(percent < 0) mtb_Draw_Local_Png({"/gain_lose/lose.png", 104, 20, 1});
    else mtb_Draw_Local_Png({"/gain_lose/gain.png", 104, 20, 1});

    if(more.mtb_Scroll_Active()) return;
    more.mtb_Scroll_This_Text("COIN: " + String(data["name"] | ""), YELLOW);
    more.mtb_Scroll_This_Text("RANK: " + String(data["rank"] | ""), FUCHSIA);
    more.mtb_Scroll_This_Text("MKT CAP: " + mtb_Format_Large_Number(atof(data["marketCapUsd"] | "0")) + " USD", GREEN);
    more.mtb_Scroll_This_Text("CIR SUP: " + mtb_Format_Large_Number(atof(data["supply"] | "0")) + " " + symbol, ORANGE);
}

void cryptoStats_App_Task(void* dApplication){
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;

    settings = (Crypto_Settings_t){"bitcoin:BTC", "", true, 30};
    mtb_Read_Nvs_Struct("cryptoSet", &settings, sizeof(settings));
    coinCount = mtb_Load_List(listPath, coins[0], COIN_LENGTH, MAX_COINS);
    if(!coinCount) for(const char* coin : {"bitcoin:BTC", "ethereum:ETH", "dogecoin:DOGE"}) strcpy(coins[coinCount++], coin);
    strcpy(shown, settings.coin);
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_EC11_Cb_Fns(onButton, mtb_Brightness_Control);
    THIS_APP->mtb_App_Set_Command_Fns(showCoin, setList, setCycle, setSeconds, setKey);
    THIS_APP->mtb_App_Init();

    Mtb_ScrollText_t more(0, 55, 128, Terminal6x8, WHITE, 20, 1);
    JsonDocument doc;

    while(THIS_APP_IS_ACTIVE == pdTRUE){
        THIS_APP->elementRefresh = false;
        char id[COIN_LENGTH], *symbol;
        strlcpy(id, shown, sizeof(id));
        symbol = strchr(id, ':');
        if(!symbol) continue;
        *symbol++ = 0;

        if(!mtb_Key_Is_Set(settings.key)){
            mtb_App_Show_Message(THIS_APP, "COINCAP NEEDS A KEY", "ADD IT ON WEB PAGE");
            THIS_APP->mtb_App_Set_State("status", "Add a CoinCap key below to start.");
            mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);
            continue;
        }
        mtb_App_Show_Message(THIS_APP, symbol);
        if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;

        Mtb_LocalImage_t icon;
        String lowerSymbol = symbol;
        lowerSymbol.toLowerCase();
        snprintf(icon.imagePath, sizeof(icon.imagePath), "/crypto/%s.png", lowerSymbol.c_str());
        icon.xAxis = 3; icon.yAxis = 16; icon.scale = 1;
        if(!LittleFS.exists(icon.imagePath)) mtb_Download_Github_File_To_SPIFFS("cryp_Icons/" + lowerSymbol + ".png", icon.imagePath);
        char url[100], authorization[110];
        snprintf(url, sizeof(url), "https://rest.coincap.io/v3/assets/%s", id);
        snprintf(authorization, sizeof(authorization), "Bearer %s", settings.key);

        uint32_t start = millis();
        bool drawn = false, stay = true;
        while(stay){
            int status = mtb_Get_Json(url, doc, "Authorization", authorization);
            bool known = status == 200 && !doc["data"].isNull(), noSuchCoin = status == 404 || (status == 200 && !known);
            if(known){
                if(!drawn){
                    mtb_Panel_Fill_Rect(0, 10, 127, 63, BLACK);
                    if(LittleFS.exists(icon.imagePath)) mtb_Draw_Local_Png(icon);
                }
                drawn = true;
                drawCoin(doc, more);
                THIS_APP->mtb_App_Set_State("status", "Showing " + String(symbol) + ".");
            } else {
                THIS_APP->mtb_App_Set_State("status", noSuchCoin ? "CoinCap has no coin called " + String(id) + "." : mtb_Http_Problem(status));
                if(!drawn) mtb_App_Show_Message(THIS_APP, symbol, noSuchCoin ? "NOT FOUND" : status == 401 || status == 403 ? "KEY REFUSED" : "NO ANSWER YET", ORANGE);
            }

            // Until the next request, or until it is the next coin's turn
            uint32_t asked = millis();
            while((stay = mtb_App_Wait(THIS_APP, 250)) && millis() - asked < UPDATE_SECONDS * 1000UL)
                if(settings.cycle && coinCount > 1 && millis() - start >= settings.seconds * 1000UL){
                    showNext();
                    stay = false;
                    break;
                }
        }
        more.mtb_Scroll_Active(STOP_SCROLL);
    }

    mtb_Delete_This_App(THIS_APP);
}

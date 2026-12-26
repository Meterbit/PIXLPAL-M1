#include <Arduino.h>
#include <LittleFS.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_github.h"
#include "mtb_text_scroll.h"
#include "mtb_app_tools.h"
#include "my_secret_keys.h"
#include "finnhub_ui.h"

#define MAX_STOCKS 30
#define SYMBOL_LENGTH 16
#define UPDATE_SECONDS 15           // How often the price is asked for. A free key allows 60 requests a minute.

struct Stocks_Settings_t {
    char symbol[SYMBOL_LENGTH];     // The one shown first
    char key[100];
    bool cycle;
    uint16_t seconds;               // Time for each stock while they change by themselves
};

EXT_RAM_BSS_ATTR static Stocks_Settings_t settings;
EXT_RAM_BSS_ATTR static char stocks[MAX_STOCKS][SYMBOL_LENGTH];
EXT_RAM_BSS_ATTR static char shown[SYMBOL_LENGTH];
static uint8_t stockCount = 0;
static const char listPath[] = "/stocks/dStocks.csv";

EXT_RAM_BSS_ATTR TaskHandle_t finhubStats_Task_H = NULL;
void finhubStats_App_Task(void *);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *finnhub_Stats_App;
Mtb_Applications* finnhub_Stats_App_GetInstance() {
    if (!finnhub_Stats_App) finnhub_Stats_App = new Mtb_Applications_StatusBar(finhubStats_App_Task, &finhubStats_Task_H, "Finnhub Stats", {4,0}, 6144);
    return finnhub_Stats_App;
}
MTB_REGISTER_APP_WITH_UI(finnhub_Stats_App, 4, 0, manifest, ui_api, ui_data)

//****************************************************************************************
static void showSettingsOnPage() {
    JsonDocument list;
    list.to<JsonArray>();
    for(int i = 0; i < stockCount; i++) list.add(String(stocks[i]));
    finnhub_Stats_App->mtb_App_Set_State("list", list);
    finnhub_Stats_App->mtb_App_Set_State("cycle", settings.cycle);
    finnhub_Stats_App->mtb_App_Set_State("seconds", settings.seconds);
    finnhub_Stats_App->mtb_App_Set_State("hasKey", mtb_Key_Is_Set(settings.key));      // Never send a key back to the page
}

static void saveSettings() {
    mtb_Write_Nvs_Struct("stocksSet", &settings, sizeof(settings));
    showSettingsOnPage();
}

// Symbols become part of a web address and of a file name
static bool copySymbol(char* symbol, const char* text) {
    size_t length = 0;
    for(; *text && length + 1 < SYMBOL_LENGTH; text++) if(isalnum((uint8_t)*text) || *text == '.' || *text == '-') symbol[length++] = toupper((uint8_t)*text);
    symbol[length] = 0;
    return length > 0;
}

static void showNext() {
    if(!stockCount) return;
    int index = 0;
    while(index < stockCount && strcmp(stocks[index], shown) != 0) index++;
    strcpy(shown, stocks[index + 1 < stockCount ? index + 1 : 0]);
}

static void showStock(JsonDocument& command) {                  // app_command 0
    char symbol[SYMBOL_LENGTH];
    if(!copySymbol(symbol, command["symbol"] | "")) return;
    strcpy(shown, symbol);
    strcpy(settings.symbol, symbol);
    saveSettings();
    finnhub_Stats_App->elementRefresh = true;
}

static void setList(JsonDocument& command) {                    // app_command 1
    uint8_t count = 0;
    for(JsonVariant symbol : command["list"].as<JsonArray>()) if(count < MAX_STOCKS && copySymbol(stocks[count], symbol | "")) count++;
    stockCount = count;
    mtb_Save_List(listPath, stocks[0], SYMBOL_LENGTH, stockCount);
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
    finnhub_Stats_App->elementRefresh = true;
}

static void onButton(button_event_t button_Data) {
    if(button_Data.type == BUTTON_PRESSED){
        showNext();
        finnhub_Stats_App->elementRefresh = true;
    } else if(button_Data.type == BUTTON_PRESSED_LONG){
        settings.cycle = !settings.cycle;
        saveSettings();
    }
}

//****************************************************************************************
static void drawStock(JsonDocument& doc, const char* symbol, Mtb_ScrollText_t& more) {
    double difference = doc["d"] | 0.0, percent = doc["dp"] | 0.0;
    uint16_t differenceColor = difference < 0 ? RED : GREEN, percentColor = percent < 0 ? ORANGE : YELLOW_GREEN;
    struct { const char* tag; String value; uint16_t color; } rows[] = {
        {"STK:", symbol, CYAN},
        {"PRC:", String((double)(doc["c"] | 0.0)), YELLOW},
        {"G/L:", String(percent) + "%", percentColor},
        {"DPR:", String(difference), differenceColor}
    };
    for(int i = 0; i < 4; i++){
        Mtb_FixedText_t tag(40, 13 + i * 10, Terminal6x8, rows[i].color), value(67, 13 + i * 10, Terminal6x8, rows[i].color);
        mtb_Panel_Fill_Rect(67, 13 + i * 10, i == 1 || i == 2 ? 102 : 127, 20 + i * 10, BLACK);
        tag.mtb_Write_String(rows[i].tag);
        value.mtb_Write_String(rows[i].value);
    }
    if(difference < 0) mtb_Draw_Local_Png({"/gain_lose/lose.png", 104, 20, 1});
    else mtb_Draw_Local_Png({"/gain_lose/gain.png", 104, 20, 1});

    if(more.mtb_Scroll_Active()) return;
    more.mtb_Scroll_This_Text("HIGH: " + String((double)(doc["h"] | 0.0)), GREEN);
    more.mtb_Scroll_This_Text("LOW: " + String((double)(doc["l"] | 0.0)), YELLOW);
    more.mtb_Scroll_This_Text("OPEN: " + String((double)(doc["o"] | 0.0)), GREEN_CYAN);
    more.mtb_Scroll_This_Text("LAST CLOSE: " + String((double)(doc["pc"] | 0.0)), ORANGE);
    more.mtb_Scroll_This_Text("TIME: " + mtb_Unix_Time_To_Readable(doc["t"] | 0), YELLOW);
}

void finhubStats_App_Task(void* dApplication){
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;

    settings = (Stocks_Settings_t){"AAPL", "", true, 30};
    mtb_Read_Nvs_Struct("stocksSet", &settings, sizeof(settings));
    stockCount = mtb_Load_List(listPath, stocks[0], SYMBOL_LENGTH, MAX_STOCKS);
    if(!stockCount) for(const char* symbol : {"AAPL", "NVDA", "AMZN", "TSLA", "MSFT", "GOOG"}) strcpy(stocks[stockCount++], symbol);
    strcpy(shown, settings.symbol);
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_EC11_Cb_Fns(onButton, mtb_Brightness_Control);
    THIS_APP->mtb_App_Set_Command_Fns(showStock, setList, setCycle, setSeconds, setKey);
    THIS_APP->mtb_App_Init();

    Mtb_ScrollText_t more(0, 55, 128, Terminal6x8, WHITE, 20, 1);
    JsonDocument doc;

    while(THIS_APP_IS_ACTIVE == pdTRUE){
        THIS_APP->elementRefresh = false;
        char symbol[SYMBOL_LENGTH];
        strlcpy(symbol, shown, sizeof(symbol));

        const char* key = mtb_Choose_Key(settings.key, finnhubApiKey);
        if(!key[0]){
            mtb_App_Show_Message(THIS_APP, "FINNHUB NEEDS A KEY", "ADD IT ON WEB PAGE");
            THIS_APP->mtb_App_Set_State("status", "Add a Finnhub key below to start.");
            mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);
            continue;
        }
        mtb_App_Show_Message(THIS_APP, symbol);
        if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;

        Mtb_LocalImage_t icon;
        snprintf(icon.imagePath, sizeof(icon.imagePath), "/stocks/%s.png", symbol);
        icon.xAxis = 5; icon.yAxis = 18; icon.scale = 2;
        if(!LittleFS.exists(icon.imagePath)) mtb_Download_Github_File_To_SPIFFS("stocks_Icons/_" + String(symbol) + ".png", icon.imagePath);
        char url[250];
        snprintf(url, sizeof(url), "https://finnhub.io/api/v1/quote?symbol=%s&token=%s", symbol, key);

        uint32_t start = millis();
        bool drawn = false, stay = true;
        while(stay){
            int status = mtb_Get_Json(url, doc);
            bool known = status == 200 && (doc["t"] | 0) != 0;      // An unknown symbol gets only zeros
            if(known){
                if(!drawn){
                    mtb_Panel_Fill_Rect(0, 10, 127, 63, BLACK);
                    if(LittleFS.exists(icon.imagePath)) mtb_Draw_Local_Png(icon);
                }
                drawn = true;
                drawStock(doc, symbol, more);
                THIS_APP->mtb_App_Set_State("status", "Showing " + String(symbol) + ".");
            } else {
                THIS_APP->mtb_App_Set_State("status", status == 200 ? "Finnhub has no price for " + String(symbol) + "." : mtb_Http_Problem(status));
                if(!drawn) mtb_App_Show_Message(THIS_APP, symbol, status == 200 ? "NOT FOUND" : status == 401 || status == 403 ? "KEY REFUSED" : "NO ANSWER YET", ORANGE);
            }

            // Until the next request, or until it is the next stock's turn
            uint32_t asked = millis();
            while((stay = mtb_App_Wait(THIS_APP, 250)) && millis() - asked < UPDATE_SECONDS * 1000UL)
                if(settings.cycle && stockCount > 1 && millis() - start >= settings.seconds * 1000UL){
                    showNext();
                    stay = false;
                    break;
                }
        }
        more.mtb_Scroll_Active(STOP_SCROLL);
    }

    mtb_Delete_This_App(THIS_APP);
}

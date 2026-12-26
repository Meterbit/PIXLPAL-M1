/**
 * @file mtb_app_tools.cpp
 * @brief Helpers for apps. See mtb_app_tools.h.
 */
#include <Arduino.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include "mtb_app_tools.h"
#include "mtb_text_scroll.h"
#include "mtb_audio.h"
#include "mtb_github.h"

//****************************************************************************************
// Waiting
bool mtb_App_Wait(Mtb_Applications* app, uint32_t milliseconds) {
    uint32_t start = millis();
    while(app->app_is_Running == pdTRUE && !app->elementRefresh){
        uint32_t passed = millis() - start;
        if(passed >= milliseconds) return true;
        delay(min<uint32_t>(milliseconds - passed, 50));
    }
    return false;
}

bool mtb_App_Wait_For_Internet(Mtb_Applications* app) {
    while(!Mtb_Applications::internetConnectStatus) if(!mtb_App_Wait(app, 200)) return false;
    return app->app_is_Running == pdTRUE;
}

void mtb_App_Show_Message(Mtb_Applications* app, const char* line1, const char* line2, uint16_t color) {
    mtb_Panel_Fill_Rect(0, app->fullScreen ? 0 : 10, 127, 63, BLACK);
    Mtb_CentreText_t top(63, line2[0] ? 30 : 36, Terminal6x8, color), bottom(63, 44, Terminal6x8, WHITE);
    top.mtb_Write_String(line1);
    if(line2[0]) bottom.mtb_Write_String(line2);
}

void mtb_Draw_Big_Digit(int16_t x, int16_t y, uint8_t width, uint8_t height, uint8_t thickness, char digit, uint16_t color) {
    // The lines that are on, from bit 0: top, right above, right below, bottom, left below, left above, middle
    static const uint8_t LINES[] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    const uint8_t on = digit >= '0' && digit <= '9' ? LINES[digit - '0'] : 0;
    const int half = thickness / 2, left = half, right = width - 1 - half, top = half, middle = height / 2, bottom = height - 1 - half;
    // A line's ends are pointed, so that neighbours meet at an angle
    auto inside = [half](int across, int along, int from, int to) { return abs(across) <= half && along - abs(across) > from && along + abs(across) < to; };

    for(int py = 0; py < height; py++) for(int px = 0; px < width; px++){
        bool lit = (on & 0x01 && inside(py - top, px, left, right)) || (on & 0x02 && inside(px - right, py, top, middle))
                || (on & 0x04 && inside(px - right, py, middle, bottom)) || (on & 0x08 && inside(py - bottom, px, left, right))
                || (on & 0x10 && inside(px - left, py, middle, bottom)) || (on & 0x20 && inside(px - left, py, top, middle))
                || (on & 0x40 && inside(py - middle, px, left, right));
        mtb_Panel_Draw_PixelRGB565(x + px, y + py, lit ? color : BLACK);
    }
}

//****************************************************************************************
// Keys
bool mtb_Key_Is_Set(const char* key) {
    return key && key[0] && !strchr(key, ' ');     // The placeholder texts have spaces, real keys do not
}

const char* mtb_Choose_Key(const char* savedKey, const char* builtInKey) {
    if(mtb_Key_Is_Set(savedKey)) return savedKey;
    return mtb_Key_Is_Set(builtInKey) ? builtInKey : "";
}

void mtb_Copy_Key(char* key, size_t size, const char* text) {
    size_t length = 0;
    for(; text && *text && length + 1 < size; text++) if((uint8_t)*text > ' ' && (uint8_t)*text < 127) key[length++] = *text;
    key[length] = 0;
}

//****************************************************************************************
// Web requests
int mtb_Get_Json(const char* url, JsonDocument& doc, const char* header, const char* value, JsonDocument* filter) {
    HTTPClient http;
    doc.clear();
    http.setConnectTimeout(8000);
    http.setTimeout(8000);
    if(!http.begin(url)) return -1;
    if(header) http.addHeader(header, value);
    int status = -1;
    for(int attempt = 0; attempt < 2 && status == -1; attempt++){   // Once more if the connection drops, also halfway through
        status = max(http.GET(), -1);
        if(status != 200) continue;
        Mtb_Psram_Text answer;
        if(http.writeToStream(&answer) < 0) status = -1;
        else if(filter ? deserializeJson(doc, answer.text, answer.length, DeserializationOption::Filter(*filter))
                       : deserializeJson(doc, answer.text, answer.length)) status = -2;
    }
    if(status < 0) ESP_LOGW("App Tools", "%s: %.*s", status == -1 ? "No connection" : "Not a JSON answer", (int)strcspn(url, "?"), url);    // Without what follows "?", which can hold a key
    http.end();
    return status;
}

String mtb_Http_Problem(int status) {
    if(status == 401 || status == 403) return "The service refused the key. Check it and save it again.";
    if(status == 429) return "The key's limit is used up for now. The app will try again later.";
    if(status == -2) return "The service's answer could not be read. The app will try again.";
    if(status < 0) return "The service could not be reached. The app will try again.";
    return "The service answered with error " + String(status) + ". The app will try again.";
}

uint16_t mtb_Command_Color(JsonDocument& command, const char* name) {
    return mtb_Panel_Color32bit_To_Color565(command[name] | "0xFFFFFFFF");
}

//****************************************************************************************
// Lists
uint8_t mtb_Load_List(const char* path, char* items, size_t itemSize, uint8_t maxItems) {
    if(!LittleFS.exists(path)) return 0;
    File file = LittleFS.open(path, "r");
    if(!file) return 0;
    uint8_t count = 0;
    size_t length = 0;
    while(count < maxItems){
        int c = file.read();
        if(c < 0 || c == ',' || c == '\n'){
            char* item = items + count * itemSize;
            while(length && item[length - 1] == ' ') length--;
            item[length] = 0;
            if(length) count++;
            length = 0;
            if(c < 0) break;
        } else if(c != '\r' && !(c == ' ' && !length) && length + 1 < itemSize) items[count * itemSize + length++] = c;
    }
    file.close();
    return count;
}

bool mtb_Save_List(const char* path, const char* items, size_t itemSize, uint8_t count) {
    if(!mtb_Prepare_Flash_File_Path(path)) return false;
    File file = LittleFS.open(path, "w");
    if(!file) return false;
    for(uint8_t i = 0; i < count; i++){
        if(i) file.print(',');
        file.print(items + i * itemSize);
    }
    file.close();
    return true;
}

//****************************************************************************************
// Headlines
String mtb_Plain_Text(const char* utf8) {
    // Letters from U+00C0 to U+00FF without their accents
    static const char latin[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
    String text;
    const uint8_t* in = (const uint8_t*)utf8;
    while(in && *in){
        uint32_t code = *in++;
        int more = code >= 0xF0 ? 3 : code >= 0xE0 ? 2 : code >= 0xC0 ? 1 : 0;
        if(more) code &= 0x3F >> more;
        else if(code >= 0x80) continue;
        while(more-- && (*in & 0xC0) == 0x80) code = code << 6 | (*in++ & 0x3F);

        if(code >= 32 && code < 127) text += (char)code;
        else if(code == '\n' || code == '\t' || code == 0xA0) text += ' ';
        else if(code >= 0xC0 && code <= 0xFF) text += latin[code - 0xC0];
        else if(code >= 0x2010 && code <= 0x2015) text += '-';
        else if(code == 0x2018 || code == 0x2019) text += '\'';
        else if(code == 0x201C || code == 0x201D) text += '"';
        else if(code == 0x2026) text += "...";
        else if(code == 0xA3) text += "GBP ";
        else if(code == 0x20AC) text += "EUR ";
    }
    return text;
}

bool mtb_App_Show_Headlines(Mtb_Applications* app, const std::vector<String>& headlines, uint32_t milliseconds) {
    static const uint8_t LINES = 3;
    static const uint16_t colors[] = {WHITE, CYAN, GREEN, YELLOW, ORANGE};
    Mtb_ScrollText_t lines[LINES] = {
        {0, 13, 128, Terminal8x12, WHITE, 20, 1},
        {0, 31, 128, Terminal8x12, WHITE, 20, 1},
        {0, 49, 128, Terminal8x12, WHITE, 20, 1}
    };
    mtb_Panel_Fill_Rect(0, 10, 127, 63, BLACK);
    uint32_t start = millis();
    size_t next = 0;
    bool whole;
    do {
        for(uint8_t i = 0; i < LINES && i < headlines.size(); i++){
            if(lines[i].mtb_Scroll_Active()) continue;
            lines[i].mtb_Scroll_This_Text(headlines[next].c_str(), colors[next % 5]);
            next = (next + 1) % headlines.size();
        }
        whole = mtb_App_Wait(app, 300);
    } while(whole && millis() - start < milliseconds);
    for(auto& line : lines) line.mtb_Scroll_Active(STOP_SCROLL);
    return whole;
}

//****************************************************************************************
// Volume
void mtb_Set_Volume(JsonDocument& command) {
    if(!command["volume"].is<int>()) return;
    deviceVolume = constrain(command["volume"].as<int>(), 0, 21);
    if(audio != nullptr) audio->setVolume(deviceVolume);
    mtb_Write_Nvs_Struct("dev_Volume", &deviceVolume, sizeof(uint8_t));
}

void mtb_Show_Volume_On_Page(Mtb_Applications* app, int& shown) {
    if(shown == deviceVolume) return;
    shown = deviceVolume;
    app->mtb_App_Set_State("volume", shown);
}

//****************************************************************************************
// Clock colours
void mtb_Set_Clock_Color(JsonDocument& command) {
    Clock_Colors colors = clk_Updt;
    mtb_Read_Nvs_Struct("Clock Cols", &colors, sizeof(colors));
    const char* id = command["id"] | "";
    uint16_t color = mtb_Command_Color(command);
    if(strcmp(id, "hourMin") == 0) colors.hourMinColour = color;
    else if(strcmp(id, "seconds") == 0) colors.secColor = color;
    else if(strcmp(id, "amPm") == 0) colors.meridiemColor = color;
    else if(strcmp(id, "weekday") == 0) colors.weekDayColour = color;
    else if(strcmp(id, "date") == 0) colors.dateColour = color;
    else return;
    mtb_Write_Nvs_Struct("Clock Cols", &colors, sizeof(colors));
    xQueueSend(clock_Update_Q, &colors, 0);
    if(Mtb_Applications::currentRunningApp) mtb_Show_Clock_Colors_On_Page(Mtb_Applications::currentRunningApp);
}

void mtb_Show_Clock_Colors_On_Page(Mtb_Applications* app) {
    Clock_Colors colors = clk_Updt;
    mtb_Read_Nvs_Struct("Clock Cols", &colors, sizeof(colors));
    app->mtb_App_Set_State("clockColors", "hourMin", mtb_Panel_Color565_To_Text(colors.hourMinColour));
    app->mtb_App_Set_State("clockColors", "seconds", mtb_Panel_Color565_To_Text(colors.secColor));
    app->mtb_App_Set_State("clockColors", "amPm", mtb_Panel_Color565_To_Text(colors.meridiemColor));
    app->mtb_App_Set_State("clockColors", "weekday", mtb_Panel_Color565_To_Text(colors.weekDayColour));
    app->mtb_App_Set_State("clockColors", "date", mtb_Panel_Color565_To_Text(colors.dateColour));
}

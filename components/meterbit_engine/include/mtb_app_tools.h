/**
 * @file mtb_app_tools.h
 * @brief Small helpers for apps: waiting, API keys, web requests, saved lists, headlines and clock colours.
 *
 * They let an app stop at once when another app is chosen, and redraw at once when a setting changes.
 * The usual shape of an app that shows something from the internet:
 *
 *     while(THIS_APP_IS_ACTIVE == pdTRUE){
 *         THIS_APP->elementRefresh = false;                    // A command sets it to start again from here
 *         if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;
 *         ... fetch and draw ...
 *         mtb_App_Wait(THIS_APP, 30000);
 *     }
 */
#ifndef MTB_APP_TOOLS_H
#define MTB_APP_TOOLS_H

#include <vector>
#include "mtb_engine.h"

#define MTB_WAIT_FOR_CHANGE UINT32_MAX   /**< For mtb_App_Wait(): wait until a setting changes or the app must stop. */

/**
 * @brief Wait, but no longer than needed.
 * @return true after the whole time, false if the app must stop or its elementRefresh was set.
 */
bool mtb_App_Wait(Mtb_Applications* app, uint32_t milliseconds);

/** @brief Wait until there is internet. Returns false if the app must stop or its elementRefresh was set. */
bool mtb_App_Wait_For_Internet(Mtb_Applications* app);

/** @brief Clear the app's part of the panel and write two centred lines, each up to 21 characters. */
void mtb_App_Show_Message(Mtb_Applications* app, const char* line1, const char* line2 = "", uint16_t color = YELLOW);

/**
 * @brief Draw a digit of any size, like those of a digital clock. All digits are equally wide, so nothing jumps when they change.
 * @param x, y       Top left corner.
 * @param thickness  Of the lines. Odd numbers look best.
 * @param digit      '0' to '9'. Anything else, such as ' ', leaves the place empty.
 */
void mtb_Draw_Big_Digit(int16_t x, int16_t y, uint8_t width, uint8_t height, uint8_t thickness, char digit, uint16_t color);

/** @brief false for an empty key and for the "place your key here" texts of my_secret_keys.h. */
bool mtb_Key_Is_Set(const char* key);

/** @brief The key saved from the web page, or else the one in my_secret_keys.h, or else "". */
const char* mtb_Choose_Key(const char* savedKey, const char* builtInKey);

/** @brief Copy a key from a command without the spaces that pasting can add. */
void mtb_Copy_Key(char* key, size_t size, const char* text);

/**
 * @brief Keeps a web service's answer in PSRAM: http.writeToStream(&answer).
 *        Use it for large answers, as an Arduino String holds at most 64 KB in this build.
 */
class Mtb_Psram_Text : public Stream {
public:
    char* text = nullptr;
    size_t length = 0;
    explicit Mtb_Psram_Text(size_t limit = 1024 * 1024) : limit(limit) {}
    Mtb_Psram_Text(const Mtb_Psram_Text&) = delete;
    Mtb_Psram_Text& operator=(const Mtb_Psram_Text&) = delete;
    ~Mtb_Psram_Text() { heap_caps_free(text); }
    size_t write(uint8_t c) override { return write(&c, 1); }
    size_t write(const uint8_t* data, size_t count) override {
        if(length + count > space){
            size_t wanted = max(length + count, space ? space * 2 : (size_t)16384);
            char* larger = length + count > limit ? nullptr : (char*)heap_caps_realloc(text, wanted, MALLOC_CAP_SPIRAM);
            if(!larger) return 0;
            text = larger;
            space = wanted;
        }
        memcpy(text + length, data, count);
        length += count;
        return count;
    }
    int available() override { return 0; }
    int read() override { return -1; }
    int peek() override { return -1; }
private:
    size_t space = 0, limit;
};

/**
 * @brief Request a web address and read its JSON answer.
 * @param header  Optional name of one request header, with its value.
 * @param filter  Optional ArduinoJson filter that keeps only some parts of a large answer.
 * @return The HTTP status (200 = fine), or a negative number if there was no usable answer.
 */
int mtb_Get_Json(const char* url, JsonDocument& doc, const char* header = nullptr, const char* value = nullptr, JsonDocument* filter = nullptr);

/** @brief One sentence for the web page about a status that is not 200. */
String mtb_Http_Problem(int status);

/** @brief The colour in a command, for example "0xFFFF6600", in the panel's format. */
uint16_t mtb_Command_Color(JsonDocument& command, const char* name = "value");

/** @brief Read a comma-separated file into rows of itemSize characters. Returns the number of rows. */
uint8_t mtb_Load_List(const char* path, char* items, size_t itemSize, uint8_t maxItems);

/** @brief Save such rows. */
bool mtb_Save_List(const char* path, const char* items, size_t itemSize, uint8_t count);

/** @brief Change the letters that the panel's fonts do not have: accents are dropped, curly quotes become plain. */
String mtb_Plain_Text(const char* utf8);

/**
 * @brief Scroll headlines on three lines below the status bar, one after another.
 * @return The same as mtb_App_Wait().
 */
bool mtb_App_Show_Headlines(Mtb_Applications* app, const std::vector<String>& headlines, uint32_t milliseconds);

/** @brief Command function for the volume: {"volume": 0 to 21}. */
void mtb_Set_Volume(JsonDocument& command);

/** @brief Tell the web page the volume, as the state "volume", if it has changed. Call it in the app's loop, as the knob changes it too. */
void mtb_Show_Volume_On_Page(Mtb_Applications* app, int& shown);

/* ---- Clock colours, shared by the clock apps and the status bar ---- */

/** @brief Command function for the clock colours: {"id": "hourMin", "value": "0xFFFFFFFF"}. */
void mtb_Set_Clock_Color(JsonDocument& command);

/** @brief Tell the web page the clock colours, as the state "clockColors". */
void mtb_Show_Clock_Colors_On_Page(Mtb_Applications* app);

#endif

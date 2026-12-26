#include <Arduino.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <vector>
#include "mbedtls/base64.h"
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_github.h"
#include "mtb_app_tools.h"
#include "my_secret_keys.h"
#include "digitalArt_ui.h"

#ifndef PIXELLAB_API_KEY
#define PIXELLAB_API_KEY
static const char pixellab_token[] = "Insert your pixellab api key here"; // Set yours in my_secret_keys.h or on the web page
#endif

// The gallery is a folder of a public GitHub repository, so new pictures need no new firmware
#define GALLERY_LIST    "https://api.github.com/repos/Meterbit/METERBIT_PRIV_RES/git/trees/main:Static_Pixel_Art"
#define GALLERY_FOLDER  "https://raw.githubusercontent.com/Meterbit/METERBIT_PRIV_RES/main/Static_Pixel_Art/"
#define PIXELLAB_URL    "https://api.pixellab.ai/v2/create-image-pixflux"
#define DRAWN_PICTURE   "/ai_art.png"       // The last picture from PixelLab stays here
#define PANEL_WIDTH     128
#define PANEL_HEIGHT    64

static const char TAG[] = "DIGITAL_ART_APP";

struct DigitalArt_Settings_t {
    char prompt[200];
    char key[100];
    uint16_t seconds;           // Time for each gallery picture
    bool gallery;               // false: pictures from PixelLab
    bool cycle;
};

EXT_RAM_BSS_ATTR static DigitalArt_Settings_t settings;
static volatile bool drawPrompt = false;                // Ask PixelLab for a new picture

// The gallery's file names, in random order, so that each one shows once before any shows again
static std::vector<String> pictures;
static size_t nextPicture = 0;

EXT_RAM_BSS_ATTR TaskHandle_t digitalArt_Task_H = NULL;
void digitalArt_App_Task(void *);

EXT_RAM_BSS_ATTR Mtb_Applications_FullScreen *digitalArt_App;
Mtb_Applications* digitalArt_App_GetInstance() {
    if (!digitalArt_App) digitalArt_App = new Mtb_Applications_FullScreen(digitalArt_App_Task, &digitalArt_Task_H, "DigitalArt App", {8,1}, 8192);
    return digitalArt_App;
}
MTB_REGISTER_APP_WITH_UI(digitalArt_App, 8, 1, manifest, ui_api, nullptr)

//****************************************************************************************
static void showSettingsOnPage() {
    digitalArt_App->mtb_App_Set_State("gallery", settings.gallery);
    digitalArt_App->mtb_App_Set_State("cycle", settings.cycle);
    digitalArt_App->mtb_App_Set_State("seconds", settings.seconds);
    digitalArt_App->mtb_App_Set_State("prompt", String(settings.prompt));
    digitalArt_App->mtb_App_Set_State("hasKey", mtb_Key_Is_Set(settings.key));     // Never send a key back to the page
}

static void saveSettings() {
    mtb_Write_Nvs_Struct("digitArtSet", &settings, sizeof(settings));
    showSettingsOnPage();
}

static void showAnother() {
    if(!settings.gallery) drawPrompt = true;
    digitalArt_App->elementRefresh = true;
}

static void setGallery(JsonDocument& command) {                 // app_command 0
    settings.gallery = command["gallery"] | true;
    saveSettings();
    digitalArt_App->elementRefresh = true;
}

static void next(JsonDocument&) {                               // app_command 1
    showAnother();
}

static void setCycle(JsonDocument& command) {                   // app_command 2
    settings.cycle = command["cycle"] | true;
    saveSettings();
}

static void setSeconds(JsonDocument& command) {                 // app_command 3
    settings.seconds = constrain(command["seconds"] | 100, 10, 600);
    saveSettings();
}

static void setPrompt(JsonDocument& command) {                  // app_command 4
    strlcpy(settings.prompt, command["prompt"] | "", sizeof(settings.prompt));
    if(!settings.prompt[0]) return;
    settings.gallery = false;
    saveSettings();
    showAnother();
}

static void setKey(JsonDocument& command) {                     // app_command 5
    mtb_Copy_Key(settings.key, sizeof(settings.key), command["key"] | "");
    saveSettings();
    if(!settings.gallery) digitalArt_App->elementRefresh = true;
}

static void onButton(button_event_t button_Data) {
    if(button_Data.type == BUTTON_PRESSED_LONG){
        settings.cycle = !settings.cycle;
        saveSettings();
    } else if(button_Data.type == BUTTON_CLICKED && button_Data.count == 1) showAnother();
}

//****************************************************************************************
// The gallery
static int loadGallery() {
    JsonDocument doc, filter;
    filter["tree"][0]["path"] = true;                           // Only the names, as the whole list is large
    int status = mtb_Get_Json(GALLERY_LIST, doc, nullptr, nullptr, &filter);
    if(status != 200) return status;
    pictures.clear();
    for(JsonVariant file : doc["tree"].as<JsonArray>()){
        String name = file["path"] | "";
        if(name.endsWith(".png")) pictures.push_back(name);
    }
    for(size_t i = pictures.size(); i > 1; i--) std::swap(pictures[i - 1], pictures[esp_random() % i]);
    nextPicture = 0;
    return status;
}

// Shrinks a larger picture by a whole factor, and puts it in the middle of the panel. The picture's memory is freed.
static bool drawPicture(uint8_t** png, size_t* size) {
    if(!*png || *size < 24 || memcmp(*png + 1, "PNG", 3) != 0){
        heap_caps_free(*png);
        *png = nullptr;
        return false;
    }
    const uint8_t* p = *png + 16;                               // The width and height are here in every PNG file
    uint32_t width = p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3], height = p[4] << 24 | p[5] << 16 | p[6] << 8 | p[7];
    uint32_t shrink = max(max((width + PANEL_WIDTH - 1) / PANEL_WIDTH, (height + PANEL_HEIGHT - 1) / PANEL_HEIGHT), (uint32_t)1);
    if(!width || !height || shrink > 16){                       // Too large to unpack
        heap_caps_free(*png);
        *png = nullptr;
        return false;
    }
    if(width / shrink < PANEL_WIDTH || height / shrink < PANEL_HEIGHT) mtb_Panel_Clear_Screen();
    return mtb_Draw_PSRAM_Png(png, size, (PANEL_WIDTH - width / shrink) / 2, (PANEL_HEIGHT - height / shrink) / 2, shrink) == 0;
}

static void showGallery(Mtb_Applications* THIS_APP) {
    int status = 200;
    if(pictures.empty() || nextPicture >= pictures.size()) status = loadGallery();
    if(pictures.empty()){
        THIS_APP->mtb_App_Set_State("status", status == 200 ? String("The gallery has no pictures.") : "The gallery's list could not be read. The app will try again.");
        mtb_App_Show_Message(THIS_APP, "NO GALLERY YET", "TRYING AGAIN SOON", ORANGE);
        mtb_App_Wait(THIS_APP, status < 0 && status != -2 ? 10000 : 300000);
        return;
    }
    if(nextPicture >= pictures.size()) nextPicture = 0;         // The list could not be read again, so use the old one

    const String& name = pictures[nextPicture++];
    uint8_t* png = nullptr;
    size_t size = 0;
    if(!mtb_Download_Png_Img_To_PSRAM((GALLERY_FOLDER + mtb_Url_Encode(name.c_str())).c_str(), &png, &size) || !drawPicture(&png, &size)){
        ESP_LOGW(TAG, "Could not show %s", name.c_str());
        mtb_App_Wait(THIS_APP, 3000);
        return;
    }
    // "pixellab-A-red-boat--1797352887817.png" -> "A red boat"
    String title = name.substring(name.startsWith("pixellab-") ? 9 : 0, name.length() - 4);
    int end = title.length();
    while(end > 0 && isdigit((uint8_t)title[end - 1])) end--;
    if((int)title.length() - end >= 10) title = title.substring(0, end);
    title.replace('-', ' ');
    title.replace('_', ' ');
    title.trim();
    THIS_APP->mtb_App_Set_State("status", "Showing \"" + title + "\".");

    uint32_t start = millis();
    while(mtb_App_Wait(THIS_APP, 250)) if(settings.cycle && millis() - start >= settings.seconds * 1000UL) return;
}

//****************************************************************************************
// PixelLab
static int askPixelLab(const char* key, uint8_t** png, size_t* size) {
    JsonDocument doc;
    doc["description"] = settings.prompt;
    doc["image_size"]["width"] = PANEL_WIDTH;
    doc["image_size"]["height"] = PANEL_HEIGHT;
    String body;
    serializeJson(doc, body);
    doc.clear();

    HTTPClient http;
    http.setTimeout(60000);                                     // Drawing takes a while
    if(!http.begin(PIXELLAB_URL)) return -1;
    http.addHeader("Content-Type", "application/json");
    http.addHeader("Authorization", String("Bearer ") + key);
    int status = http.POST(body);
    if(status == 200 && deserializeJson(doc, http.getString())) status = -2;
    http.end();
    if(status != 200) return status;

    const char* text = doc["image"]["base64"] | "";
    const char* comma = strchr(text, ',');                      // There may be "data:image/png;base64," first
    if(comma) text = comma + 1;
    size_t length = strlen(text);
    *png = (uint8_t*)heap_caps_malloc(length / 4 * 3 + 4, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if(!*png) return -2;
    if(!length || mbedtls_base64_decode(*png, length / 4 * 3 + 4, size, (const unsigned char*)text, length) != 0){
        heap_caps_free(*png);
        *png = nullptr;
        return -2;
    }
    return 200;
}

static void showPixelLab(Mtb_Applications* THIS_APP) {
    if(drawPrompt && settings.prompt[0]){
        drawPrompt = false;
        const char* key = mtb_Choose_Key(settings.key, pixellab_token);
        if(!key[0]){
            mtb_App_Show_Message(THIS_APP, "PIXELLAB NEEDS A KEY", "ADD IT ON WEB PAGE");
            THIS_APP->mtb_App_Set_State("status", "Add a PixelLab key below, then press \"Next picture\".");
            mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);
            return;
        }
        mtb_App_Show_Message(THIS_APP, "DRAWING...");
        THIS_APP->mtb_App_Set_State("status", "PixelLab is drawing. This can take a minute.");
        uint8_t* png = nullptr;
        size_t size = 0;
        int status = askPixelLab(key, &png, &size);
        if(status != 200){
            ESP_LOGE(TAG, "PixelLab: %d", status);
            THIS_APP->mtb_App_Set_State("status", status == 402 ? String("The PixelLab account has no credit left.") : status == 401 || status == 403 ? mtb_Http_Problem(status) : "PixelLab could not draw this (" + String(status) + "). Press \"Next picture\" to try again.");
            mtb_App_Show_Message(THIS_APP, "NO PICTURE", "SEE THE WEB PAGE", ORANGE);
            mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);
            return;
        }
        File file = LittleFS.open(DRAWN_PICTURE, "w", true);
        if(file){
            bool saved = file.write(png, size) == size;
            file.close();
            if(!saved) LittleFS.remove(DRAWN_PICTURE);
        }
        drawPicture(&png, &size);
        THIS_APP->mtb_App_Set_State("status", "Showing your picture. \"Next picture\" draws the same words again.");
    } else if(LittleFS.exists(DRAWN_PICTURE)){
        mtb_Panel_Clear_Screen();
        Mtb_LocalImage_t picture;
        strcpy(picture.imagePath, DRAWN_PICTURE);
        mtb_Draw_Local_Png(picture);
        THIS_APP->mtb_App_Set_State("status", "Showing your last picture.");
    } else {
        mtb_App_Show_Message(THIS_APP, "WHAT SHALL I DRAW?", "TELL THE WEB PAGE");
        THIS_APP->mtb_App_Set_State("status", "Write below what to draw.");
    }
    mtb_App_Wait(THIS_APP, MTB_WAIT_FOR_CHANGE);
}

//****************************************************************************************
void digitalArt_App_Task(void* dApplication){
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;

    settings = (DigitalArt_Settings_t){"", "", 100, true, true};
    mtb_Read_Nvs_Struct("digitArtSet", &settings, sizeof(settings));
    drawPrompt = false;
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_EC11_Cb_Fns(onButton, mtb_Brightness_Control);
    THIS_APP->mtb_App_Set_Command_Fns(setGallery, next, setCycle, setSeconds, setPrompt, setKey);
    THIS_APP->mtb_App_Init();

    mtb_App_Show_Message(THIS_APP, "DIGITAL ART");
    while (THIS_APP_IS_ACTIVE == pdTRUE){
        THIS_APP->elementRefresh = false;
        if(!mtb_App_Wait_For_Internet(THIS_APP)) continue;
        if(settings.gallery) showGallery(THIS_APP);
        else showPixelLab(THIS_APP);
    }

    mtb_Delete_This_App(THIS_APP);
}

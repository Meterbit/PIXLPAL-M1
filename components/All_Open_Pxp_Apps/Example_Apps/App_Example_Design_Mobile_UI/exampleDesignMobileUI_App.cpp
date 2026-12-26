/**
 * @file exampleDesignMobileUI_App.cpp
 * @brief Shows how an app gets controls on the web page. The controls are in exampleUI_Design_Components.h.
 *
 * How a change travels: the page sends a command -> its function below changes and saves the
 * settings -> mtb_App_Set_State() tells every open page -> the app's own loop redraws the panel.
 */
#include <Arduino.h>
#include "mtb_engine.h"
#include "mtb_graphics.h"
#include "mtb_buzzer.h"
#include "exampleUI_Design_Components.h"

static const int MAX_FRUIT = 5;

struct ExampleUI_Settings_t {
    uint16_t textColor, accentColor, titleColor;
    char title[21];
    bool blink;
    uint8_t bar;            // 0 to 100
    uint8_t shape;          // 0 = circle, 1 = square
    uint8_t size;
    char fruit[MAX_FRUIT][12];
    uint8_t fruitCount;
    char key[41];
};

EXT_RAM_BSS_ATTR static ExampleUI_Settings_t settings;
EXT_RAM_BSS_ATTR static char shownFruit[12];
static uint32_t beeps = 0;

EXT_RAM_BSS_ATTR TaskHandle_t exampleDesignMobileUI_Task_H = NULL;
void exampleDesignMobileUI_Task(void *dApplication);

EXT_RAM_BSS_ATTR Mtb_Applications_FullScreen *exampleDesignMobileUI_App;
Mtb_Applications* exampleDesignMobileUI_App_GetInstance() {
    if (!exampleDesignMobileUI_App) exampleDesignMobileUI_App = new Mtb_Applications_FullScreen(exampleDesignMobileUI_Task, &exampleDesignMobileUI_Task_H, "exampleDesignMobileUI_App", {11,0}, 4096);
    return exampleDesignMobileUI_App;
}
MTB_REGISTER_APP_WITH_UI(exampleDesignMobileUI_App, 11, 0, manifest, ui_api, ui_data)

//****************************************************************************************
// Tell the page what every control should show
static void showSettingsOnPage() {
    Mtb_Applications* app = exampleDesignMobileUI_App;
    app->mtb_App_Set_State("colors", "text", mtb_Panel_Color565_To_Text(settings.textColor));
    app->mtb_App_Set_State("colors", "accent", mtb_Panel_Color565_To_Text(settings.accentColor));
    app->mtb_App_Set_State("title", "text", String(settings.title));
    app->mtb_App_Set_State("title", "color", mtb_Panel_Color565_To_Text(settings.titleColor));
    app->mtb_App_Set_State("blink", settings.blink);
    app->mtb_App_Set_State("bar", settings.bar);
    app->mtb_App_Set_State("shape", settings.shape);
    app->mtb_App_Set_State("size", settings.size);
    app->mtb_App_Set_State("hasKey", settings.key[0] != 0);      // Never send a key back to the page
    JsonDocument fruit;
    fruit.to<JsonArray>();
    for(int i = 0; i < settings.fruitCount; i++) fruit.add(String(settings.fruit[i]));
    app->mtb_App_Set_State("fruit", fruit);
}

// Every command ends here: save, update the page and ask the app to redraw
static void settingsChanged() {
    mtb_Write_Nvs_Struct("exampleUI", &settings, sizeof(settings));
    showSettingsOnPage();
    exampleDesignMobileUI_App->elementRefresh = true;
}

//****************************************************************************************
// Command functions. Values come from the network, so give each one a default and check its range.
static void setColor(JsonDocument& command) {                   // app_command 0
    const char* id = command["id"] | "";
    const char* value = command["value"] | "0xFFFFFFFF";
    uint16_t color = mtb_Panel_Color32bit_To_Color565(value);
    if(strcmp(id, "text") == 0) settings.textColor = color;
    else if(strcmp(id, "accent") == 0) settings.accentColor = color;
    settingsChanged();
}

static void setTitle(JsonDocument& command) {                   // app_command 1
    strlcpy(settings.title, command["text"] | "", sizeof(settings.title));
    settings.titleColor = mtb_Panel_Color32bit_To_Color565(command["color"] | "0xFFFFFF00");
    settingsChanged();
}

static void setBlink(JsonDocument& command) {                   // app_command 2
    settings.blink = command["blink"] | false;
    settingsChanged();
}

static void setBar(JsonDocument& command) {                     // app_command 3
    settings.bar = constrain(command["bar"] | 50, 0, 100);
    settingsChanged();
}

static void setShape(JsonDocument& command) {                   // app_command 4
    settings.shape = constrain(command["shape"] | 0, 0, 1);
    settingsChanged();
}

static void setSize(JsonDocument& command) {                    // app_command 5
    settings.size = constrain(command["size"] | 6, 1, 9);
    settingsChanged();
}

static void showFruit(JsonDocument& command) {                  // app_command 6
    strlcpy(shownFruit, command["fruit"] | "", sizeof(shownFruit));
    exampleDesignMobileUI_App->elementRefresh = true;
}

static void setFruitList(JsonDocument& command) {               // app_command 7
    settings.fruitCount = 0;
    for(JsonVariant fruit : command["fruitList"].as<JsonArray>()){
        const char* name = fruit | "";
        if(!name[0]) continue;
        if(settings.fruitCount >= MAX_FRUIT) break;
        strlcpy(settings.fruit[settings.fruitCount++], name, sizeof(settings.fruit[0]));
    }
    settingsChanged();
}

static void setKey(JsonDocument& command) {                     // app_command 8
    strlcpy(settings.key, command["key"] | "", sizeof(settings.key));
    settingsChanged();
}

static void beep(JsonDocument&) {                               // app_command 9
    mtb_Do_Beep(CLICK_BEEP);
    beeps++;
    exampleDesignMobileUI_App->mtb_App_Set_State("message", String("The app has beeped ") + beeps + (beeps == 1 ? " time." : " times."));
}

//****************************************************************************************
static void draw(bool titleVisible) {
    mtb_Panel_Clear_Screen();
    if(titleVisible){
        Mtb_FixedText_t title((128 - strlen(settings.title) * 6) / 2, 2, Terminal6x8, settings.titleColor);
        title.mtb_Write_String(settings.title);
    }
    if(settings.shape == 0) mtb_Panel_Fill_Circle(14, 28, settings.size, settings.accentColor);
    else mtb_Panel_Fill_Rect(14 - settings.size, 28 - settings.size, 14 + settings.size, 28 + settings.size, settings.accentColor);

    Mtb_FixedText_t fruit(32, 24, Terminal6x8, settings.textColor);
    fruit.mtb_Write_String(shownFruit[0] ? shownFruit : "TAP A FRUIT");

    mtb_Panel_Draw_Rect(3, 46, 124, 56, settings.textColor);
    if(settings.bar > 0) mtb_Panel_Fill_Rect(5, 48, 5 + settings.bar * 117 / 100, 54, settings.accentColor);
}

void exampleDesignMobileUI_Task(void* dApplication){
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;

    // The defaults stay if nothing is saved yet
    settings = {};
    settings.textColor = WHITE;
    settings.accentColor = mtb_Panel_Color565(255, 102, 0);
    settings.titleColor = YELLOW;
    strcpy(settings.title, "HELLO");
    settings.bar = 50;
    settings.size = 6;
    strcpy(settings.fruit[0], "APPLE");
    strcpy(settings.fruit[1], "MANGO");
    settings.fruitCount = 2;
    mtb_Read_Nvs_Struct("exampleUI", &settings, sizeof(settings));
    showSettingsOnPage();

    THIS_APP->mtb_App_Set_Command_Fns(setColor, setTitle, setBlink, setBar, setShape, setSize, showFruit, setFruitList, setKey, beep);
    THIS_APP->mtb_App_Set_EC11_Cb_Fns();
    THIS_APP->mtb_App_Init();

    THIS_APP->elementRefresh = true;
    bool titleVisible = true;
    uint32_t lastBlink = millis();
    while (THIS_APP_IS_ACTIVE == pdTRUE) {
        if(millis() - lastBlink >= 500){
            lastBlink = millis();
            bool visible = !settings.blink || !titleVisible;
            if(visible != titleVisible){
                titleVisible = visible;
                THIS_APP->elementRefresh = true;
            }
        }
        if(THIS_APP->elementRefresh){
            THIS_APP->elementRefresh = false;
            draw(titleVisible);
        }
        delay(50);
    }

    mtb_Delete_This_App(THIS_APP);
}

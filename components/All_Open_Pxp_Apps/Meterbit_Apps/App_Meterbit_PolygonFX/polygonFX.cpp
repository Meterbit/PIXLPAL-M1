#include "mtb_engine.h"
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <WiFiClientSecure.h>
#include "my_secret_keys.h"

#ifndef POLYGON_API_KEY
#define POLYGON_API_KEY
static const char polygon_token[] = "place your Polygon API key here"; // Set yours in my_secret_keys.h
#endif

static const char TAG[] = "PXP_POLYGON_FX";

struct PolygonFX_t {
    char pair[20] = {0};
    char apiToken[100] = {0};
    int16_t updateInterval;
};

EXT_RAM_BSS_ATTR PolygonFX_t polygonFX;

EXT_RAM_BSS_ATTR TaskHandle_t polygonFX_Task_H = NULL;
void polygonFX_App_Task(void *);

// BLE command functions
void setPolygonPair(JsonDocument &);
void setPolygonInterval(JsonDocument &);
void setPolygonAPIKey(JsonDocument &);

EXT_RAM_BSS_ATTR Mtb_Applications_StatusBar *polygonFX_App;
Mtb_Applications* polygonFX_App_GetInstance() {
    if (!polygonFX_App) polygonFX_App = new Mtb_Applications_StatusBar(polygonFX_App_Task, &polygonFX_Task_H, "Polygon FX", {4,3}, 4096);
    return polygonFX_App;
}
MTB_REGISTER_APP(polygonFX_App, 4, 3)

void polygonFX_App_Task(void *dApplication){
    Mtb_Applications *THIS_APP = (Mtb_Applications *)dApplication;
    THIS_APP->mtb_App_Set_EC11_Cb_Fns(buttonDoNothing, mtb_Brightness_Control);
    THIS_APP->mtb_App_Set_Ble_Comm_Fns(setPolygonPair, setPolygonInterval, setPolygonAPIKey);
    THIS_APP->mtb_App_Init();

      polygonFX = (PolygonFX_t){
        "EUR/USD",
        "",
        60
    };
    strncpy(polygonFX.apiToken, polygon_token, sizeof(polygonFX.apiToken) - 1);
    
    mtb_Read_Nvs_Struct("polygonFX", &polygonFX, sizeof(PolygonFX_t));

    JsonDocument doc;
    char apiUrl[256];
    HTTPClient http;
    WiFiClientSecure client;
    client.setInsecure();

    Mtb_CentreText_t pairTxt(63, 16, Terminal6x8, YELLOW);
    Mtb_CentreText_t priceTxt(63, 32, Terminal6x8, CYAN);

    while(THIS_APP_IS_ACTIVE == pdTRUE){
        while ((Mtb_Applications::internetConnectStatus != true) && (THIS_APP_IS_ACTIVE == pdTRUE)) delay(1000);

        const char *delim = "/";
        char from[8] = {0};
        char to[8] = {0};
        char *slash = strchr(polygonFX.pair, '/');
        if(slash){
            size_t len1 = slash - polygonFX.pair;
            strncpy(from, polygonFX.pair, len1);
            strncpy(to, slash + 1, sizeof(to)-1);
        }

        snprintf(apiUrl, sizeof(apiUrl),
                 "https://api.polygon.io/v3/reference/exchange-rates?from=%s&to=%s&apiKey=%s",
                 from, to, polygonFX.apiToken);

        ESP_LOGI(TAG, "Requesting Polygon FX rate: %s\n", polygonFX.pair); // apiUrl holds the API key, so never log it

        http.begin(client, apiUrl);
        int httpCode = http.GET();
        if(httpCode == 200){
            String payload = http.getString();
            ESP_LOGI(TAG, "HTTP GET response: %s\n", payload.c_str());

            DeserializationError err = deserializeJson(doc, payload);
            if(!err){
                float rate = doc["exchange_rate"] | 0.0;
                if(rate > 0.0){
                    pairTxt.mtb_Write_String(String(polygonFX.pair));
                    priceTxt.mtb_Write_String(String(rate, 4));
                }
            }
        } else {
            ESP_LOGI(TAG, "HTTP GET failed: %d\n", httpCode);
        }
        http.end();

        int32_t waitMs = (polygonFX.updateInterval > 0 ? polygonFX.updateInterval * 1000 : 30000);
        for(int32_t t=0; t<waitMs && THIS_APP_IS_ACTIVE; t+=1000) delay(1000);
    }

    mtb_Delete_This_App(THIS_APP);
}


void setPolygonPair(JsonDocument &dCommand){
    const char *pair = dCommand["pair"];
    if(pair){
        strncpy(polygonFX.pair, pair, sizeof(polygonFX.pair)-1);
        mtb_Write_Nvs_Struct("polygonFX", &polygonFX, sizeof(PolygonFX_t));
    }
}

void setPolygonInterval(JsonDocument &dCommand){
    int16_t interval = dCommand["dInterval"];
    if(interval > 0){
        polygonFX.updateInterval = interval;
        mtb_Write_Nvs_Struct("polygonFX", &polygonFX, sizeof(PolygonFX_t));
    }
}

void setPolygonAPIKey(JsonDocument &dCommand){
    String key = dCommand["api_key"];
    strncpy(polygonFX.apiToken, key.c_str(), sizeof(polygonFX.apiToken)-1);
    mtb_Write_Nvs_Struct("polygonFX", &polygonFX, sizeof(PolygonFX_t));
}


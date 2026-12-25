/**
 * @file mtb_web_auth.cpp
 * @brief PIN pairing and the list of paired browsers.
 *
 * Only a SHA-256 hash of each token is stored, so reading the flash does not
 * reveal a working token.
 */
#include "mtb_web_auth.h"
#include <Arduino.h>
#include <string.h>
#include "esp_log.h"
#include "esp_random.h"
#include "mbedtls/sha256.h"
#include "nvs.h"

static const char* TAG = "MTB_WEB_AUTH";
static const char NVS_SPACE[] = "mtb_web";

static const int      MAX_BROWSERS   = 8;       // The oldest one is dropped to make room for a ninth
static const uint32_t PIN_LIFE_MS    = 180000;
static const uint32_t LOCKOUT_MS     = 30000;
static const int      MAX_WRONG_PINS = 5;

struct Paired_Browsers {
    uint8_t next;
    uint8_t hash[MAX_BROWSERS][32];             // All zero when unused
};
static Paired_Browsers browsers;

static portMUX_TYPE pinLock = portMUX_INITIALIZER_UNLOCKED;
static char     pin[7] = "";                    // Empty when no PIN is active
static uint32_t pinStart = 0;
static int      wrongPins = 0;
static uint32_t lockedAt = 0;

static void save() {
    nvs_handle_t nvs;
    if(nvs_open(NVS_SPACE, NVS_READWRITE, &nvs) != ESP_OK) return;
    if(nvs_set_blob(nvs, "browsers", &browsers, sizeof(browsers)) != ESP_OK || nvs_commit(nvs) != ESP_OK) ESP_LOGE(TAG, "Paired browsers could not be saved");
    nvs_close(nvs);
}

void mtb_Web_Auth_Init(void) {
    nvs_handle_t nvs;
    size_t size = sizeof(browsers);
    if(nvs_open(NVS_SPACE, NVS_READONLY, &nvs) != ESP_OK) return;
    if(nvs_get_blob(nvs, "browsers", &browsers, &size) != ESP_OK || size != sizeof(browsers) || browsers.next >= MAX_BROWSERS) memset(&browsers, 0, sizeof(browsers));
    nvs_close(nvs);
}

static void hashToken(const char* token, uint8_t* out) {
    mbedtls_sha256((const unsigned char*)token, MTB_WEB_TOKEN_LEN, out, 0);
}

bool mtb_Web_Auth_Check(const char* token) {
    if(strlen(token) != MTB_WEB_TOKEN_LEN) return false;
    uint8_t hash[32];
    hashToken(token, hash);
    for(int i = 0; i < MAX_BROWSERS; i++) if(memcmp(hash, browsers.hash[i], sizeof(hash)) == 0) return true;
    return false;
}

void mtb_Web_Auth_Forget_All(void) {
    memset(&browsers, 0, sizeof(browsers));
    save();
}

bool mtb_Web_Pair_Start(void) {
    if(lockedAt != 0 && millis() - lockedAt < LOCKOUT_MS) return false;
    lockedAt = 0;
    char current[7];
    if(mtb_Web_Pair_Get_Pin(current)) return true;   // Already on the panel: keep the same PIN

    char fresh[7];
    snprintf(fresh, sizeof(fresh), "%06u", (unsigned)(esp_random() % 1000000));
    portENTER_CRITICAL(&pinLock);
    memcpy(pin, fresh, sizeof(pin));
    pinStart = millis();
    portEXIT_CRITICAL(&pinLock);
    wrongPins = 0;
    return true;
}

static void clearPin() {
    portENTER_CRITICAL(&pinLock);
    pin[0] = 0;
    portEXIT_CRITICAL(&pinLock);
}

bool mtb_Web_Pair_Get_Pin(char* pinOut) {
    portENTER_CRITICAL(&pinLock);
    if(pin[0] && millis() - pinStart > PIN_LIFE_MS) pin[0] = 0;
    memcpy(pinOut, pin, sizeof(pin));
    portEXIT_CRITICAL(&pinLock);
    return pinOut[0] != 0;
}

Mtb_Web_Pair_t mtb_Web_Pair_Finish(const char* entered, char* tokenOut) {
    char current[7];
    if(!mtb_Web_Pair_Get_Pin(current)) return PAIR_NO_PIN;
    if(strcmp(entered, current) != 0){
        if(++wrongPins < MAX_WRONG_PINS) return PAIR_WRONG_PIN;
        clearPin();
        lockedAt = millis();
        return PAIR_NO_PIN;
    }
    clearPin();

    uint8_t random[MTB_WEB_TOKEN_LEN / 2];
    esp_fill_random(random, sizeof(random));
    for(size_t i = 0; i < sizeof(random); i++) snprintf(tokenOut + i * 2, 3, "%02x", random[i]);
    hashToken(tokenOut, browsers.hash[browsers.next]);
    browsers.next = (browsers.next + 1) % MAX_BROWSERS;
    save();
    return PAIR_OK;
}

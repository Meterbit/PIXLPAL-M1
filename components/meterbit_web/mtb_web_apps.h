/**
 * @file mtb_web_apps.h
 * @brief The Apps part of the control page: list, launch, controls and app cycling.
 */
#ifndef MTB_WEB_APPS_H
#define MTB_WEB_APPS_H

#include <ArduinoJson.h>

/** @brief Set up what the other functions need. Call once, before the web server starts. */
void mtb_Web_Apps_Init(void);

/** @brief Add the Apps addresses to the running web server. */
void mtb_Web_Apps_Add_Handlers(void);

/** @brief Start apps and change app cycling when asked. Call repeatedly from the main task. */
void mtb_Web_Apps_Loop(void);

/** @brief true while an app or app cycling is being started or stopped. Leave the panel alone meanwhile. */
bool mtb_Web_Apps_Busy(void);

/** @brief Add which app is running, and the cycling settings, to the state sent to the page. */
void mtb_Web_Apps_Add_State(JsonDocument& doc);

#endif

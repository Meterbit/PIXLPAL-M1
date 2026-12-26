/**
 * @file mtb_web.h
 * @brief Web page for setting up and controlling the PIXLPAL-M1 from a browser.
 *
 * The page is served at http://pixlpal.local on the home network, and at
 * http://4.3.2.1 on the M1's own hotspot. A new browser has to enter a PIN
 * shown on the panel. Browsers on the hotspot don't, because joining it already
 * takes a password that only the panel shows.
 */
#ifndef MTB_WEB_H
#define MTB_WEB_H

/** @brief Start the web server. Call once, after mtb_Wifi_Init(). */
extern void mtb_Web_Init(void);

/**
 * @brief Run the slower jobs: panel screens, delayed saves and restarts.
 * @note  Call repeatedly from the same task as mtb_Wifi_Loop().
 */
extern void mtb_Web_Loop(void);

#endif

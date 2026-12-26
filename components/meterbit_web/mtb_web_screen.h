/**
 * @file mtb_web_screen.h
 * @brief Panel screens for Wi-Fi setup and PIN pairing.
 */
#ifndef MTB_WEB_SCREEN_H
#define MTB_WEB_SCREEN_H

/** @brief Show or remove the setup and PIN screens as needed. Call repeatedly from one task. */
void mtb_Web_Screen_Loop(void);

/** @brief true while a setup or PIN screen has the panel, or is still handing it back. */
bool mtb_Web_Screen_Visible(void);

/** @brief Stop showing a screen that would soon go away by itself, because something else needs the panel. */
void mtb_Web_Screen_Dismiss(void);

#endif

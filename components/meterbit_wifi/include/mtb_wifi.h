/**
 * @file mtb_wifi.h
 * @brief Wi-Fi connection management API for the PIXLPAL-M1.
 *
 * Connects to the saved network and keeps retrying it. When there is no saved
 * network, or it stays out of reach for a minute, the M1 opens its own
 * password-protected hotspot so that a phone or computer can set up Wi-Fi from
 * the web page (see mtb_web.h). Credentials are saved to NVS only after a
 * network has accepted them.
 */
#ifndef meterbit_wifi_manager_H
#define meterbit_wifi_manager_H

#include "Arduino.h"
#include "WiFi.h"

extern struct Wifi_Credentials last_Successful_Wifi; /**< Credentials of the most recently connected network, loaded from NVS on boot. */

/** @brief Progress of the last mtb_Wifi_Join() request. */
enum Mtb_Wifi_Join_t : uint8_t {
    WIFI_JOIN_NONE,         /**< No request since boot. */
    WIFI_JOIN_CONNECTING,   /**< Trying the network. */
    WIFI_JOIN_CONNECTED,    /**< Connected, and the credentials are saved. */
    WIFI_JOIN_BAD_PASSWORD, /**< The network refused the password. */
    WIFI_JOIN_NOT_FOUND,    /**< No network with that name is in range. */
    WIFI_JOIN_FAILED        /**< Any other failure, or a timeout. */
};

/** @brief Start Wi-Fi and load the saved network. mtb_Wifi_Loop() then connects to it. */
extern void mtb_Wifi_Init();

/**
 * @brief Run the connection manager: retries, join requests and the hotspot.
 * @note  Call repeatedly from one task only. app_main does this.
 */
extern void mtb_Wifi_Loop();

/**
 * @brief Ask to join a network. Returns at once; follow it with mtb_Wifi_Join_Status().
 *        If it fails, the M1 goes back to the network it had before.
 * @param ssid  Network name, 1 to 31 characters.
 * @param pass  Password: empty for an open network, otherwise 8 to 63 characters.
 * @return false if the values are not valid or another request is in progress.
 */
extern bool mtb_Wifi_Join(const char* ssid, const char* pass);

extern Mtb_Wifi_Join_t mtb_Wifi_Join_Status();   /**< Result of the last join request. */
extern bool mtb_Wifi_Has_Saved_Network();        /**< true if a network has been saved. */

/** @brief Report that someone is using the page over the hotspot. Pauses retries, which would cut them off. */
extern void mtb_Wifi_Note_Setup_Use();

extern bool mtb_Wifi_Hotspot_Active();           /**< true while the setup hotspot is open. */
extern const char* mtb_Wifi_Hotspot_Name();      /**< Hotspot network name. */
extern const char* mtb_Wifi_Hotspot_Password();  /**< Hotspot password, chosen at random on every boot. */
extern IPAddress mtb_Wifi_Hotspot_IP();          /**< Address of the M1 on its own hotspot. */

#endif

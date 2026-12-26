/**
 * @file mtb_web_auth.h
 * @brief PIN pairing and the list of browsers that are allowed to control the M1.
 */
#ifndef MTB_WEB_AUTH_H
#define MTB_WEB_AUTH_H

#include <stddef.h>

#define MTB_WEB_TOKEN_LEN 32   /**< Characters in a browser's token. */

enum Mtb_Web_Pair_t { PAIR_OK, PAIR_WRONG_PIN, PAIR_NO_PIN };

void mtb_Web_Auth_Init(void);                      /**< Load the paired browsers from NVS. */
bool mtb_Web_Auth_Check(const char* token);        /**< true if the token belongs to a paired browser. */
void mtb_Web_Auth_Forget_All(void);                /**< Unpair every browser. */

/** @brief Create a PIN and show it on the panel. @return false if there were too many wrong tries just now. */
bool mtb_Web_Pair_Start(void);
/** @brief Check a PIN. On PAIR_OK, writes the browser's new token (MTB_WEB_TOKEN_LEN + 1 bytes). */
Mtb_Web_Pair_t mtb_Web_Pair_Finish(const char* pin, char* tokenOut);
/** @brief Copy the PIN to show (7 bytes). @return false if no PIN is active. */
bool mtb_Web_Pair_Get_Pin(char* pinOut);

#endif

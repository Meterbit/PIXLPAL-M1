/**
 * @file mtb_web_http.h
 * @brief Helpers shared by the web API's source files.
 */
#ifndef MTB_WEB_HTTP_H
#define MTB_WEB_HTTP_H

#include <ArduinoJson.h>
#include "esp_http_server.h"

/** @brief true if this browser is paired, or is on the M1's own hotspot. */
bool isAllowed(httpd_req_t* req);

void setCommonHeaders(httpd_req_t* req);
esp_err_t sendJson(httpd_req_t* req, const JsonDocument& doc, const char* status = "200 OK");
esp_err_t sendOk(httpd_req_t* req);
esp_err_t sendError(httpd_req_t* req, const char* status, const char* message);
esp_err_t sendNotAllowed(httpd_req_t* req);

/** @brief Read the JSON body. On failure it has already sent the answer. */
bool readBody(httpd_req_t* req, JsonDocument& doc);

void addHandler(const char* path, httpd_method_t method, esp_err_t (*handler)(httpd_req_t*));

#endif

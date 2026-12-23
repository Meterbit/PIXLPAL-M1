idf_component_register(SRCS "mtb_PosixTZtoLocalTime.cpp" "mtb_buzzer.cpp" "mtb_littleFs.cpp" "mtb_system.cpp" "mtb_nvs.cpp" "mtb_ntp.cpp"
                    INCLUDE_DIRS "include"
                    REQUIRES "nvs_flash" "wpa_supplicant" "lwip" "app_update" "esp_http_server" "esp_http_client" "esp_https_ota" arduino-esp32 ebtn meterbit_wifi meterbit_engine joltwallet__littlefs meterbit_github ArduinoJson-7xx
                    )

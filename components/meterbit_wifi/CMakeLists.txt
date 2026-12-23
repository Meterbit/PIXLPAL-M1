idf_component_register(SRCS "mtb_wifi.cpp"
                    INCLUDE_DIRS "include"
                    REQUIRES meterbit_mqtt arduino-esp32 meterbit_engine "json"
                    )

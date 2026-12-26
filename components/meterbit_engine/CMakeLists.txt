

idf_component_register(
                    SRCS "mtb_app_tools.cpp" "mtb_status_bar_calendar.cpp" "workerWorldFlagsFns.cpp" "mtb_status_bar_clock.cpp" "mtb_engine.cpp"
                    INCLUDE_DIRS "include"
                    REQUIRES driver esp_timer meterbit_usb meterbit_system meterbit_graphics meterbit_mqtt ArduinoJson-7xx meterbit_github PicoMQTT arduino-esp32 ebtn meterbit_wifi meterbit_audio
                    )


# Add the static library file to the component
#target_link_libraries(${COMPONENT_LIB} "${CMAKE_CURRENT_SOURCE_DIR}/libmeterbit_engine.a")
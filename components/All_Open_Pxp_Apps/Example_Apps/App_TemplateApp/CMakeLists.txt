# Every folder in Example_Apps and Meterbit_Apps is built by itself: there is no list to add it to.
# WHOLE_ARCHIVE keeps the app in the firmware although no other code mentions it.
idf_component_register(SRCS "pxp_Template_App.cpp"
                    INCLUDE_DIRS "include"
                    REQUIRES arduino-esp32 meterbit_engine meterbit_system meterbit_graphics ArduinoJson-7xx
                    WHOLE_ARCHIVE)

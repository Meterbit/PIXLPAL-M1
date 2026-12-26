idf_component_register(SRCS "mtb_web.cpp" "mtb_web_apps.cpp" "mtb_web_auth.cpp" "mtb_web_screen.cpp"
                    INCLUDE_DIRS "include"
                    PRIV_INCLUDE_DIRS "."
                    REQUIRES esp_http_server nvs_flash mbedtls arduino-esp32 ArduinoJson-7xx espressif__qrcode
                             meterbit_wifi meterbit_system meterbit_graphics meterbit_engine
                    )

# Compress the page files and build them into the firmware, so the page always matches it.
idf_build_get_property(python PYTHON)
foreach(file index.html timezones.json)
    set(source ${CMAKE_CURRENT_LIST_DIR}/web/${file})
    set(packed ${CMAKE_CURRENT_BINARY_DIR}/${file}.gz)
    set(tool ${CMAKE_CURRENT_LIST_DIR}/tools/gzip_file.py)
    add_custom_command(OUTPUT ${packed} COMMAND ${python} ${tool} ${source} ${packed} DEPENDS ${source} ${tool} VERBATIM)
    target_add_binary_data(${COMPONENT_LIB} ${packed} BINARY DEPENDS ${packed})
endforeach()

# For more information about build system see
# https://docs.espressif.com/projects/esp-idf/en/latest/api-guides/build-system.html
# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

set(EXTRA_COMPONENT_DIRS    ${CMAKE_SOURCE_DIR}/components/All_Open_Pxp_Apps/Meterbit_Apps
                            ${CMAKE_SOURCE_DIR}/components/All_Open_Pxp_Apps/Example_Apps
                            )

# API keys live in my_secret_keys.h, which git ignores. Create it from the template on the first build.
set(MTB_KEYS_DIR ${CMAKE_SOURCE_DIR}/components/meterbit_engine/include)
if(NOT EXISTS ${MTB_KEYS_DIR}/my_secret_keys.h)
    configure_file(${MTB_KEYS_DIR}/my_secret_keys.example.h ${MTB_KEYS_DIR}/my_secret_keys.h COPYONLY)
    message(STATUS "Created my_secret_keys.h from the template. Add your API keys to it.")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
add_compile_definitions(CONFIG_SPIRAM_SUPPORT=1)
add_compile_definitions(NANOSVG_IMPLEMENTATION=1)
add_compile_definitions(ARDUINO_ARCH_ESP32=1)
add_compile_definitions(NANOSVGRAST_IMPLEMENTATION=1)
add_compile_options(-DDISABLE_SMTP=0)
add_compile_definitions(CORE_DEBUG_LEVEL=1)
add_definitions(
-DARDUINO_USB_MODE
-DARDUINO_USB_CDC_ON_BOOT
)
# add_compile_definitions(CONFIG_BLUEDROID_ENABLED=1)
project(PIXLPAL-M1)

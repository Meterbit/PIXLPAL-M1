idf_component_register( SRCS "main.cpp" 
                        INCLUDE_DIRS "." 
                        REQUIRES meterbit_system ebtn meterbit_audio meterbit_wifi meterbit_web meterbit_graphics "nvs_flash"
                        )

                         littlefs_create_partition_image(spiffs sysLitFs FLASH_IN_PROJECT)
                         # userLitFs starts out empty, and git does not keep empty folders
                         file(MAKE_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/userLitFs)
                         littlefs_create_partition_image(userDat userLitFs)

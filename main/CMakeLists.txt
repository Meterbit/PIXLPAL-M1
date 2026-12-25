idf_component_register( SRCS "main.cpp" 
                        INCLUDE_DIRS "." 
                        REQUIRES meterbit_system ebtn meterbit_audio meterbit_wifi meterbit_web meterbit_graphics "nvs_flash"

                        App_TemplateApp
                        App_Example_Write_Text
                        App_Example_Draw_Shapes
                        App_Example_Draw_Local_Image
                        App_Example_Encoder_N_Beep
                        App_Example_Draw_Online_Image
                        App_Example_NVS_Storage
                        )

                         littlefs_create_partition_image(spiffs sysLitFs FLASH_IN_PROJECT)
                         # userLitFs starts out empty, and git does not keep empty folders
                         file(MAKE_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}/userLitFs)
                         littlefs_create_partition_image(userDat userLitFs)

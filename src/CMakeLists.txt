add_library(app OBJECT)

target_sources(app PRIVATE 
    main.cpp
    init.cpp
    core_log.cpp
    driver_protocols.cpp
    driver_st7789.cpp
    driver_int.cpp
    driver_display.cpp
    driver_display_main_ui.cpp
    driver_display_home_ui.cpp
    driver_display_auto_ui.cpp
    driver_display_manu_ui.cpp
    driver_display_rcp_ui.cpp
    driver_display_sets_ui.cpp
    driver_display_bind_ui.cpp
    driver_display_estop_ui.cpp
    driver_joystick.cpp
    driver_motor.cpp
    driver_switch.cpp
    driver_flash.cpp
    ${LVGL_SOURCES}
)

target_include_directories(app PRIVATE
    ${PROJECT_SOURCE_DIR}/vendor/
    ${PROJECT_SOURCE_DIR}/vendor/FreeRTOS/include/
    ${PROJECT_SOURCE_DIR}/vendor/FreeRTOS/portable/GCC/ARM_CM4F/
    ${CMAKE_CURRENT_SOURCE_DIR}/
)

include_directories(SYSTEM 
    ${PROJECT_SOURCE_DIR}/vendor/lvgl
    ${PROJECT_SOURCE_DIR}  
)
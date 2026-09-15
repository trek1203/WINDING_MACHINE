cmake_minimum_required(VERSION 3.13)

project(Display C CXX ASM)

if (NOT CMAKE_BUILD_TYPE )
    message(WARNING "Build type not specified.")
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS 1)

# The MCU architecture specs
set(arch_flags 
    -mcpu=cortex-m4
    -mfpu=fpv4-sp-d16
    -mfloat-abi=hard
    -mthumb
    -mabi=aapcs
)

# Compiler and Linker options
set(common_flags
    $<$<C_COMPILER_ID:GNU>:--specs=nosys.specs>
    $<$<C_COMPILER_ID:GNU>:--specs=nano.specs>
)

# Compiler options
set(compile_flags
    -Wall -Wextra
    -Wshadow
    -Wdouble-promotion
    -Wformat=2 
    -Wformat-truncation
    -Wformat-signedness
    -Wundef
    -Wconversion
    -Werror
    $<$<COMPILE_LANGUAGE:CXX>:-Weffc++>
    -ffunction-sections 
    -fdata-sections 
    -fstack-usage 
    -fno-strict-aliasing 
    -fno-builtin 
    -ffast-math
    -fno-common
    -fstack-usage -Wstack-usage=256
    $<$<COMPILE_LANGUAGE:C>:-std=gnu11>
    $<$<COMPILE_LANGUAGE:CXX>:-std=c++17>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-rtti>
    $<$<COMPILE_LANGUAGE:CXX>:-fno-exceptions>
)

# Linker Options
set(link_flags
    -Wl,--gc-sections -static
    -T ${CMAKE_CURRENT_LIST_DIR}/vendor/STM32F411CEUX.ld
    -flto
    -Wl,--start-group -lc -lm -lstdc++ -lsupc++ -Wl,--end-group
    -Wl,--print-memory-usage
    -Xlinker -Map=output.map 
)

# Add folder-wise  options, will be passed to added subdirectories
add_compile_options(
    ${arch_flags}
    ${common_flags}
    ${compile_flags}
)

add_definitions(
    -DSTM32F411xE
)

include_directories(
    ${PROJECT_SOURCE_DIR}/src/
    ${PROJECT_SOURCE_DIR}/vendor/
    ${PROJECT_SOURCE_DIR}/vendor/FreeRTOS/include/
    ${PROJECT_SOURCE_DIR}/vendor/FreeRTOS/portable/GCC/ARM_CM4F/
)

#===========================================#
#---          LVGL v9.5.0                ---#
#############################################
set(LV_CONF_DIR "${PROJECT_SOURCE_DIR}/src" CACHE INTERNAL "")
set(LVGL_BUILD_EXAMPLES OFF CACHE INTERNAL "")
set(LVGL_BUILD_DEMOS OFF CACHE INTERNAL "")
set(LV_CONF_BUILD_DISABLE_EXAMPLES ON CACHE INTERNAL "")
set(LV_CONF_BUILD_DISABLE_DEMOS ON CACHE INTERNAL "")
add_subdirectory("vendor/lvgl")
if(TARGET lvgl)
    target_include_directories(lvgl BEFORE PUBLIC "${PROJECT_SOURCE_DIR}")
    target_compile_options(lvgl PRIVATE 
        "-Wno-error" 
        "-Wno-conversion" 
        "-Wno-sign-conversion"
        "-Wno-stack-usage"
        "-Wno-unused-parameter"
        "-Wno-format-nonliteral"
    )
endif()
#===========================================#

# include after options have been defined
add_subdirectory("vendor/FreeRTOS/")
add_subdirectory("src/")
add_subdirectory("vendor/")

# add the executable
# all code comes from libraries -> need to have a dummy empty file
add_executable(firmware.elf dummy.c)

target_include_directories(firmware.elf PRIVATE
    ${PROJECT_SOURCE_DIR}/src/
)


target_link_libraries(firmware.elf
    app
    vendor
    FreeRTOS
    lvgl
)

target_link_options(firmware.elf PRIVATE 
    ${arch_flags} 
    ${common_flags}
    ${link_flags}
)

add_custom_command(TARGET firmware.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} -O binary firmware.elf firmware.bin
    COMMAND ${CMAKE_OBJCOPY} -O ihex firmware.elf firmware.hex
    COMMENT "Generating binary and hex files"
)



set(CMAKE_TOOLCHAIN_FILE ${CMAKE_CURRENT_LIST_DIR}/arm-gcc-toolchain.cmake)
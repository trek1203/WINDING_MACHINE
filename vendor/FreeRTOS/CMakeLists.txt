add_library(FreeRTOS OBJECT)

target_sources(FreeRTOS PRIVATE 
    croutine.c
    list.c
    tasks.c
    event_groups.c
    queue.c 
    timers.c
    ${CMAKE_CURRENT_LIST_DIR}/portable/GCC/ARM_CM4F/port.c
    ${CMAKE_CURRENT_LIST_DIR}/portable/MemMang/heap_4.c
)

target_include_directories(FreeRTOS PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/include/
    ${CMAKE_CURRENT_LIST_DIR}/portable/GCC/ARM_CM4F/
    ${PROJECT_SOURCE_DIR}/src/
    ${PROJECT_SOURCE_DIR}/vendor/
) 

target_compile_options(FreeRTOS PRIVATE
    $<$<COMPILE_LANGUAGE:C>:-std=gnu11>
    $<$<COMPILE_LANGUAGE:C>:-Wno-old-style-declaration>
    $<$<COMPILE_LANGUAGE:C>:-Wno-unused-parameter>
    $<$<COMPILE_LANGUAGE:C>:-Wno-conversion>
    $<$<COMPILE_LANGUAGE:C>:-Wno-sign-conversion>
    $<$<COMPILE_LANGUAGE:C>:-Wno-cast-qual>
    $<$<COMPILE_LANGUAGE:C>:-Wno-strict-prototypes>
)
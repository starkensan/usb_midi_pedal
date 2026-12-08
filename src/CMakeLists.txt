add_executable(usb_midi_pedal
    main.c
    board/input_i2c.c
    board/peripherals.c
    board/settings_flash.c
    lib/rtos_wrapper/event_flags.c
    lib/rtos_wrapper/mailbox.c
    lib/rtos_wrapper/mutex.c
    lib/rtos_wrapper/semaphore.c
    lib/rtos_wrapper/delay.c
    lib/rtos_wrapper/timer.c
    lib/rtos_wrapper/rtos_task.c
    lib/rtos_wrapper/rtos_hooks.c
    lib/state_machine/state_machine.c
    lib/input/footswitch_debounce.c
    lib/input/rotary_encoder_input.c
    lib/graphics/framebuffer.c
    lib/graphics/canvas.c
    lib/logging/log_level.c
    lib/logging/logging.c
    drivers/log_output/log_output.c
    drivers/flash_storage/flash_storage.c
    drivers/rgb_led/rgb_led.c
    drivers/rotary_encoder/rotary_encoder.c
    drivers/debug_uart/debug_uart.c
    drivers/usb_cdc/usb_cdc.c
    drivers/usb_midi/usb_midi.c
    drivers/usb_midi/usb_midi_descriptors.c
    app/app_controller/app_controller.c
    app/app_controller/settings_manager.c
    app/app_controller/settings_ui.c
    app/settings_storage/settings_storage.c
    lib/preset/preset.c
    lib/preset/preset_record.c
    app/runtime/runtime.c
    app/ui/ui.c
    app/ui/ui_renderer.c
    app/tasks/encoder_task.c
    app/tasks/footswitch_task.c
    app/tasks/ui_task.c
    app/tasks/usb_midi_task.c
)

if(PICO_BOARD STREQUAL "waveshare_rp2040_zero")
    target_compile_definitions(usb_midi_pedal PRIVATE BOARD_PI_PEDAL)
    target_sources(usb_midi_pedal PRIVATE
        drivers/display/ssd1306.c
        drivers/expression/mcp3421.c
        drivers/footswitch/pi_pedal_footswitch.c
    )
    target_link_libraries(usb_midi_pedal PRIVATE hardware_clocks hardware_pio)
    pico_generate_pio_header(usb_midi_pedal
        ${CMAKE_CURRENT_LIST_DIR}/drivers/rgb_led/ws2812.pio
    )
else()
    target_sources(usb_midi_pedal PRIVATE
        drivers/din_midi/din_midi.c
        drivers/display/sh1106.c
        drivers/expression/ads1015.c
        drivers/footswitch/footswitch.c
    )
endif()

pico_add_linker_script_override_path(usb_midi_pedal
    ${CMAKE_CURRENT_LIST_DIR}/board/linker
    FILES section_extra_post_platform_end.incl
)

target_include_directories(usb_midi_pedal PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
    ${CMAKE_CURRENT_LIST_DIR}/drivers/debug_uart
    ${CMAKE_CURRENT_LIST_DIR}/drivers/din_midi
    ${CMAKE_CURRENT_LIST_DIR}/drivers/display
    ${CMAKE_CURRENT_LIST_DIR}/drivers/expression
    ${CMAKE_CURRENT_LIST_DIR}/drivers/flash_storage
    ${CMAKE_CURRENT_LIST_DIR}/drivers/footswitch
    ${CMAKE_CURRENT_LIST_DIR}/drivers/log_output
    ${CMAKE_CURRENT_LIST_DIR}/drivers/usb_cdc
    ${CMAKE_CURRENT_LIST_DIR}/drivers/usb_midi
    ${CMAKE_CURRENT_LIST_DIR}/app/tasks
    ${CMAKE_CURRENT_LIST_DIR}/lib/logging
)

target_link_libraries(usb_midi_pedal PRIVATE
    pico_stdlib
    pico_flash
    pico_unique_id
    FreeRTOS-Kernel-Static
    tinyusb_device
    hardware_flash
    hardware_i2c
    hardware_uart
)

# FreeRTOS links pico_multicore on RP2040, but this firmware never starts core 1.
target_compile_definitions(usb_midi_pedal PRIVATE PICO_FLASH_ASSUME_CORE1_SAFE=1)

target_include_directories(usb_midi_pedal PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/inc
    ${PROJECT_SOURCE_DIR}/config
)

target_compile_options(usb_midi_pedal PRIVATE
    -Wall
    -Wextra
)

if(LOG_OUTPUT STREQUAL "USB_CDC")
    target_compile_definitions(usb_midi_pedal PRIVATE LOG_CONFIG_OUTPUT_USB_CDC)
else()
    target_compile_definitions(usb_midi_pedal PRIVATE LOG_CONFIG_OUTPUT_UART)
endif()

pico_enable_stdio_usb(usb_midi_pedal 0)
pico_enable_stdio_uart(usb_midi_pedal 0)

if(LOG_LEVEL STREQUAL "ERROR")
    target_compile_definitions(usb_midi_pedal PRIVATE LOG_CONFIG_MIN_LEVEL=LOG_LEVEL_ERROR)
elseif(LOG_LEVEL STREQUAL "WARN")
    target_compile_definitions(usb_midi_pedal PRIVATE LOG_CONFIG_MIN_LEVEL=LOG_LEVEL_WARN)
elseif(LOG_LEVEL STREQUAL "INFO")
    target_compile_definitions(usb_midi_pedal PRIVATE LOG_CONFIG_MIN_LEVEL=LOG_LEVEL_INFO)
else()
    target_compile_definitions(usb_midi_pedal PRIVATE LOG_CONFIG_MIN_LEVEL=LOG_LEVEL_DEBUG)
endif()

pico_add_extra_outputs(usb_midi_pedal)

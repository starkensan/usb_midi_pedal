find_package(Ruby 3.0 REQUIRED)

add_subdirectory(${PROJECT_SOURCE_DIR}/external/Unity
    ${CMAKE_CURRENT_BINARY_DIR}/unity)

set(CMOCK_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/generated)
set(CMOCK_GPIO_HEADER ${CMAKE_CURRENT_SOURCE_DIR}/mocks/hardware/gpio.h)
set(CMOCK_GPIO_SOURCE ${CMOCK_OUTPUT_DIRECTORY}/Mockgpio.c)
set(CMOCK_GPIO_INCLUDE ${CMOCK_OUTPUT_DIRECTORY}/Mockgpio.h)

add_custom_command(
    OUTPUT ${CMOCK_GPIO_SOURCE} ${CMOCK_GPIO_INCLUDE}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMOCK_OUTPUT_DIRECTORY}
    COMMAND ${Ruby_EXECUTABLE} ${PROJECT_SOURCE_DIR}/external/CMock/lib/cmock.rb
        ${CMOCK_GPIO_HEADER}
        --mock_path=${CMOCK_OUTPUT_DIRECTORY}
    DEPENDS ${CMOCK_GPIO_HEADER} ${PROJECT_SOURCE_DIR}/external/CMock/lib/cmock.rb
    VERBATIM
)

add_executable(rgb_led_test
    drivers/rgb_led_test.c
    ${PROJECT_SOURCE_DIR}/src/drivers/rgb_led/rgb_led.c
    ${PROJECT_SOURCE_DIR}/external/CMock/src/cmock.c
    ${CMOCK_GPIO_SOURCE}
    ${CMOCK_GPIO_INCLUDE}
)

target_include_directories(rgb_led_test PRIVATE
    ${CMOCK_OUTPUT_DIRECTORY}
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks/hardware
    ${PROJECT_SOURCE_DIR}/external/CMock/src
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(rgb_led_test PRIVATE unity::framework)
target_compile_options(rgb_led_test PRIVATE -Wall -Wextra -Werror)

add_test(NAME rgb_led_test COMMAND rgb_led_test)

add_executable(usb_midi_test
    drivers/usb_midi_test.c
    ${PROJECT_SOURCE_DIR}/src/drivers/usb_midi/usb_midi.c
    ${PROJECT_SOURCE_DIR}/src/lib/rtos_wrapper/mutex.c
)
target_include_directories(usb_midi_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/src/inc
)
target_link_libraries(usb_midi_test PRIVATE unity::framework)
target_compile_options(usb_midi_test PRIVATE -Wall -Wextra -Werror)

add_test(NAME usb_midi_test COMMAND usb_midi_test)

add_executable(din_midi_test
    drivers/din_midi_test.c
    ${PROJECT_SOURCE_DIR}/src/drivers/din_midi/din_midi.c
)
target_include_directories(din_midi_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(din_midi_test PRIVATE unity::framework)
target_compile_options(din_midi_test PRIVATE -Wall -Wextra -Werror)

add_test(NAME din_midi_test COMMAND din_midi_test)

add_executable(ads1015_test
    drivers/ads1015_test.c
    ${PROJECT_SOURCE_DIR}/src/drivers/expression/ads1015.c
)
target_include_directories(ads1015_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/src/inc
)
target_link_libraries(ads1015_test PRIVATE unity::framework)
target_compile_options(ads1015_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME ads1015_test COMMAND ads1015_test)

add_executable(sh1106_test
    drivers/sh1106_test.c
    ${PROJECT_SOURCE_DIR}/src/drivers/display/sh1106.c
)
target_include_directories(sh1106_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(sh1106_test PRIVATE unity::framework)
target_compile_options(sh1106_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME sh1106_test COMMAND sh1106_test)

add_executable(ssd1306_test
    drivers/ssd1306_test.c
    ${PROJECT_SOURCE_DIR}/src/drivers/display/ssd1306.c
)
target_include_directories(ssd1306_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(ssd1306_test PRIVATE unity::framework)
target_compile_options(ssd1306_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME ssd1306_test COMMAND ssd1306_test)

add_executable(usb_cdc_test
    drivers/usb_cdc_test.c
    ${PROJECT_SOURCE_DIR}/src/drivers/usb_cdc/usb_cdc.c
)
target_include_directories(usb_cdc_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src
)
target_compile_definitions(usb_cdc_test PRIVATE LOG_CONFIG_OUTPUT_USB_CDC)
target_link_libraries(usb_cdc_test PRIVATE unity::framework)
target_compile_options(usb_cdc_test PRIVATE -Wall -Wextra -Werror)

add_test(NAME usb_cdc_test COMMAND usb_cdc_test)

add_executable(test_log_level
    test_log_level.c
    ${PROJECT_SOURCE_DIR}/src/lib/logging/log_level.c
)

target_include_directories(test_log_level PRIVATE
    ${PROJECT_SOURCE_DIR}/src/lib/logging
)
target_link_libraries(test_log_level PRIVATE unity::framework)
target_compile_options(test_log_level PRIVATE -Wall -Wextra)

add_test(NAME test_log_level COMMAND test_log_level)

add_executable(rtos_wrapper_test
    rtos_wrapper/rtos_wrapper_test.c
    ${PROJECT_SOURCE_DIR}/src/lib/rtos_wrapper/delay.c
    ${PROJECT_SOURCE_DIR}/src/lib/rtos_wrapper/event_flags.c
    ${PROJECT_SOURCE_DIR}/src/lib/rtos_wrapper/mailbox.c
    ${PROJECT_SOURCE_DIR}/src/lib/rtos_wrapper/mutex.c
    ${PROJECT_SOURCE_DIR}/src/lib/rtos_wrapper/semaphore.c
    ${PROJECT_SOURCE_DIR}/src/lib/rtos_wrapper/rtos_task.c
    ${PROJECT_SOURCE_DIR}/src/lib/rtos_wrapper/timer.c
)
target_include_directories(rtos_wrapper_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/src/inc
)
target_link_libraries(rtos_wrapper_test PRIVATE unity::framework)
target_compile_options(rtos_wrapper_test PRIVATE -Wall -Wextra -Werror)

add_test(NAME rtos_wrapper_test COMMAND rtos_wrapper_test)

add_executable(state_machine_test
    state_machine/state_machine_test.c
    ${PROJECT_SOURCE_DIR}/src/lib/state_machine/state_machine.c
)
target_include_directories(state_machine_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/src/inc
)
target_link_libraries(state_machine_test PRIVATE unity::framework)
target_compile_options(state_machine_test PRIVATE -Wall -Wextra -Werror)

add_test(NAME state_machine_test COMMAND state_machine_test)

add_executable(rotary_encoder_test
    drivers/rotary_encoder_test.c
    ${PROJECT_SOURCE_DIR}/src/drivers/rotary_encoder/rotary_encoder.c
    ${PROJECT_SOURCE_DIR}/src/lib/input/rotary_encoder_input.c
)
target_include_directories(rotary_encoder_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src
)
target_link_libraries(rotary_encoder_test PRIVATE unity::framework)
target_compile_options(rotary_encoder_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME rotary_encoder_test COMMAND rotary_encoder_test)

set(graphics_sources
    ${PROJECT_SOURCE_DIR}/src/lib/graphics/framebuffer.c
    ${PROJECT_SOURCE_DIR}/src/lib/graphics/canvas.c
)

add_executable(graphics_test lib/graphics_test.c ${graphics_sources})
set(ui_sources ${graphics_sources}
    ${PROJECT_SOURCE_DIR}/src/app/ui/ui.c
    ${PROJECT_SOURCE_DIR}/src/app/ui/ui_renderer.c
)
add_executable(ui_test app/ui_test.c ${ui_sources})
add_executable(ui_task_test app/ui_task_test.c ${ui_sources}
    ${PROJECT_SOURCE_DIR}/src/app/tasks/ui_task.c
)
add_executable(encoder_task_test
    app/encoder_task_test.c
    ${PROJECT_SOURCE_DIR}/src/app/tasks/encoder_task.c
    ${PROJECT_SOURCE_DIR}/src/drivers/rotary_encoder/rotary_encoder.c
    ${PROJECT_SOURCE_DIR}/src/lib/input/rotary_encoder_input.c
)
add_executable(runtime_test app/runtime_test.c)
add_executable(footswitch_task_test app/footswitch_task_test.c
    ${PROJECT_SOURCE_DIR}/src/app/tasks/footswitch_task.c
    ${PROJECT_SOURCE_DIR}/src/lib/input/footswitch_debounce.c
)
target_include_directories(ui_task_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src/inc
)
target_include_directories(encoder_task_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src/inc
)
target_include_directories(runtime_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src/inc
)
target_include_directories(footswitch_task_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src/inc
)

foreach(test_target IN ITEMS graphics_test ui_test ui_task_test encoder_task_test runtime_test footswitch_task_test)
    target_include_directories(${test_target} PRIVATE ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(${test_target} PRIVATE unity::framework)
    target_compile_options(${test_target} PRIVATE -Wall -Wextra -Werror)
    add_test(NAME ${test_target} COMMAND ${test_target})
endforeach()

add_test(NAME ui_task_without_controller_test COMMAND ui_task_test offline)
add_test(NAME ui_task_command_queue_full_test COMMAND ui_task_test full)

add_executable(pi_pedal_input_test
    drivers/pi_pedal_input_test.c
    ${PROJECT_SOURCE_DIR}/src/drivers/expression/mcp3421.c
    ${PROJECT_SOURCE_DIR}/src/drivers/footswitch/pi_pedal_footswitch.c
)
target_include_directories(pi_pedal_input_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/src/inc
)
target_link_libraries(pi_pedal_input_test PRIVATE unity::framework)
target_compile_options(pi_pedal_input_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME pi_pedal_input_test COMMAND pi_pedal_input_test)

add_executable(app_controller_test
    app/app_controller_test.c
    ${PROJECT_SOURCE_DIR}/src/app/app_controller/app_controller.c
    ${PROJECT_SOURCE_DIR}/src/app/app_controller/settings_manager.c
    ${PROJECT_SOURCE_DIR}/src/app/app_controller/settings_ui.c
    ${PROJECT_SOURCE_DIR}/src/lib/preset/preset.c
    ${PROJECT_SOURCE_DIR}/src/lib/state_machine/state_machine.c
)
target_include_directories(app_controller_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/mocks
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/src/inc
)
target_link_libraries(app_controller_test PRIVATE unity::framework)
target_compile_options(app_controller_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME app_controller_test COMMAND app_controller_test)

add_executable(settings_manager_test
    app/settings_manager_test.c
    ${PROJECT_SOURCE_DIR}/src/app/app_controller/settings_manager.c
    ${PROJECT_SOURCE_DIR}/src/lib/preset/preset.c
)
target_include_directories(settings_manager_test PRIVATE
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/src/inc
)
target_link_libraries(settings_manager_test PRIVATE unity::framework)
target_compile_options(settings_manager_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME settings_manager_test COMMAND settings_manager_test)

add_executable(footswitch_debounce_test
    input/footswitch_debounce_test.c
    ${PROJECT_SOURCE_DIR}/src/lib/input/footswitch_debounce.c
)
target_include_directories(footswitch_debounce_test PRIVATE ${PROJECT_SOURCE_DIR}/src)
target_link_libraries(footswitch_debounce_test PRIVATE unity::framework)
target_compile_options(footswitch_debounce_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME footswitch_debounce_test COMMAND footswitch_debounce_test)

add_executable(settings_storage_test
    app/settings_storage_test.c
    ${PROJECT_SOURCE_DIR}/src/app/settings_storage/settings_storage.c
    ${PROJECT_SOURCE_DIR}/src/lib/preset/preset.c
    ${PROJECT_SOURCE_DIR}/src/lib/preset/preset_record.c
)
target_include_directories(settings_storage_test PRIVATE
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/src/inc
)
target_link_libraries(settings_storage_test PRIVATE unity::framework)
target_compile_options(settings_storage_test PRIVATE -Wall -Wextra -Werror)
add_test(NAME settings_storage_test COMMAND settings_storage_test)

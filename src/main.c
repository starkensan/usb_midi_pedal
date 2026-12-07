#include <stdbool.h>

#include "app/app_controller/app_controller.h"
#include "app/settings_storage/settings_storage.h"
#include "app/tasks/encoder_task.h"
#include "app/tasks/footswitch_task.h"
#include "app/tasks/ui_task.h"
#include "app/tasks/usb_midi_task.h"
#include "board/board_config.h"
#include "board/input_i2c.h"
#include "board/settings_flash.h"
#include "drivers/display/sh1106.h"
#include "drivers/footswitch/mcp23017_footswitch.h"
#include "drivers/rgb_led/rgb_led.h"
#include "drivers/usb_cdc/usb_cdc.h"
#include "drivers/usb_midi/usb_midi.h"
#include "lib/logging/logging.h"
#include "lib/rtos_wrapper/rtos_task.h"
#include "lib/rtos_wrapper/delay.h"
#include "pico/stdlib.h"

enum {
    HEARTBEAT_TASK_STACK_WORDS = 256,
    HEARTBEAT_PERIOD_MS = 500,
};

static rtos_task_t heartbeat_task_state;
static rtos_stack_word_t heartbeat_task_stack[HEARTBEAT_TASK_STACK_WORDS];
static flash_storage_t settings_flash;
static settings_storage_t settings_storage;


static void heartbeat_task(void *parameters)
{
    (void)parameters;

    rgb_led_init();
    rgb_led_set_color(RGB_LED_COLOR_GREEN);

    for (;;) {
        rgb_led_toggle();
        (void)rtos_delay_ms(HEARTBEAT_PERIOD_MS);
    }
}

int main(void)
{
    if (!board_input_i2c_init()) {
        return 1;
    }

    if (!usb_midi_init()) {
        return 1;
    }

#if defined(LOG_CONFIG_OUTPUT_USB_CDC)
    if (!usb_cdc_init()) {
        return 1;
    }
#else
    stdio_init_all();
#endif

    logging_init();
    LOG_INFO("USB MIDI Pedal starting");

    const bool footswitch_ready = mcp23017_footswitch_driver.init() == ERROR_CODE_OK;
    if (!footswitch_ready) {
        LOG_WARN("MCP23017 footswitch initialization failed");
    }

    if (rtos_task_init(&heartbeat_task_state) != ERROR_CODE_OK) {
        return 1;
    }
    if (rtos_task_create(&heartbeat_task_state,
                         heartbeat_task,
                         "heartbeat",
                         heartbeat_task_stack,
                         HEARTBEAT_TASK_STACK_WORDS,
                         NULL,
                         RTOS_TASK_PRIORITY_LOW)
        != ERROR_CODE_OK) {
        return 1;
    }

    const bool usb_midi_task_started = usb_midi_task_start();
    if (!usb_midi_task_started) {
        return 1;
    }

    settings_storage_t *storage = NULL;
    if (board_settings_flash_init(&settings_flash)
        && settings_storage_init(&settings_storage, &settings_flash) == ERROR_CODE_OK) {
        storage = &settings_storage;
    } else {
        LOG_WARN("Settings flash unavailable");
    }

    if (app_controller_start(storage) != ERROR_CODE_OK) {
        LOG_ERROR("App Controller start failed");
        return 1;
    }

    if (!ui_task_start(&sh1106_driver, app_controller_post_ui_command)) {
        LOG_WARN("OLED UI task unavailable");
    } else if (!encoder_task_start(app_controller_post_encoder_event)) {
        LOG_WARN("Rotary encoder task unavailable");
    }

    if (footswitch_ready && footswitch_task_start() != ERROR_CODE_OK) {
        LOG_ERROR("Footswitch task start failed");
        return 1;
    }

    (void)rtos_scheduler_start();

    for (;;) {
        tight_loop_contents();
    }
}

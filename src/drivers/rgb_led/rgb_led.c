#include "rgb_led.h"

#include <stdbool.h>

#include "board/board_config.h"
#include "hardware/gpio.h"

#if defined(BOARD_PI_PEDAL)
#include "hardware/clocks.h"
#include "pico/time.h"
#include "ws2812.pio.h"
#endif

static rgb_led_color_t current_color = RGB_LED_COLOR_OFF;
static bool is_on;

#if defined(BOARD_PI_PEDAL)

static PIO led_pio;
static uint led_sm;

static void rgb_led_apply(void)
{
    if (led_pio == NULL) {
        return;
    }

    const rgb_led_color_t color = is_on ? current_color : RGB_LED_COLOR_OFF;
    const uint32_t brightness = 32u;
    const uint32_t green = (color & RGB_LED_COLOR_GREEN) ? brightness : 0u;
    const uint32_t red = (color & RGB_LED_COLOR_RED) ? brightness : 0u;
    const uint32_t blue = (color & RGB_LED_COLOR_BLUE) ? brightness : 0u;

    /* WS2812 takes 24 bits in GRB order, starting at the most significant bit. */
    pio_sm_put_blocking(led_pio, led_sm, (green << 24) | (red << 16) | (blue << 8));
    /* One pixel takes 30 us; then keep the line low to latch the color. */
    busy_wait_us_32(350u);
}

void rgb_led_init(void)
{
    uint offset;
    if (led_pio == NULL) {
        if (!pio_claim_free_sm_and_add_program(&ws2812_program, &led_pio, &led_sm, &offset)) {
            return;
        }

        pio_gpio_init(led_pio, BOARD_WS2812_PIN);
        pio_sm_set_consecutive_pindirs(led_pio, led_sm, BOARD_WS2812_PIN, 1u, true);
        pio_sm_config config = ws2812_program_get_default_config(offset);
        sm_config_set_sideset_pins(&config, BOARD_WS2812_PIN);
        sm_config_set_out_shift(&config, false, true, 24u);
        sm_config_set_clkdiv(&config, (float)clock_get_hz(clk_sys) / 8000000.0f);
        pio_sm_init(led_pio, led_sm, offset, &config);
        pio_sm_set_enabled(led_pio, led_sm, true);
    }

    current_color = RGB_LED_COLOR_OFF;
    is_on = false;
    rgb_led_apply();
}

#else

static void rgb_led_write_channel(uint pin, bool enabled)
{
    gpio_put(pin, BOARD_RGB_LED_IS_ACTIVE_LOW ? !enabled : enabled);
}

static void rgb_led_apply(void)
{
    rgb_led_write_channel(
        BOARD_RGB_LED_RED_PIN,
        is_on && ((current_color & RGB_LED_COLOR_RED) != 0U));
    rgb_led_write_channel(
        BOARD_RGB_LED_GREEN_PIN,
        is_on && ((current_color & RGB_LED_COLOR_GREEN) != 0U));
    rgb_led_write_channel(
        BOARD_RGB_LED_BLUE_PIN,
        is_on && ((current_color & RGB_LED_COLOR_BLUE) != 0U));
}

void rgb_led_init(void)
{
    const uint pins[] = {
        BOARD_RGB_LED_RED_PIN,
        BOARD_RGB_LED_GREEN_PIN,
        BOARD_RGB_LED_BLUE_PIN,
    };

    current_color = RGB_LED_COLOR_OFF;
    is_on = false;

    for (uint index = 0; index < 3U; ++index) {
        gpio_init(pins[index]);
        gpio_put(pins[index], true);
        gpio_set_dir(pins[index], GPIO_OUT);
    }
}

#endif /* BOARD_PI_PEDAL */

void rgb_led_set_color(rgb_led_color_t color)
{
    current_color = color & RGB_LED_COLOR_WHITE;
    rgb_led_apply();
}

void rgb_led_on(void)
{
    is_on = true;
    rgb_led_apply();
}

void rgb_led_off(void)
{
    is_on = false;
    rgb_led_apply();
}

void rgb_led_toggle(void)
{
    is_on = !is_on;
    rgb_led_apply();
}

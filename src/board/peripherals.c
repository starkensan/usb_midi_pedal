#include "peripherals.h"

#if defined(BOARD_PI_PEDAL)
#include "drivers/display/ssd1306.h"
#include "drivers/expression/mcp3421.h"
#include "drivers/footswitch/pi_pedal_footswitch.h"

const display_driver_t *const board_display = &ssd1306_driver;
const expression_driver_t *const board_expression = &pi_pedal_mcp3421_driver;
const footswitch_driver_t *const board_footswitch = &pi_pedal_footswitch_driver;
#else
#include "drivers/display/sh1106.h"
#include "drivers/expression/ads1015.h"
#include "drivers/footswitch/mcp23017_footswitch.h"

const display_driver_t *const board_display = &sh1106_driver;
const expression_driver_t *const board_expression = &tiny2040_ads1015_driver;
const footswitch_driver_t *const board_footswitch = &mcp23017_footswitch_driver;
#endif

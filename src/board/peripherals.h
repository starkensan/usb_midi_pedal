#ifndef BOARD_PERIPHERALS_H
#define BOARD_PERIPHERALS_H

#include "drivers/display/display.h"
#include "drivers/expression/expression.h"
#include "drivers/footswitch/footswitch.h"

extern const display_driver_t *const board_display;
extern const expression_driver_t *const board_expression;
extern const footswitch_driver_t *const board_footswitch;

#endif

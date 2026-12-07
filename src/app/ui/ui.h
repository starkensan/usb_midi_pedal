#ifndef APP_UI_UI_H
#define APP_UI_UI_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    UI_SCREEN_STACK_CAPACITY = 6,
    UI_MENU_VISIBLE_ROWS = 5,
    UI_PRESET_COUNT = 10,
    UI_FOOTSWITCH_COUNT = 6,
};

typedef enum {
    UI_SCREEN_HOME,
    UI_SCREEN_PRESET,
    UI_SCREEN_MENU,
    UI_SCREEN_EDITOR,
    UI_SCREEN_CONFIRM,
} ui_screen_id_t;

typedef enum {
    UI_MENU_SETTINGS,
    UI_MENU_PRESET,
    UI_MENU_DEVICE,
    UI_MENU_FOOTSWITCH_SELECT,
    UI_MENU_FOOTSWITCH,
    UI_MENU_EXPRESSION,
} ui_menu_id_t;

typedef enum {
    UI_PARAMETER_SETTINGS_PRESET,
    UI_PARAMETER_INITIAL_PC,
    UI_PARAMETER_SWITCH_MODE,
    UI_PARAMETER_SWITCH_PC,
    UI_PARAMETER_SWITCH_CC,
    UI_PARAMETER_SWITCH_ON_VALUE,
    UI_PARAMETER_SWITCH_OFF_VALUE,
    UI_PARAMETER_EXPRESSION_CC,
    UI_PARAMETER_EXPRESSION_MIN,
    UI_PARAMETER_EXPRESSION_MAX,
    UI_PARAMETER_EXPRESSION_CALIBRATION,
    UI_PARAMETER_MIDI_CHANNEL,
    UI_PARAMETER_MIDI_OUTPUT,
} ui_parameter_id_t;

typedef enum {
    UI_SWITCH_PC,
    UI_SWITCH_PC_NEXT,
    UI_SWITCH_PC_PREVIOUS,
    UI_SWITCH_CC_TOGGLE,
    UI_SWITCH_CC_MOMENTARY,
} ui_switch_mode_t;

typedef enum {
    UI_OUTPUT_USB,
    UI_OUTPUT_DIN,
    UI_OUTPUT_BOTH,
} ui_midi_output_t;

typedef enum {
    UI_EDIT_LOADING,
    UI_EDIT_VALUE,
    UI_EDIT_CALIBRATE_MIN,
    UI_EDIT_CALIBRATE_MAX,
} ui_edit_mode_t;

typedef enum {
    UI_CONFIRM_SAVE,
    UI_CONFIRM_DISCARD,
    UI_CONFIRM_FACTORY_RESET,
} ui_confirmation_t;

typedef struct {
    ui_parameter_id_t parameter;
    /* 1-based for switch parameters, zero for device, preset and expression parameters. */
    uint8_t footswitch;
} ui_parameter_ref_t;

typedef struct {
    ui_screen_id_t id;
    union {
        uint8_t preset;
        struct {
            ui_menu_id_t id;
            uint8_t footswitch;
            uint8_t cursor;
            uint8_t scroll;
        } menu;
        struct {
            ui_parameter_ref_t target;
            ui_edit_mode_t mode;
            /* Holds the draft value, or the sampled minimum during calibration. */
            int32_t value;
            int32_t minimum;
            int32_t maximum;
        } editor;
        ui_confirmation_t confirmation;
    } view;
} ui_screen_t;

typedef struct {
    ui_screen_t entries[UI_SCREEN_STACK_CAPACITY];
    size_t depth;
} ui_screen_stack_t;

void ui_stack_init(ui_screen_stack_t *stack);
bool ui_stack_push(ui_screen_stack_t *stack, const ui_screen_t *screen);
bool ui_stack_pop(ui_screen_stack_t *stack);
bool ui_stack_replace(ui_screen_stack_t *stack, const ui_screen_t *screen);
bool ui_stack_home(ui_screen_stack_t *stack);
const ui_screen_t *ui_stack_current(const ui_screen_stack_t *stack);

typedef struct {
    bool available;
    uint8_t preset;
    /* Selectable preset numbers run from 1 through preset_count. */
    uint8_t preset_count;
    uint8_t program;
    bool expression_available;
    uint8_t expression;
    /* Low six bits correspond to footswitches 1 through 6. */
    uint8_t toggle_mask;
    uint8_t momentary_mask;
    uint8_t active_mask;
    bool midi_error;
} ui_status_t;

typedef enum {
    UI_EVENT_ROTATE,
    UI_EVENT_SHORT_PRESS,
    UI_EVENT_LONG_PRESS,
    UI_EVENT_REPLY,
    UI_EVENT_REDRAW,
} ui_event_kind_t;

typedef struct {
    ui_event_kind_t kind;
    union {
        int16_t steps;
        struct {
            uint32_t request_id;
            bool success;
            bool delivery_failed;
            /* Successful BEGIN_EDIT supplies an inclusive range and starting value. */
            int32_t value;
            int32_t minimum;
            int32_t maximum;
        } reply;
    } data;
} ui_event_t;

typedef enum {
    UI_COMMAND_NONE,
    UI_COMMAND_ENTER_SETTINGS,
    UI_COMMAND_APPLY_PRESET,
    UI_COMMAND_BEGIN_EDIT,
    UI_COMMAND_COMMIT_EDIT,
    UI_COMMAND_CANCEL_EDIT,
    UI_COMMAND_CAPTURE_CALIBRATION_MIN,
    UI_COMMAND_CAPTURE_CALIBRATION_MAX,
    UI_COMMAND_SAVE_SETTINGS,
    UI_COMMAND_DISCARD_SETTINGS,
    UI_COMMAND_FACTORY_RESET,
} ui_command_kind_t;

typedef struct {
    ui_command_kind_t kind;
    uint32_t request_id;
    union {
        uint8_t preset;
        struct {
            ui_parameter_ref_t target;
            /* Value to commit, or previously sampled minimum when capturing maximum. */
            int32_t value;
        } parameter;
    } data;
} ui_command_t;

typedef struct {
    ui_screen_stack_t navigation;
    ui_status_t status;
    uint32_t last_request_id;
    ui_command_kind_t pending_command;
    bool rejected;
    bool dirty;
} ui_t;

void ui_init(ui_t *ui);
/* Produces at most one command. The caller supplies an output for all events. */
void ui_handle_event(ui_t *ui, const ui_event_t *event, ui_command_t *command);
void ui_set_status(ui_t *ui, const ui_status_t *status);
bool ui_needs_redraw(const ui_t *ui);
void ui_mark_drawn(ui_t *ui);

#endif

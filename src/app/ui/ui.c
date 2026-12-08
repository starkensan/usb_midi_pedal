#include "ui.h"

#include "ui_internal.h"

#define ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))
#define SUBMENU(text, id, footswitch) { UI_MENU_ITEM_SUBMENU, text, { .menu = {id, footswitch} } }
#define PARAMETER(id) { UI_MENU_ITEM_PARAMETER, NULL, { .parameter = id } }
#define CONFIRMATION(id) { UI_MENU_ITEM_CONFIRMATION, NULL, { .confirmation = id } }
#define BACK { .kind = UI_MENU_ITEM_BACK }
#define MENU(text, rows) {text, rows, ARRAY_COUNT(rows)}

static const ui_menu_item_t settings_items[] = {
    SUBMENU("Preset settings", UI_MENU_PRESET, 0),
    SUBMENU("Device settings", UI_MENU_DEVICE, 0),
    CONFIRMATION(UI_CONFIRM_SAVE),
    CONFIRMATION(UI_CONFIRM_DISCARD),
    CONFIRMATION(UI_CONFIRM_FACTORY_RESET),
    BACK,
};

static const ui_menu_item_t preset_items[] = {
    PARAMETER(UI_PARAMETER_SETTINGS_PRESET),
    PARAMETER(UI_PARAMETER_INITIAL_PC),
    SUBMENU("Footswitches", UI_MENU_FOOTSWITCH_SELECT, 0),
    SUBMENU("Expression", UI_MENU_EXPRESSION, 0),
    BACK,
};

static const ui_menu_item_t device_items[] = {
    PARAMETER(UI_PARAMETER_MIDI_CHANNEL),
    PARAMETER(UI_PARAMETER_MIDI_OUTPUT),
    BACK,
};

static const ui_menu_item_t switch_select_items[] = {
    SUBMENU("Footswitch 1", UI_MENU_FOOTSWITCH, 1),
    SUBMENU("Footswitch 2", UI_MENU_FOOTSWITCH, 2),
    SUBMENU("Footswitch 3", UI_MENU_FOOTSWITCH, 3),
    SUBMENU("Footswitch 4", UI_MENU_FOOTSWITCH, 4),
    SUBMENU("Footswitch 5", UI_MENU_FOOTSWITCH, 5),
    SUBMENU("Footswitch 6", UI_MENU_FOOTSWITCH, 6),
    BACK,
};

static const ui_menu_item_t switch_items[] = {
    PARAMETER(UI_PARAMETER_SWITCH_MODE),
    PARAMETER(UI_PARAMETER_SWITCH_PC),
    PARAMETER(UI_PARAMETER_SWITCH_CC),
    PARAMETER(UI_PARAMETER_SWITCH_ON_VALUE),
    PARAMETER(UI_PARAMETER_SWITCH_OFF_VALUE),
    BACK,
};

static const ui_menu_item_t expression_items[] = {
    PARAMETER(UI_PARAMETER_EXPRESSION_CC),
    PARAMETER(UI_PARAMETER_EXPRESSION_MIN),
    PARAMETER(UI_PARAMETER_EXPRESSION_MAX),
    PARAMETER(UI_PARAMETER_EXPRESSION_CALIBRATION),
    BACK,
};

static const ui_menu_t menus[] = {
    [UI_MENU_SETTINGS] = MENU("Settings", settings_items),
    [UI_MENU_PRESET] = MENU("Preset settings", preset_items),
    [UI_MENU_DEVICE] = MENU("Device settings", device_items),
    [UI_MENU_FOOTSWITCH_SELECT] = MENU("Footswitches", switch_select_items),
    [UI_MENU_FOOTSWITCH] = MENU("Footswitch", switch_items),
    [UI_MENU_EXPRESSION] = MENU("Expression", expression_items),
};

static const char *const parameter_labels[] = {
    [UI_PARAMETER_SETTINGS_PRESET] = "Select preset",
    [UI_PARAMETER_INITIAL_PC] = "Initial PC",
    [UI_PARAMETER_SWITCH_MODE] = "Switch mode",
    [UI_PARAMETER_SWITCH_PC] = "PC number",
    [UI_PARAMETER_SWITCH_CC] = "CC number",
    [UI_PARAMETER_SWITCH_ON_VALUE] = "On / press value",
    [UI_PARAMETER_SWITCH_OFF_VALUE] = "Off / release value",
    [UI_PARAMETER_EXPRESSION_CC] = "CC number",
    [UI_PARAMETER_EXPRESSION_MIN] = "MIDI minimum",
    [UI_PARAMETER_EXPRESSION_MAX] = "MIDI maximum",
    [UI_PARAMETER_EXPRESSION_CALIBRATION] = "Calibrate EXP",
    [UI_PARAMETER_MIDI_CHANNEL] = "MIDI channel",
    [UI_PARAMETER_MIDI_OUTPUT] = "MIDI output",
};

static const char *const confirmation_labels[] = {
    [UI_CONFIRM_SAVE] = "Save and exit",
    [UI_CONFIRM_DISCARD] = "Discard changes",
    [UI_CONFIRM_FACTORY_RESET] = "Factory reset",
};

static const ui_command_kind_t confirmation_commands[] = {
    [UI_CONFIRM_SAVE] = UI_COMMAND_SAVE_SETTINGS,
    [UI_CONFIRM_DISCARD] = UI_COMMAND_DISCARD_SETTINGS,
    [UI_CONFIRM_FACTORY_RESET] = UI_COMMAND_FACTORY_RESET,
};

const ui_menu_t *ui_menu_definition(ui_menu_id_t menu)
{
    return (unsigned)menu < ARRAY_COUNT(menus) ? &menus[menu] : NULL;
}

const char *ui_parameter_label(ui_parameter_id_t parameter)
{
    return (unsigned)parameter < ARRAY_COUNT(parameter_labels) ? parameter_labels[parameter] : "";
}

const char *ui_confirmation_label(ui_confirmation_t confirmation)
{
    return (unsigned)confirmation < ARRAY_COUNT(confirmation_labels)
        ? confirmation_labels[confirmation] : "";
}

const char *ui_menu_item_label(const ui_menu_item_t *item)
{
    switch (item->kind) {
    case UI_MENU_ITEM_SUBMENU:
        return item->label;
    case UI_MENU_ITEM_PARAMETER:
        return ui_parameter_label(item->target.parameter);
    case UI_MENU_ITEM_CONFIRMATION:
        return ui_confirmation_label(item->target.confirmation);
    case UI_MENU_ITEM_BACK:
        return "Back";
    }
    return "";
}

void ui_stack_init(ui_screen_stack_t *stack)
{
    if (stack != NULL) {
        *stack = (ui_screen_stack_t){.entries = {{.id = UI_SCREEN_HOME}}, .depth = 1};
    }
}

const ui_screen_t *ui_stack_current(const ui_screen_stack_t *stack)
{
    if (stack == NULL || stack->depth == 0 || stack->depth > UI_SCREEN_STACK_CAPACITY) {
        return NULL;
    }
    return &stack->entries[stack->depth - 1];
}

static bool screen_id_valid(const ui_screen_t *screen)
{
    return screen != NULL && (unsigned)screen->id <= UI_SCREEN_CONFIRM;
}

bool ui_stack_push(ui_screen_stack_t *stack, const ui_screen_t *screen)
{
    if (ui_stack_current(stack) == NULL || stack->depth == UI_SCREEN_STACK_CAPACITY ||
        !screen_id_valid(screen)) {
        return false;
    }
    stack->entries[stack->depth] = *screen;
    ++stack->depth;
    return true;
}

bool ui_stack_pop(ui_screen_stack_t *stack)
{
    if (ui_stack_current(stack) == NULL || stack->depth == 1) {
        return false;
    }
    --stack->depth;
    return true;
}

bool ui_stack_replace(ui_screen_stack_t *stack, const ui_screen_t *screen)
{
    if (ui_stack_current(stack) == NULL || !screen_id_valid(screen)) {
        return false;
    }
    stack->entries[stack->depth - 1] = *screen;
    return true;
}

bool ui_stack_home(ui_screen_stack_t *stack)
{
    if (ui_stack_current(stack) == NULL || stack->depth == 1) {
        return false;
    }
    stack->depth = 1;
    return true;
}

void ui_init(ui_t *ui)
{
    if (ui != NULL) {
        *ui = (ui_t){.dirty = true};
        ui_stack_init(&ui->navigation);
    }
}

static uint8_t selectable_preset_count(const ui_status_t *status)
{
    if (!status->available) {
        return 0U;
    }
    return status->preset_count > UI_PRESET_COUNT ? UI_PRESET_COUNT : status->preset_count;
}

static bool visible_status_changed(const ui_screen_t *screen, const ui_status_t *old,
                                   const ui_status_t *status)
{
    if (screen == NULL || (screen->id != UI_SCREEN_HOME && screen->id != UI_SCREEN_PRESET)) {
        return false;
    }
    if (old->available != status->available) {
        return true;
    }
    if (!status->available) {
        return false;
    }
    if (old->preset != status->preset) {
        return true;
    }
    const bool expression_changed = old->expression_available != status->expression_available ||
        (status->expression_available && old->expression != status->expression);
    return screen->id == UI_SCREEN_HOME &&
        (old->program != status->program || expression_changed ||
         old->toggle_mask != status->toggle_mask || old->momentary_mask != status->momentary_mask ||
         old->active_mask != status->active_mask || old->midi_error != status->midi_error);
}

void ui_set_status(ui_t *ui, const ui_status_t *status)
{
    if (ui == NULL || status == NULL) {
        return;
    }
    const ui_screen_t *screen = ui_stack_current(&ui->navigation);
    const bool changed = visible_status_changed(screen, &ui->status, status);
    ui->status = *status;
    if (changed) {
        ui->dirty = true;
    }
    if (screen != NULL && screen->id == UI_SCREEN_PRESET) {
        const uint8_t count = selectable_preset_count(status);
        if (count <= 1U || screen->view.preset > count) {
            (void)ui_stack_pop(&ui->navigation);
            ui->dirty = true;
        }
    }
}

bool ui_needs_redraw(const ui_t *ui)
{
    return ui != NULL && ui->dirty;
}

void ui_mark_drawn(ui_t *ui)
{
    if (ui != NULL) {
        ui->dirty = false;
    }
}

static void view_changed(ui_t *ui)
{
    ui->rejected = false;
    ui->dirty = true;
}

static void begin_request(ui_t *ui, ui_command_t *command, ui_command_kind_t kind)
{
    ++ui->last_request_id;
    if (ui->last_request_id == 0) {
        ++ui->last_request_id;
    }
    ui->pending_command = kind;
    *command = (ui_command_t){.kind = kind, .request_id = ui->last_request_id};
    view_changed(ui);
}

static void begin_parameter_request(ui_t *ui, ui_command_t *command, ui_command_kind_t kind,
                                    ui_parameter_ref_t target, int32_t value)
{
    begin_request(ui, command, kind);
    command->data.parameter.target = target;
    command->data.parameter.value = value;
}

static bool open_screen(ui_t *ui, const ui_screen_t *screen)
{
    if (!ui_stack_push(&ui->navigation, screen)) {
        ui->rejected = true;
        ui->dirty = true;
        return false;
    }
    view_changed(ui);
    return true;
}

static void return_to_parent(ui_t *ui)
{
    if (ui_stack_pop(&ui->navigation)) {
        view_changed(ui);
    }
}

static int32_t clamp(int64_t value, int32_t minimum, int32_t maximum)
{
    if (value < minimum) {
        return minimum;
    }
    if (value > maximum) {
        return maximum;
    }
    return (int32_t)value;
}

static uint8_t rotate_preset(uint8_t current, int16_t steps, uint8_t count)
{
    const int32_t index = ((int32_t)current - 1 + steps) % count;
    return (uint8_t)((index < 0 ? index + count : index) + 1);
}

static void handle_home_event(ui_t *ui, ui_screen_t *screen, const ui_event_t *event,
                              ui_command_t *command)
{
    if (event->kind == UI_EVENT_LONG_PRESS) {
        begin_request(ui, command, UI_COMMAND_ENTER_SETTINGS);
    } else if (screen->id == UI_SCREEN_PRESET && event->kind == UI_EVENT_SHORT_PRESS) {
        begin_request(ui, command, UI_COMMAND_APPLY_PRESET);
        command->data.preset = screen->view.preset;
    } else if (event->kind == UI_EVENT_ROTATE && ui->status.available) {
        const uint8_t count = selectable_preset_count(&ui->status);
        const uint8_t current = screen->id == UI_SCREEN_PRESET
            ? screen->view.preset : ui->status.preset;
        if (count <= 1U || current == 0U || current > count) {
            return;
        }
        const uint8_t next = rotate_preset(current, event->data.steps, count);
        if (next != current) {
            if (screen->id == UI_SCREEN_HOME) {
                (void)open_screen(ui, &(ui_screen_t){.id = UI_SCREEN_PRESET, .view.preset = next});
            } else {
                screen->view.preset = next;
                view_changed(ui);
            }
        }
    }
}

static void move_menu_cursor(ui_t *ui, ui_screen_t *screen, size_t count, int16_t steps)
{
    const uint8_t cursor = (uint8_t)clamp((int32_t)screen->view.menu.cursor - steps, 0,
                                         (int32_t)count - 1);
    if (screen->view.menu.cursor == cursor) {
        return;
    }
    screen->view.menu.cursor = cursor;
    if (cursor < screen->view.menu.scroll) {
        screen->view.menu.scroll = cursor;
    } else if (cursor >= screen->view.menu.scroll + UI_MENU_VISIBLE_ROWS) {
        screen->view.menu.scroll = (uint8_t)(cursor - UI_MENU_VISIBLE_ROWS + 1);
    }
    view_changed(ui);
}

static void select_menu_item(ui_t *ui, const ui_screen_t *screen, const ui_menu_item_t *item,
                             ui_command_t *command)
{
    switch (item->kind) {
    case UI_MENU_ITEM_SUBMENU:
        (void)open_screen(ui, &(ui_screen_t){
            .id = UI_SCREEN_MENU,
            .view.menu = {.id = item->target.menu.id, .footswitch = item->target.menu.footswitch},
        });
        break;
    case UI_MENU_ITEM_PARAMETER: {
        const ui_parameter_ref_t target = {
            .parameter = item->target.parameter, .footswitch = screen->view.menu.footswitch,
        };
        if (open_screen(ui, &(ui_screen_t){
                .id = UI_SCREEN_EDITOR, .view.editor = {.target = target, .mode = UI_EDIT_LOADING},
            })) {
            begin_parameter_request(ui, command, UI_COMMAND_BEGIN_EDIT, target, 0);
        }
        break;
    }
    case UI_MENU_ITEM_CONFIRMATION:
        (void)open_screen(ui, &(ui_screen_t){
            .id = UI_SCREEN_CONFIRM, .view.confirmation = item->target.confirmation,
        });
        break;
    case UI_MENU_ITEM_BACK:
        if (screen->view.menu.id == UI_MENU_SETTINGS) {
            (void)open_screen(ui, &(ui_screen_t){
                .id = UI_SCREEN_CONFIRM, .view.confirmation = UI_CONFIRM_DISCARD,
            });
        } else {
            return_to_parent(ui);
        }
        break;
    }
}

static void handle_menu_event(ui_t *ui, ui_screen_t *screen, const ui_event_t *event,
                              ui_command_t *command)
{
    const ui_menu_t *menu = ui_menu_definition(screen->view.menu.id);
    if (menu == NULL) {
        return;
    }
    switch (event->kind) {
    case UI_EVENT_ROTATE:
        move_menu_cursor(ui, screen, menu->count, event->data.steps);
        break;
    case UI_EVENT_SHORT_PRESS:
        if (screen->view.menu.cursor < menu->count) {
            select_menu_item(ui, screen, &menu->items[screen->view.menu.cursor], command);
        }
        break;
    default:
        break;
    }
}

static void handle_editor_event(ui_t *ui, ui_screen_t *screen, const ui_event_t *event,
                                ui_command_t *command)
{
    const ui_parameter_ref_t target = screen->view.editor.target;
    if (event->kind == UI_EVENT_LONG_PRESS) {
        begin_parameter_request(ui, command, UI_COMMAND_CANCEL_EDIT, target, 0);
    } else if (event->kind == UI_EVENT_SHORT_PRESS) {
        static const ui_command_kind_t edit_commands[] = {
            [UI_EDIT_LOADING] = UI_COMMAND_NONE,
            [UI_EDIT_VALUE] = UI_COMMAND_COMMIT_EDIT,
            [UI_EDIT_CALIBRATE_MIN] = UI_COMMAND_CAPTURE_CALIBRATION_MIN,
            [UI_EDIT_CALIBRATE_MAX] = UI_COMMAND_CAPTURE_CALIBRATION_MAX,
        };
        const unsigned mode = (unsigned)screen->view.editor.mode;
        if (mode < ARRAY_COUNT(edit_commands) && edit_commands[mode] != UI_COMMAND_NONE) {
            const ui_command_kind_t kind = edit_commands[mode];
            begin_parameter_request(ui, command, kind, target, screen->view.editor.value);
        }
    } else if (event->kind == UI_EVENT_ROTATE && screen->view.editor.mode == UI_EDIT_VALUE) {
        const int32_t value = clamp((int64_t)screen->view.editor.value + event->data.steps,
                                     screen->view.editor.minimum, screen->view.editor.maximum);
        if (value != screen->view.editor.value) {
            screen->view.editor.value = value;
            view_changed(ui);
        }
    }
}

static bool load_editor_value(ui_screen_t *screen, const ui_event_t *event)
{
    if (screen->view.editor.target.parameter == UI_PARAMETER_EXPRESSION_CALIBRATION) {
        screen->view.editor.mode = UI_EDIT_CALIBRATE_MIN;
        return true;
    }
    const int32_t value = event->data.reply.value;
    const int32_t minimum = event->data.reply.minimum;
    const int32_t maximum = event->data.reply.maximum;
    if (value < minimum || value > maximum) {
        return false;
    }
    screen->view.editor.mode = UI_EDIT_VALUE;
    screen->view.editor.value = value;
    screen->view.editor.minimum = minimum;
    screen->view.editor.maximum = maximum;
    return true;
}

static void handle_reply(ui_t *ui, ui_screen_t *screen, const ui_event_t *event)
{
    if (ui->pending_command == UI_COMMAND_NONE || event->data.reply.request_id != ui->last_request_id) {
        return;
    }
    const ui_command_kind_t kind = ui->pending_command;
    ui->pending_command = UI_COMMAND_NONE;
    view_changed(ui);
    if (!event->data.reply.success) {
        if (kind == UI_COMMAND_BEGIN_EDIT ||
            (!event->data.reply.delivery_failed &&
             (kind == UI_COMMAND_SAVE_SETTINGS || kind == UI_COMMAND_FACTORY_RESET))) {
            return_to_parent(ui);
        }
        ui->rejected = true;
        return;
    }

    switch (kind) {
    case UI_COMMAND_ENTER_SETTINGS:
        (void)ui_stack_home(&ui->navigation);
        (void)open_screen(ui, &(ui_screen_t){.id = UI_SCREEN_MENU, .view.menu.id = UI_MENU_SETTINGS});
        break;
    case UI_COMMAND_APPLY_PRESET:
    case UI_COMMAND_SAVE_SETTINGS:
    case UI_COMMAND_DISCARD_SETTINGS:
    case UI_COMMAND_FACTORY_RESET:
        (void)ui_stack_home(&ui->navigation);
        break;
    case UI_COMMAND_BEGIN_EDIT:
        ui->rejected = !load_editor_value(screen, event);
        break;
    case UI_COMMAND_CAPTURE_CALIBRATION_MIN:
        screen->view.editor.value = event->data.reply.value;
        screen->view.editor.mode = UI_EDIT_CALIBRATE_MAX;
        break;
    case UI_COMMAND_COMMIT_EDIT:
    case UI_COMMAND_CANCEL_EDIT:
    case UI_COMMAND_CAPTURE_CALIBRATION_MAX:
        return_to_parent(ui);
        break;
    case UI_COMMAND_NONE:
        break;
    }
}

void ui_handle_event(ui_t *ui, const ui_event_t *event, ui_command_t *command)
{
    if (command == NULL) {
        return;
    }
    *command = (ui_command_t){.kind = UI_COMMAND_NONE};
    if (ui == NULL || event == NULL || ui_stack_current(&ui->navigation) == NULL) {
        return;
    }

    ui_screen_t *screen = &ui->navigation.entries[ui->navigation.depth - 1];
    if (event->kind == UI_EVENT_REDRAW) {
        ui->dirty = true;
    } else if (event->kind == UI_EVENT_REPLY) {
        handle_reply(ui, screen, event);
    } else if (ui->pending_command == UI_COMMAND_NONE) {
        switch (screen->id) {
        case UI_SCREEN_HOME:
        case UI_SCREEN_PRESET:
            handle_home_event(ui, screen, event, command);
            break;
        case UI_SCREEN_MENU:
            handle_menu_event(ui, screen, event, command);
            break;
        case UI_SCREEN_EDITOR:
            handle_editor_event(ui, screen, event, command);
            break;
        case UI_SCREEN_CONFIRM:
            if (event->kind == UI_EVENT_LONG_PRESS) {
                return_to_parent(ui);
            } else if (event->kind == UI_EVENT_SHORT_PRESS &&
                       (unsigned)screen->view.confirmation < ARRAY_COUNT(confirmation_commands)) {
                begin_request(ui, command, confirmation_commands[screen->view.confirmation]);
            }
            break;
        }
    }
}

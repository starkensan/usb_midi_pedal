#include "ui_renderer.h"

#include "ui_internal.h"

enum {
    CONTENT_TOP = 11,
    FOOTER_Y = 57,
    MENU_ROW_HEIGHT = 9,
    EXPRESSION_BAR_X = 49,
    EXPRESSION_BAR_WIDTH = FRAMEBUFFER_WIDTH - EXPRESSION_BAR_X,
    EXPRESSION_BAR_HEIGHT = 8,
    MIDI_VALUE_MAX = 127,
};

static void draw_number(canvas_t *canvas, int x, int y, int32_t value, bool on)
{
    char digits[12];
    char *start = &digits[sizeof(digits) - 1];
    *start = '\0';
    uint32_t remaining = value < 0 ? (uint32_t)(-(int64_t)value) : (uint32_t)value;
    do {
        *--start = (char)('0' + remaining % 10);
        remaining /= 10;
    } while (remaining != 0);
    if (value < 0) {
        *--start = '-';
    }
    canvas_text(canvas, x, y, start, on);
}

static void draw_header(canvas_t *canvas, const char *title)
{
    canvas_text(canvas, 0, 0, title, true);
    canvas_line(canvas, 0, 8, FRAMEBUFFER_WIDTH - 1, 8, true);
}

static void draw_footer(canvas_t *canvas, const ui_t *ui, const char *hint)
{
    if (ui->pending_command != UI_COMMAND_NONE) {
        hint = "Working...";
    } else if (ui->rejected) {
        hint = "Request failed";
    }
    if (hint != NULL) {
        canvas_text(canvas, 0, FOOTER_Y, hint, true);
    }
}

static void draw_switches(canvas_t *canvas, const ui_status_t *status)
{
    for (unsigned index = 0; index < UI_FOOTSWITCH_COUNT; ++index) {
        const uint8_t bit = (uint8_t)(1u << index);
        const bool toggle = (status->toggle_mask & bit) != 0;
        const bool momentary = (status->momentary_mask & bit) != 0;
        const int x = 2 + 21 * (int)index;
        const bool active = (toggle || momentary) && (status->active_mask & bit) != 0;
        if (active) {
            canvas_fill_rect(canvas, x, 24, 19, 11, true);
        } else {
            canvas_rect(canvas, x, 24, 19, 11, true);
        }
        canvas_char(canvas, x + 3, 26, (char)('1' + index), !active);
        canvas_char(canvas, x + 11, 26, toggle ? 'T' : momentary ? 'M' : '-', !active);
    }
}

static void draw_home(canvas_t *canvas, const ui_t *ui)
{
    draw_header(canvas, "USB MIDI Pedal");
    if (!ui->status.available) {
        canvas_text(canvas, 0, 24, "Waiting for runtime", true);
        draw_footer(canvas, ui, NULL);
        return;
    }

    canvas_text(canvas, 0, CONTENT_TOP, "PC", true);
    draw_number(canvas, 18, CONTENT_TOP, ui->status.program, true);
    canvas_text(canvas, 64, CONTENT_TOP, "Preset", true);
    draw_number(canvas, 106, CONTENT_TOP, ui->status.preset, true);
    draw_switches(canvas, &ui->status);

    canvas_text(canvas, 0, 43, "EXP", true);
    canvas_rect(canvas, EXPRESSION_BAR_X, 43, EXPRESSION_BAR_WIDTH, EXPRESSION_BAR_HEIGHT, true);
    if (ui->status.expression_available) {
        const uint8_t value = ui->status.expression > MIDI_VALUE_MAX
            ? MIDI_VALUE_MAX : ui->status.expression;
        draw_number(canvas, 24, 43, value, true);
        const int fill = (value * (EXPRESSION_BAR_WIDTH - 2)) / MIDI_VALUE_MAX;
        canvas_fill_rect(canvas, EXPRESSION_BAR_X + 1, 44, fill, EXPRESSION_BAR_HEIGHT - 2, true);
    } else {
        canvas_text(canvas, 24, 43, "--", true);
    }
    draw_footer(canvas, ui, ui->status.midi_error ? "MIDI send error" : "Hold: settings");
}

static void draw_preset(canvas_t *canvas, const ui_t *ui, const ui_screen_t *screen)
{
    draw_header(canvas, "Select preset");
    canvas_text(canvas, 0, 20, "Preset", true);
    draw_number(canvas, 43, 20, screen->view.preset, true);
    if (ui->status.available) {
        canvas_text(canvas, 0, 33, "Current", true);
        draw_number(canvas, 49, 33, ui->status.preset, true);
    }
    draw_footer(canvas, ui, "Press: apply");
}

static void draw_menu(canvas_t *canvas, const ui_t *ui, const ui_screen_t *screen)
{
    const ui_menu_t *menu = ui_menu_definition(screen->view.menu.id);
    if (menu == NULL) {
        return;
    }
    draw_header(canvas, menu->title);
    if (screen->view.menu.id == UI_MENU_FOOTSWITCH) {
        draw_number(canvas, 66, 0, screen->view.menu.footswitch, true);
    }

    const size_t first = screen->view.menu.scroll;
    for (size_t index = first; index < menu->count && index < first + UI_MENU_VISIBLE_ROWS; ++index) {
        const int y = CONTENT_TOP + (int)(index - first) * MENU_ROW_HEIGHT;
        const bool selected = index == screen->view.menu.cursor;
        if (selected) {
            canvas_fill_rect(canvas, 0, y - 1, 119, MENU_ROW_HEIGHT, true);
        }
        canvas_text(canvas, 2, y, ui_menu_item_label(&menu->items[index]), !selected);
    }
    if (first > 0) {
        canvas_char(canvas, 122, CONTENT_TOP, '^', true);
    }
    if (first + UI_MENU_VISIBLE_ROWS < menu->count) {
        canvas_char(canvas, 122, CONTENT_TOP + (UI_MENU_VISIBLE_ROWS - 1) * MENU_ROW_HEIGHT, 'v', true);
    }
    draw_footer(canvas, ui, screen->view.menu.id == UI_MENU_SETTINGS ? "Hold: discard" : "Hold: back");
}

static const char *parameter_value_label(ui_parameter_id_t parameter, int32_t value)
{
    static const char *const switch_modes[] = {
        [UI_SWITCH_PC] = "Program Change",
        [UI_SWITCH_PC_NEXT] = "PC next",
        [UI_SWITCH_PC_PREVIOUS] = "PC previous",
        [UI_SWITCH_CC_TOGGLE] = "CC toggle",
        [UI_SWITCH_CC_MOMENTARY] = "CC momentary",
    };
    static const char *const outputs[] = {
        [UI_OUTPUT_USB] = "USB",
        [UI_OUTPUT_DIN] = "DIN",
        [UI_OUTPUT_BOTH] = "USB + DIN",
    };
    if (parameter == UI_PARAMETER_SWITCH_MODE && (uint32_t)value < sizeof(switch_modes) / sizeof(*switch_modes)) {
        return switch_modes[value];
    }
    if (parameter == UI_PARAMETER_MIDI_OUTPUT && (uint32_t)value < sizeof(outputs) / sizeof(*outputs)) {
        return outputs[value];
    }
    return NULL;
}

static void draw_editor(canvas_t *canvas, const ui_t *ui, const ui_screen_t *screen)
{
    const ui_parameter_ref_t target = screen->view.editor.target;
    draw_header(canvas, ui_parameter_label(target.parameter));
    if (target.footswitch != 0) {
        canvas_text(canvas, 0, CONTENT_TOP, "Footswitch", true);
        draw_number(canvas, 66, CONTENT_TOP, target.footswitch, true);
    }
    switch (screen->view.editor.mode) {
    case UI_EDIT_LOADING:
        if (ui->rejected) {
            canvas_text(canvas, 0, 25, "Value unavailable", true);
            canvas_text(canvas, 0, 42, "Hold: cancel", true);
        }
        break;
    case UI_EDIT_VALUE: {
        const int32_t value = screen->view.editor.value;
        const char *label = parameter_value_label(target.parameter, value);
        if (label == NULL) {
            draw_number(canvas, 2, 27, value, true);
        } else {
            canvas_text(canvas, 2, 27, label, true);
        }
        canvas_text(canvas, 0, 42, "Press: confirm", true);
        break;
    }
    case UI_EDIT_CALIBRATE_MIN:
        canvas_text(canvas, 0, 22, "Move to minimum", true);
        canvas_text(canvas, 0, 42, "Press: sample", true);
        break;
    case UI_EDIT_CALIBRATE_MAX:
        canvas_text(canvas, 0, 22, "Move to maximum", true);
        canvas_text(canvas, 0, 42, "Press: sample", true);
        break;
    }
    draw_footer(canvas, ui, "Hold: cancel");
}

static void draw_confirmation(canvas_t *canvas, const ui_t *ui, const ui_screen_t *screen)
{
    draw_header(canvas, "Confirm");
    canvas_text(canvas, 0, 25, ui_confirmation_label(screen->view.confirmation), true);
    canvas_text(canvas, 0, 42, "Press: confirm", true);
    draw_footer(canvas, ui, "Hold: cancel");
}

void ui_render(canvas_t *canvas, const ui_t *ui)
{
    if (canvas == NULL || ui == NULL) {
        return;
    }
    const ui_screen_t *screen = ui_stack_current(&ui->navigation);
    if (screen == NULL) {
        return;
    }
    switch (screen->id) {
    case UI_SCREEN_HOME:
        draw_home(canvas, ui);
        break;
    case UI_SCREEN_PRESET:
        draw_preset(canvas, ui, screen);
        break;
    case UI_SCREEN_MENU:
        draw_menu(canvas, ui, screen);
        break;
    case UI_SCREEN_EDITOR:
        draw_editor(canvas, ui, screen);
        break;
    case UI_SCREEN_CONFIRM:
        draw_confirmation(canvas, ui, screen);
        break;
    }
}

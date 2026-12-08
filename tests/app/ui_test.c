#include "app/ui/ui.h"
#include "app/ui/ui_renderer.h"
#include "lib/graphics/framebuffer.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

static ui_command_t send_event(ui_t *ui, ui_event_t event)
{
    ui_command_t command;
    ui_handle_event(ui, &event, &command);
    return command;
}

static ui_command_t press(ui_t *ui, ui_event_kind_t kind)
{
    return send_event(ui, (ui_event_t){.kind = kind});
}

static ui_command_t rotate(ui_t *ui, int16_t steps)
{
    return send_event(ui, (ui_event_t){.kind = UI_EVENT_ROTATE, .data.steps = steps});
}

static ui_command_t respond(ui_t *ui, uint32_t request_id, bool success)
{
    return send_event(ui, (ui_event_t){
        .kind = UI_EVENT_REPLY, .data.reply = {.request_id = request_id, .success = success},
    });
}

static const ui_screen_t *current(const ui_t *ui)
{
    return ui_stack_current(&ui->navigation);
}

static void enter_settings(ui_t *ui)
{
    const ui_command_t command = press(ui, UI_EVENT_LONG_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_ENTER_SETTINGS, command.kind);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_NONE, respond(ui, command.request_id, true).kind);
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_MENU, current(ui)->id);
    TEST_ASSERT_EQUAL_INT(UI_MENU_SETTINGS, current(ui)->view.menu.id);
}

static ui_command_t open_midi_channel(ui_t *ui)
{
    (void)rotate(ui, -1);
    (void)press(ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_MENU_DEVICE, current(ui)->view.menu.id);
    const ui_command_t command = press(ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_BEGIN_EDIT, command.kind);
    TEST_ASSERT_EQUAL_INT(UI_PARAMETER_MIDI_CHANNEL, command.data.parameter.target.parameter);
    return command;
}

static void provide_edit_range(ui_t *ui, uint32_t request_id, int32_t value, int32_t minimum,
                               int32_t maximum)
{
    const ui_command_t command = send_event(ui, (ui_event_t){
        .kind = UI_EVENT_REPLY,
        .data.reply = {
            .request_id = request_id, .success = true, .value = value,
            .minimum = minimum, .maximum = maximum,
        },
    });
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_NONE, command.kind);
}

static void test_stack_bounds_replace_home_and_view_restore(void)
{
    ui_screen_stack_t stack = {0};
    const ui_screen_t parent = {
        .id = UI_SCREEN_MENU, .view.menu = {.id = UI_MENU_FOOTSWITCH_SELECT, .cursor = 5, .scroll = 1},
    };
    const ui_screen_t child = {.id = UI_SCREEN_CONFIRM, .view.confirmation = UI_CONFIRM_SAVE};
    TEST_ASSERT_NULL(ui_stack_current(&stack));
    TEST_ASSERT_FALSE(ui_stack_push(&stack, &parent));
    ui_stack_init(&stack);
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_HOME, ui_stack_current(&stack)->id);
    TEST_ASSERT_FALSE(ui_stack_pop(&stack));
    TEST_ASSERT_TRUE(ui_stack_push(&stack, &parent));
    while (stack.depth < UI_SCREEN_STACK_CAPACITY) {
        TEST_ASSERT_TRUE(ui_stack_push(&stack, &child));
    }
    TEST_ASSERT_FALSE(ui_stack_push(&stack, &parent));
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_CONFIRM, ui_stack_current(&stack)->id);
    TEST_ASSERT_TRUE(ui_stack_replace(&stack, &(ui_screen_t){.id = UI_SCREEN_PRESET, .view.preset = 2}));
    TEST_ASSERT_EQUAL_UINT(UI_SCREEN_STACK_CAPACITY, stack.depth);
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_PRESET, ui_stack_current(&stack)->id);
    while (stack.depth > 2) {
        TEST_ASSERT_TRUE(ui_stack_pop(&stack));
    }
    TEST_ASSERT_EQUAL_UINT8(5, ui_stack_current(&stack)->view.menu.cursor);
    TEST_ASSERT_EQUAL_UINT8(1, ui_stack_current(&stack)->view.menu.scroll);
    TEST_ASSERT_TRUE(ui_stack_home(&stack));
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_HOME, ui_stack_current(&stack)->id);
    TEST_ASSERT_FALSE(ui_stack_home(&stack));
}

static void test_settings_waits_for_matching_performance_stop_response(void)
{
    ui_t ui;
    ui_init(&ui);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_NONE, rotate(&ui, 1).kind);
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_HOME, current(&ui)->id);
    const ui_command_t first = press(&ui, UI_EVENT_LONG_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_ENTER_SETTINGS, first.kind);
    TEST_ASSERT_NOT_EQUAL(0, first.request_id);
    ui_mark_drawn(&ui);
    (void)respond(&ui, first.request_id + 1, true);
    TEST_ASSERT_FALSE(ui_needs_redraw(&ui));
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_HOME, current(&ui)->id);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_NONE, press(&ui, UI_EVENT_LONG_PRESS).kind);
    (void)respond(&ui, first.request_id, false);
    TEST_ASSERT_TRUE(ui.rejected);
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_HOME, current(&ui)->id);

    const ui_command_t retry = press(&ui, UI_EVENT_LONG_PRESS);
    TEST_ASSERT_TRUE(retry.request_id > first.request_id);
    (void)respond(&ui, retry.request_id, true);
    (void)respond(&ui, retry.request_id, true);
    TEST_ASSERT_EQUAL_UINT(2, ui.navigation.depth);
    TEST_ASSERT_EQUAL_INT(UI_MENU_SETTINGS, current(&ui)->view.menu.id);
}

static void test_menu_navigation_transmits_footswitch_and_restores_scroll(void)
{
    ui_t ui;
    ui_init(&ui);
    enter_settings(&ui);
    (void)press(&ui, UI_EVENT_SHORT_PRESS);
    (void)rotate(&ui, -2);
    (void)press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_MENU_FOOTSWITCH_SELECT, current(&ui)->view.menu.id);
    (void)rotate(&ui, -1);
    TEST_ASSERT_EQUAL_UINT8(1, current(&ui)->view.menu.cursor);
    (void)rotate(&ui, 1);
    TEST_ASSERT_EQUAL_UINT8(0, current(&ui)->view.menu.cursor);
    (void)rotate(&ui, -5);
    TEST_ASSERT_EQUAL_UINT8(5, current(&ui)->view.menu.cursor);
    TEST_ASSERT_EQUAL_UINT8(1, current(&ui)->view.menu.scroll);
    (void)press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_UINT8(6, current(&ui)->view.menu.footswitch);
    const ui_command_t edit = press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_BEGIN_EDIT, edit.kind);
    TEST_ASSERT_EQUAL_INT(UI_PARAMETER_SWITCH_MODE, edit.data.parameter.target.parameter);
    TEST_ASSERT_EQUAL_UINT8(6, edit.data.parameter.target.footswitch);
    (void)respond(&ui, edit.request_id, false);
    (void)rotate(&ui, INT16_MIN);
    TEST_ASSERT_EQUAL_UINT8(5, current(&ui)->view.menu.cursor);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_NONE, press(&ui, UI_EVENT_LONG_PRESS).kind);
    TEST_ASSERT_EQUAL_INT(UI_MENU_FOOTSWITCH, current(&ui)->view.menu.id);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_NONE, press(&ui, UI_EVENT_SHORT_PRESS).kind);
    TEST_ASSERT_EQUAL_INT(UI_MENU_FOOTSWITCH_SELECT, current(&ui)->view.menu.id);
    TEST_ASSERT_EQUAL_UINT8(5, current(&ui)->view.menu.cursor);
    TEST_ASSERT_EQUAL_UINT8(1, current(&ui)->view.menu.scroll);
}

static void test_preset_wraps_and_waits_for_application_status(void)
{
    ui_t ui;
    ui_init(&ui);
    ui_set_status(&ui, &(ui_status_t){.available = true, .preset = 1, .preset_count = UI_PRESET_COUNT});
    (void)rotate(&ui, -1);
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_PRESET, current(&ui)->id);
    TEST_ASSERT_EQUAL_UINT8(10, current(&ui)->view.preset);
    const ui_command_t apply = press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_APPLY_PRESET, apply.kind);
    TEST_ASSERT_EQUAL_UINT8(10, apply.data.preset);
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_PRESET, current(&ui)->id);
    (void)respond(&ui, apply.request_id, true);
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_HOME, current(&ui)->id);
    TEST_ASSERT_EQUAL_UINT8(1, ui.status.preset);
    ui_set_status(&ui, &(ui_status_t){.available = true, .preset = 10, .preset_count = UI_PRESET_COUNT});
    TEST_ASSERT_EQUAL_UINT8(10, ui.status.preset);
}

static void test_preset_selection_respects_the_available_catalog(void)
{
    ui_t ui;
    ui_init(&ui);
    ui_status_t status = {.available = true, .preset = 1U};
    ui_set_status(&ui, &status);
    (void)rotate(&ui, -1);
    TEST_ASSERT_EQUAL(UI_SCREEN_HOME, current(&ui)->id);
    status.preset_count = 1U;
    ui_set_status(&ui, &status);
    (void)rotate(&ui, -1);
    TEST_ASSERT_EQUAL(UI_SCREEN_HOME, current(&ui)->id);

    status.preset_count = 3U;
    ui_set_status(&ui, &status);
    (void)rotate(&ui, -1);
    TEST_ASSERT_EQUAL(UI_SCREEN_PRESET, current(&ui)->id);
    TEST_ASSERT_EQUAL_UINT8(3U, current(&ui)->view.preset);
    ui_mark_drawn(&ui);
    status.preset_count = 2U;
    ui_set_status(&ui, &status);
    TEST_ASSERT_TRUE(ui_needs_redraw(&ui));
    TEST_ASSERT_EQUAL(UI_SCREEN_HOME, current(&ui)->id);

    status.preset_count = UINT8_MAX;
    ui_set_status(&ui, &status);
    (void)rotate(&ui, -1);
    TEST_ASSERT_EQUAL_UINT8(UI_PRESET_COUNT, current(&ui)->view.preset);
    status.available = false;
    ui_set_status(&ui, &status);
    TEST_ASSERT_EQUAL(UI_SCREEN_HOME, current(&ui)->id);
}

static void test_editor_clamps_preserves_rejected_draft_and_confirms(void)
{
    ui_t ui;
    ui_init(&ui);
    enter_settings(&ui);
    const ui_command_t begin = open_midi_channel(&ui);
    provide_edit_range(&ui, begin.request_id, 5, 1, 16);
    (void)rotate(&ui, INT16_MAX);
    TEST_ASSERT_EQUAL_INT32(16, current(&ui)->view.editor.value);
    ui_mark_drawn(&ui);
    (void)rotate(&ui, 1);
    TEST_ASSERT_FALSE(ui_needs_redraw(&ui));
    const ui_command_t commit = press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_COMMIT_EDIT, commit.kind);
    TEST_ASSERT_EQUAL_INT32(16, commit.data.parameter.value);
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_EDITOR, current(&ui)->id);
    (void)respond(&ui, commit.request_id, false);
    TEST_ASSERT_TRUE(ui.rejected);
    TEST_ASSERT_EQUAL_INT32(16, current(&ui)->view.editor.value);
    (void)rotate(&ui, INT16_MIN);
    const ui_command_t retry = press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT32(1, retry.data.parameter.value);
    (void)respond(&ui, retry.request_id, true);
    TEST_ASSERT_EQUAL_INT(UI_MENU_DEVICE, current(&ui)->view.menu.id);
    TEST_ASSERT_EQUAL_UINT8(0, current(&ui)->view.menu.cursor);
}

static void test_editor_cancel_discards_draft_and_uses_fresh_value(void)
{
    ui_t ui;
    ui_init(&ui);
    enter_settings(&ui);
    ui_command_t begin = open_midi_channel(&ui);
    provide_edit_range(&ui, begin.request_id, 5, 1, 16);
    (void)rotate(&ui, 4);
    const ui_command_t cancel = press(&ui, UI_EVENT_LONG_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_CANCEL_EDIT, cancel.kind);
    TEST_ASSERT_EQUAL_INT32(0, cancel.data.parameter.value);
    (void)respond(&ui, cancel.request_id, true);
    TEST_ASSERT_EQUAL_INT(UI_MENU_DEVICE, current(&ui)->view.menu.id);
    begin = press(&ui, UI_EVENT_SHORT_PRESS);
    provide_edit_range(&ui, begin.request_id, 5, 1, 16);
    TEST_ASSERT_EQUAL_INT32(5, current(&ui)->view.editor.value);
}

static void test_malformed_edit_reply_can_cancel_backend_edit_session(void)
{
    ui_t ui;
    ui_init(&ui);
    enter_settings(&ui);
    const ui_command_t begin = open_midi_channel(&ui);
    provide_edit_range(&ui, begin.request_id, 17, 1, 16);
    TEST_ASSERT_TRUE(ui.rejected);
    TEST_ASSERT_EQUAL_INT(UI_EDIT_LOADING, current(&ui)->view.editor.mode);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_NONE, press(&ui, UI_EVENT_SHORT_PRESS).kind);
    const ui_command_t cancel = press(&ui, UI_EVENT_LONG_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_CANCEL_EDIT, cancel.kind);
    (void)respond(&ui, cancel.request_id, true);
    TEST_ASSERT_EQUAL_INT(UI_MENU_DEVICE, current(&ui)->view.menu.id);
}

static void test_save_failure_restores_menu_and_delivery_failure_keeps_confirmation(void)
{
    ui_t ui;
    ui_init(&ui);
    enter_settings(&ui);
    (void)rotate(&ui, -2);
    (void)press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_CONFIRM_SAVE, current(&ui)->view.confirmation);
    const ui_command_t save = press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_SAVE_SETTINGS, save.kind);
    (void)send_event(&ui, (ui_event_t){
        .kind = UI_EVENT_REPLY, .data.reply = {.request_id = save.request_id, .delivery_failed = true},
    });
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_CONFIRM, current(&ui)->id);
    TEST_ASSERT_TRUE(ui.rejected);

    const ui_command_t retry = press(&ui, UI_EVENT_SHORT_PRESS);
    (void)respond(&ui, retry.request_id, false);
    TEST_ASSERT_TRUE(ui.rejected);
    TEST_ASSERT_EQUAL_INT(UI_MENU_SETTINGS, current(&ui)->view.menu.id);
    TEST_ASSERT_EQUAL_UINT8(2, current(&ui)->view.menu.cursor);
    (void)rotate(&ui, INT16_MIN);
    TEST_ASSERT_EQUAL_UINT8(5, current(&ui)->view.menu.cursor);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_NONE, press(&ui, UI_EVENT_LONG_PRESS).kind);
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_MENU, current(&ui)->id);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_NONE, press(&ui, UI_EVENT_SHORT_PRESS).kind);
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_CONFIRM, current(&ui)->id);
    TEST_ASSERT_EQUAL_INT(UI_CONFIRM_DISCARD, current(&ui)->view.confirmation);

    TEST_ASSERT_EQUAL_INT(UI_COMMAND_NONE, press(&ui, UI_EVENT_LONG_PRESS).kind);
    TEST_ASSERT_EQUAL_INT(UI_MENU_SETTINGS, current(&ui)->view.menu.id);
    TEST_ASSERT_EQUAL_UINT8(5, current(&ui)->view.menu.cursor);
    TEST_ASSERT_EQUAL_UINT8(1, current(&ui)->view.menu.scroll);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_NONE, press(&ui, UI_EVENT_SHORT_PRESS).kind);
    const ui_command_t discard = press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_DISCARD_SETTINGS, discard.kind);
    (void)respond(&ui, discard.request_id, true);
    TEST_ASSERT_EQUAL_INT(UI_SCREEN_HOME, current(&ui)->id);
}

static void test_calibration_samples_minimum_then_validated_maximum(void)
{
    ui_t ui;
    ui_init(&ui);
    enter_settings(&ui);
    (void)press(&ui, UI_EVENT_SHORT_PRESS);
    (void)rotate(&ui, -3);
    (void)press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_MENU_EXPRESSION, current(&ui)->view.menu.id);
    (void)rotate(&ui, -3);
    const ui_command_t begin = press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_PARAMETER_EXPRESSION_CALIBRATION, begin.data.parameter.target.parameter);
    (void)respond(&ui, begin.request_id, true);
    TEST_ASSERT_EQUAL_INT(UI_EDIT_CALIBRATE_MIN, current(&ui)->view.editor.mode);
    const ui_command_t sample_min = press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_CAPTURE_CALIBRATION_MIN, sample_min.kind);
    provide_edit_range(&ui, sample_min.request_id, 256, 0, 0);
    TEST_ASSERT_EQUAL_INT(UI_EDIT_CALIBRATE_MAX, current(&ui)->view.editor.mode);
    const ui_command_t sample_max = press(&ui, UI_EVENT_SHORT_PRESS);
    TEST_ASSERT_EQUAL_INT(UI_COMMAND_CAPTURE_CALIBRATION_MAX, sample_max.kind);
    TEST_ASSERT_EQUAL_INT32(256, sample_max.data.parameter.value);
    (void)respond(&ui, sample_max.request_id, false);
    TEST_ASSERT_TRUE(ui.rejected);
    TEST_ASSERT_EQUAL_INT(UI_EDIT_CALIBRATE_MAX, current(&ui)->view.editor.mode);
    const ui_command_t retry = press(&ui, UI_EVENT_SHORT_PRESS);
    (void)respond(&ui, retry.request_id, true);
    TEST_ASSERT_EQUAL_INT(UI_MENU_EXPRESSION, current(&ui)->view.menu.id);
    TEST_ASSERT_EQUAL_UINT8(3, current(&ui)->view.menu.cursor);
}

static void test_dirty_tracks_visible_changes_and_renderer_only_reads_ui(void)
{
    ui_t ui;
    framebuffer_t framebuffer;
    canvas_t canvas;
    ui_init(&ui);
    framebuffer_clear(&framebuffer);
    canvas_init(&canvas, &framebuffer);
    ui_render(&canvas, &ui);
    TEST_ASSERT_TRUE(ui_needs_redraw(&ui));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 95, 46));
    ui_mark_drawn(&ui);
    ui_status_t unavailable_expression = {
        .available = true, .preset = 1U, .preset_count = 1U, .program = 7U,
        .expression = 127U,
    };
    ui_set_status(&ui, &unavailable_expression);
    framebuffer_clear(&framebuffer);
    ui_render(&canvas, &ui);
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 26, 46));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 95, 46));
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 49, 46));
    ui_mark_drawn(&ui);
    unavailable_expression.expression = 0U;
    ui_set_status(&ui, &unavailable_expression);
    TEST_ASSERT_FALSE(ui_needs_redraw(&ui));
    const ui_status_t playing = {
        .available = true, .preset = 1, .preset_count = 1U, .program = 7,
        .expression_available = true, .expression = 127,
    };
    ui_set_status(&ui, &playing);
    TEST_ASSERT_TRUE(ui_needs_redraw(&ui));
    framebuffer_clear(&framebuffer);
    ui_render(&canvas, &ui);
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 126, 46));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 48, 46));
    TEST_ASSERT_TRUE(ui_needs_redraw(&ui));
    ui_mark_drawn(&ui);
    ui_set_status(&ui, &playing);
    TEST_ASSERT_FALSE(ui_needs_redraw(&ui));
    enter_settings(&ui);
    ui_mark_drawn(&ui);
    ui_set_status(&ui, &(ui_status_t){.available = true, .preset = 1, .preset_count = 1U, .program = 3});
    TEST_ASSERT_FALSE(ui_needs_redraw(&ui));
    framebuffer_clear(&framebuffer);
    ui_render(&canvas, &ui);
    TEST_ASSERT_TRUE(framebuffer_get_pixel(&framebuffer, 116, 13));
    TEST_ASSERT_FALSE(framebuffer_get_pixel(&framebuffer, 116, 22));
    TEST_ASSERT_FALSE(ui_needs_redraw(&ui));
    (void)press(&ui, UI_EVENT_REDRAW);
    TEST_ASSERT_TRUE(ui_needs_redraw(&ui));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_stack_bounds_replace_home_and_view_restore);
    RUN_TEST(test_settings_waits_for_matching_performance_stop_response);
    RUN_TEST(test_menu_navigation_transmits_footswitch_and_restores_scroll);
    RUN_TEST(test_preset_wraps_and_waits_for_application_status);
    RUN_TEST(test_preset_selection_respects_the_available_catalog);
    RUN_TEST(test_editor_clamps_preserves_rejected_draft_and_confirms);
    RUN_TEST(test_editor_cancel_discards_draft_and_uses_fresh_value);
    RUN_TEST(test_malformed_edit_reply_can_cancel_backend_edit_session);
    RUN_TEST(test_save_failure_restores_menu_and_delivery_failure_keeps_confirmation);
    RUN_TEST(test_calibration_samples_minimum_then_validated_maximum);
    RUN_TEST(test_dirty_tracks_visible_changes_and_renderer_only_reads_ui);
    return UNITY_END();
}

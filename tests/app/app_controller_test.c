#include <setjmp.h>
#include <stdio.h>
#include <string.h>

#include "app/app_controller/app_controller.h"
#include "app/runtime/runtime.h"
#include "app/tasks/ui_task.h"
#include "lib/logging/logging.h"
#include "lib/rtos_wrapper/mailbox.h"
#include "lib/rtos_wrapper/rtos_task.h"
#include "unity.h"

enum { INBOX_CAPACITY = 8, DELIVERY_CAPACITY = 48, ACTIVATION_CAPACITY = 8, SAVE_CAPACITY = 4 };

typedef struct {
    ui_event_t event;
    uint32_t timeout_ms;
    bool performance_enabled;
} ui_delivery_t;

typedef struct {
    bool enabled;
    error_code_t result;
    size_t preceding_deliveries;
} performance_request_t;

static jmp_buf task_idle;
static rtos_task_entry_t controller_entry;
static void *controller_parameter;
static uint8_t *inbox_storage;
static size_t inbox_item_size;
static size_t inbox_head;
static size_t inbox_count;
static uint32_t last_send_timeout_ms;
static const ui_command_t *commands;
static size_t command_count;
static size_t next_command;
static error_code_t activation_results[ACTIVATION_CAPACITY];
static unsigned int activation_count;
static runtime_config_t requested_config;
static runtime_config_t activations[ACTIVATION_CAPACITY];
static unsigned int preceding_saves[ACTIVATION_CAPACITY];
static runtime_status_sink_t status_sink;
static settings_storage_t storage;
static error_code_t load_result;
static unsigned int load_count;
static pedal_settings_t persisted_settings;
static error_code_t save_results[SAVE_CAPACITY];
static unsigned int save_count;
static bool persisted;
static bool performance_enabled;
static const performance_request_t *expected_requests;
static size_t expected_request_count;
static size_t performance_calls;
static ui_delivery_t delivered[DELIVERY_CAPACITY];
static size_t delivery_count;
static ui_status_t published_status;
static unsigned int status_count;
static log_level_t boot_log_level;
static char boot_log[80];

void setUp(void)
{
    controller_entry = NULL;
    controller_parameter = NULL;
    inbox_storage = NULL;
    inbox_count = 0U;
    last_send_timeout_ms = 0U;
    commands = NULL;
    command_count = 0U;
    next_command = 0U;
    memset(activation_results, 0, sizeof(activation_results));
    activation_count = 0U;
    requested_config = (runtime_config_t){0};
    status_sink = NULL;
    load_result = ERROR_CODE_NOT_READY;
    load_count = 0U;
    persisted_settings = *pedal_settings_defaults();
    memset(save_results, 0, sizeof(save_results));
    save_count = 0U;
    persisted = false;
    performance_enabled = false;
    expected_requests = NULL;
    expected_request_count = 0U;
    performance_calls = 0U;
    delivery_count = 0U;
    published_status = (ui_status_t){0};
    status_count = 0U;
    boot_log[0] = '\0';
}

void tearDown(void)
{
}

error_code_t rtos_task_init(rtos_task_t *task)
{
    (void)task;
    return ERROR_CODE_OK;
}

error_code_t rtos_task_create(rtos_task_t *task,
                              rtos_task_entry_t entry,
                              const char *name,
                              rtos_stack_word_t *stack_buffer,
                              size_t stack_depth,
                              void *parameter,
                              rtos_task_priority_t priority)
{
    (void)task;
    (void)name;
    (void)stack_buffer;
    (void)stack_depth;
    (void)priority;
    controller_entry = entry;
    controller_parameter = parameter;
    return ERROR_CODE_OK;
}

error_code_t mailbox_init(mailbox_t *mailbox, void *storage, size_t capacity, size_t item_size)
{
    TEST_ASSERT_EQUAL_size_t(INBOX_CAPACITY, capacity);
    TEST_ASSERT_NOT_NULL(storage);
    TEST_ASSERT_GREATER_THAN_size_t(0U, item_size);
    mailbox->handle = storage;
    inbox_storage = storage;
    inbox_item_size = item_size;
    inbox_head = 0U;
    inbox_count = 0U;
    return ERROR_CODE_OK;
}

error_code_t mailbox_send(mailbox_t *mailbox, const void *message, uint32_t timeout_ms)
{
    TEST_ASSERT_EQUAL_PTR(inbox_storage, mailbox->handle);
    last_send_timeout_ms = timeout_ms;
    if (inbox_count == INBOX_CAPACITY) {
        return ERROR_CODE_TIMEOUT;
    }
    const size_t tail = (inbox_head + inbox_count) % INBOX_CAPACITY;
    memcpy(inbox_storage + tail * inbox_item_size, message, inbox_item_size);
    ++inbox_count;
    return ERROR_CODE_OK;
}

error_code_t mailbox_receive(mailbox_t *mailbox, void *message, uint32_t timeout_ms)
{
    TEST_ASSERT_EQUAL_PTR(inbox_storage, mailbox->handle);
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, timeout_ms);
    if (inbox_count == 0U && next_command < command_count) {
        TEST_ASSERT_EQUAL(ERROR_CODE_OK, app_controller_post_ui_command(&commands[next_command++]));
    }
    if (inbox_count == 0U) {
        longjmp(task_idle, 1);
    }
    memcpy(message, inbox_storage + inbox_head * inbox_item_size, inbox_item_size);
    inbox_head = (inbox_head + 1U) % INBOX_CAPACITY;
    --inbox_count;
    return ERROR_CODE_OK;
}

error_code_t runtime_start(runtime_status_sink_t sink)
{
    status_sink = sink;
    return ERROR_CODE_OK;
}

error_code_t runtime_activate(const runtime_config_t *config)
{
    TEST_ASSERT_LESS_THAN_UINT(ACTIVATION_CAPACITY, activation_count);
    preceding_saves[activation_count] = save_count;
    activations[activation_count] = *config;
    requested_config = *config;
    const error_code_t result = activation_results[activation_count++];
    performance_enabled = result == ERROR_CODE_OK;
    if (performance_enabled) {
        TEST_ASSERT_NOT_NULL(status_sink);
        const runtime_status_t snapshot = {
            .preset_number = config->preset_number,
            .program = config->preset.initial_program,
        };
        status_sink(&snapshot);
    }
    return result;
}

error_code_t settings_storage_load(settings_storage_t *workspace, pedal_settings_t *settings)
{
    TEST_ASSERT_EQUAL_PTR(&storage, workspace);
    ++load_count;
    if (load_result == ERROR_CODE_OK) {
        *settings = persisted_settings;
    }
    return load_result;
}

error_code_t settings_storage_save(void *workspace, const pedal_settings_t *settings)
{
    TEST_ASSERT_EQUAL_PTR(&storage, workspace);
    TEST_ASSERT_FALSE(performance_enabled);
    TEST_ASSERT_TRUE(pedal_settings_is_valid(settings));
    TEST_ASSERT_LESS_THAN_UINT(SAVE_CAPACITY, save_count);
    const error_code_t result = save_results[save_count++];
    if (result == ERROR_CODE_OK) {
        persisted_settings = *settings;
        persisted = true;
    }
    return result;
}

error_code_t runtime_set_performance(bool enabled)
{
    TEST_ASSERT_LESS_THAN_size_t(expected_request_count, performance_calls);
    const performance_request_t *request = &expected_requests[performance_calls++];
    TEST_ASSERT_EQUAL(request->enabled, enabled);
    TEST_ASSERT_EQUAL_size_t(request->preceding_deliveries, delivery_count);
    if (request->result == ERROR_CODE_OK) {
        performance_enabled = enabled;
    }
    return request->result;
}

error_code_t ui_task_publish_status(const ui_status_t *status)
{
    published_status = *status;
    ++status_count;
    return ERROR_CODE_OK;
}

error_code_t ui_task_post_event(const ui_event_t *event, uint32_t timeout_ms)
{
    TEST_ASSERT_LESS_THAN_size_t(DELIVERY_CAPACITY, delivery_count);
    delivered[delivery_count++] = (ui_delivery_t){
        .event = *event,
        .timeout_ms = timeout_ms,
        .performance_enabled = performance_enabled,
    };
    return ERROR_CODE_OK;
}

error_code_t logging_write(log_level_t level, const char *format, ...)
{
    va_list arguments;
    va_start(arguments, format);
    (void)vsnprintf(boot_log, sizeof(boot_log), format, arguments);
    va_end(arguments);
    boot_log_level = level;
    return ERROR_CODE_OK;
}

static void start_controller_with_storage(settings_storage_t *workspace)
{
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, app_controller_start(workspace));
    TEST_ASSERT_NOT_NULL(controller_entry);
}

static void start_controller(void)
{
    start_controller_with_storage(NULL);
}

static void run_controller_until_idle(void)
{
    if (setjmp(task_idle) == 0) {
        controller_entry(controller_parameter);
        TEST_FAIL_MESSAGE("Controller task returned");
    }
    TEST_ASSERT_EQUAL_size_t(expected_request_count, performance_calls);
    TEST_ASSERT_EQUAL_size_t(command_count, next_command);
}

static void run_commands(const ui_command_t *script, size_t count)
{
    commands = script;
    command_count = count;
    run_controller_until_idle();
}

static void post_command(ui_command_kind_t kind, uint32_t request_id)
{
    const ui_command_t command = {.kind = kind, .request_id = request_id};
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, app_controller_post_ui_command(&command));
    TEST_ASSERT_EQUAL_UINT32(0U, last_send_timeout_ms);
}

static void assert_reply(size_t index, uint32_t request_id, bool success, bool enabled)
{
    TEST_ASSERT_LESS_THAN_size_t(delivery_count, index);
    TEST_ASSERT_EQUAL(UI_EVENT_REPLY, delivered[index].event.kind);
    TEST_ASSERT_EQUAL_UINT32(request_id, delivered[index].event.data.reply.request_id);
    TEST_ASSERT_EQUAL(success, delivered[index].event.data.reply.success);
    TEST_ASSERT_FALSE(delivered[index].event.data.reply.delivery_failed);
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, delivered[index].timeout_ms);
    TEST_ASSERT_EQUAL(enabled, delivered[index].performance_enabled);
}

static void enters_home_after_runtime_activation(void)
{
    start_controller();
    run_controller_until_idle();

    TEST_ASSERT_EQUAL_UINT8(1U, requested_config.preset_number);
    TEST_ASSERT_EQUAL_UINT8(1U, requested_config.device.midi_channel);
    TEST_ASSERT_EQUAL(MIDI_OUTPUT_USB, requested_config.device.output);
    TEST_ASSERT_EQUAL_UINT8(11U, requested_config.preset.expression_cc);
    TEST_ASSERT_EQUAL_UINT32(4094000U, requested_config.preset.expression_adc_max_uv);
    TEST_ASSERT_EQUAL(LOG_LEVEL_INFO, boot_log_level);
    TEST_ASSERT_EQUAL_STRING("App Controller entered HOME_ACTIVE", boot_log);
    TEST_ASSERT_EQUAL_UINT(1U, status_count);
    TEST_ASSERT_TRUE(published_status.available);
    TEST_ASSERT_EQUAL_UINT8(requested_config.preset_number, published_status.preset);
    TEST_ASSERT_EQUAL_UINT8(PRESET_COUNT, published_status.preset_count);
    TEST_ASSERT_EQUAL_UINT8(requested_config.preset.initial_program, published_status.program);
    TEST_ASSERT_FALSE(published_status.expression_available);
    TEST_ASSERT_EQUAL_UINT(0U, save_count);
}

static void reports_failure_instead_of_entering_home(void)
{
    activation_results[0] = ERROR_CODE_TIMEOUT;
    start_controller();
    post_command(UI_COMMAND_ENTER_SETTINGS, 11U);
    run_controller_until_idle();

    char expected_log[80];
    (void)snprintf(expected_log, sizeof(expected_log), "App Controller boot failed (%d)",
                   (int)ERROR_CODE_TIMEOUT);
    TEST_ASSERT_EQUAL(LOG_LEVEL_ERROR, boot_log_level);
    TEST_ASSERT_EQUAL_STRING(expected_log, boot_log);
    TEST_ASSERT_EQUAL_UINT(0U, status_count);
    TEST_ASSERT_EQUAL_size_t(1U, delivery_count);
    assert_reply(0U, 11U, false, false);
}

static void forwards_inputs_in_fifo_order_and_reports_a_full_inbox(void)
{
    const ui_event_t invalid_event = {.kind = UI_EVENT_REPLY};
    const ui_command_t invalid_command = {.kind = UI_COMMAND_ENTER_SETTINGS};
    const ui_event_t short_press = {.kind = UI_EVENT_SHORT_PRESS};
    const ui_event_t long_press = {.kind = UI_EVENT_LONG_PRESS};
    ui_event_t rotation = {.kind = UI_EVENT_ROTATE, .data.steps = -2};

    start_controller();
    TEST_ASSERT_EQUAL(ERROR_CODE_INVALID_ARGUMENT, app_controller_post_encoder_event(NULL, 0U));
    TEST_ASSERT_EQUAL(ERROR_CODE_INVALID_ARGUMENT, app_controller_post_encoder_event(&invalid_event, 0U));
    TEST_ASSERT_EQUAL(ERROR_CODE_INVALID_ARGUMENT, app_controller_post_ui_command(NULL));
    TEST_ASSERT_EQUAL(ERROR_CODE_INVALID_ARGUMENT, app_controller_post_ui_command(&invalid_command));

    TEST_ASSERT_EQUAL(ERROR_CODE_OK, app_controller_post_encoder_event(&rotation, 5U));
    TEST_ASSERT_EQUAL_UINT32(5U, last_send_timeout_ms);
    rotation.data.steps = 1;
    post_command(UI_COMMAND_APPLY_PRESET, 12U);
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, app_controller_post_encoder_event(&short_press, 0U));
    for (size_t index = 3U; index < INBOX_CAPACITY; ++index) {
        TEST_ASSERT_EQUAL(ERROR_CODE_OK, app_controller_post_encoder_event(&long_press, 0U));
    }
    TEST_ASSERT_EQUAL(ERROR_CODE_TIMEOUT, app_controller_post_encoder_event(&short_press, 0U));
    run_controller_until_idle();

    TEST_ASSERT_EQUAL_size_t(INBOX_CAPACITY, delivery_count);
    TEST_ASSERT_EQUAL(UI_EVENT_ROTATE, delivered[0].event.kind);
    TEST_ASSERT_EQUAL_INT16(-2, delivered[0].event.data.steps);
    TEST_ASSERT_EQUAL_UINT32(0U, delivered[0].timeout_ms);
    assert_reply(1U, 12U, false, true);
    TEST_ASSERT_EQUAL(UI_EVENT_SHORT_PRESS, delivered[2].event.kind);
    TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, delivered[2].timeout_ms);
    for (size_t index = 3U; index < delivery_count; ++index) {
        TEST_ASSERT_EQUAL(UI_EVENT_LONG_PRESS, delivered[index].event.kind);
        TEST_ASSERT_EQUAL_UINT32(UINT32_MAX, delivered[index].timeout_ms);
    }
}

static void changes_mode_only_after_runtime_acknowledges_and_allows_retries(void)
{
    static const performance_request_t requests[] = {
        {false, ERROR_CODE_TIMEOUT, 1U},
        {false, ERROR_CODE_OK, 2U},
        {true, ERROR_CODE_IO, 4U},
        {true, ERROR_CODE_OK, 5U},
        {false, ERROR_CODE_OK, 6U},
    };
    expected_requests = requests;
    expected_request_count = sizeof(requests) / sizeof(requests[0]);
    start_controller();
    post_command(UI_COMMAND_DISCARD_SETTINGS, 20U);
    post_command(UI_COMMAND_ENTER_SETTINGS, 21U);
    post_command(UI_COMMAND_ENTER_SETTINGS, 22U);
    post_command(UI_COMMAND_ENTER_SETTINGS, 23U);
    post_command(UI_COMMAND_DISCARD_SETTINGS, 24U);
    post_command(UI_COMMAND_DISCARD_SETTINGS, 25U);
    post_command(UI_COMMAND_ENTER_SETTINGS, 26U);
    run_controller_until_idle();

    TEST_ASSERT_EQUAL_size_t(7U, delivery_count);
    assert_reply(0U, 20U, false, true);
    assert_reply(1U, 21U, false, true);
    assert_reply(2U, 22U, true, false);
    assert_reply(3U, 23U, false, false);
    assert_reply(4U, 24U, false, false);
    assert_reply(5U, 25U, true, true);
    assert_reply(6U, 26U, true, false);
    TEST_ASSERT_EQUAL_UINT(1U, activation_count);
}

#define ACTION(kind_, id_) { .kind = kind_, .request_id = id_ }
#define PRESET(id_, number_) { .kind = UI_COMMAND_APPLY_PRESET, .request_id = id_, .data.preset = number_ }
#define PARAMETER(kind_, id_, parameter_, footswitch_, value_) \
    { .kind = kind_, .request_id = id_, .data.parameter = { \
        .target = {.parameter = parameter_, .footswitch = footswitch_}, .value = value_ } }
#define ARRAY_SIZE(array) (sizeof(array) / sizeof((array)[0]))

static void rejects_calibration_and_save_without_storage(void)
{
    static const performance_request_t requests[] = {
        {false, ERROR_CODE_OK, 0U},
        {true, ERROR_CODE_OK, 6U},
    };
    expected_requests = requests;
    expected_request_count = sizeof(requests) / sizeof(requests[0]);
    static const ui_command_t script[] = {
        ACTION(UI_COMMAND_ENTER_SETTINGS, 31U),
        PRESET(32U, 2U),
        PARAMETER(UI_COMMAND_BEGIN_EDIT, 33U, UI_PARAMETER_EXPRESSION_CALIBRATION, 0U, 0),
        PARAMETER(UI_COMMAND_COMMIT_EDIT, 34U, UI_PARAMETER_EXPRESSION_CALIBRATION, 0U, 0),
        ACTION(UI_COMMAND_SAVE_SETTINGS, 35U),
        ACTION(UI_COMMAND_FACTORY_RESET, 36U),
        ACTION(UI_COMMAND_DISCARD_SETTINGS, 37U),
    };
    start_controller();
    run_commands(script, ARRAY_SIZE(script));

    TEST_ASSERT_EQUAL_size_t(7U, delivery_count);
    assert_reply(0U, 31U, true, false);
    for (size_t index = 1U; index <= 5U; ++index) {
        assert_reply(index, 31U + (uint32_t)index, false, false);
    }
    assert_reply(6U, 37U, true, true);
    TEST_ASSERT_EQUAL_UINT8(1U, requested_config.preset_number);
    TEST_ASSERT_EQUAL_UINT(1U, activation_count);
    TEST_ASSERT_EQUAL_UINT(1U, status_count);
}

static void boots_from_saved_settings_without_writing(void)
{
    load_result = ERROR_CODE_OK;
    persisted_settings.device.midi_channel = 9U;
    persisted_settings.presets[0].initial_program = 42U;
    start_controller_with_storage(&storage);
    run_controller_until_idle();

    TEST_ASSERT_EQUAL_UINT(1U, load_count);
    TEST_ASSERT_EQUAL_UINT(0U, save_count);
    TEST_ASSERT_EQUAL_UINT8(1U, requested_config.preset_number);
    TEST_ASSERT_EQUAL_UINT8(9U, requested_config.device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(42U, published_status.program);
    TEST_ASSERT_EQUAL_UINT8(PRESET_COUNT, published_status.preset_count);
    const runtime_status_t snapshot = {.preset_number = 1U, .program = 45U, .midi_error = true};
    status_sink(&snapshot);
    TEST_ASSERT_EQUAL_UINT8(45U, published_status.program);
    TEST_ASSERT_TRUE(published_status.midi_error);
}

static void edits_selected_preset_and_retries_a_failed_save(void)
{
    static const performance_request_t requests[] = {{false, ERROR_CODE_OK, 0U}};
    static const ui_command_t script[] = {
        ACTION(UI_COMMAND_ENTER_SETTINGS, 40U),
        PARAMETER(UI_COMMAND_BEGIN_EDIT, 41U, UI_PARAMETER_SETTINGS_PRESET, 0U, 0),
        PARAMETER(UI_COMMAND_COMMIT_EDIT, 42U, UI_PARAMETER_SETTINGS_PRESET, 0U, 2),
        PARAMETER(UI_COMMAND_BEGIN_EDIT, 43U, UI_PARAMETER_INITIAL_PC, 0U, 0),
        PARAMETER(UI_COMMAND_COMMIT_EDIT, 44U, UI_PARAMETER_MIDI_CHANNEL, 0U, 12),
        PARAMETER(UI_COMMAND_COMMIT_EDIT, 45U, UI_PARAMETER_INITIAL_PC, 0U, 256),
        PARAMETER(UI_COMMAND_COMMIT_EDIT, 46U, UI_PARAMETER_INITIAL_PC, 0U, 61),
        PARAMETER(UI_COMMAND_BEGIN_EDIT, 47U, UI_PARAMETER_MIDI_CHANNEL, 0U, 0),
        PARAMETER(UI_COMMAND_COMMIT_EDIT, 48U, UI_PARAMETER_MIDI_CHANNEL, 0U, 12),
        ACTION(UI_COMMAND_SAVE_SETTINGS, 49U),
        PARAMETER(UI_COMMAND_BEGIN_EDIT, 50U, UI_PARAMETER_MIDI_CHANNEL, 0U, 0),
        PARAMETER(UI_COMMAND_CANCEL_EDIT, 51U, UI_PARAMETER_MIDI_CHANNEL, 0U, 0),
        ACTION(UI_COMMAND_SAVE_SETTINGS, 52U),
        PRESET(53U, 2U),
    };
    expected_requests = requests;
    expected_request_count = ARRAY_SIZE(requests);
    save_results[0] = ERROR_CODE_STORAGE;
    start_controller_with_storage(&storage);
    run_commands(script, ARRAY_SIZE(script));

    TEST_ASSERT_EQUAL_size_t(ARRAY_SIZE(script), delivery_count);
    assert_reply(0U, 40U, true, false);
    assert_reply(1U, 41U, true, false);
    TEST_ASSERT_EQUAL_INT32(1, delivered[1].event.data.reply.value);
    TEST_ASSERT_EQUAL_INT32(PRESET_COUNT, delivered[1].event.data.reply.maximum);
    assert_reply(4U, 44U, false, false);
    assert_reply(5U, 45U, false, false);
    assert_reply(6U, 46U, true, false);
    assert_reply(9U, 49U, false, false);
    TEST_ASSERT_EQUAL_INT32(12, delivered[10].event.data.reply.value);
    assert_reply(12U, 52U, true, true);
    assert_reply(13U, 53U, true, true);
    TEST_ASSERT_EQUAL_UINT(2U, save_count);
    TEST_ASSERT_TRUE(persisted);
    TEST_ASSERT_EQUAL_UINT8(12U, persisted_settings.device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(0U, persisted_settings.presets[0].initial_program);
    TEST_ASSERT_EQUAL_UINT8(61U, persisted_settings.presets[1].initial_program);
    TEST_ASSERT_EQUAL_UINT(3U, activation_count);
    TEST_ASSERT_EQUAL_UINT(2U, preceding_saves[1]);
    TEST_ASSERT_EQUAL_UINT8(1U, activations[1].preset_number);
    TEST_ASSERT_EQUAL_UINT8(0U, activations[1].preset.initial_program);
    TEST_ASSERT_EQUAL_UINT8(2U, requested_config.preset_number);
    TEST_ASSERT_EQUAL_UINT8(61U, published_status.program);
}

static void retries_durable_reset_configuration_on_discard_after_resume_failure(void)
{
    static const performance_request_t requests[] = {{false, ERROR_CODE_OK, 0U}};
    static const ui_command_t script[] = {
        ACTION(UI_COMMAND_ENTER_SETTINGS, 60U),
        ACTION(UI_COMMAND_FACTORY_RESET, 61U),
        PARAMETER(UI_COMMAND_BEGIN_EDIT, 62U, UI_PARAMETER_MIDI_CHANNEL, 0U, 0),
        PARAMETER(UI_COMMAND_CANCEL_EDIT, 63U, UI_PARAMETER_MIDI_CHANNEL, 0U, 0),
        ACTION(UI_COMMAND_FACTORY_RESET, 64U),
        PARAMETER(UI_COMMAND_BEGIN_EDIT, 65U, UI_PARAMETER_MIDI_CHANNEL, 0U, 0),
        PARAMETER(UI_COMMAND_COMMIT_EDIT, 66U, UI_PARAMETER_MIDI_CHANNEL, 0U, 14),
        ACTION(UI_COMMAND_DISCARD_SETTINGS, 67U),
    };
    expected_requests = requests;
    expected_request_count = ARRAY_SIZE(requests);
    load_result = ERROR_CODE_OK;
    persisted_settings.device.midi_channel = 6U;
    persisted_settings.presets[0].initial_program = 77U;
    save_results[0] = ERROR_CODE_STORAGE;
    activation_results[1] = ERROR_CODE_TIMEOUT;
    start_controller_with_storage(&storage);
    run_commands(script, ARRAY_SIZE(script));

    assert_reply(1U, 61U, false, false);
    TEST_ASSERT_EQUAL_INT32(6, delivered[2].event.data.reply.value);
    assert_reply(4U, 64U, false, false);
    TEST_ASSERT_EQUAL_INT32(1, delivered[5].event.data.reply.value);
    assert_reply(7U, 67U, true, true);
    TEST_ASSERT_EQUAL_UINT(2U, save_count);
    TEST_ASSERT_EQUAL_UINT(3U, activation_count);
    TEST_ASSERT_EQUAL_UINT(2U, preceding_saves[1]);
    TEST_ASSERT_EQUAL_UINT(2U, preceding_saves[2]);
    TEST_ASSERT_EQUAL_UINT8(1U, requested_config.device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(1U, persisted_settings.device.midi_channel);
    TEST_ASSERT_EQUAL_UINT8(0U, published_status.program);
}

static void restores_active_preset_when_selection_fails(void)
{
    static const ui_command_t script[] = {PRESET(71U, 2U), PRESET(72U, 3U)};
    activation_results[1] = ERROR_CODE_IO;
    start_controller();
    run_commands(script, ARRAY_SIZE(script));

    assert_reply(0U, 71U, false, true);
    assert_reply(1U, 72U, true, true);
    TEST_ASSERT_EQUAL_UINT(4U, activation_count);
    TEST_ASSERT_EQUAL_UINT8(2U, activations[1].preset_number);
    TEST_ASSERT_EQUAL_UINT8(1U, activations[2].preset_number);
    TEST_ASSERT_EQUAL_UINT8(3U, published_status.preset);
    TEST_ASSERT_EQUAL_UINT(0U, save_count);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(enters_home_after_runtime_activation);
    RUN_TEST(reports_failure_instead_of_entering_home);
    RUN_TEST(forwards_inputs_in_fifo_order_and_reports_a_full_inbox);
    RUN_TEST(changes_mode_only_after_runtime_acknowledges_and_allows_retries);
    RUN_TEST(rejects_calibration_and_save_without_storage);
    RUN_TEST(boots_from_saved_settings_without_writing);
    RUN_TEST(edits_selected_preset_and_retries_a_failed_save);
    RUN_TEST(retries_durable_reset_configuration_on_discard_after_resume_failure);
    RUN_TEST(restores_active_preset_when_selection_fails);
    return UNITY_END();
}

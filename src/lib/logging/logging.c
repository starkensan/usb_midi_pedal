#include "lib/logging/logging.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "drivers/log_output/log_output.h"
#include "lib/rtos_wrapper/mutex.h"

enum {
    LOG_BUFFER_SIZE = 256,
};

static rtos_mutex_t log_mutex;

static const char *const level_names[] = {
    [LOG_LEVEL_ERROR] = "ERROR",
    [LOG_LEVEL_WARN] = "WARN",
    [LOG_LEVEL_INFO] = "INFO",
    [LOG_LEVEL_DEBUG] = "DEBUG",
};

static size_t bounded_length(const char *text, size_t maximum_length)
{
    size_t length = 0;

    while (length < maximum_length && text[length] != '\0') {
        ++length;
    }

    return length;
}

error_code_t logging_init(void)
{
    if (log_mutex.handle != NULL) {
        return ERROR_CODE_OK;
    }

    const error_code_t result = freertos_mutex_init(&log_mutex);
    if (result != ERROR_CODE_OK) {
        return result;
    }

    log_output_init();

    return ERROR_CODE_OK;
}

error_code_t logging_write(log_level_t level, const char *format, ...)
{
    error_code_t result;
    va_list arguments;

    va_start(arguments, format);
    result = logging_vwrite(level, format, arguments);
    va_end(arguments);

    return result;
}

error_code_t logging_vwrite(log_level_t level, const char *format, va_list arguments)
{
    char buffer[LOG_BUFFER_SIZE];
    int prefix_length;
    int message_length;
    size_t length;

    if (!log_level_is_valid(level)) {
        return ERROR_CODE_OUT_OF_RANGE;
    }

    if (format == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }

    if (!log_level_is_enabled(level, LOG_CONFIG_MIN_LEVEL)) {
        return ERROR_CODE_OK;
    }

    if (log_mutex.handle == NULL) {
        return ERROR_CODE_NOT_READY;
    }

    const error_code_t lock_result = mutex_lock_forever(&log_mutex);
    if (lock_result != ERROR_CODE_OK) {
        return lock_result;
    }

    prefix_length = snprintf(buffer, sizeof(buffer), "[%s] ", level_names[level]);
    if (prefix_length > 0 && (size_t)prefix_length < sizeof(buffer)) {
        message_length = vsnprintf(
            &buffer[prefix_length], sizeof(buffer) - (size_t)prefix_length - 2U, format, arguments);

        if (message_length >= 0) {
            length = bounded_length(buffer, sizeof(buffer) - 2U);
            buffer[length++] = '\r';
            buffer[length++] = '\n';
            buffer[length] = '\0';
            const error_code_t result = log_output_write(buffer, length);
            (void)mutex_unlock(&log_mutex);
            return result;
        }
    }

    (void)mutex_unlock(&log_mutex);
    return ERROR_CODE_IO;
}

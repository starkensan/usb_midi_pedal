#ifndef LIB_STATE_MACHINE_STATE_MACHINE_H
#define LIB_STATE_MACHINE_STATE_MACHINE_H

#include <stdbool.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include "error_code.h"

typedef uint32_t state_machine_state_t;
typedef uint32_t state_machine_event_t;
typedef bool (*state_machine_callback_t)(void *parameter);

typedef struct {
    bool transition;
    state_machine_state_t next_state;
    state_machine_callback_t callback;
    void *parameter;
} state_machine_cell_t;

#define SM_CELL_N() { .transition = false, .next_state = 0U, .callback = NULL, .parameter = NULL }
#define SM_CELL_T(state) { .transition = true, .next_state = (state), .callback = NULL, .parameter = NULL }
#define SM_CELL_C(fn, param) { .transition = false, .next_state = 0U, .callback = (fn), .parameter = (param) }
#define SM_CELL_B(state, fn, param) { .transition = true, .next_state = (state), .callback = (fn), .parameter = (param) }

typedef struct {
    const void *table;
    size_t event_count;
    size_t state_count;
    _Atomic(state_machine_state_t) current_state;
} state_machine_t;

error_code_t state_machine_init(state_machine_t *machine, const void *table,
                                size_t event_count, size_t state_count,
                                state_machine_state_t initial_state);
error_code_t state_machine_dispatch(state_machine_t *machine, state_machine_event_t event);
error_code_t state_machine_current_state(const state_machine_t *machine, state_machine_state_t *state);

#endif

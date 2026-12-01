#include "state_machine.h"

error_code_t state_machine_init(state_machine_t *machine, const void *table,
                                size_t event_count, size_t state_count,
                                state_machine_state_t initial_state)
{
    if ((machine == NULL) || (table == NULL) || (event_count == 0U) || (state_count == 0U)) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    if ((initial_state >= state_count) || (state_count > SIZE_MAX / sizeof(state_machine_cell_t))
        || (event_count > SIZE_MAX / (state_count * sizeof(state_machine_cell_t)))) {
        return ERROR_CODE_OUT_OF_RANGE;
    }
    const state_machine_cell_t (*cells)[state_count] = table;
    for (size_t event = 0U; event < event_count; ++event) {
        for (size_t state = 0U; state < state_count; ++state) {
            if (cells[event][state].transition && (cells[event][state].next_state >= state_count)) {
                return ERROR_CODE_OUT_OF_RANGE;
            }
        }
    }
    machine->table = table;
    machine->event_count = event_count;
    machine->state_count = state_count;
    machine->current_state = initial_state;
    return ERROR_CODE_OK;
}

error_code_t state_machine_dispatch(state_machine_t *machine, state_machine_event_t event)
{
    if (machine == NULL) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    if ((machine->table == NULL) || (machine->state_count == 0U) || (machine->event_count == 0U)) {
        return ERROR_CODE_NOT_READY;
    }
    if ((event >= machine->event_count) || (machine->current_state >= machine->state_count)) {
        return ERROR_CODE_OUT_OF_RANGE;
    }
    const state_machine_cell_t (*cells)[machine->state_count] = machine->table;
    const state_machine_cell_t *cell = &cells[event][machine->current_state];
    bool accepted = (cell->callback == NULL) || cell->callback(cell->parameter);
    if (cell->transition && accepted) {
        machine->current_state = cell->next_state;
    }
    return ERROR_CODE_OK;
}

error_code_t state_machine_current_state(const state_machine_t *machine, state_machine_state_t *state)
{
    if ((machine == NULL) || (state == NULL)) {
        return ERROR_CODE_INVALID_ARGUMENT;
    }
    if (machine->table == NULL) {
        return ERROR_CODE_NOT_READY;
    }
    *state = machine->current_state;
    return ERROR_CODE_OK;
}

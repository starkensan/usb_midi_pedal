#include "unity.h"
#include "lib/state_machine/state_machine.h"

static bool callback(void *parameter)
{
    return *(bool *)parameter;
}

void setUp(void) {}
void tearDown(void) {}

void test_cells_and_callback_result(void)
{
    bool accept = false;
    state_machine_state_t state;
    state_machine_t machine = {0};
    const state_machine_cell_t table[][2] = {
        {SM_CELL_N(), SM_CELL_N()},
        {SM_CELL_T(1U), SM_CELL_N()},
        {SM_CELL_N(), SM_CELL_C(callback, &accept)},
        {SM_CELL_N(), SM_CELL_B(0U, callback, &accept)},
    };
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, state_machine_init(&machine, table, 4U, 2U, 0U));
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, state_machine_dispatch(&machine, 0U));
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, state_machine_dispatch(&machine, 1U));
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, state_machine_dispatch(&machine, 2U));
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, state_machine_dispatch(&machine, 3U));
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, state_machine_current_state(&machine, &state));
    TEST_ASSERT_EQUAL_UINT32(1U, state);
    accept = true;
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, state_machine_dispatch(&machine, 3U));
    TEST_ASSERT_EQUAL(ERROR_CODE_OK, state_machine_current_state(&machine, &state));
    TEST_ASSERT_EQUAL_UINT32(0U, state);
    TEST_ASSERT_EQUAL(ERROR_CODE_OUT_OF_RANGE, state_machine_dispatch(&machine, 4U));
}

void test_invalid_transition(void)
{
    state_machine_t machine = {0};
    const state_machine_cell_t table[][1] = {{SM_CELL_T(1U)}};
    TEST_ASSERT_EQUAL(ERROR_CODE_OUT_OF_RANGE, state_machine_init(&machine, table, 1U, 1U, 0U));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_cells_and_callback_result);
    RUN_TEST(test_invalid_transition);
    return UNITY_END();
}

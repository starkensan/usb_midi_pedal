#ifndef TEST_MOCK_HARDWARE_I2C_H
#define TEST_MOCK_HARDWARE_I2C_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct i2c_inst i2c_inst_t;
typedef uint64_t absolute_time_t;
extern i2c_inst_t *i2c0;
#define i2c1 ((i2c_inst_t *)0)

unsigned int i2c_init(i2c_inst_t *i2c, unsigned int baudrate);
int i2c_write_blocking_until(i2c_inst_t *i2c, uint8_t address, const uint8_t *data,
                             size_t length, bool nostop, absolute_time_t until);
int i2c_read_blocking_until(i2c_inst_t *i2c, uint8_t address, uint8_t *data,
                            size_t length, bool nostop, absolute_time_t until);
int i2c_write_timeout_us(i2c_inst_t *i2c, uint8_t address, const uint8_t *data,
                         size_t length, bool nostop, unsigned int timeout_us);
int i2c_read_timeout_us(i2c_inst_t *i2c, uint8_t address, uint8_t *data,
                        size_t length, bool nostop, unsigned int timeout_us);

#endif /* TEST_MOCK_HARDWARE_I2C_H */

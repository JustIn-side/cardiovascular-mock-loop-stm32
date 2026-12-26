/**
 * @file    ina219.h
 * @brief   Minimal platform-independent INA219 high-side current/power driver
 *          for monitoring +12V_Pompe across the 0.100 Ohm shunt resistor.
 */

#ifndef INA219_H
#define INA219_H

#include <stdint.h>
#include <stdbool.h>

typedef int (*ina219_i2c_read_fn)(uint8_t addr, uint8_t reg, uint8_t *buf, uint16_t len);
typedef int (*ina219_i2c_write_fn)(uint8_t addr, uint8_t reg, const uint8_t *buf, uint16_t len);

typedef struct {
    uint8_t             addr_7bit;
    float               shunt_ohm;
    ina219_i2c_read_fn  i2c_read;
    ina219_i2c_write_fn i2c_write;
} ina219_dev_t;

typedef struct {
    float bus_voltage_v;
    float shunt_voltage_mv;
    float current_a;
    float power_w;
    bool  fault_overcurrent;
    bool  fault_dry_run;
} ina219_reading_t;

int ina219_init(const ina219_dev_t *dev);
int ina219_read_telemetry(const ina219_dev_t *dev, bool systole_active, ina219_reading_t *out);

#endif /* INA219_H */

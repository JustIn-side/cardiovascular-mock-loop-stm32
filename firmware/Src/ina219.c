/**
 * @file    ina219.c
 * @brief   INA219 I2C1 driver implementation (bus voltage, shunt current, faults).
 */

#include "ina219.h"
#include "cardiac_config.h"

#define INA219_REG_CONFIG      0x00U
#define INA219_REG_SHUNT_V     0x01U
#define INA219_REG_BUS_V       0x02U

/* 16 V / 320 mV PGA range, 12-bit continuous shunt + bus conversion */
#define INA219_CONFIG_DEFAULT  0x099FU

static uint16_t read_u16_be(const ina219_dev_t *dev, uint8_t reg, int *err)
{
    uint8_t buf[2] = {0U, 0U};
    *err = dev->i2c_read(dev->addr_7bit, reg, buf, 2U);
    return (uint16_t)(((uint16_t)buf[0] << 8) | buf[1]);
}

int ina219_init(const ina219_dev_t *dev)
{
    if (dev == 0 || dev->i2c_write == 0) {
        return -1;
    }
    uint8_t cfg[2] = {
        (uint8_t)(INA219_CONFIG_DEFAULT >> 8),
        (uint8_t)(INA219_CONFIG_DEFAULT & 0xFFU)
    };
    return dev->i2c_write(dev->addr_7bit, INA219_REG_CONFIG, cfg, 2U);
}

int ina219_read_telemetry(const ina219_dev_t *dev, bool systole_active, ina219_reading_t *out)
{
    if (dev == 0 || out == 0 || dev->i2c_read == 0 || dev->shunt_ohm <= 0.0f) {
        return -1;
    }

    int err = 0;
    int16_t raw_shunt = (int16_t)read_u16_be(dev, INA219_REG_SHUNT_V, &err);
    if (err != 0) {
        return err;
    }
    uint16_t raw_bus = read_u16_be(dev, INA219_REG_BUS_V, &err);
    if (err != 0) {
        return err;
    }

    /* Datasheet LSBs: Shunt = 10 uV/LSB; Bus (bits 15:3) = 4 mV/LSB */
    float shunt_v = (float)raw_shunt * 10.0e-6f;
    float bus_v   = (float)(raw_bus >> 3) * 0.004f;
    float curr_a  = shunt_v / dev->shunt_ohm;

    out->shunt_voltage_mv  = shunt_v * 1000.0f;
    out->bus_voltage_v     = bus_v;
    out->current_a         = curr_a;
    out->power_w           = bus_v * curr_a;
    out->fault_overcurrent = (curr_a > PUMP_STALL_LIMIT_A);
    out->fault_dry_run     = (systole_active && curr_a < PUMP_DRYRUN_MIN_A);

    return 0;
}

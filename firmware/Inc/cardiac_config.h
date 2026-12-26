/**
 * @file    cardiac_config.h
 * @brief   Pinout, AFE calibration constants, and hemodynamic regime presets
 *          for the 4-Chamber Cardiovascular Simulator (STM32 Nucleo-F446RE).
 * @author  Iustin Loghin (UTCN - CTI, MES Project)
 */

#ifndef CARDIAC_CONFIG_H
#define CARDIAC_CONFIG_H

#include <stdint.h>

/* ── Timing & Actuation (TIM1 on PA8/PA9 -> IRLZ44N Q1/Q2) ───────────────── */
#define CTRL_TICK_HZ             1000U      /* 1 kHz cardiac FSM update      */
#define PWM_CARRIER_HZ          25000U      /* 25 kHz quiet motor carrier    */
#define PUMP_DEADZONE_PCT        20.0f      /* Brushed DC start threshold    */
#define ADC_OSR_SAMPLES            16U      /* 16 kHz -> 1 kHz boxcar average*/

/* ── Analog Front-End Constants (SchemaElectrica.kicad_sch) ──────────────── */
#define ADC_VREF_V                3.30f
#define ADC_MAX_COUNTS         4095.0f
#define VREF_1V65_NOM_V           1.65f     /* R9/R10 divider + MCP6002 U2B  */
#define AD623_GAIN               22.2766f   /* 1 + 100k / 4.7k (R5)          */
#define MPS20N_SENS_V_PER_MMHG    0.00011f  /* Nominal 0.11 mV/mmHg @ 3.3 V  */
#define AUTOZERO_SAMPLE_COUNT   256U

/* ── INA219 High-Side Shunt Telemetry (I2C1 PB8/PB9, addr 0x40) ──────────── */
#define INA219_I2C_ADDR_7BIT      0x40U
#define INA219_SHUNT_OHM          0.100f
#define PUMP_STALL_LIMIT_A        1.80f
#define PUMP_DRYRUN_MIN_A         0.08f     /* Flagged during active systole */

typedef enum {
    REGIME_RSN = 0,  /* Normal Sinus Rhythm (75 BPM)         */
    REGIME_RVS,      /* Hypertension / Elevated RVS (75 BPM) */
    REGIME_ICS,      /* Systolic Heart Failure (95 BPM)      */
    REGIME_SAO       /* Aortic Stenosis (78 BPM)             */
} cardiac_regime_t;

typedef struct {
    cardiac_regime_t id;
    uint16_t rr_period_ms;
    uint16_t civ_end_ms;
    uint16_t eject_end_ms;
    uint16_t riv_end_ms;
    uint16_t fill_end_ms;
    float    lv_peak_duty_pct;
    float    rv_peak_duty_pct;
} regime_profile_t;

#endif /* CARDIAC_CONFIG_H */

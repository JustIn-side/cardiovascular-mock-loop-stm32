/**
 * @file    cardiac_controller.h
 * @brief   1 kHz 5-phase cardiac cycle FSM, 16x ADC oversampling accumulator,
 *          and startup auto-zero offset calibration against VREF_1V65.
 */

#ifndef CARDIAC_CONTROLLER_H
#define CARDIAC_CONTROLLER_H

#include "cardiac_config.h"
#include <stdbool.h>

typedef enum {
    PHASE_CIV = 0,          /* 0–50 ms   Isovolumetric contraction */
    PHASE_EJECTION,         /* 50–313 ms Systolic ejection         */
    PHASE_RIV,              /* 313–380 ms Isovolumetric relaxation */
    PHASE_PASSIVE_FILL,     /* 380–680 ms Passive diastolic fill   */
    PHASE_ATRIAL_SYSTOLE    /* 680–800 ms Atrial systole           */
} cardiac_phase_t;

typedef struct {
    cardiac_regime_t regime;
    cardiac_phase_t  phase;
    uint16_t         cycle_ms;
    float            pressure_zero_v;
    float            piezo_zero_v;
    float            sensitivity_v_per_mmhg;
    uint32_t         pres_acc;
    uint32_t         piezo_acc;
    uint8_t          osr_count;
} cardiac_ctrl_t;

typedef struct {
    cardiac_phase_t phase;
    float           pwm_lv_pct;
    float           pwm_rv_pct;
    bool            systole_active;
} cardiac_pwm_cmd_t;

void cardiac_ctrl_init(cardiac_ctrl_t *ctrl, cardiac_regime_t regime);
void cardiac_ctrl_set_regime(cardiac_ctrl_t *ctrl, cardiac_regime_t regime);
void cardiac_ctrl_calibrate_zero(cardiac_ctrl_t *ctrl, float mean_pres_v, float mean_piezo_v);
cardiac_pwm_cmd_t cardiac_ctrl_step_1khz(cardiac_ctrl_t *ctrl);
bool cardiac_ctrl_push_adc_sample(cardiac_ctrl_t *ctrl,
                                  uint16_t raw_pres_12b,
                                  uint16_t raw_piezo_12b,
                                  float *out_pressure_mmhg,
                                  float *out_pcg_v);

#endif /* CARDIAC_CONTROLLER_H */

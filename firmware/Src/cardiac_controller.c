/**
 * @file    cardiac_controller.c
 * @brief   Deterministic 1 kHz cardiac state machine and ADC post-processing.
 */

#include "cardiac_controller.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846f
#endif

static const regime_profile_t kRegimes[] = {
    /* id,         T_RR, CIV, EJ,  RIV, FILL, LV%,   RV%   */
    { REGIME_RSN,  800U, 50U, 313U, 380U, 680U, 82.0f, 55.0f },
    { REGIME_RVS,  800U, 50U, 313U, 380U, 680U, 88.0f, 55.0f },
    { REGIME_ICS,  632U, 45U, 250U, 315U, 535U, 58.0f, 45.0f },
    { REGIME_SAO,  769U, 50U, 315U, 380U, 650U, 92.0f, 55.0f },
};

static float counts_to_volts(float counts)
{
    return (counts / ADC_MAX_COUNTS) * ADC_VREF_V;
}

void cardiac_ctrl_init(cardiac_ctrl_t *ctrl, cardiac_regime_t regime)
{
    ctrl->regime                 = regime;
    ctrl->phase                  = PHASE_CIV;
    ctrl->cycle_ms               = 0U;
    ctrl->pressure_zero_v        = VREF_1V65_NOM_V;
    ctrl->piezo_zero_v           = VREF_1V65_NOM_V;
    ctrl->sensitivity_v_per_mmhg = MPS20N_SENS_V_PER_MMHG;
    ctrl->pres_acc               = 0U;
    ctrl->piezo_acc              = 0U;
    ctrl->osr_count              = 0U;
}

void cardiac_ctrl_set_regime(cardiac_ctrl_t *ctrl, cardiac_regime_t regime)
{
    ctrl->regime = regime;
}

void cardiac_ctrl_calibrate_zero(cardiac_ctrl_t *ctrl, float mean_pres_v, float mean_piezo_v)
{
    /* Removes static MPS20N0040D bridge offset (+/-20 mV * 22.28) numerically */
    ctrl->pressure_zero_v = mean_pres_v;
    ctrl->piezo_zero_v    = mean_piezo_v;
}

cardiac_pwm_cmd_t cardiac_ctrl_step_1khz(cardiac_ctrl_t *ctrl)
{
    const regime_profile_t *p = &kRegimes[ctrl->regime];
    const uint16_t t = ctrl->cycle_ms;
    cardiac_pwm_cmd_t cmd = { PHASE_PASSIVE_FILL, 0.0f, 0.0f, false };

    if (t < p->civ_end_ms) {
        float frac = (float)t / (float)p->civ_end_ms;
        cmd.phase          = PHASE_CIV;
        cmd.pwm_lv_pct     = p->lv_peak_duty_pct * frac;
        cmd.pwm_rv_pct     = p->rv_peak_duty_pct * frac;
        cmd.systole_active = true;
    } else if (t < p->eject_end_ms) {
        float frac = (float)(t - p->civ_end_ms) / (float)(p->eject_end_ms - p->civ_end_ms);
        float env  = 0.65f + 0.35f * sinf((float)M_PI * frac);
        cmd.phase          = PHASE_EJECTION;
        cmd.pwm_lv_pct     = p->lv_peak_duty_pct * env;
        cmd.pwm_rv_pct     = p->rv_peak_duty_pct * env;
        cmd.systole_active = true;
    } else if (t < p->riv_end_ms) {
        cmd.phase = PHASE_RIV;
    } else if (t < p->fill_end_ms) {
        cmd.phase = PHASE_PASSIVE_FILL;
    } else {
        cmd.phase = PHASE_ATRIAL_SYSTOLE;
    }

    ctrl->phase = cmd.phase;
    ctrl->cycle_ms = (uint16_t)((t + 1U) % p->rr_period_ms);
    return cmd;
}

bool cardiac_ctrl_push_adc_sample(cardiac_ctrl_t *ctrl,
                                  uint16_t raw_pres_12b,
                                  uint16_t raw_piezo_12b,
                                  float *out_pressure_mmhg,
                                  float *out_pcg_v)
{
    /* 16x boxcar oversampling at 16 kHz yields notches at k*1 kHz (incl. 25 kHz PWM) */
    ctrl->pres_acc  += raw_pres_12b;
    ctrl->piezo_acc += raw_piezo_12b;
    ctrl->osr_count++;

    if (ctrl->osr_count < ADC_OSR_SAMPLES) {
        return false;
    }

    float avg_pres_v  = counts_to_volts((float)ctrl->pres_acc / (float)ADC_OSR_SAMPLES);
    float avg_piezo_v = counts_to_volts((float)ctrl->piezo_acc / (float)ADC_OSR_SAMPLES);

    ctrl->pres_acc  = 0U;
    ctrl->piezo_acc = 0U;
    ctrl->osr_count = 0U;

    *out_pressure_mmhg = (avg_pres_v - ctrl->pressure_zero_v) /
                         (AD623_GAIN * ctrl->sensitivity_v_per_mmhg);
    *out_pcg_v         = avg_piezo_v - ctrl->piezo_zero_v;
    return true;
}

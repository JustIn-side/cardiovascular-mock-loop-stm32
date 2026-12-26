"""Closed-loop lumped-parameter cardiovascular mock-loop solver & analog Bode calculator.

Reproduces the 4 hemodynamic regimes (RSN, RVS, ICS, SAo), AD623 aortic pressure
conditioning chain, and MCP6002 U2A piezoelectric PCG bandpass response documented
in the UTCN MES technical report (Dec 2026).

Usage:
    python simulation/cardiovascular_model.py
    python simulation/cardiovascular_model.py --export-csv
"""

from __future__ import annotations

import argparse
import csv
from dataclasses import dataclass
from pathlib import Path
import numpy as np

# ── Hardware & Analog Front-End Constants (from KiCad SchemaElectrica.kicad_sch) ──
VDD_3V3 = 3.30
VREF_1V65 = VDD_3V3 * (100e3 / (100e3 + 100e3))  # Eq. 2.1: 1.65 V buffered by U2B

R5_GAIN_OHM = 4.7e3
G_AD623 = 1.0 + 100e3 / R5_GAIN_OHM               # Eq. 2.2: ~22.28 V/V

R11_CLAMP_OHM = 1.0e3
R12_FILT_OHM = 3.3e3
C5_FILT_F = 1.0e-6
FC_PRES_NOM_HZ = 1.0 / (2.0 * np.pi * R12_FILT_OHM * C5_FILT_F)
FC_PRES_EFF_HZ = 1.0 / (2.0 * np.pi * (R11_CLAMP_OHM + R12_FILT_OHM) * C5_FILT_F)

R6_PIEZO_OHM = 4.7e3
RF1_PIEZO_OHM = 47.0e3
CF1_PIEZO_F = 15.0e-9
R7_BIAS_OHM = 1.0e6
CP_PIEZO_F = 15.0e-9
G_PIEZO = 1.0 + RF1_PIEZO_OHM / R6_PIEZO_OHM      # Eq. 2.4: 11.0 (20.83 dB)
FL_PIEZO_HZ = 1.0 / (2.0 * np.pi * R7_BIAS_OHM * CP_PIEZO_F)
FC_PIEZO_HZ = 1.0 / (2.0 * np.pi * RF1_PIEZO_OHM * CF1_PIEZO_F)

K_V_SCALE = 8.0                                    # Volumetric scaling factor (phys -> bench)
S_NOM_MV_PER_MMHG = 0.11                           # MPS20N0040D nominal @ 3.3 V
S_MAX_MV_PER_MMHG = 0.22                           # Upper-lot sensitivity @ 3.3 V
OFFSET_WORST_V = 0.020                             # +/-20 mV max bridge offset


@dataclass(frozen=True)
class RegimeParams:
    name: str
    hr_bpm: float
    e_max: float         # Peak LV elastance [mmHg/mL]
    e_min: float         # Diastolic LV elastance [mmHg/mL]
    v_0: float           # Unstressed LV volume [mL]
    r_sys: float         # Systemic vascular resistance [mmHg*s/mL]
    r_ao_valve: float    # Aortic valve resistance [mmHg*s/mL]
    c_art: float         # Arterial Windkessel compliance [mL/mmHg]
    p_la: float          # Left atrial preload pressure [mmHg]
    p_ven: float         # Venous return pressure [mmHg]


REGIMES = [
    RegimeParams("RSN (Normal)", 75.0, 2.35, 0.06, 10.0, 1.12, 0.025, 0.90, 9.6, 2.0),
    RegimeParams("RVS (Hypertension)", 75.0, 2.75, 0.07, 10.0, 1.72, 0.025, 0.88, 10.4, 2.0),
    RegimeParams("ICS (Systolic HF)", 95.0, 1.32, 0.075, 18.0, 1.12, 0.025, 0.92, 13.0, 2.0),
    RegimeParams("SAo (Aortic Stenosis)", 78.0, 3.05, 0.065, 10.0, 1.12, 0.145, 0.90, 10.2, 2.0),
]


def elastance(t_mod: float, t_rr: float, e_max: float, e_min: float) -> float:
    """Normalized double-Hill style ventricular elastance curve."""
    t_sys = 0.313 * (t_rr / 0.800) ** 0.55
    t_rel = 0.067 * (t_rr / 0.800) ** 0.55
    if t_mod < t_sys:
        phase = t_mod / t_sys
        act = np.sin(0.5 * np.pi * phase) ** 1.6
    elif t_mod < t_sys + t_rel:
        phase = (t_mod - t_sys) / t_rel
        act = np.cos(0.5 * np.pi * phase) ** 2.0
    else:
        act = 0.0
    return e_min + (e_max - e_min) * act


def simulate_regime(cfg: RegimeParams, n_cycles: int = 12, dt: float = 0.0005) -> dict:
    """Integrate closed-loop LV + passive check valves + 2-element Windkessel model."""
    t_rr = 60.0 / cfg.hr_bpm
    steps_per_cycle = int(round(t_rr / dt))
    total_steps = n_cycles * steps_per_cycle

    v_lv = 115.0
    p_ao = 80.0
    r_mitral = 0.025

    t_last = np.zeros(steps_per_cycle)
    p_lv_last = np.zeros(steps_per_cycle)
    p_ao_last = np.zeros(steps_per_cycle)
    v_lv_last = np.zeros(steps_per_cycle)

    tau_filt = (R11_CLAMP_OHM + R12_FILT_OHM) * C5_FILT_F
    alpha = dt / (tau_filt + dt)
    p_ao_filt = p_ao

    for i in range(total_steps):
        idx = i % steps_per_cycle
        t_mod = idx * dt
        el = elastance(t_mod, t_rr, cfg.e_max, cfg.e_min)
        p_lv = el * max(v_lv - cfg.v_0, 0.0)

        q_in = max(0.0, (cfg.p_la - p_lv) / r_mitral)
        q_ao = max(0.0, (p_lv - p_ao) / cfg.r_ao_valve)
        q_sys = (p_ao - cfg.p_ven) / cfg.r_sys

        v_lv += (q_in - q_ao) * dt
        p_ao += ((q_ao - q_sys) / cfg.c_art) * dt
        p_ao_filt += alpha * (p_ao - p_ao_filt)

        if i >= (n_cycles - 1) * steps_per_cycle:
            t_last[idx] = t_mod
            p_lv_last[idx] = p_lv
            p_ao_last[idx] = p_ao_filt
            v_lv_last[idx] = v_lv

    edv = float(np.max(v_lv_last))
    esv = float(np.min(v_lv_last))
    sv = edv - esv
    ef = 100.0 * sv / edv
    co = sv * cfg.hr_bpm / 1000.0
    p_lv_peak = float(np.max(p_lv_last))
    p_ao_sys = float(np.max(p_ao_last))
    p_ao_dia = float(np.min(p_ao_last))
    map_ao = float(np.mean(p_ao_last))
    grad_sys = p_lv_peak - p_ao_sys

    adc_nom = VREF_1V65 + G_AD623 * (S_NOM_MV_PER_MMHG * 1e-3) * p_ao_last
    adc_max_lot_peak = VREF_1V65 + G_AD623 * (S_MAX_MV_PER_MMHG * 1e-3) * p_ao_sys
    adc_worst_peak = VREF_1V65 + G_AD623 * (S_MAX_MV_PER_MMHG * 1e-3 * p_ao_sys + OFFSET_WORST_V)

    return {
        "name": cfg.name,
        "hr_bpm": cfg.hr_bpm,
        "sv_phys_ml": sv,
        "sv_bench_ml": sv / K_V_SCALE,
        "ef_pct": ef,
        "co_phys_lpm": co,
        "co_bench_lpm": co / K_V_SCALE,
        "p_lv_peak": p_lv_peak,
        "p_ao_sys": p_ao_sys,
        "p_ao_dia": p_ao_dia,
        "map_ao": map_ao,
        "grad_sys": grad_sys,
        "adc_min_v": float(np.min(adc_nom)),
        "adc_max_v": float(np.max(adc_nom)),
        "adc_max_lot_peak_v": adc_max_lot_peak,
        "adc_worst_peak_v": adc_worst_peak,
        "t": t_last,
        "p_lv": p_lv_last,
        "p_ao": p_ao_last,
        "adc_nom": adc_nom,
    }


def compute_bode_checkpoints() -> dict[str, float]:
    """Compute exact magnitude [dB] checkpoints for U2A piezo and pressure RC filter."""
    def piezo_gain_db(f_hz: float) -> float:
        s = 1j * 2.0 * np.pi * f_hz
        h_hp = (s * R7_BIAS_OHM * CP_PIEZO_F) / (1.0 + s * R7_BIAS_OHM * CP_PIEZO_F)
        z_f = RF1_PIEZO_OHM / (1.0 + s * RF1_PIEZO_OHM * CF1_PIEZO_F)
        h_amp = 1.0 + z_f / R6_PIEZO_OHM
        return float(20.0 * np.log10(np.abs(h_hp * h_amp)))

    def pres_rc_db(f_hz: float) -> float:
        s = 1j * 2.0 * np.pi * f_hz
        h_rc = 1.0 / (1.0 + s * (R11_CLAMP_OHM + R12_FILT_OHM) * C5_FILT_F)
        return float(20.0 * np.log10(np.abs(h_rc)))

    return {
        "piezo_passband_db": float(20.0 * np.log10(G_PIEZO)),
        "piezo_nyquist_500hz_db": piezo_gain_db(500.0),
        "piezo_pwm_25khz_db": piezo_gain_db(25_000.0),
        "pres_fc_eff_db": pres_rc_db(FC_PRES_EFF_HZ),
        "pres_500hz_db": pres_rc_db(500.0),
    }


def main() -> None:
    parser = argparse.ArgumentParser(description="Cardiovascular mock-loop & AFE simulator")
    parser.add_argument("--export-csv", action="store_true", help="Write simulated cycle CSVs")
    args = parser.parse_args()

    print("=== Analog Front-End Verification (SchemaElectrica.kicad_sch) ===")
    print(f"VREF_1V65   : {VREF_1V65:.3f} V")
    print(f"G_AD623     : {G_AD623:.2f} V/V (R5 = {R5_GAIN_OHM/1e3:.1f} kOhm)")
    print(f"fc_pres nom : {FC_PRES_NOM_HZ:.1f} Hz | eff (R11+R12): {FC_PRES_EFF_HZ:.1f} Hz")
    print(f"Piezo U2A   : G = {G_PIEZO:.1f} ({20*np.log10(G_PIEZO):.2f} dB) | "
          f"fL = {FL_PIEZO_HZ:.1f} Hz | fc = {FC_PIEZO_HZ:.1f} Hz")

    bode = compute_bode_checkpoints()
    print(f"Bode U2A    : @500 Hz = {bode['piezo_nyquist_500hz_db']:.2f} dB "
          f"({bode['piezo_nyquist_500hz_db'] - bode['piezo_passband_db']:.2f} dB rel) | "
          f"@25 kHz = {bode['piezo_pwm_25khz_db']:.2f} dB (G -> 1)")
    print(f"Bode Pres   : @37.0 Hz = {bode['pres_fc_eff_db']:.2f} dB | @500 Hz = {bode['pres_500hz_db']:.2f} dB\n")

    print("=== Closed-Loop Hemodynamic Simulation (4 Regimes, k_V = 8.0) ===")
    header = (
        f"{'Regime':<22} {'HR':>5} {'SV(b)':>7} {'EF%':>6} {'CO(b)':>7} "
        f"{'P_Ao sys/dia':>14} {'dP':>6} {'ADC nom [V]':>15} {'Worst [V]':>10}"
    )
    print(header)
    print("-" * len(header))

    out_dir = Path(__file__).resolve().parent / "exports"
    for cfg in REGIMES:
        res = simulate_regime(cfg)
        print(
            f"{res['name']:<22} {res['hr_bpm']:>5.1f} {res['sv_bench_ml']:>7.2f} "
            f"{res['ef_pct']:>6.1f} {res['co_bench_lpm']:>7.3f} "
            f"{res['p_ao_sys']:>6.1f}/{res['p_ao_dia']:<6.1f} {res['grad_sys']:>6.1f} "
            f"{res['adc_min_v']:>6.3f}–{res['adc_max_v']:<6.3f} {res['adc_worst_peak_v']:>10.3f}"
        )
        assert res["adc_worst_peak_v"] < VDD_3V3, f"ADC saturation in {res['name']}"

        if args.export_csv:
            out_dir.mkdir(parents=True, exist_ok=True)
            slug = cfg.name.split()[0].lower()
            csv_path = out_dir / f"regime_{slug}.csv"
            with csv_path.open("w", newline="", encoding="utf-8") as fh:
                w = csv.writer(fh)
                w.writerow(["time_s", "p_lv_mmhg", "p_ao_mmhg", "adc_presiune_aorta_v"])
                for t_i, plv_i, pao_i, adc_i in zip(res["t"], res["p_lv"], res["p_ao"], res["adc_nom"]):
                    w.writerow([f"{t_i:.5f}", f"{plv_i:.3f}", f"{pao_i:.3f}", f"{adc_i:.5f}"])

    if args.export_csv:
        print(f"\nExported regime CSVs to {out_dir}")


if __name__ == "__main__":
    main()

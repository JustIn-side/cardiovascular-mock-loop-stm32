# Bench Verification & Metrological Checklist

Prepared from Appendix Tables **A.1** and **A.2** of the UTCN MES technical report (`Documentatie_Simulator_Cardiovascular_RO.pdf`) for physical assembly validation.

## Table A.1 — Electrical & Metrological Verification

| Block / Probe Point | Design Criterion (Section 2.2) | Measured | Deviation | Status |
| :--- | :--- | :---: | :---: | :---: |
| Power Rails | `+12V_Pompe ≈ 12.0 V`; USB `+5V`, `+3V3` stable | ___ | ___ | `[ ]` |
| `VREF_1V65` (`U2B` pin 7) | `1.65 V ± 0.02 V` vs. `GNDA` (low impedance) | ___ | ___ | `[ ]` |
| Aortic Pressure (`U1`, `R5 = 4.7 kΩ`) | `G = 22.28`, `f_c,eff ≈ 37.0 Hz`, linear `0–150 cm H₂O` | ___ | ___ | `[ ]` |
| ADC Clamping (`R11`, `D5`) | `ADC_Presiune_Aorta < 3.6 V` during forced `U1` saturation | ___ | ___ | `[ ]` |
| Piezo Stage (`U2A`, `Cf1 = 15 nF`) | `G = 11 (20.8 dB)`, `f_c = 225.8 Hz`, zero clipping `> 3.3 V` | ___ | ___ | `[ ]` |
| Pump Telemetry (`INA219`, `J3`) | Valid `I2C` read (`0x40`); confirm `D1/D2` & `C6/C7` snubbing | ___ | ___ | `[ ]` |

## Table A.2 — Hemodynamic Functional Validation

| Functional Test | Simulation Target (Table 2.3) | Measured | Deviation | Status |
| :--- | :--- | :---: | :---: | :---: |
| **`RSN` (75 BPM)** | `P_Ao ≈ 128/69 mmHg`, visible dicrotic notch | ___ | ___ | `[ ]` |
| **`RVS` (tightened clamp)** | `PAM ≈ 132 mmHg`, elevated `INA219` current | ___ | ___ | `[ ]` |
| **`ICS` (reduced PWM)** | Systolic `P_Ao ≈ 120 mmHg`, lower pump current vs. `RSN` | ___ | ___ | `[ ]` |
| **`SAo` (clamp downstream `V_A`)** | Attenuated aortic pulse, acoustic murmur captured on `J6` | ___ | ___ | `[ ]` |
| **Software Auto-Zero** | Zero static offset relative to `VREF_1V65` at `P = 0` | ___ | ___ | `[ ]` |

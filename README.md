# 4-Chamber Electromechanical & Hydraulic Cardiovascular Simulator

![MCU](https://img.shields.io/badge/MCU-STM32F446RE%20(Cortex--M4)-03234B?style=flat-square)
![EDA](https://img.shields.io/badge/EDA-KiCad%2010.0.8-314CB0?style=flat-square)
![AFE](https://img.shields.io/badge/Analog%20Front--End-AD623%20%7C%20MCP6002-007A78?style=flat-square)
![Telemetry](https://img.shields.io/badge/Power%20Telemetry-INA219%20(I2C)-B22222?style=flat-square)
![Model](https://img.shields.io/badge/Model-Python%20%7C%20NumPy-3776AB?style=flat-square)
![License](https://img.shields.io/badge/License-MIT-blue?style=flat-square)

A compact benchtop **4-chamber cardiovascular mock circulatory loop** integrating mixed-signal biomedical instrumentation (`KiCad 10.0.8`), real-time `STM32 Nucleo-F446RE` actuation/acquisition firmware architecture, and closed-loop numerical hemodynamic modeling across four physiological and pathological regimes. Developed for *Electronic Measurements and Sensors (MES)* at the **Technical University of Cluj-Napoca (UTCN)**, Faculty of Automation and Computer Science (`CTI`, Year II, Group `30225`).

> [!NOTE]
> **Project Stage & Documentation Scope:** This repository documents the **complete electrical schematic design (`SchemaElectrica.kicad_sch`), BOM budgeting (`555.90 RON` / `~112 EUR`), firmware control architecture, and closed-loop numerical modeling across 4 hemodynamic regimes**. Physical bench assembly and experimental metrological validation are prepared via Appendix verification sheets (`docs/bench_verification_checklist.md`, Tables `A.1` & `A.2`). Full 16-page Romanian technical report: [`docs/Documentatie_Simulator_Cardiovascular_RO.pdf`](docs/Documentatie_Simulator_Cardiovascular_RO.pdf).

---

## 1. Hydraulic Mock Circulatory Loop Architecture

Commercial closed-loop cardiovascular testbeds cost thousands of euros and occupy laboratory racks. This prototype scales cardiac volumes down while preserving **1:1 physiological pressures (`0–180 mmHg`)**:

| Parameter | Design Value | Rationale |
| :--- | :--- | :--- |
| **Blood-analog fluid** | `62%` distilled water + `38%` vegetable glycerin | Dynamic viscosity `μ ≈ 3.5 mPa·s` at room temperature (matches blood) |
| **Pressure scale** | **`1 : 1`** (`0–180 mmHg`) | Direct physiological sensor range (`MPS20N0040D`, `0–40 kPa`) |
| **Volumetric scale factor** | **`k_V = 8.0`** | `67.2 mL` physiological SV ↔ `8.4 mL` bench SV (`0.63 L/min` mean systemic flow) |
| **Heart chambers & valves** | `AD`, `AS` open atrial reservoirs; `VD` (`J4`), `VS` (`J2`) `12 V` diaphragm pumps; 4× Ø6 mm passive check valves (`V_T`, `V_P`, `V_M`, `V_A`) | Separates pulmonary and systemic circuits with automatic ΔP > 0 opening |
| **Arterial compliance** | `60 mL` syringe **Windkessel** air-cushion chamber + calibrated diastolic bleed capillary | Sustains diastolic aortic pressure while pumps are OFF |
| **Pathology tuning** | Two screw clamps (**`RVS`** & **`SAo`**) | Models Systemic Vascular Resistance (hypertension) and Aortic Stenosis |

---

## 2. Full KiCad Electrical Schematic (`SchemaElectrica.kicad_sch`)

<p align="center">
  <img src="docs/figures/fig2_2_kicad_schematic.png" alt="KiCad 10.0.8 Electrical Schematic of the Cardiovascular Simulator" width="900">
</p>

### Signal Chain & Star-Ground Isolation (`NT1`)

```mermaid
flowchart LR
    PSU["12 V / 5 A PSU<br/>(J1, F1 = 5 A)"] --> INA["INA219 High-Side<br/>0.100 Ohm Shunt (J3)"]
    INA -->|"+12V_Pompe"| PUMPS["LV (J2) & RV (J4)<br/>12 V Diaphragm Pumps<br/>1N5822 + 100 nF"]
    PUMPS --> MOSFET["IRLZ44N Low-Side<br/>25 kHz PWM (Q1, Q2)"]
    MOSFET --> GND["Power Return<br/>GND"]

    GND --- NT1(("NT1<br/>NetTie_2<br/>Star Point")) --- GNDA["Analog Return<br/>GNDA"]

    MPS["MPS20N0040D<br/>Wheatstone Bridge (J5)"] --> AD623["AD623 (+5 V Supply)<br/>G = 22.28, Ref = 1.65 V"]
    AD623 --> PFILT["BAT85 Clamp +<br/>RC Filter (fc,eff = 37.0 Hz)"]

    PIEZO["Ø27 mm Piezo Disc (J6)<br/>R7 = 1 MOhm (fL = 10.6 Hz)"] --> PCLAMP["R8 = 10 kOhm +<br/>Dual BAT85 Clamp"]
    PCLAMP --> U2A["MCP6002 U2A (+3.3 V)<br/>G = 11, fc = 225.8 Hz"]

    USB["Nucleo-F446RE<br/>USB +5 V / +3.3 V<br/>(&lt;25 mA Analog Load)"] --> U2B["MCP6002 U2B<br/>VREF_1V65 Buffer"]
    U2B --> AD623
    U2B --> PIEZO

    MCU["STM32 Nucleo-F446RE"] -->|"PA8, PA9 (TIM1)"| MOSFET
    PFILT -->|"PA0 (ADC1_IN0)"| MCU
    U2A -->|"PB0 (ADC1_IN8)"| MCU
    INA <-->|"PB8, PB9 (I2C1, 0x40)"| MCU
```

### STM32 Nucleo-F446RE Interconnect Pinout (`J7` & `J8`)

| Connector / Stage | Schematic Net | Nucleo-F446RE Pin | Function & Key Specs |
| :--- | :--- | :--- | :--- |
| **`J7` (Power)** | `+5V`, `+3V3`, `GNDA` | `5V`, `3V3`, `GND` | USB-derived low-noise rails (`<25 mA`); single analog reference `GNDA` |
| **`J7` (I2C Bus)** | `I2C_Curent_SCL`, `SDA` | `PB8`, `PB9` (`I2C1`) | `INA219` (`J3`, addr `0x40`) bus voltage & total pump current |
| **`U1 / R12 / C5`** | `ADC_Presiune_Aorta` | `PA0` (`ADC1_IN0`) | Conditioned aortic pressure (`G = 22.28`, `f_c,eff = 37.0 Hz`, `1.65 V` bias) |
| **`J7` (Piezo)** | `ADC_Piezo_Cardiac` | `PB0` (`ADC1_IN8`) | Cardiac acoustic PCG (`U2A`, `G = 11`, `10.6–225.8 Hz`, `1.65 V` bias) |
| **`J8` (Actuation)** | `PWM_Pompa_Stanga`, `Dreapta` | `PA8`, `PA9` (`TIM1`) | `25 kHz` PWM for `Q1` (`J2`) & `Q2` (`J4`); **pin 3 (`GND`) left unconnected** to preserve `NT1` star ground |

---

## 3. Five Electrical Functional Blocks & Key Calculations

1. **Power, Current Telemetry & Star Ground (`J1`, `F1`, `J3`, `NT1`):** External `12 V / 5 A` supply fused at `5 A` feeding the `0.100 Ω` high-side shunt of `INA219` (`+12V_Pompe`). Logic/analog rails (`+5V`, `+3V3`) come directly from Nucleo USB regulators (`<25 mA`), eliminating switching-PSU ripple near millivolt amplifiers. Physical separation of motor return (`GND`) and sensor ground (`GNDA`) meets at a single **`NetTie_2` (`NT1`)** point.
2. **Dual Logic-Level MOSFET Pump Drivers (`J2`, `J4`, `Q1`, `Q2`):** Low-side **`IRLZ44N`** N-MOSFETs driven at `25 kHz` (`3.3 V` logic) via `220 Ω` gate resistors (`R1`, `R4`, `~15 mA` peak gate charge) and `10 kΩ` pull-downs (`R2`, `R3`) for safe MCU reset state. Protected by **`1N5822`** (`40 V / 3 A`) Schottky flyback diodes (`D1`, `D2`), `100 nF` brush-noise ceramic caps (`C6`, `C7`), and a `470 µF / 25 V` bulk capacitor (`C1`).
3. **Buffered Virtual Mid-Rail (`VREF_1V65`):** `100 kΩ / 100 kΩ` divider (`R9`, `R10`) from `+3V3` decoupled with `100 nF` (`C4`) buffered by unity-gain **`MCP6002` (`U2B`)**. Low output impedance preserves **`AD623` CMRR** and removes the need for manual trimpots.
4. **Aortic Pressure Instrumentation Stage (`J5`, `U1`, `R5`, `R11`, `D5`, `R12`, `C5`):**
   - `MPS20N0040D` Wheatstone bridge (`0–40 kPa` / `0–300 mmHg`, dry air-column isolated `≥20 cm`) powered at `+3V3` (`V_CM ≈ 1.65 V`).
   - **`AD623` (`U1`) asymmetrically powered at `+5V`:** raises input common-mode upper ceiling from `1.80 V` (`0.15 V` critical margin at `3.3 V`) to **`3.50 V`**.
   - Gain: `G_U1 = 1 + 100 kΩ / 4.7 kΩ ≈ 22.28` (`R5 = 4.7 kΩ`). Biasing `Ref = VREF_1V65` absorbs the bridge's `±20 mV` native zero offset inside `[1.20 V, 2.89 V] < 3.30 V` even on high-sensitivity (`0.22 mV/mmHg`) lots during hypertension (`162 mmHg`).
   - Protection & Anti-Aliasing: `R11 = 1 kΩ` + **`BAT85`** Schottky clamp (`D5` to `+3V3`, max `~3.55 V`, `<1.3 mA`) + `R12 = 3.3 kΩ`, `C5 = 1 µF` → effective pole **`f_c,eff = 1 / (2π · 4.3 kΩ · 1 µF) ≈ 37.0 Hz`**, preserving the systolic slope and **`313 ms` aortic dicrotic notch**. Sampled at `1 kHz` with **`16×` oversampling (`OSR = 16×` at `16 kHz`)** → `~0.08 mmHg` effective resolution.
5. **Piezoelectric Phonocardiogram (PCG) Stage (`J6`, `R7`, `R8`, `D3–D4`, `U2A`, `Rf1`, `Cf1`):**
   - Ø27 mm passive piezo disc (`C_p ≈ 15 nF`) biased to `VREF_1V65` through `R7 = 1 MΩ` (`f_L ≈ 10.6 Hz` high-pass, removing baseline drift).
   - Shock protection via `R8 = 10 kΩ` + dual **`BAT85`** clamps (`[-0.25 V, +3.55 V]`).
   - Non-inverting **`MCP6002` (`U2A`, `+3V3` supply intrinsically clamping ADC input ≤ `3.30 V`)**: `R6 = 4.7 kΩ`, `Rf1 = 47 kΩ || Cf1 = 15 nF` → **`G_piezo = 11` (`20.83 dB`)**, **`f_c,piezo ≈ 225.8 Hz`**. Captures `25–180 Hz` **S1/S2 heart sounds** with `-7.5 dB` attenuation at `500 Hz` Nyquist; `16×` boxcar averaging at `16 kHz` introduces notches at multiples of `1 kHz`, suppressing the `25 kHz` PWM carrier.

### Bode Frequency Response (`U2A` Piezo Bandpass & Pressure RC Filter)

<p align="center">
  <img src="docs/figures/fig2_3_bode_response.png" alt="Bode Magnitude and Phase Response" width="820">
</p>

---

## 4. Cardiac Cycle Phases & Closed-Loop Simulation Results

### 5-Phase Cardiac Cycle (`RSN`, `75 BPM`, `T_RR = 800 ms`)

| Cardiac Phase | Window [ms] | Passive Check Valves | PWM Actuation (`J8`) |
| :--- | :---: | :--- | :--- |
| **1. Isovolumetric Contraction (CIV)** | `0–50` | `V_T`, `V_M`, `V_P`, `V_A` closed | Ramp `0–82%` (LV) / `0–55%` (RV) above `~20%` deadzone |
| **2. Systolic Ejection** | `50–313` | `V_P`, `V_A` open (`ΔP > 0`) | Active PWM pulse (`>20%`) modulated per regime |
| **3. Isovolumetric Relaxation (RIV)** | `313–380` | `V_A`, `V_P` close (**`S2`** sound) | PWM OFF (`0%`); diastolic bleed capillary drainage |
| **4. Passive Filling** | `380–680` | `V_T`, `V_M` open | Pumps OFF; Windkessel sustains aortic pressure |
| **5. Atrial Systole** | `680–800` | `V_T`, `V_M` open (**`S1`** at end) | Pumps OFF; Windkessel sustains aortic pressure |

<p align="center">
  <img src="docs/figures/fig2_1_cardiac_cycle_rsn.png" alt="Two-Cycle Normal Sinus Rhythm Simulation" width="820">
</p>

### 4 Simulated Hemodynamic Regimes (`k_V = 8.0`, `G_U1 = 22.28`, Nominal `0.11 mV/mmHg`)

| Parameter | `RSN` (Normal) | `RVS` (Hypertension) | `ICS` (Systolic HF) | `SAo` (Aortic Stenosis) |
| :--- | :---: | :---: | :---: | :---: |
| **Heart Rate [BPM]** | `75.0` | `75.0` | `95.0` | `78.0` |
| **Stroke Volume (phys. / bench) [mL]** | `67.23 / 8.40` | `60.28 / 7.53` | `51.64 / 6.46` | `68.07 / 8.51` |
| **Ejection Fraction [%]** | `55.82` | `46.92` | `34.33` | `55.58` |
| **Cardiac Output (phys. / bench) [L/min]** | `5.042 / 0.630` | `4.521 / 0.565` | `4.906 / 0.613` | `5.309 / 0.664` |
| **Peak LV Pressure `P_VS` [mmHg]** | `131.63` | `165.80` | `122.37` | `169.39` |
| **Aortic Pressure `P_Ao` sys/dia [mmHg]** | `127.8 / 69.0` | `162.3 / 108.6` | `119.8 / 71.6` | `126.8 / 74.7` |
| **Mean Arterial Pressure `PAM` [mmHg]** | `94.75` | `132.41` | `92.08` | `99.70` |
| **Systolic Gradient `ΔP_VS-Ao` [mmHg]** | `3.87` | `3.55` | `2.53` | **`42.63`** |
| **`ADC_Presiune_Aorta` min/max [V]** | `1.819 / 1.963` | `1.916 / 2.047` | `1.826 / 1.944` | `1.833 / 1.961` |
| **Peak ADC (`0.22 mV/mmHg` lot, 0 offset) [V]** | `2.276` | `2.445` | `2.237` | `2.271` |

*Nominal average pump draw (`RSN`, `75 BPM`): **`0.332 A / 3.98 W`** on `+12V_Pompe`, well below the `5 A` fuse and `3.2 A` `INA219` limit.*

<p align="center">
  <img src="docs/figures/fig2_4_hemodynamic_regimes.png" alt="Comparison of 4 Simulated Hemodynamic Regimes" width="820">
</p>

---

## 5. Open Bench Engineering Trade-offs (Pre-Assembly)

From Section 2.3 of the design report, eight physical items are explicitly tracked for bench calibration:
1. Dry-air vertical isolation column (`≥20 cm`) protecting `MPS20N0040D` from glycerin liquid ingress + static water-column calibration (`0.11–0.22 mV/mmHg`).
2. `VREF_1V65` mid-scale bias halves single-ended ADC range (`0.33 mmHg` raw 12-bit LSB, improved to `~0.08 mmHg` with `16×` oversampling).
3. Brushed DC pump deadzone (`~18–22%` PWM) and finite flow under `120–160 mmHg` load.
4. Mechanical vibration coupling from pumps into piezo disc (`20–100 Hz`) — mitigated by foam isolation mounts.
5. Passive Ø6 mm check-valve cracking pressure (`~10 cm H₂O`) and reverse sealing (`100–150 cm H₂O` for `60 s`).
6. Final pump selection (`R365` vs `R385`) after measuring `P–Q` curves at `0 / 100 / 170 cm H₂O`.
7. Verification of `25 kHz` PWM carrier rejection via `16×` averaging at `16 kHz` sampling (since non-inverting `U2A` asymptotes to unity gain at `25 kHz`).
8. Diastolic passive refilling behavior through internal pump check valves.

---

## 6. Bill of Materials Summary

Full itemized BOM available in [`docs/bom.csv`](docs/bom.csv). Total schematic component cost: **`555.90 RON` (`~111.85 EUR` at `4.97 RON/EUR`)**. Estimated total procurement including shipping, spares, and dual pump test variants: **`~1,071.44 RON`**.

---

## 7. Repository Structure & Running the Model

```text
cardiovascular-mock-loop-stm32/
├── docs/
│   ├── figures/
│   │   ├── fig2_1_cardiac_cycle_rsn.png
│   │   ├── fig2_2_kicad_schematic.png
│   │   ├── fig2_3_bode_response.png
│   │   └── fig2_4_hemodynamic_regimes.png
│   ├── bench_verification_checklist.md   # Appendix A.1 & A.2 test protocols
│   ├── bom.csv                           # Itemized 555.90 RON schematic BOM
│   └── Documentatie_Simulator_Cardiovascular_RO.pdf
├── firmware/
│   ├── Inc/
│   │   ├── cardiac_config.h              # Pinout, TIM1, OSR=16, 4 regime presets
│   │   ├── cardiac_controller.h          # 1 kHz 5-phase FSM & auto-zero API
│   │   └── ina219.h                      # I2C1 0x40 shunt monitor header
│   └── Src/
│       ├── cardiac_controller.c          # Deterministic cardiac cycle state machine
│       └── ina219.c                      # Current/power telemetry & fault flags
├── simulation/
│   └── cardiovascular_model.py           # Executable 4-regime Windkessel + Bode solver
├── .gitignore
├── LICENSE
└── README.md
```

Run the closed-loop numerical model and Bode transfer calculator locally (requires only `numpy`):

```bash
python simulation/cardiovascular_model.py
```

Export simulated time-series waveforms to CSV:

```bash
python simulation/cardiovascular_model.py --export-csv
```

---

## References

1. Analog Devices, *AD623: Single-Supply, Rail-to-Rail, Low Cost Instrumentation Amplifier*, Rev. G, 2016.
2. Microchip Technology, *MCP6001/1R/1U/2/4: 1 MHz, Low-Power Op Amp*, DS20001733L, 2020.
3. STMicroelectronics, *RM0390 Reference Manual: STM32F446xx Advanced Arm-based 32-bit MCUs*, Rev. 6, 2020.
4. Texas Instruments, *INA219: Zerø-Drift, Bidirectional Current/Power Monitor With I2C Interface*, SBOS448G, 2015.
5. Infineon Technologies, *IRLZ44N: HEXFET Power MOSFET*, 2014.
6. J. G. Webster (Ed.), *Medical Instrumentation: Application and Design*, 4th ed., Wiley, 2009.
7. N. Westerhof, J.-W. Lankhaar, B. E. Westerhof, *The arterial Windkessel*, Med. Biol. Eng. Comput., 47(2), 131–141, 2009.

## Author

**Iustin Loghin** — B.Sc. Computer Science & Information Technology (CTI), Technical University of Cluj-Napoca (UTCN)  
[LinkedIn](https://www.linkedin.com/in/iustin-loghin-003a02410/) · [GitHub](https://github.com/JustIn-side) · `loghiniustin06@gmail.com`

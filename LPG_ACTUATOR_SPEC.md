# LPG Distributor Stepper Actuator — Replacement Controller Spec

Firmware target: **ATtiny1614-SSF** driving a **TMC2240** (BIGTREETECH TMC2240 V1.0 module, SPI mode).
Purpose: drop-in replacement for the electronics of the **8623R007** LPG distributor actuator (Sonceboz design, Volvo S60 bi-fuel), driving a **Topran 206167-equivalent** stepper/lead-screw actuator.

Items marked **VERIFY** were not confirmed against a datasheet or measurement and must be checked before relying on them. Items marked **TBD** are unknown and must be measured/calibrated.

Code style preference: minimal, flat C. No abstraction layers, no HAL, no C++ class hierarchies. Direct register access is fine and preferred.

---

## 1. Background and failure analysis

### 1.1 What the actuator does
- The ECM sends a PWM signal; the actuator moves a piston (via lead screw) to a position proportional to duty cycle. The piston meters LPG flow in the distributor.
- The actuator reports health on a READY line. With READY low the ECM refuses/abandons LPG operation and runs on petrol.
- Observed in-car: ECM uses roughly **20–80 % duty** (20 % ≈ fully retracted, 80 % ≈ fully out per the owner's observation). The datasheet mapping in §2 is authoritative for firmware.

### 1.2 Original electronics (for reference only)
- PIC16C622A (OTP, 18-pin), crystal ~8 MHz, two complementary H-bridges from Si4946 (dual N, 60 V) + Si4948 (dual P, 60 V), voltage-mode bipolar half-step drive, BC856 PNP high-side READY output, 6.8 µF tantalum bulk cap.
- Open loop: **homes only at power-up**, no stall detection, **no open-coil detection** (only short-to-ground is detected).

### 1.3 Observed failures (what the new firmware must fix)
1. **Engine dies when leaving the highway** (lift-off, brake, clutch). Large fast move from high-flow position toward idle/overrun loses steps against dirt friction → piston not where the controller thinks → wrong idle mixture → stall. **Ignition cycle fixes it** (re-home at power-up).
2. **Heat-related loss of throttle response**: power drops, throttle unresponsive on LPG, READY stays **high** (ECM keeps LPG on). Persists when manually switching petrol→LPG (no re-home). Recovers after cool-down + ignition cycle.
3. Contributing causes: dirt/heavy-ends in the distributor (cleaning helps), cracked solder joints on the original board (reflow helped once), reduced motor force when hot (copper resistance +~0.4 %/°C, voltage-mode drive).

**Conclusion**: the real defects are (a) lost steps with no detection/recovery and (b) faults that never pull READY low. Current overload of the driver was ruled out (coil resistance caps current at V/R).

### 1.4 Firmware goals beyond the original
- Detect lost steps / stalls (StallGuard) and **re-home automatically**.
- **Opportunistic re-homing** whenever the commanded position is 0 mm.
- Detect open coil / persistent stall and **pull READY low** so the car falls back to petrol instead of losing throttle or stalling.
- Acceleration ramps on large moves.
- Constant-current drive (TMC2240) so force does not collapse when hot (within the V/R limit, see §4.4).

---

## 2. Original actuator specification (8623R007) — behaviour to replicate

| Parameter | Value |
|---|---|
| Supply | 9–16 V DC |
| Supply current @ 13.2 V | 380 mA moving, 150 mA standing |
| PWM frequency | 140 Hz ± 5 % (133–147 Hz) |
| PWM input | internal 1.0 kΩ pull-up to Ubatt; ECM pulls low (open collector) |
| Input thresholds (at connector) | high > 6.4 V, low < 3.2 V |
| Stroke | 0–8.5 mm |
| Drive | bipolar half step; current reduced to 1/2 when standing |
| Linear velocity | Ubatt > 12 V: **8 mm/s**; 9 V ≤ Ubatt ≤ 12 V: **4 mm/s** |
| Force | > 15 N (9–16 V, −40…100 °C) |
| READY output | high-side ("open collector"), Imax 20 mA, > 7 V for Ubatt = 12 V into ECM pull-down ≥ 1.2 kΩ |
| Operating temp | −40…100 °C |

### 2.1 Duty cycle definition
**Duty % = (time from falling edge to next rising edge) / (time between two falling edges) × 100.**
I.e. duty = **fraction of the period the line is LOW** (ECM transistor on).

### 2.2 Duty → position mapping
| Duty | Action |
|---|---|
| ≤ 3 % | Fault: go **fully extended**, READY low (after 500 ms) |
| > 3 % and < 5 % | 0 mm |
| 5 % … 95 % | linear 0 … 8.5 mm |
| > 95 % and ≤ 97 % | 8.5 mm |
| > 97 % | Fault: go **fully extended**, READY low (after 500 ms) |

### 2.3 Fault conditions (READY low)
| Condition | Behaviour |
|---|---|
| Ubatt < 8 V | Go fully extended (coils powered). Return to position when Ubatt > 9 V. |
| Ubatt < 7 V | Reset (brown-out). Re-initialise when Ubatt > 9 V, then go to position. |
| PWM line short or open (no edges) | Fully extended 500 ms after error. Return to position when PWM OK. |
| PWM frequency out of tolerance | Fully extended 500 ms after error. Return to position when PWM OK. |
| Coil short to ground | READY low. Re-initialise 50 ms after the short is released, then return to position. |

Note 2 of the datasheet: **READY is turned low 500 ms after the error.**

### 2.4 Robustness requirements (hardware, listed for context)
- Wrong input connections: no defect.
- Jump start 28 V for 60 s: no defect.
- Coil short to ground: no defect.

---

## 3. Hardware

### 3.0 Schematic and module pinout

![Full schematic](sch/SCH_Schematic1_1-P1_2026-12-06.png)

Exports: `sch/SCH_Schematic1_1-P1_2026-12-06.svg` (vector, searchable), `sch/SCH_Schematic1_2026-12-06.pdf`. `sch/schematic.png` is an older, lower-resolution render. Pin-by-pin notes: `docs/schematic_notes.md`.

Schematic notes:
- TMC2240 module symbol pins 9/10 are **DIAG0 (pin 9)** and **AIN (pin 10)**, matching the BTT module.
- The net labelled "12V" is raw battery after the SS14 diode (VBAT, 9–16 V, up to 28 V on jump start), not a regulated rail.
- BOM changes pending: C4 → 100 µF/50 V aluminium electrolytic; C8 → 100 µF ≥ 10 V tantalum; R8, R9 → 2010 (0.5 W).
- LM2936 SOT-223 tab (pin 4) is GND. The line next to it is decoupling cap C3 between 12V and GND.
- **CN1 / CN2** (Molex Micro-Fit 3.0, 2×2) are alternative connectors wired pin-for-pin in parallel with H1 (motor) and H3 (ECM). Fit either the header or the Micro-Fit.
- Near CN2/H3 the Ubatt and PWM wires sit on one line with a small gap: they are **not connected** (drawing artefact). Crossing wires without a junction dot are not connected either.

![BTT TMC2240 V1.0 module pinout](docs/tmc2240_module_pinout.png)

### 3.1 Block overview
```
ECM connector H3 (4-pin):
  1 Ubatt ──SS14──┬── VBAT net (labelled "12V" in schematic) ──┬── TMC2240 VM (C4 100µF/50V + C5 100nF)
                  │                                           ├── LM2936MP-5.0 ── 5V (C8 100µF) ── ATtiny VDD, TMC VIO
                  │                                           ├── SMBJ28A TVS to GND
                  │                                           └── 100k/4.3k divider ── TMC2240 AIN (C7 100nF)
  2 GND
  3 PWM  ── R8 1k pull-up to VBAT ── R3 2k ──┬── PB0 (PWM_IN_MCU)
                                             ├── C1 2.2nF to GND
                                             └── BAT54S clamp to 5V / GND
  4 READY ── R9 680Ω ── Q3 AO3407 drain (source = VBAT)
             C2 4.7nF to GND, BAV99 clamp to VBAT/GND
             Q3 gate: R10 10k to VBAT, pulled low by Q4 MMBT2222
             Q4 base: R12 1k from PB1 (READY_OUT_MCU), R11 10k to GND

Motor connector H1: 1 A1, 2 A2, 3 B2, 4 B1 → TMC2240 module A1/A2/B2/B1
```

### 3.2 ATtiny1614-SSF pin map
| Pin | Port | Function | Direction | Notes |
|---|---|---|---|---|
| 10 | PA0 | UPDI | — | programming header H2 (1 = 5V, 2 = UPDI, 3 = GND) |
| 11 | PA1 | SPI MOSI → TMC2240 SDI | out | SPI0 default pins |
| 12 | PA2 | SPI MISO ← TMC2240 SDO | in | |
| 13 | PA3 | SPI SCK → TMC2240 SCK | out | |
| 2 | PA4 | TMC2240 CS | out | active low; idle high |
| 3 | PA5 | TMC2240 EN (DRV_ENN) | out | **active low = driver enabled**. R1 1 kΩ series; pull-ups to 5 V on the driver side of R1: R4 10 kΩ (board), R3 4.7 kΩ (module), TMC internal 60–140 kΩ → ≈ 3.1 kΩ combined → driver **disabled** during MCU reset. With PA5 low, DRV_ENN sits at ≈ 1.21–1.24 V vs VIL max 0.3 × VCC_IO = 1.5 V (TMC p.10): thin margin, consider R1 → 100 Ω and/or removing R4 (module pull-up alone keeps the reset default) |
| 4 | PA6 | DIR | out | |
| 5 | PA7 | STEP | out | |
| 9 | PB0 | PWM_IN_MCU | in | same polarity as connector (LOW when ECM pulls low). Measure with TCB via EVSYS |
| 8 | PB1 | READY_OUT_MCU | out | **HIGH = READY OK (≈ VBAT on connector)**, LOW = fault. External 10 kΩ base pull-down → READY reads fault while MCU in reset |
| 7 | PB2 | DIAG (TMC2240 DIAG0) | in | 10 kΩ pull-up to 5 V. Polarity/function set in TMC2240 GCONF (**VERIFY** diag0 options) |
| 6 | PB3 | unused | — | enable internal pull-up |
| 1 | VDD | 5 V | | 100 nF decoupling (C6) |
| 14 | GND | | | |

### 3.3 TMC2240 module (BIGTREETECH TMC2240 V1.0)
- Interface: **SPI** (module pins MOSI, SPI-CLK, CS, MISO).
- Module **CLK pin tied to GND** → internal oscillator (~12.5 MHz, **VERIFY**).
- **AIN** = VBAT divider output: `V_AIN = V_VBAT × 4.3 / 104.3 = 0.04123 × V_VBAT`. AIN range 0–1.25 V → readable up to ≈ 30.3 V. Read via SPI/UART ADC register (AIN measured with internal ADC at fCLK/2048).
- The TMC2240 may also measure its own supply directly (ADC_VSUPPLY field). **VERIFY** in datasheet; if present it is an alternative/cross-check for VBAT.
- `V_Ubatt ≈ V_VBAT + 0.35 V` (SS14 forward drop at load). Use this correction for the 7/8/9/12 V thresholds.
- VIO = 5 V.
- Full-scale current set by the module's IREF resistor + DRV_CONF current range + GLOBALSCALER (**VERIFY** the module's R_IREF value to compute full scale).
- Protections in the chip: overcurrent/short protection, thermal shutdown, UVLO, open-load detection flags in DRV_STATUS (**VERIFY** bit names).

### 3.4 Motor
- Topran 206167-equivalent, bipolar, **52 Ω per coil** (original 8623R007 motor: 45 Ω).
- At 12 V: max coil current = 12 / 52 ≈ **0.23 A**; at 9 V ≈ 0.17 A; at 14.4 V ≈ 0.28 A.
- Piston connects to the distributor plunger via a clip; head geometry is irrelevant.
- **TBD**: full steps per revolution, lead-screw pitch → **steps per mm**; usable mechanical stroke; which end is the hard stop used for homing; axial offset vs. original actuator (Topran piston is slightly shorter).

---

## 4. Firmware specification

### 4.1 Clock
- Run CPU at **8 MHz** (internal 16 MHz oscillator with main clock prescaler /2; fuse OSCCFG = 16 MHz).
- Reason 1: errata — *TCB Input Capture Frequency and Pulse-Width Measurement mode not working with prescaled TCB clock*. TCB must be clocked from CLK_PER directly.
- Reason 2: 16-bit TCB at 8 MHz overflows at 8.19 ms > 7.52 ms (slowest valid period, 133 Hz). At 16 MHz it would overflow at 4.1 ms.
- Internal oscillator accuracy (a few %) is acceptable for the ±5 % frequency window. Do not stop/disable the oscillator (errata: drift above 85 °C after oscillator stop at VDD > 4.5 V — **VERIFY** applies to 1614).

### 4.2 PWM input measurement
- Route PB0 through EVSYS to a TCB (TCB0) in **Input Capture Frequency and Pulse-Width Measurement (FRQPW)** mode. **VERIFY** which async event channel can take PB0 on the 1-series.
- Configure the edge so the counter starts on the **falling** edge (EDGE bit / event invert) → captured pulse width = **LOW time** = duty per §2.1. **VERIFY** FRQPW capture semantics in datasheet.
- 1 tick = 125 ns. Valid period: 133–147 Hz → 6.80–7.52 ms → **54 422 – 60 150 ticks** (compute exactly from 8 MHz; leave margin for oscillator error only if bench data shows it's needed).
- Duty (in 0.01 % units) = low_ticks × 10000 / period_ticks.
- Filtering: median of last 3–5 periods; hysteresis (~0.2 %) on band boundaries (3 %, 5 %, 95 %, 97 %).
- **Missing PWM detection**: if no complete capture for > 2 periods (~20 ms) → line stuck. Read PB0 level: stuck low = short (100 %), stuck high = open/0 %. Both → PWM fault.
- Frequency out of 133–147 Hz on consecutive periods → PWM fault.

### 4.3 Position mapping
```
duty <= 3.00 %            -> FAULT (full extend)
3.00 % < duty < 5.00 %    -> target = 0 mm
5.00 % <= duty <= 95.00 % -> target = (duty - 5) / 90 * 8.5 mm
95.00 % < duty <= 97.00 % -> target = 8.5 mm
duty > 97.00 %            -> FAULT (full extend)
```
- Internal position unit: microsteps (integer). `STEPS_PER_MM` = **TBD** constant.
- `POS_OFFSET_STEPS` = **TBD** constant to compensate Topran vs original geometry (measured with calipers at the home stop).
- "Fully extended" = max stroke position (8.5 mm, or the extended hard stop — **TBD** which).
- Potential gap between datasheet and practice: if the duty cycle is around 20%, it is already fully retracted. If it goes above 80%, the piston pops out of the stepper due to the spring. Whether this is caused by it being outside of the gas distributor and loose on the bench or the datasheet being wrong, is uncertain at this point.

### 4.4 Motor drive (TMC2240 configuration)
- **VERIFY all register addresses and field names against the TMC2240 datasheet.** Expected (from TMC family conventions): GCONF 0x00, GSTAT 0x01, IOIN 0x04, DRV_CONF 0x0A, GLOBAL_SCALER 0x0B, IHOLD_IRUN 0x10, TPOWERDOWN 0x11, TSTEP 0x12, TPWMTHRS 0x13, TCOOLTHRS 0x14, THIGH 0x15, ADC_VSUPPLY_AIN 0x50, ADC_TEMP 0x51, CHOPCONF 0x6C, COOLCONF 0x6D, DRV_STATUS 0x6F, PWMCONF 0x70, SG4_THRS 0x74, SG4_RESULT 0x75.
- SPI: **mode 3**, MSB first, **40-bit datagrams** (8-bit address + 32-bit data). Write = address | 0x80. Read: send address, data is returned in the *next* datagram. First byte returned is SPI_STATUS. SCK ≤ ~4 MHz with internal clock (**VERIFY** max SCK vs fCLK).
- Current:
  - Coils are voltage-limited at ≈ V/52 Ω. Set **IRUN above V/R** (e.g. ≈ 0.30 A peak) so the chopper does not cap current below what the coil can draw at normal battery voltage; the setting acts as a ceiling at high Ubatt.
  - IHOLD ≈ 50 % of IRUN (original: half current when standing; 150 mA vs 380 mA).
  - Use the lowest DRV_CONF current range + GLOBALSCALER so IRUN/IHOLD sit in the upper part of the 0–31 CS scale.
- Chopper: **SpreadCycle** recommended (torque at low speed, StallGuard2 usable). StealthChop only if StallGuard4 is chosen and tested.
- Microstepping: e.g. 1/16 with interpolation (intpol = 1) — low STEP rate from the MCU, smooth motion. Final choice depends on STEPS_PER_MM.
- Speed: 8 mm/s if Ubatt > 12 V, 4 mm/s if 9–12 V (spec). Add acceleration ramp (linear ramp, e.g. 0 → v_max over ~100 ms; **TBD** tune on bench).
- STEP generation: timer-driven (TCA0 or TCB1 periodic interrupt toggling PA7), or TCA0 waveform output. Keep ISR minimal.
- Enable: PA5 LOW only after the TMC2240 is fully configured.

### 4.5 Homing / initialisation
- At power-up (and after brown-out recovery, coil-short recovery, or detected stall):
  1. Configure TMC2240, enable driver.
  2. Drive toward the home hard stop at reduced current (e.g. 50–70 % IRUN) and low speed for (full stroke + margin) steps, or until StallGuard reports stall.
  3. Set position = home reference (+ POS_OFFSET_STEPS).
  4. Move to commanded position.
  5. READY high from power-up once the TMC2240 is configured and Ubatt > 9 V, including during this homing; low only on fault conditions (§4.9). **Decision 2026-12-06**: the original datasheet lists READY low only for faults, and the ECM stays on petrol until the coolant is warm, so the actuator position is not used during the first seconds. Homing starts on power (Ubatt > 9 V), not on PWM. Exception: re-homing after a driver fault (coil short, overtemperature, TMC reset, failed home) keeps READY low until it completes.
- Home direction (retracted vs extended stop) = **TBD**. The datasheet's "full extended on error" suggests extended is the safe end; the original likely homed against one of the two stops — determine on the bench by observing the original board at power-up if possible.

### 4.6 Opportunistic re-home (new)
- When the commanded target is 0 mm (3–5 % band) and the piston has reached 0 mm, overdrive a few extra steps (e.g. 0.2–0.5 mm worth) into the stop at reduced current, then reset the position counter. Only valid if 0 mm is the home stop; otherwise do it at whichever end is the stop when commanded there.
- Rate-limit (e.g. at most once per N seconds) to avoid hammering the stop.

### 4.7 Stall / open-load handling (new)
- Use StallGuard (SG2 in SpreadCycle, threshold via COOLCONF.sgt; or SG4 in StealthChop via SG4_THRS) with DIAG0 on PB2 as interrupt, or poll DRV_STATUS. StallGuard needs a minimum velocity (TCOOLTHRS) — **TBD** tune on bench, hot and cold, with the actuator mounted in a dirty and a clean distributor.
- On stall during a normal move: stop, re-home, retry move.
- If ≥ 3 stalls within ~10 s, or homing fails: **READY low** (ECM falls back to petrol). Keep retrying in the background; READY high again only after a successful re-home and stable operation.
- Open load (DRV_STATUS open-load flags) or short (s2ga/s2gb/s2vsa/s2vsb, **VERIFY** names) → READY low, driver disabled. For coil short: re-init 50 ms after the short clears (spec §2.3).
- Overtemperature pre-warning (otpw) → optionally reduce speed; overtemperature (ot) → READY low.

### 4.8 Supply voltage handling
- Read VBAT via TMC2240 ADC (AIN or VSUPPLY) every ~10 ms.
- Ubatt = VBAT + 0.35 V.
- Ubatt < 8 V → go fully extended, READY low. Return to position when Ubatt > 9 V.
- Ubatt < 7 V → treat as brown-out: stop, disable driver; re-initialise (home) when Ubatt > 9 V.
- Speed select: > 12 V → 8 mm/s; 9–12 V → 4 mm/s (with ~0.2 V hysteresis).
- MCU itself: enable BOD (≈ 4.3 V). LM2936 drops out below ≈ 5.5 V input, so the MCU resets on its own somewhere below ~5.5 V Ubatt.

### 4.9 READY output timing
- Any fault condition must persist **500 ms** before READY goes low (datasheet note 2), except stall-retry exhaustion / open load which may go low immediately after the retry logic gives up.
- READY high when: initialised (or in the power-up / brown-out homing, §4.5 item 5), PWM valid, Ubatt ≥ 9 V (after a < 8 V event), no driver faults.

### 4.10 General
- Enable the watchdog (e.g. 250 ms); kick it from the main loop only.
- No dynamic memory. Fixed-point arithmetic only.
- Unused pins: input with pull-up.
- Main loop structure (suggested, flat):
  ```
  init_clock(); init_io(); init_spi(); init_tcb_pwm(); init_step_timer(); wdt_enable();
  tmc_config(); home();
  for (;;) {
      wdt_reset();
      read_pwm();          // duty, freq, line state
      read_vbat();         // every 10 ms
      read_tmc_status();   // DRV_STATUS / DIAG
      update_faults();     // timers, 500 ms rule
      update_target();     // duty -> target or fault position
      update_motion();     // ramp, step rate, re-home logic
      set_ready();
  }
  ```

---

## 5. Build / programming
- Toolchain: avr-gcc + avr-libc (ATtiny1614 device pack) **or** Arduino megaTinyCore. Prefer plain C with avr-gcc.
- Programming: UPDI via SerialUPDI (USB-serial adapter + resistor), e.g. `pymcuprog` or `avrdude -c serialupdi`.
- Fuses: OSCCFG = 16 MHz, BOD enabled (level ≈ 4.3 V, sampled/enabled mode), WDT configurable by software, UPDI pin kept as UPDI.

---

## 6. Bench calibration / test procedure (to fill TBD values)
1. Measure STEPS_PER_MM: command N steps, measure piston travel with calipers/dial indicator.
2. Determine hard stops and usable stroke; confirm ≥ 8.5 mm + homing overtravel.
3. Measure POS_OFFSET_STEPS: protrusion of piston/clip groove from mounting face at the home stop, Topran vs original.
4. Generate 140 Hz PWM (open-drain, pull-up to 12 V) and sweep 0–100 %: verify mapping, fault bands, 500 ms READY delay.
5. Vary supply 6–16 V and 28 V: verify 7/8/9/12 V behaviour and survival.
6. StallGuard tuning: block the piston by hand, hot (~100 °C, heat gun) and cold, in a clean and a dirty distributor.
7. Pull a motor wire: verify open-load → READY low. Short a motor wire to GND: verify READY low and recovery 50 ms after release.
8. In-car: log PWM, Ubatt and READY during highway exit / decel to confirm commanded 0 mm events exist for opportunistic re-homing.

---

## 7. Open questions summary
- STEPS_PER_MM, stroke, home stop, POS_OFFSET_STEPS (Topran).
- Which mechanical end is the "fully extended" fault position and whether a hard stop exists there.
- BTT module R_IREF value → current scaling.
- TMC2240 register addresses/fields, ADC LSB scaling for AIN/VSUPPLY, max SPI clock.
- ATtiny1614 EVSYS channel for PB0 → TCB, FRQPW edge semantics.
- Whether the ECM ever commands 0 mm during driving (for opportunistic re-homing).

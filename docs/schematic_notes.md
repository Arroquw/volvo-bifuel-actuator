# Schematic notes

Sources:
- `SCH-SVG` = `sch/SCH_Schematic1_1-P1_2026-12-06.svg` (EasyEDA vector export, primary). Coordinates are SVG units `(x,y)`, y negative upward. Sheet grid: columns 1–6 = x 0–1170 in 195-unit steps; rows A–D = y −825…0 in 206.25-unit steps (A top).
- `SCH-PNG2` = `sch/SCH_Schematic1_1-P1_2026-12-06.png` (2362×1672 render, same sheet). Used for visual cross-check.
- `SCH-PDF` = `sch/SCH_Schematic1_2026-12-06.pdf`. NOT INSPECTED (no PDF renderer available in this pass).
- `SCH-OLD` = `sch/schematic.png` (low-res, superseded). Only cited where it caused a previous item.
- `MOD-PIN` = `docs/tmc2240_module_pinout.png`. `MOD-SCH` = `docs/TMC2240_V1.0-SCH.pdf` (on-module facts taken via TMCN, which cites it as BTT-SCH).
- `TMCN` = `docs/tmc2240_notes.md`. `ATN` = `docs/attiny1614_notes.md`. Page refs = datasheet pages those notes cite.
- `SPEC §x` = `LPG_ACTUATOR_SPEC.md`. `user` = fact confirmed by the user.
- VBAT = net labelled "12V" (SPEC §3.0). `(derived)` = arithmetic shown. Vf of D1/D5 and Vbe of Q4 are not in any source; where used they are named or flagged as assumptions.
- All part values in SCH-SVG are identical to the previous (SCH-OLD) reading. Derived numbers were re-checked; two corrections (EN pull-up range, PWM edge-delay sign), see changelog at the end.

---

## Connectors

### H3 (ECM, 4-pin, header) — SCH-SVG A5, pin ends at x=975
| Pin | (x,y) | Net | Destination | Src |
|---|---|---|---|---|
| 1 | (975,−680) | Ubatt (no name) | D5 SS14 anode (975,−715); CN2-1 via (1010,−680)→(1010,−625)→(1030,−625)→(1030,−595)→(1010,−595) | SCH-SVG; SPEC §3.1 |
| 2 | (975,−670) | GND | GND bus y=−670: U2 TAB, C3, D3 anode, R6, C7, GND symbol (1100,−600), CN2-2 | SCH-SVG |
| 3 | (975,−660) | PWM_IN_ECM | netport PWM_IN_ECM (985,−660) → R8/R3 node (405,−430); CN2-3 via (980,−660)→(980,−625)→(1000,−625)→(1000,−615)→(1010,−615)→(1010,−605) | SCH-SVG |
| 4 | (975,−650) | READY_OUT_ECM | netport READY_OUT_ECM (985,−650) → C2 / R9 node (680,−450); CN2-4 via (925,−650)→(925,−605)→(930,−605) | SCH-SVG |

### CN2 (430450400, 2×2) — SCH-SVG A5/B5/B6. Parallel to H3. NOT IN SPEC
| Pin | (x,y) | Net | Same as |
|---|---|---|---|
| 1 | (1010,−595) | Ubatt | H3-1 |
| 2 | (930,−595) | GND | H3-2 |
| 3 | (1010,−605) | PWM_IN_ECM | H3-3 |
| 4 | (930,−605) | READY_OUT_ECM | H3-4 |
- Dangling wire stubs (grey end markers): (1030,−595)→(1035,−595) on Ubatt; (905,−595)→(905,−590) on GND. Electrically harmless. SCH-SVG.
- Ubatt segment (1010…1030,−625) and PWM segment (980…1000,−625) are collinear with a 10-unit gap. Not connected in SCH-SVG; looks joined in SCH-PNG2. Check copper on PCB.
- Wire crossings without junction (not connected): Ubatt x=1010 crosses GND y=−670; PWM x=980 crosses READY y=−650. SCH-SVG.

### H1 (motor, 4-pin, header) — SCH-SVG A1, pin ends at x=90
| Pin | (x,y) | Net | Destination | Src |
|---|---|---|---|---|
| 1 | (90,−725) | STEPPER_A1 | U3-3 MA1; CN1-1 | SCH-SVG |
| 2 | (90,−715) | STEPPER_A2 | U3-4 MA2; CN1-2 | SCH-SVG |
| 3 | (90,−705) | STEPPER_B2 | U3-5 MB2; CN1-3 | SCH-SVG |
| 4 | (90,−695) | STEPPER_B1 | U3-6 MB1; CN1-4 | SCH-SVG |
- Numbering: SCH-SVG has exactly one pin-number text (1,2,3,4) and one pin-name text (1,2,3,4) per pin. The "1,1,2,3,4" in SCH-OLD was number + name overlap. Resolved. Matches SPEC §3.1.

### CN1 (430450400, 2×2) — SCH-SVG A1. Parallel to H1. NOT IN SPEC
| Pin | (x,y) | Net |
|---|---|---|
| 1 | (95,−760) | STEPPER_A1 |
| 2 | (15,−760) | STEPPER_A2 |
| 3 | (95,−770) | STEPPER_B2 |
| 4 | (15,−770) | STEPPER_B1 |

### H2 (UPDI, PZ254V-11-03P) — SCH-SVG A5/B5, pin ends at x=855
| Pin | (x,y) | Net | Destination | Src |
|---|---|---|---|---|
| 1 | (855,−620) | 5V | 5V flag | SCH-SVG |
| 2 | (855,−610) | UPDI | netport UPDI → U1-10 PA0 | SCH-SVG |
| 3 | (855,−600) | GND | GND flag | SCH-SVG |
- Matches SPEC §3.2.

### U3 (TMC2240 module symbol "TMC2240 Module") — SCH-SVG A2/A3
Symbol pin n ↔ module header (MOD-PIN; J numbering from TMCN §2): pins 1–8 = J2 reversed (U3 n = J2 9−n), pins 11–18 = J1 1–8, pins 9/10 = J3.
| U3 pin | Name on symbol | Module header | Net | Destination | Src |
|---|---|---|---|---|---|
| 1 | GND | J2-8 GND | GND | (270,−745)→(115,−745)→(115,−630) GND symbol; joins U3-7 and C4/C5 low side | SCH-SVG |
| 2 | VIO | J2-7 VIO | 5V | 5V flag (150,−755) | SCH-SVG |
| 3 | MA1 | J2-6 A1 | STEPPER_A1 | H1-1, CN1-1 | SCH-SVG |
| 4 | MA2 | J2-5 A2 | STEPPER_A2 | H1-2, CN1-2 | SCH-SVG |
| 5 | MB2 | J2-4 B2 | STEPPER_B2 | H1-3, CN1-3 | SCH-SVG |
| 6 | MB1 | J2-3 B1 | STEPPER_B1 | H1-4, CN1-4 | SCH-SVG |
| 7 | GND | J2-2 GND | GND | (270,−685)→(115,−685) GND bus | SCH-SVG |
| 8 | VM | J2-1 VM | 12V (VBAT) | 12V flag (125,−755); C4 100uF, C5 100nF | SCH-SVG |
| 9 | DIAG0 | J3-2 DIAG0 | DIAG | R2 10kΩ to 5V; U1-7 PB2 | SCH-SVG |
| 10 | AIN | J3-1 AIN | SENSE (wire label "AIN") | R5/R6 node, C7 | SCH-SVG |
| 11 | !EN | J1-1 EN | (no name) | R4 10kΩ to 5V; R1 1kΩ → U1-3 PA5 | SCH-SVG; user |
| 12 | MOSI | J1-2 MOSI | MOSI | U1-11 PA1 | SCH-SVG (text is "MOSI") |
| 13 | SPI_CLK | J1-3 SPI-CLK (silk "CLK") | SPI_CLK | U1-13 PA3 | SCH-SVG |
| 14 | CS | J1-4 CS | CS | U1-2 PA4, direct wire (430→565,−705) | SCH-SVG |
| 15 | MISO | J1-5 MISO | MISO | U1-12 PA2 | SCH-SVG |
| 16 | CLK | J1-6 CLK (silk "CLK") | CLK | **GND**: (430,−725)→(440,−725)→(440,−660) GND symbol | SCH-SVG |
| 17 | STEP | J1-7 STEP | STEP | U1-5 PA7 | SCH-SVG |
| 18 | DIR | J1-8 DIR | DIR | U1-4 PA6 | SCH-SVG |
- Symbol numbering ≠ module J1/J2 numbering. Check on PCB that footprint maps U3 pin n to the right pad (e.g. U3-8 VM = J2-1).
- MOD-PIN silk: "CLK" at J1-3 and J1-6. Outside labels "SPI-CLK" (J1-3) / "CLK" (J1-6). SCH-SVG names 13 SPI_CLK, 16 CLK. Correct.

---

## ATtiny1614 pins
U1 ATTINY1614-SSF, SCH-SVG A3/A4. Left pin ends x=565 (pin n at y = −725+10n), right pin ends x=730 (pin 14 at −715 … pin 8 at −655). Pin numbers per ATN p. 14. Thresholds at VDD 5 V: VIL ≤ 1.5 V, VIH ≥ 3.5 V (ATN §16, p. 513, derived). Internal pull-up 20/35/50 kΩ (ATN p. 514). PORT DIR/OUT reset values: NOT IN NOTES (ATN §5 lists offsets only). "hi-Z?" = unconfirmed.

| Pin | Port | Net | External parts on net | Dir | Level / polarity at MCU pin | During MCU reset | Quirk |
|---|---|---|---|---|---|---|---|
| 1 | VDD | 5V | C6 100nF to GND (550,−625/−585, B3); C8 100uF on rail | — | 5 V | — | — |
| 2 | PA4 | CS | direct to U3-14; TMC CSN internal pull-up (TMCN §1, p. 15) | out | active low | held high by TMC pull-up | SPI0 SS alt (ATN p. 18). Must be output or SSD=1, or SPI leaves master mode (ATN §7, p. 350–351) |
| 3 | PA5 | (no name) !EN | R1 1kΩ series (470…510,−665) → U3-11; R4 10kΩ to 5V and module 4.7kΩ pull-up on far side of R1 | out | low = driver on; see DRV_ENN quirk for low level | hi-Z? → pull-ups → driver disabled | Route (510,−665)→(510,−695)→(565,−695). SCH-SVG; user. TCB0 WO alt (ATN p. 18) |
| 4 | PA6 | DIR | netflag DIR on pin → U3-18 | out | DIR=0 increments MSCNT (TMCN §7, p. 20) | hi-Z? floats | — |
| 5 | PA7 | STEP | netflag STEP on pin → U3-17 | out | rising edge = step (dedge=0) | hi-Z? floats | Harmless: driver held disabled by EN pull-ups |
| 6 | PB3 | none | none. No-connect end marker at (565,−665) | — | — | — | Unconnected (SCH-SVG). SPEC §3.2: unused, enable internal pull-up. Symbol "TOSC/PB3" (TOSC1) |
| 7 | PB2 | DIAG | R2 10kΩ to 5V (420, A3/B3); U3-9. Module: R5 100Ω series, no pull-up (TMCN §4) | in | default open-drain, active **low** (TMCN p. 81) | R2 pulls high; TMC drives low during TMC reset (TMCN p. 57) | Route (565,−655)→(525,−655)→(525,−590)→(360,−590)→U3-9. Alt TCA0 WO2 / TOSC2 / EVOUT1 (ATN p. 18). Fully async (ATN §5) |
| 8 | PB1 | READY_OUT_MCU | R12 1kΩ series → Q4 base; R11 10kΩ base to GND (B5/C5) | out | **HIGH = READY on connector ≈ VBAT**, LOW = off | R11 holds Q4 off → READY low (fault) | Alt TCA0 WO1 (ATN p. 18) |
| 9 | PB0 | PWM_IN_MCU | R3 2kΩ series from connector; R8 1kΩ to 12V on connector side; C1 2.2nF to GND; D1 BAT54S to 5V / GND (B3/C3) | in | same polarity as connector; low = ECM transistor on | input; R8 pulls connector high | Alt TCA0 WO0 (ATN p. 18). Async source ASYNCCH1=0x0A (ATN §8) |
| 10 | PA0 | UPDI | netport UPDI → H2-2. No pull-up/down | — | — | UPDI | Keep RSTPINCFG = UPDI (ATN p. 39) |
| 11 | PA1 | MOSI | → U3-12; TMC SDI internal pull-up (TMCN p. 15) | out | SPI mode 3 | pulled high by TMC | — |
| 12 | PA2 | MISO | ← U3-15; TMC SDO tri-state (TMCN p. 15) | in | — | floats while CSN high | Alt EVOUT0 (ATN p. 18) |
| 13 | PA3 | SPI_CLK | → U3-13; TMC SCK internal pull-up (TMCN p. 15) | out | idle high (mode 3) | pulled high by TMC | Alt TCB1 WO, EXTCLK ("PA3/EXTCLK"). Never select CLKSEL EXTCLK (ATN p. 81) |
| 14 | GND | GND | (730,−715)→(825,−715): GND flag and U2-2 GND | — | — | — | — |

---

## TMC2240 module pins
On-module parts: TMCN (cites BTT-SCH = MOD-SCH). Board parts: SCH-SVG.
| Module pin | Net | Driven by | On-module parts | Board parts | State during MCU reset / power-up |
|---|---|---|---|---|---|
| J1-1 EN (DRV_ENN) | !EN | PA5 via R1 1kΩ | R3 **4.7 kΩ** to VCC_IO; IC pull-up 60/100/140 kΩ (TMCN §7, p. 10) | R4 10kΩ to 5V | high → driver **disabled** |
| J1-2 MOSI | MOSI | PA1 | IC internal pull-up (p. 15) | none | high |
| J1-3 SPI-CLK | SPI_CLK | PA3 | IC internal pull-up (p. 15) | none | high |
| J1-4 CS | CS | PA4 | IC internal pull-up (p. 15) | none | high (deselected) |
| J1-5 MISO | MISO | TMC SDO | tri-state output (p. 15) | none | floating |
| J1-6 CLK | CLK | GND | R2 10 kΩ to GND (TMCN §2) | tied to GND (SCH-SVG A3) | internal osc 11.9/12.5/13.2 MHz (TMCN §2, p. 12) |
| J1-7 STEP | STEP | PA7 | NOT IN NOTES | none | floating; ignored, driver disabled |
| J1-8 DIR | DIR | PA6 | NOT IN NOTES | none | floating |
| J2-1 VM | 12V (VBAT) | supply | OV brake circuit Q1/R9 2kΩ/1W (TMCN §6) | C4 100uF, C5 100nF | VBAT |
| J2-2 GND | GND | — | — | U3-7 | — |
| J2-3 B1 / J2-4 B2 / J2-5 A2 / J2-6 A1 | STEPPER_B1/B2/A2/A1 | TMC bridges | — | H1-4/3/2/1, CN1-4/3/2/1 | floating (DRV_ENN high) |
| J2-7 VIO | 5V | LM2936 | — | none local to U3 | 5 V |
| J2-8 GND | GND | — | — | U3-1 → GND bus (SCH-SVG) | — |
| J3-1 AIN | SENSE | divider R5/R6 | direct to IC pin 2, no filter (TMCN §6) | C7 100nF | 0.04123 × VBAT |
| J3-2 DIAG0 | DIAG | TMC open-drain (default) | R5 100Ω series, no pull-up (TMCN §4) | R2 10kΩ to 5V | **low during TMC reset** (p. 57); then high via R2 until an enabled diag0_* event |
- Module DRV_ENN pull-up = 4.7 kΩ (TMCN), not 10 kΩ as SPEC §3.2 says (CONFLICT 1). Board R4 10k is in parallel.
- Header "CLK" appears twice on MOD-PIN. J1-6 = chip CLK with 10k pull-down. Board ties it to GND.

---

## Power
| Item | Value | Src |
|---|---|---|
| Input | H3-1 / CN2-1 Ubatt → D5 SS14 → 12V net | SCH-SVG A5/A6 |
| D5 orientation | anode (975,−715) = Ubatt; cathode (975,−755) = 12V. Triangle apex and bar at top (y=−740). Forward Ubatt → VBAT | SCH-SVG; SPEC §3.1 |
| 12V net | = VBAT, raw battery after SS14, 9–16 V, 28 V jump | SPEC §3.0 |
| D5 drop | 0.35 V assumed by spec. SS14 datasheet not in sources | SPEC §3.3 |
| D3 SMBJ28A | cathode (1020,−755) = 12V; anode (1020,−715) = GND. Unidirectional TVS, correct orientation | SCH-SVG A6 |
| C3 100nF | 12V (945,−745) to GND (945,−705), at U2 IN | SCH-SVG A5 |
| U2 LM2936MPX-5.0/NOPB | 1 IN (930,−745) = 12V; 3 OUT (830,−745) = 5V; 2 GND (830,−765) = GND; 4 TAB (930,−765) = **GND** via (935,−765)→(935,−700)→(945,−700) junction with C3 low side | SCH-SVG A5; SPEC §3.0; user |
| C8 100uF (polarised, + at top) | 5V to GND. Pending BOM: 100 µF ≥ 10 V tantalum | SCH-SVG A5; SPEC §3.0 |
| C6 100nF | U1 VDD decoupling | SCH-SVG B3 |
| C4 100uF (polarised, + at top) | VM (145,−670) to GND (145,−640). Pending BOM: 100 µF/50 V alu electrolytic | SCH-SVG A1; SPEC §3.0 |
| C5 100nF | VM to GND | SCH-SVG A1 |
| 5V loads | U1 VDD, U3 VIO, R2, R4, H2-1, D1 high side | SCH-SVG |
| Divider | R5 100kΩ (12V→SENSE), R6 4.3kΩ (SENSE→GND), C7 100nF SENSE→GND | SCH-SVG A6 |
| Divider ratio | 4.3 / (100 + 4.3) = 0.04123 (derived) | |
| Divider Thevenin R | 100k ∥ 4.3k = 430/104.3 = 4.123 kΩ (derived) | |
| AIN τ | 4.123 kΩ × 100 nF = 0.412 ms (derived) | |
| AIN full-scale | 1.25 V / 0.04123 = 30.32 V VBAT (derived); AIN range 0–1.25 V (TMCN §6, p. 13) | |
| AIN at 28 V jump | (28 − 0.35) × 0.04123 = 1.140 V (derived), in range | |
| AIN leakage error | ±1 µA (TMCN p. 13) × 4.123 kΩ = ±4.1 mV AIN = ±0.10 V VBAT (derived) | |
| Divider current | 13.65 V / 104.3 kΩ = 0.131 mA (derived) | |
| Resistor tolerances | not drawn | SCH-SVG |

Threshold table (Ubatt → VBAT = Ubatt − 0.35 → AIN = ×0.04123 → counts at 305.2 µV/LSB (TMCN p. 96)), all (derived):
| Ubatt | VBAT | AIN | ADC_AIN |
|---|---|---|---|
| 7 V | 6.65 V | 0.2742 V | 898 |
| 8 V | 7.65 V | 0.3154 V | 1033 |
| 9 V | 8.65 V | 0.3566 V | 1168 |
| 12 V | 11.65 V | 0.4803 V | 1574 |
| 28 V | 27.65 V | 1.1400 V | 3735 |

---

## Hardware quirks

### PWM_IN (SCH-SVG B3/C3)
- Topology: H3-3 ── PWM_IN_ECM (405,−430) ── R8 1k up to 12V ── R3 2k ── node (450,−430) = PWM_IN_MCU: C1 2.2nF to GND, D1 BAT54S common pin ── PB0.
- D1 BAT54S (SCH-SVG): common pin (455,−430) on the signal node. Upper diode anode = common, cathode (500,−440) → 5V. Lower diode cathode = common, anode (500,−420) → (500,−360) → GND (C1 low side, GND symbol). Correct clamp to 5V / GND.
- Falling edge (ECM pulls low): τ = R3 × C1 = 2k × 2.2n = 4.4 µs. From ≈ 5 V to VIL 1.5 V: 4.4 × ln(5/1.5) = 5.3 µs (derived; D1 Vf ignored).
- Rising edge (ECM releases): C1 charges via R8 + R3 = 3 kΩ toward VBAT. τ = 6.6 µs. To VIH 3.5 V: VBAT 13.65 V: 6.6 × ln(13.65/10.15) = 1.96 µs. VBAT 8.65 V: 6.6 × ln(8.65/5.15) = 3.42 µs (derived).
- Net effect: measured LOW time = true − 5.3 + (1.96…3.42) = true − (1.9…3.3) µs, i.e. **shorter** (derived). At 7.14 ms period: −0.03…−0.05 % duty (derived). Negligible against 0.2 % hysteresis.
- PB0 Schmitt/hysteresis: NOT IN NOTES.
- Connector thresholds: R3 carries only leakage at DC, so MCU level ≈ connector level clipped by D1. High > 3.5 V, low < 1.5 V (derived from ATN p. 513). Original: high > 6.4 V, low < 3.2 V (SPEC §2). 1.5–3.2 V connector levels undefined here.
- ECM sink current when low: VBAT / R8 = 13.65 mA at 14 V, 27.65 mA at 28 V (derived).
- R8 dissipation, line held low: 13.65² / 1k = 0.19 W at 14 V; 27.65² / 1k = **0.76 W at 28 V** (derived). Above pending 0.5 W 2010 rating (SPEC §3.0).
- Clamp current, line released: (27.65 − 5 − Vf) / 3 kΩ ≈ 7.5 mA at 28 V; (13.65 − 5) / 3k ≈ 2.9 mA at 14 V (derived, Vf ignored). PB0 pin itself is protected by D1; the pin's internal clamp current limit is NOT IN NOTES.
- Clamp current flows into the 5V rail. LM2936 cannot sink, so 5V stays regulated only while 5V load > clamp current. Bench check: 5V rail at 28 V with MCU in reset (lowest load).
- PB0 alt TCA0 WO0. Never set TCA0.CTRLB.CMP0EN with default PORTMUX (ATN p. 18, 190).

### READY output (SCH-SVG B4/B5/C4/C5)
- Chain: PB1 → R12 1k (890…930,−450) → Q4 MMBT2222 base (875,−450), R11 10k base to GND. Q4 emitter (855,−430) → GND; collector (855,−470) → Q3 AO3407 gate (850,−480), R10 10k to 12V. Q3 source (820,−500) = 12V; drain (820,−460) → R9 680Ω → READY_OUT_ECM (C2 4.7nF to GND) → H3-4 / CN2-4.
- Q3 symbol (SCH-SVG): channel arrow points outward = P-channel; body-diode cathode at source (top), anode at drain. Q4 emitter arrow outward on lower lead = NPN, emitter to GND. Consistent with SPEC §3.1.
- Logic: PB1 HIGH → Q4 on → Q3 gate ≈ 0 V → Q3 on → READY ≈ VBAT via 680 Ω. PB1 LOW or hi-Z → R11 holds Q4 off → R10 holds Q3 off → READY pulled low by ECM load.
- During MCU reset/power-up: PB1 not driven → READY **low** (fault). Matches SPEC §3.2.
- Q4 base current ≈ (5 − 0.7)/1k − 0.7/10k = 4.23 mA (derived; Vbe 0.7 V assumed). Q4 collector ≈ VBAT / 10k = 1.4 mA at 14 V. Hard saturation.
- PB1 source current ≈ 4.3 mA (derived). Within VOH spec at 15 mA (ATN p. 513).
- READY high into ECM min load 1.2 kΩ at Ubatt 12 V: 11.65 × 1.2 / (1.2 + 0.68) = 7.44 V (derived, Q3 RDS(on) ignored). Spec > 7 V (SPEC §2). Margin 0.44 V.
- Q3 VGS when on ≈ −VBAT: −16 V at 16 V, **−27.65 V at 28 V** (derived). AO3407 VGS rating not in sources. Check AO3407 datasheet (±20 V would be exceeded). No gate zener drawn.
- R9 with H3-4 shorted to GND: 15.65² / 680 = 0.36 W at 16 V; **1.12 W at 28 V** (derived). Pending rating 0.5 W (SPEC §3.0).
- C2 / R9: τ = 680 × 4.7n = 3.2 µs (derived). Irrelevant for timing.
- D4 BAV99 tap: common pin (805,−400)→(820,−400) on the **Q3-drain / R9 node**, not the connector side. Upper diode cathode (770,−410) → 12V; lower diode anode (770,−390) → GND. Orientation correct (drain clamped to −Vf…VBAT+Vf). Connector-side surges reach D4 through R9 680 Ω; only C2 sits at the connector. SCH-SVG.

### DRV_ENN (EN)
- Pin: PA5 (U1-3) via R1 1 kΩ. SCH-SVG (510,−665)→(510,−695)→(565,−695); user. Matches SPEC §3.2.
- Pull-ups on U3-11: board R4 10 kΩ to 5V ∥ module R3 4.7 kΩ to VCC_IO (TMCN §7) ∥ IC 60–140 kΩ (TMCN p. 10) → 1/(0.1 + 0.2128 + 0.0167…0.0071) = **3.04–3.13 kΩ** (derived).
- Default with PA5 hi-Z: high → driver **disabled**.
- PA5 driven low through R1: V_EN = 5 × 1 / (1 + 3.13) = 1.21 V … 5 × 1 / (1 + 3.04) = 1.24 V (derived), plus MCU VOL drop at ≈ 1.2 mA (5 / 4.04…4.13 kΩ, derived). TMC2240 DRV_ENN VIL: NOT IN NOTES. If VIL ≈ 0.3 × VCC_IO = 1.5 V, margin ≈ 0.26 V. **Bench check: V at U3-11 with PA5 low; read IOIN.DRV_ENN (TMCN §4).**

### DIAG0
- R2 10 kΩ to 5V (SCH-SVG A3). No module pull-up (TMCN §4).
- Default GCONF.diag0_pushpull = 0 → open-drain, active low (TMCN p. 81).
- TMC reset / VCC_IO UVLO: DIAG0 driven low (TMCN p. 57, §8). PB2 reads low at power-up until TMC reset ends.
- Do not set diag0_pushpull = 1 without accounting for R2.
- Sink current when asserted: 5 V / (10k + 100 Ω) = 0.50 mA (derived).

### CLK
- U3-16 tied to GND on board (SCH-SVG A3). Module R2 10k pull-down (TMCN §2). Internal osc used (TMCN p. 15).

### AIN / SS14
- See Power. VBAT max readable 30.32 V (derived). Ubatt = VBAT + 0.35 V is a spec assumption (SPEC §3.3). SS14 Vf vs current/temperature not in sources. Calibrate at standing (150 mA) and moving (380 mA) load.
- Cross-check: ADC_VSUPPLY measures VM (= VBAT) directly, 9.732 mV/LSB, ±5 % (TMCN p. 96, 13).

### 28 V jump start
- VM = 27.65 V (derived). TMC VS operating max 36 V (TMCN p. 9). OK.
- SMBJ28A, LM2936 input and SS14 ratings not in sources.
- R8 0.76 W, R9 1.12 W (shorted), Q3 VGS −27.65 V, clamp 7.5 mA into 5V: see above.

### Alternate functions that can interfere (ATN p. 18)
| Pin | Alt | Risk |
|---|---|---|
| PA0 | UPDI/RESET | RSTPINCFG must stay UPDI (0x1) or the chip cannot be reprogrammed (ATN p. 39) |
| PA3 | EXTCLK, TCB1 WO | Never select EXTCLK. If TCB1 is used, keep CCMPEN = 0 |
| PA5 | TCB0 WO | EN pin. If TCB0 = PWM capture, keep CCMPEN = 0 or TCB0 drives EN |
| PA2 | EVOUT0 | Leave EVOUT off |
| PB0/PB1/PB2 | TCA0 WO0/1/2 | If TCA0 is used, keep CMPnEN = 0 |
| PB2/PB3 | TOSC2/TOSC1 | Do not enable XOSC32K |
| PB2 | EVOUT1 | Leave off |

### Unused / missing / unconnected
- PB3 (pin 6): unconnected (SCH-SVG no-connect marker). SPEC §3.2: enable internal pull-up.
- No bulk/decoupling cap on board at U3-2 VIO (only C8/C6 elsewhere on 5V).
- No pull-up on UPDI (not needed for SerialUPDI).
- Designators skipped: R7, D2, Q1, Q2 (not on sheet). Informational.
- CN1/CN2 (430450400) duplicate H1/H3 pin-for-pin. Not in SPEC §3.1. Only one of each pair should be fitted/used, or both are paralleled.
- Dangling stubs, collinear-gap wires and junction-less crossings near H3/CN2: see CN2 table.
- Part numbers for H1/H3 not drawn. Resistor tolerances, capacitor voltages, resistor packages not drawn.

---

## Conflicts and unreadable items

| # | Tag | Item | Image (SCH-SVG) | Spec / notes |
|---|---|---|---|---|
| 1 | CONFLICT | DRV_ENN pull-up | Board R4 10kΩ to 5V | SPEC §3.2: "10 kΩ pull-up on module side". TMCN: module R3 = 4.7 kΩ. Effective 3.04–3.13 kΩ |
| 2 | CONFLICT (doc only) | U3 pins 9/10 labels | Symbol shows DIAG0 (9) / AIN (10) | SPEC §3.0 says image still shows INDEX/DIAG. Note is stale |
| 3 | NOT IN SPEC | CN1, CN2 (430450400) | Parallel to H1 / H3, same pin mapping | SPEC §3.1 lists only H1, H3. No pin disagreement |
| — | NOT INSPECTED | SCH-PDF | — | No PDF renderer in this pass. SVG + PNG2 used |
| — | Not drawn | C4/C8 voltage and type, R8/R9 package, resistor tolerance, H1/H3 part numbers | — | SPEC §3.0 BOM changes pending |
| — | NOT IN NOTES | ATtiny PORT DIR/OUT reset values, PB0 Schmitt/hysteresis, pin clamp current limit; TMC2240 DRV_ENN VIL, STEP/DIR internal pulls | — | Needed for EN low-level margin |

### Resolved since previous version
| Old # | Item | Resolution | Src |
|---|---|---|---|
| 1 | EN / R1 landing pin | PA5 (pin 3). R1 right lead (510,−665) runs up to y=−695 = pin 3. PB3 unconnected | SCH-SVG; user |
| 3 | LM2936 TAB | GND. TAB wire (935,−765…−700) joins GND at C3 low side; the nearby x=945 line is the C3 12V-side wire | SCH-SVG; user |
| 5 | U3-1 GND | To GND bus via (115,−745)→(115,−630) | SCH-SVG |
| 6 | D1 BAT54S low side | Anode → GND via (500,−420)→(500,−360)→(450,−360). Not on signal node | SCH-SVG |
| 7 | D4 BAV99 tap | Q3-drain / R9 node (820,−400). Spec does not state side; no conflict | SCH-SVG |
| 8 | D5 / D3 orientation | D5 cathode to 12V; D3 cathode to 12V, anode GND. Both correct | SCH-SVG |
| 9 | "MDSI" label | Text is "MOSI" everywhere | SCH-SVG |
| 10 | H1 numbering | Pins 1–4, single numbering. SCH-OLD overlap | SCH-SVG |

Counts: CONFLICT 2 (#1, #2; #2 documentation only). AMBIGUOUS 0. UNREADABLE 0.

### Changelog vs previous version
- Primary source switched from SCH-OLD to SCH-SVG; grid refs re-derived from SVG coordinates.
- Added CN1 and CN2 (new in export, not in spec) and H3/CN2 wiring details (stubs, gap, crossings).
- PA5 = !EN via R1 confirmed; PB3 now "unconnected".
- U2 TAB = GND confirmed; CONFLICT removed.
- U3-1, D1 low side, D4 tap, D5/D3 orientation, MOSI label, H1 numbering: resolved.
- Q3/Q4 symbol polarity verified.
- Corrected EN pull-up range 3.04–3.10 → 3.04–3.13 kΩ and V_EN 1.22–1.24 → 1.21–1.24 V.
- Corrected PWM edge-delay sign: measured LOW time is 1.9–3.3 µs shorter (was "2–3.5 µs longer"). Magnitude still ≈ 0.03–0.05 % duty.
- No part values changed.

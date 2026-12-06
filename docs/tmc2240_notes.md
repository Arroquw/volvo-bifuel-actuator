# TMC2240 notes

Sources:
- DS = `docs/tmc2240_datasheet.pdf`, ADI TMC2240 Rev 2 (11/23). `p. N` = DS page.
- BTT-UM = `docs/BIGTREETECH TMC2240 v1.0 User Manual.pdf` (rev 01.01). Used only for module facts.
- BTT-SCH = `docs/TMC2240_V1.0-SCH.pdf` (1 page). Used only for module facts.
- "(derived)" = arithmetic on cited values, not stated in the source.

---

## VERIFY items

| Spec ref | Item | Answer | Cite |
|---|---|---|---|
| §3.2 PB2 | DIAG0 options / polarity | GCONF bits: diag0_error (5), diag0_otpw (6), diag0_stall (7), diag0_pushpull (12). Default: open-drain, active **low** (diag0_pushpull=0). diag0_pushpull=1 makes it push-pull, active **high**. DIAG0 is always pulled low during reset. During VCC_IO UVLO it is active low (open drain). No diag0_inverted bit exists. No diag0_intpol bit exists. diag0_nint_step is mentioned in the text, but there is no such bit in the GCONF map. | p. 57, 58, 68, 80, 81, 16, 62 |
| §3.3 | Internal osc ~12.5 MHz | fCLKOSC min 11.9 / typ 12.5 / max 13.2 MHz | p. 12 |
| §3.3 | CLK tied to GND → internal osc | Confirmed: "Tie to GND using short wire for internal clock" | p. 15, 68 |
| §3.3 | ADC_VSUPPLY present | Yes. ADC_VSUPPLY_AIN (0x50) bits 12:0. VS = ADC_VSUPPLY × 9.732 mV. Low-pass filtered. Updated every 2048 clocks. Accuracy −5…+5 %. | p. 77, 96, 66, 13 |
| §3.3 | AIN range / rate (not marked VERIFY) | Confirmed: 0–1.25 V. ADC rate fCLK/2048. VAIN = ADC_AIN × 305.2 µV | p. 13, 17, 68, 96 |
| §3.3 / §7 | Module R_IREF | **12 kΩ** (R1, IREF to GND) | BTT-SCH |
| §3.3 | Protection flag names | DRV_STATUS: ola (29), olb (30), s2ga (27), s2gb (28), s2vsa (12), s2vsb (13), ot (25), otpw (26). GSTAT: drv_err (1), uv_cp (2), vm_uvlo (4). | p. 79, 82, 115, 116 |
| §4.4 | Register addresses | All 19 expected addresses match the DS (table below in §3). Naming difference: the DS calls the register "GLOBAL SCALER" (0x0B) and the field "GLOBALSCALER". | p. 75–79, 86 |
| §4.4 | SPI mode 3 | Confirmed "SPI MODE 3" | p. 24 |
| §4.4 | 40-bit, MSB first, addr+32 data | Confirmed | p. 22, 23 |
| §4.4 | Write = addr \| 0x80 | Confirmed | p. 22, 74 |
| §4.4 | Read returned on next datagram | Confirmed (pipelined) | p. 22, 23 |
| §4.4 | First byte returned = SPI_STATUS | Confirmed (bits 39:32) | p. 22, 23 |
| §4.4 / §7 | Max SCK vs fCLK | fSCK max **10 MHz**. "SCK is independent from the clock frequency of the system." The only fCLK-dependent parameter is tCSH ≥ 4×TCLK. So the 4 MHz limit in the spec is not required by the DS. | p. 12, 24 |
| §4.7 | Short flag names s2ga/s2gb/s2vsa/s2vsb | Confirmed exact names | p. 79, 115, 116 |
| §4.7 | Open-load flag names | ola, olb | p. 115 |
| §4.7 | otpw / ot names | Confirmed | p. 115 |
| §7 | ADC LSB AIN / VSUPPLY | AIN: 305.2 µV/LSB. VSUPPLY: 9.732 mV/LSB | p. 96 |
| §3.2 PA5 (not marked VERIFY) | Module pull-up on DRV_ENN = 10 kΩ? | The schematic shows R3 **4.7 kΩ** DRV_ENN→VCC_IO, not 10 kΩ. The chip also has an internal pull-up (60/100/140 kΩ). | BTT-SCH; p. 10, 16 |

---

## 1. SPI interface

| Item | Value | Cite |
|---|---|---|
| Mode | SPI MODE 3 | p. 24 |
| Sampling | SDI latched on SCK rising edge. SDO driven after SCK falling edge. | p. 23 |
| Bit order | MSB first | p. 22, 23 |
| Datagram | 40 bit = 8-bit addr (W + 7-bit addr) + 32-bit data | p. 22 |
| Write bit | bit 39 (MSB of addr byte). 1 = write, 0 = read. Write addr = addr + 0x80 | p. 22 |
| Read pipelining | The response carries data from the address sent in the *previous* datagram. After a write, the response echoes the previous write data. | p. 22, 23 |
| Example flow | `0x2100000000` → `SS`+unused. `0x2100000000` → `SS`+XACTUAL. `0xA700ABCDEF` → `SS`+XACTUAL. `0xA700123456` → `SS00ABCDEF` | p. 23 (Table 2) |
| Status latch | New status is latched at the end of each access and returned with the next transfer | p. 23 |
| Min clocks | ≥ 40 SCK per transaction. With >40 clocks, only the last 40 bits before CSN rises count. Extra bits shift out on SDO (daisy chain). | p. 23, 24 |
| CSN | Must stay low for the whole datagram. The command is latched on CSN rising edge. | p. 22, 23 |
| Interface select | UART_EN pin low = SPI. Internal pull-down. | p. 15 |
| SPI pins pull | CSN, SCK, SDI: internal pull-up | p. 15 |
| SDO | Three-state output (UART_EN=0) | p. 15 |

### SPI_STATUS (response bits 39:32) (p. 23, Table 3)
| Bit | Name | Source |
|---|---|---|
| 7:4 | don't care | not used |
| 3 | standstill | DRV_STATUS[31] |
| 2 | sg2 | DRV_STATUS[24] (StallGuard flag) |
| 1 | driver_error | GSTAT[1] ("clear by reading GSTAT") |
| 0 | reset_flag | GSTAT[0] ("clear by reading GSTAT") |

### SPI timing (p. 12)
| Param | Sym | Min | Typ | Max | Unit |
|---|---|---|---|---|---|
| SCK valid before/after CSN change | tCC | TSCLK | | | ns |
| CSN high time | tCSH | 4 × TCLK | | | ns |
| SCK low | tCL | 20 | | | ns |
| SCK high | tCH | 20 | | | ns |
| SCK freq | fSCK | | | 10 | MHz |
| SDI setup before SCK rise | tDU | 10 | | | ns |
| SDI hold after SCK rise | tDH | 10 | | | ns |
| Data out valid after SCK fall (VCC_IO=3.3 V) | tDO | | 27 | 40 | ns |
| SDI/SCK/CSN filter | tFILT | | 10 | | ns |
| SDO disable after CSN | tZC | (shown in Fig. 4, p. 24, no value) | | | |

- tCSH worst case with internal osc (11.9 MHz): 4 × 84.0 ns = 336 ns (derived).

---

## 2. Clock

| Item | Value | Cite |
|---|---|---|
| Internal fCLKOSC | 11.9 / 12.5 / 13.2 MHz (min/typ/max) | p. 12 |
| Ext clock fCLK | 8 / 16 / 20 MHz | p. 12 |
| Ext clock duty | 40–60 % | p. 12 |
| Ext clock detection | 4–8 cycles | p. 12 |
| Ext clock timeout | 12–16 cycles of fCLKOSC | p. 12 |
| Ext clock lower freq threshold fCLKLO | 4 MHz | p. 12 |
| CLK tied to GND | Uses the internal oscillator. "Directly tie the CLK input pin to GND close to the IC." | p. 15, 68 |
| Ext clock enable | Automatic as soon as a clock is present at CLK | p. 68 |
| Clock loss | "internal clocks takes over seamlessly and automatically" | p. 15, 68 |
| Clock source readback | IOIN.EXT_CLK (bit 14): 0 = internal (12.5 MHz), 1 = external | p. 68, 85 |

### Module (BTT) CLK wiring
| Item | Value | Cite |
|---|---|---|
| IC CLK pin 30 | Net CLK has **R2 10 kΩ to GND** on the module and is routed to header J1 pin 6 | BTT-SCH |
| Header label conflict | The left header silkscreen shows "CLK" twice. J1-3 = SPI_SCK, J1-6 = IC CLK. | BTT-SCH, BTT-UM p. 5 |
| J1 order | 1 DRV_ENN, 2 SPI_MOSI, 3 SPI_SCK, 4 SPI_NSS, 5 SPI_MISO, 6 CLK, 7 STEP, 8 DIR | BTT-SCH |
| J2 order | 1 VM, 2 GND, 3 BMB1, 4 BMB2, 5 BMA2, 6 BMA1, 7 VCC_IO, 8 GND | BTT-SCH |
| J3 (top) | 1 AIN, 2 DIAG0 | BTT-SCH |

---

## 3. Register map

R = read only. RW = write/read. W1C = write 1 to clear. Reset = composite of the per-field resets in the DS (derived where marked).

| Addr | Name | R/W | Reset (32-bit) | Cite |
|---|---|---|---|---|
| 0x00 | GCONF | RW | 0x00000008 (multistep_filt=1) (derived) | p. 75, 80 |
| 0x01 | GSTAT | R/W1C | 0x0000001D (vm_uvlo, register_reset, uv_cp, reset = 1) (derived) | p. 75, 82 |
| 0x02 | IFCNT | R | 0x0 (UART only, disabled in SPI) | p. 75, 83 |
| 0x03 | NODECONF | RW | 0x0 | p. 75, 83 |
| 0x04 | IOIN | R (bit 12 OUTPUT RW) | VERSION = 0x40 "first version". OUTPUT=1. Other bits = pin states | p. 75, 84, 85 |
| 0x0A | DRV_CONF | RW | 0x0 | p. 75, 86 |
| 0x0B | GLOBAL SCALER | RW | 0x0 (= full scale) | p. 75, 86, 87 |
| 0x10 | IHOLD_IRUN | RW | 0x04011F08 (IRUNDELAY 4, IHOLDDELAY 1, IRUN 31, IHOLD 8) (derived) | p. 75, 87 |
| 0x11 | TPOWERDOWN | RW | 0x0A | p. 76, 88 |
| 0x12 | TSTEP | R | 0x0 | p. 76, 89 |
| 0x13 | TPWMTHRS | RW | 0x0 | p. 76, 89 |
| 0x14 | TCOOLTHRS | RW | 0x0 | p. 76, 90 |
| 0x15 | THIGH | RW | 0x0 | p. 76, 91 |
| 0x2D | DIRECT_MODE | RW | not stated | p. 76, 91 |
| 0x38 | ENCMODE | RW | 0x0 | p. 76, 92 |
| 0x39 | X_ENC | RW | 0x0 | p. 76, 93 |
| 0x3A | ENC_CONST | RW | 0x00010000 | p. 76, 94 |
| 0x3B | ENC_STATUS | R/W1C | 0x0 | p. 77, 95 |
| 0x3C | ENC_LATCH | R | 0x0 | p. 77, 95 |
| 0x50 | ADC_VSUPPLY_AIN | R | not stated | p. 77, 96 |
| 0x51 | ADC_TEMP | R | not stated | p. 77, 97 |
| 0x52 | OTW_OV_VTH | RW | 0x0B920F25 (derived from field resets) | p. 77, 97, 98 |
| 0x60–0x67 | MSLUT_0…7 | RW | 0xAAAAB554, 0x4A9554AA, 0x24492929, 0x10104222, 0xFBFFFFFF, 0xB5BB777D, 0x49295556, 0x00404222 | p. 61, 98–105 |
| 0x68 | MSLUTSEL | RW | 0xFFFF8056 | p. 61, 106 |
| 0x69 | MSLUTSTART | RW | 0x00F70000 (START_SIN90 = 247) | p. 61, 108 |
| 0x6A | MSCNT | R | 0x0 | p. 78, 109 |
| 0x6B | MSCURACT | R | CUR_A 0xF7, CUR_B 0x0 | p. 78, 109 |
| 0x6C | CHOPCONF | RW | 0x10410150 (intpol 1, TPFD 4, TBL 2, HEND 2, HSTRT 5, TOFF 0) (derived) | p. 78, 110 |
| 0x6D | COOLCONF | RW | 0x0 | p. 78, 113 |
| 0x6F | DRV_STATUS | R | not stated | p. 79, 114 |
| 0x70 | PWMCONF | RW | 0xC40C001D (derived) | p. 79, 116, 117 |
| 0x71 | PWM_SCALE | R | 0x0 | p. 79, 120 |
| 0x72 | PWM_AUTO | R | 0x0 | p. 79, 120 |
| 0x74 | SG4_THRS | RW | 0x00000200 (sg_angle_offset=1) (derived) | p. 79, 121 |
| 0x75 | SG4_RESULT | R | 0x0 | p. 79, 122 |
| 0x76 | SG4_IND | R | 0x0 | p. 79, 122 |

- General: "All registers become reset to 0 upon power up, unless otherwise noted." (p. 73)
- No register at 0x05–0x09, 0x0C–0x0F, 0x16–0x2C, 0x6E, 0x73 in the map (p. 75–79).

---

## 4. Bit fields

### GCONF 0x00 (p. 80, 81)
| Bit | Field | Reset | Meaning |
|---|---|---|---|
| 0 | – | – | reserved |
| 1 | fast_standstill | 0 | 0: standstill timeout 2^20 clk. 1: 2^18 clk |
| 2 | en_pwm_mode | 0 | 1: StealthChop2 enabled (velocity thresholds apply). Switch off→on only in standstill at IHOLD = IRUN |
| 3 | multistep_filt | **1** | "Enable step input filtering for StealthChop2" (decode text duplicated from en_pwm_mode, see Errata) |
| 4 | shaft | 0 | 1: inverse motor direction |
| 5 | diag0_error | 0 | 1: DIAG0 active on driver errors: ot, s2g, uv_cp |
| 6 | diag0_otpw | 0 | 1: DIAG0 active on otpw |
| 7 | diag0_stall | 0 | 1: DIAG0 active on stall ("set TCOOLTHRS before using") |
| 8 | diag1_stall | 0 | DIAG1 on stall |
| 9 | diag1_index | 0 | DIAG1 on index (LUT position 0) |
| 10 | diag1_onstate | 0 | DIAG1 active when chopper on |
| 11 | – | – | reserved |
| 12 | diag0_pushpull | 0 | 0: open collector, active low. 1: push-pull, active high |
| 13 | diag1_pushpull | 0 | same for DIAG1 |
| 14 | small_hysteresis | 0 | TSTEP compare hysteresis: 0 = 1/16, 1 = 1/32 |
| 15 | stop_enable | 0 | 1: ENCA high stops the sequencer |
| 16 | direct_mode | 0 | 1: coil currents taken from DIRECT_MODE (0x2D), scaled by IHOLD |

- DIAG0 always shows reset (active low during reset) (p. 57, 81).
- No diag0_inverted field exists (p. 75, 80).
- Module: DIAG0 pin 11 → R5 100 Ω series → J3-2. No pull-up on the module. DIAG1/SW not connected. (BTT-SCH)

### GSTAT 0x01 (p. 81, 82). Header: "Re-Write with '1' bit to clear respective flags"
| Bit | Field | Reset | Meaning |
|---|---|---|---|
| 0 | reset | 1 | IC has been reset. Active after boot, so clear after boot |
| 1 | drv_err | 0 | Driver shut down due to OT or short. "can only be cleared when the temperature is below the limit again" |
| 2 | uv_cp | 1 | Charge pump undervoltage. Driver disabled during UV. Latched. Active after boot |
| 3 | register_reset | 1 | Register map reset to defaults. Active after boot |
| 4 | vm_uvlo | 1 | VS undervoltage since last reset. Active after boot. W1C (also p. 68) |
| 7:5 | – | – | – |

### IOIN 0x04 (p. 84, 85)
| Bit | Field | Reset | Note |
|---|---|---|---|
| 0 | STEP | 0 | pin |
| 1 | DIR | 0 | pin |
| 2 | ENCB | 0 | pin |
| 3 | ENCA | 0 | pin |
| 4 | DRV_ENN | 0 | driver disabled/enabled state |
| 5 | ENCN | – | pin |
| 6 | UART_EN | 0 | 1 = UART |
| 7 | reserved | – | |
| 8 | COMP_A | 0 | chopper comparator A (IC test) |
| 9 | COMP_B | 0 | chopper comparator B (IC test) |
| 10 | COMP_A1_A2 | 0 | SG4 comparator A (IC test) |
| 11 | COMP_B1_B2 | 0 | SG4 comparator B (IC test) |
| 12 | OUTPUT | 1 | RW. SDO/NAO polarity in UART mode |
| 13 | EXT_RES_DET | 0 | 1: external resistor between REF and GND detected |
| 14 | EXT_CLK | 0 | 1: external clock in use |
| 15 | ADC_ERR | 0 | 1: ADC not working, do not use ADC features |
| 18:16 | SILICON_RV | 0x0 | silicon revision |
| 31:24 | VERSION | – | 0x40 = first version |

### DRV_CONF 0x0A (p. 86)
| Bits | Field | Reset | Decode |
|---|---|---|---|
| 1:0 | CURRENT_RANGE | 0 | 0: 1 A, 1: 2 A, 2: 3 A, 3: 3 A (peak). "Select the lowest fitting range" |
| 5:4 | SLOPE_CONTROL | 0 | 0: 100, 1: 200, 2: 400, 3: 800 V/µs |

### GLOBAL SCALER 0x0B (p. 87)
| Bits | Field | Reset | Decode |
|---|---|---|---|
| 7:0 | GLOBALSCALER | 0 | 0: full scale (or write 256). 1…31: **not allowed**. 32…255: 32/256…255/256 of max current. Hint: >128 recommended |

- Changing GLOBALSCALER invalidates StealthChop2 auto-tuning (p. 31).

### IHOLD_IRUN 0x10 (p. 87, 88)
| Bits | Field | Reset | Meaning |
|---|---|---|---|
| 4:0 | IHOLD | 8 (0b01000) | standstill current (0=1/32 … 31=32/32). IHOLD=0 + StealthChop2 → FREEWHEEL option |
| 12:8 | IRUN | 31 (0b11111) | run current (0=1/32 … 31=32/32). Hint: 16–31 for best microstepping |
| 19:16 | IHOLDDELAY | 1 | 0: instant power-down. 1..15: delay per current step = n × 2^18 clk |
| 27:24 | IRUNDELAY | 4 | 0: instant. 1..15: delay per increment step = IRUNDELAY × 512 clk |

### TPOWERDOWN 0x11 (p. 50, 88)
- Bits 7:0, reset 10. Delay after stst to power-down. Units 2^18 tCLK. Range 0…255 ("about 0 to 4 seconds"). "Setting 0 is no delay, 1 a one clock cycle delay. Further increment is in discrete steps of 2^18" (p. 50).
- Min 2 required for StealthChop2 PWM_OFS auto-tuning (p. 88).
- Reset 10 at 12.5 MHz ≈ 0.21 s (derived).

### TSTEP 0x12 (p. 50, 89)
- Bits 19:0, R. Time between two 1/256 microsteps, in units of 1/fCLK. Value is 2^20−1 on overflow or standstill.
- Thresholds use hysteresis 1/16 (or 1/32 with small_hysteresis). The second compare value is (Txxx × 15/16) − 1 or (Txxx × 31/32) − 1.
- Always normalised to 256 microsteps (p. 49).

### TPWMTHRS / TCOOLTHRS / THIGH (p. 50, 90, 91), all 19:0, reset 0
| Reg | Condition | Effect |
|---|---|---|
| TPWMTHRS 0x13 | TSTEP ≥ TPWMTHRS | StealthChop2 enabled (if en_pwm_mode). 0 = StealthChop2 only (p. 38) |
| TCOOLTHRS 0x14 | TCOOLTHRS ≥ TSTEP ≥ THIGH | CoolStep enabled. StealthChop2 disabled (p. 50) |
| TCOOLTHRS 0x14 | TCOOLTHRS ≥ TSTEP | stall output (DIAG0/1) enabled |
| THIGH 0x15 | TSTEP ≤ THIGH | CoolStep off, StealthChop2 off. vhighchm → chm=1/TFD=0. vhighfs → fullstep. Stall detection off 2–3 electrical periods when crossing THIGH |

### CHOPCONF 0x6C (p. 110–112)
| Bits | Field | Reset | Decode |
|---|---|---|---|
| 3:0 | TOFF | 0 | NCLK = 24 + 32 × TOFF. 0: driver disabled, all bridges off. 1: use only with TBL ≥ 2. 2…15 |
| 6:4 | HSTRT_TFD210 | 5 | chm=0: HSTRT, add 1…8 to HEND. HEND+HSTRT ≤ 16. chm=1: TFD[2:0] |
| 10:7 | HEND_OFFSET | 2 | chm=0: HEND −3…12 (%0000…%1111). chm=1: sine offset −3…12 |
| 11 | fd3 | 0 | chm=1: TFD[3] |
| 12 | disfdcc | 0 | chm=1: 1 = no comparator termination of fast decay |
| 13 | – | – | |
| 14 | chm | 0 | 0: SpreadCycle. 1: constant off time. Only effective if en_pwm_mode=0 or TSTEP < TPWMTHRS |
| 16:15 | TBL | 2 | 0: 16, 1: 24, 2: 36, 3: 54 clk. TBL=0 only with ext clk ≤ 8 MHz. TBL=1 OK with internal clk |
| 17 | – | – | |
| 18 | vhighfs | 0 | fullstep above VHIGH (switch at 45°) |
| 19 | vhighchm | 0 | chm=1, fd=0 above VHIGH. TOFF doubled |
| 23:20 | TPFD | 4 | passive fast decay NCLK = 128 × TPFD. 0 = disable |
| 27:24 | MRES | 0 | 0: 256, 1: 128, 2: 64, 3: 32, 4: 16, 5: 8, 6: 4, 7: 2, 8: FULLSTEP, 9: unused. step width = 2^MRES |
| 28 | intpol | 1 | 1: interpolate to 256 µsteps (MicroPlyer) |
| 29 | dedge | 0 | 1: step on both edges |
| 30 | diss2g | 0 | 1: short-to-GND protection disabled |
| 31 | diss2vs | 0 | 1: short-to-VS protection disabled |

### COOLCONF 0x6D (p. 113, 114)
| Bits | Field | Reset | Decode |
|---|---|---|---|
| 3:0 | semin | 0 | 0: CoolStep off. 1…15: lower threshold = SEMIN × 32 |
| 6:5 | seup | 0 | increment 1, 2, 4, 8 |
| 11:8 | semax | 0 | upper threshold = (SEMIN + SEMAX + 1) × 32 |
| 14:13 | sedn | 0 | decrement per 32, 8, 2, 1 SG values |
| 15 | seimin | 0 | 0: ½ IRUN (StealthChop needs IRUN ≥ 16). 1: ¼ IRUN (StealthChop needs IRUN ≥ 28) |
| 22:16 | sgt | 0 | **signed 7-bit**, −64…+63. Lower = more sensitive |
| 24 | sfilt | 0 | 1: SG2 filtered, updated every 4 fullsteps |

### DRV_STATUS 0x6F (p. 114–116), all R, reset not stated
| Bits | Field | Meaning |
|---|---|---|
| 9:0 | SG_RESULT | SG2 result (SpreadCycle), or SG4 depending on chopper mode. In standstill/SpreadCycle: coil A chopper on-time. 0 = highest load |
| 12 | s2vsa | short to supply phase A. Driver disabled. Stays until TOFF=0 or ENN |
| 13 | s2vsb | short to supply phase B. Same |
| 14 | stealth | 1: StealthChop2 active |
| 15 | fsactive | 1: fullstep active |
| 20:16 | CS_ACTUAL | actual current scale (CoolStep) |
| 24 | stallguard | stall detected (SG2 in SpreadCycle / SG4 in StealthChop2 / fullstep stall) |
| 25 | ot | overtemperature. Drivers disabled "until otpw is also cleared" |
| 26 | otpw | overtemperature pre-warning |
| 27 | s2ga | short to GND phase A. Driver disabled. Stays until TOFF=0 or ENN |
| 28 | s2gb | short to GND phase B. Same |
| 29 | ola | open load A. Informative only. False detection possible in fast motion and standstill |
| 30 | olb | open load B. Same |
| 31 | stst | standstill: 2^20 clk after last step |

### PWMCONF 0x70 (p. 116–119)
| Bits | Field | Reset | Decode |
|---|---|---|---|
| 7:0 | PWM_OFS | 0x1D | amplitude offset (see Errata: "Reset default=30" on p. 119) |
| 15:8 | PWM_GRAD | 0 | velocity gradient |
| 17:16 | PWM_FREQ | 0 | fPWM = 2/1024, 2/683, 2/512, 2/410 × fCLK |
| 18 | pwm_autoscale | 1 | auto current control |
| 19 | pwm_autograd | 1 | auto gradient |
| 21:20 | FREEWHEEL | 0 | (IHOLD=0) 0 normal, 1 freewheel, 2 LS short, 3 HS short |
| 22 | pwm_meas_sd_enable | 0 | measure in slow decay too |
| 23 | pwm_dis_reg_stst | 0 | disable regulation in standstill with reduced current |
| 27:24 | PWM_REG | 4 | regulation gradient 1…15 (0.5…7.5 increments) |
| 31:28 | PWM_LIM | 0xC | upper limit for PWM_SCALE_AUTO bits 7:4 when switching back to StealthChop2 |

- 12.5 MHz internal: fPWM = 24.4 / 36.6 / 48.8 / 61.0 kHz for PWM_FREQ 0–3 (p. 33).

### SG4_THRS 0x74 (p. 121, 122)
| Bits | Field | Reset | Meaning |
|---|---|---|---|
| 7:0 | SG4_THRS | 0 | stall if SG4_RESULT ≤ SG4_THRS. "covers half of the possible SG4_RESULT range" |
| 8 | sg4_filt_en | 0 | 1: average of 4 measurements, SG4_IND_x valid |
| 9 | sg_angle_offset | **1** | auto phase-shift compensation on StealthChop2→SpreadCycle switch |

### SG4_RESULT 0x75 (p. 53, 122)
- Bits 9:0, R. Updated every fullstep, independent of TCOOLTHRS/SG4_THRS. High = low load. "Bits 9 and 0 will always show 0." Range 0…510 (p. 53).

### SG4_IND 0x76 (p. 122, 123)
- SG4_IND_0 (7:0), _1 (15:8), _2 (23:16), _3 (31:24). Filtered mode only, except SG4_IND_0.

---

## 5. Current scaling

| Item | Value | Cite |
|---|---|---|
| IFS formula | IFS = KIFS(KV) / RREF(kΩ). IFS is a **peak** current | p. 47 |
| RREF range | 12…60 kΩ (EC). EC conditions use RREF 12…24 kΩ | p. 11, 9, 47 |
| VREF (IREF pin) | 0.882 / 0.9 / 0.918 V | p. 11 |
| KIFS range 00 | 11.75 A·kΩ (1 A FS @12 k) | p. 11, 47, 48 |
| KIFS range 01 | 24 A·kΩ (2 A) | p. 11, 47 |
| KIFS range 10/11 | 36 A·kΩ (3 A) | p. 11, 47 |
| Regulation accuracy | −5…+5 % (7–100 % FS, RREF 12 k) | p. 11 |
| GLOBALSCALER factor | n/256 (n = 32…255, 0 = 256/256) | p. 87 |
| CS factor | (CS+1)/32, CS = IRUN / IHOLD / CS_ACTUAL | p. 46, 87 |
| Sine table peak | wave swing −248…+248 | p. 59 |
| Fullstep current | 70.7 % of amplitude | p. 29 |
| Combined single equation (IFS × GS × CS) | NOT FOUND (only the separate factors above) | |

### RMS full scale per range vs RREF (p. 48, Table 18)
| RREF kΩ | 11 | 10 | 01 | 00 |
|---|---|---|---|---|
| 12 | 2.12 | 2.12 | 1.41 | 0.69 |
| 15 | 1.70 | 1.70 | 1.13 | 0.55 |
| 16 | 1.59 | 1.59 | 1.06 | 0.52 |
| 18 | 1.41 | 1.41 | 0.94 | 0.46 |
| 22 | 1.16 | 1.16 | 0.77 | 0.38 |
| 24 | 1.06 | 1.06 | 0.71 | 0.35 |
| 27 | 0.94 | 0.94 | 0.63 | 0.31 |
| 33 | 0.77 | 0.77 | 0.51 | 0.25 |
| 39 | 0.65 | 0.65 | 0.44 | 0.21 |
| 47 | 0.54 | 0.54 | 0.36 | 0.18 |
| 48 | 0.53 | 0.53 | 0.35 | 0.17 |
| 56 | 0.45 | 0.45 | 0.30 | 0.15 |

### Module
| Item | Value | Cite |
|---|---|---|
| R_IREF | **12 kΩ** (R1) | BTT-SCH |
| IFS peak @12 k | range 00: 11.75/12 = 0.979 A. 01: 2.0 A. 10/11: 3.0 A (derived) | p. 47 |
| Module spec | IRMS = 2.1 A, IFS = 3 A | BTT-UM p. 4 |
| Tolerance of R1 | NOT FOUND | |

- Derived example only (spec target ≈ 0.30 A peak, range 00): GLOBALSCALER 128 → 0.49 A scale → IRUN ≈ 19 gives (20/32) × 0.49 ≈ 0.31 A. GLOBALSCALER 0 (256) → IRUN ≈ 9 (below the recommended 16).

---

## 6. ADC

| Item | Value | Cite |
|---|---|---|
| Register | ADC_VSUPPLY_AIN 0x50 (R). ADC_AIN = bits 28:16 (13 bit). ADC_VSUPPLY = bits 12:0 (13 bit) | p. 77, 96 |
| AIN scaling | VAIN = ADC_AIN × 305.2 µV | p. 68, 96 |
| VSUPPLY scaling | VS = ADC_VSUPPLY × 9.732 mV (low-pass filtered) | p. 66, 96 |
| Update rate | every 2048 clocks. fSAMPLE,ADC = fCLK/2048 | p. 13, 96, 97 |
| Resolution | 12 bit + sign = 13 bit | p. 13 |
| AIN range | 0…1.25 V | p. 13, 17 |
| AIN abs max | −0.3 V to min(2.2, VDD1V8 + 0.3) V | p. 9 |
| AIN leakage | −1…+1 µA | p. 13 |
| AIN input freq | ≤ 70 kHz (undersampling accepted) | p. 13 |
| VS accuracy | −5…+5 % | p. 13 |
| Temp register | ADC_TEMP 0x51 bits 12:0 (R). Bits 28:16 RESERVED. Low-pass filtered. Every 2048 clk | p. 77, 97 |
| Temp formula | ADC_TEMP = 7.7 × TEMP + 2038. TEMP[°C] = (ADC_TEMP − 2038) / 7.7 | p. 65, 97 |
| Temp accuracy | ±10 °C | p. 13 |
| ADC fault | IOIN.ADC_ERR (bit 15) = 1 → do not use ADC | p. 85 |
| OTW_OV_VTH 0x52 | OVERTEMPPREWARNING_VTH 28:16, reset 0xB92 (= 120 °C). OVERVOLTAGE_VTH 12:0, reset 0xF25 ("Default: 38V. 36 V equals 1.125 V at ADC inputs") | p. 97, 98 |
| OV pin | ADC_VSUPPLY ≥ OVERVOLTAGE_VTH → OV goes Z (open drain) | p. 66 |

- Derived: 12.5 MHz / 2048 ≈ 6.1 kHz (≈ 164 µs). Full-scale AIN 1.25 V ≈ 4096 counts. With the spec divider 0.04123: ≈ 135.1 counts per V of VBAT.
- Module: AIN (IC pin 2) goes directly to J3-1. No filter on the module. (BTT-SCH)
- Module: OV drives Q1 (ES3400) + R9 2 kΩ/1 W from VM (on-board brake load). R10 10 k pull-up to VCC_IO, R11 10 Ω gate. (BTT-SCH)

---

## 7. STEP/DIR, enable, reset

### Timing (p. 12, 13)
| Param | Sym | Min | Max |
|---|---|---|---|
| Step freq, dedge=0 | fSTEP | | fCLK/4 |
| Step freq, dedge=1 | fSTEP | | fCLK/8 |
| Fullstep freq | fFS | | fCLK/512 |
| STEP high | tSH | tCLK + 20 ns | |
| STEP low | tSL | tCLK + 20 ns | |
| DIR/STEP to CLK setup | tSU | 10 ns | |
| DIR/STEP to CLK hold | tSH | 10 ns | |
| DIR to STEP setup | tSU | 20 ns | |
| DIR to STEP hold | tH | 20 ns | |

- Input filter ≈ 10 ns ±40 % (p. 28).
- DIR = 0 increments MSCNT, DIR = 1 decrements (p. 20, 28).
- dedge set → both edges active. Do not use dedge without 50 % duty (p. 28, 29).
- Standstill (stst) after 2^20 clk without a step (2^18 with fast_standstill) (p. 50, 81). That is ≈ 83.9 ms at 12.5 MHz (derived).
- MicroPlyer min input step rate: 16 Hz at 16 MHz (2^20 clk) (p. 29).

### DRV_ENN (p. 11, 16, 63)
| Item | Value |
|---|---|
| Polarity | high = power stage off, all outputs floating. Internal pull-up |
| Enable time TEN (falling edge → driver on) | max 1.5 µs |
| Disable time (rising edge → driver off) | max 6 µs |
| IC pull-up | RPULL 60 / 100 / 140 kΩ (p. 10) |
| Module | R3 4.7 kΩ DRV_ENN → VCC_IO (BTT-SCH) |

### Reset / power-up / sleep
| Item | Value | Cite |
|---|---|---|
| Register reset | All registers reset to 0 unless noted. Reset on power-up, sleep, or SLEEPN reset | p. 64, 73 |
| Reconfigure | Required after power-up / sleep / reset. Keep DRV_ENN high while configuring | p. 16, 64 |
| Detection | GSTAT.reset, register_reset, vm_uvlo, uv_cp set after boot. DIAG0 low during reset | p. 57, 82 |
| SLEEPN pulse | > 30 µs = chip reset. < 30 µs filtered | p. 63 |
| SLEEPN low | sleep, all supplies off. IVS 4 / 18 µA (typ/max) | p. 9, 63 |
| tSLEEP | max 50 µs | p. 11 |
| TWAKE (SLEEPN=1 → normal) | max 2.5 ms | p. 11 |
| SLEEPN levels | VIH ≥ 0.9 V, VIL ≤ 0.6 V. Internal pull-down 0.8/1.5 MΩ | p. 10 |
| Module SLEEPN | R8 4.7 kΩ to VCC_IO | BTT-SCH |
| Module UART_EN | R4 4.7 kΩ to VCC_IO marked NC → internal pull-down → SPI | BTT-SCH, p. 15 |
| Module mode | SPI by factory default | BTT-UM p. 4, 6 |
| MSCNT after power-up | 0 | p. 64 |

---

## 8. Protections

### Overcurrent / short (p. 11, 65, 67)
| Item | Value |
|---|---|
| OCP threshold range 10/11 | 5.0 A (min) |
| OCP threshold range 01 | 3.33 A |
| OCP threshold range 00 | 1.67 A |
| OCP blanking TOCP | 0.9 / 1.5 / 2.3 µs |
| Detection | over threshold longer than the blanking time → H-bridge disabled immediately |
| Retry | "trying three times" before the fault flag is set and the bridge is continuously disabled |
| Flags | s2ga, s2gb, s2vsa, s2vsb (DRV_STATUS). GSTAT.drv_err |
| Short to GND sensing | extra measurement of current through the high-side MOSFETs (p. 67) |
| Clear option 1 | cycle the DRV_ENN pin (p. 65) |
| Clear option 2 | TOFF = 0 in CHOPCONF, then TOFF > 0 (p. 65) |
| Flag lifetime | "stay active, until the driver is disabled by software (TOFF=0) or by the ENN input" (p. 115, 116) |
| Device during fault | alive. Config and status readable |
| Disable | diss2g (CHOPCONF 30), diss2vs (CHOPCONF 31) |
| StealthChop note | a stall or abrupt stop can cause overcurrent. Use the lowest current_range (p. 39) |

### Open load (p. 39, 67, 115)
- Detected by not reaching the target coil current. Also triggered by undervoltage, high velocity, short, or OT.
- Cannot be measured in standstill.
- Reliable method: SpreadCycle, motion of ≥ 4 fullsteps in one direction, low or nominal velocity.
- ola/olb are informative only. The driver takes no action.
- StealthChop2: constant OLA/OLB = coil interrupted. Flickering = coil resistance mismatch > ~5 %. With one coil open, the other coil can exceed target current up to the OCP trip.

### Thermal (p. 11, 65, 98, 115)
| Item | Value |
|---|---|
| TSD | 165 °C typ |
| Hysteresis | 20 °C typ. Text: re-enable below ≈ 145 °C |
| Behaviour | ot set. Driver three-stated. Auto re-enable after cooling |
| otpw | ADC-based. ADC_TEMP ≥ OVERTEMPPREWARNING_VTH. Default 0xB92 = 120 °C |
| Caveat | ADC senses chip average temperature. TSD can occur without otpw being asserted |

### UVLO (p. 11, 67, 68)
| Rail | Falling threshold min/typ/max | Hysteresis | Note |
|---|---|---|---|
| VS | 3.75 / 3.9 / 4.05 V | 0.12 V | text p. 67: "below 4.15V (max)". Flag GSTAT.vm_uvlo (W1C) |
| VCC_IO | 0.9 / 1.5 / 1.95 V | 100 mV | no communication possible. DIAG0 active low |
| Charge pump | on CP error (e.g. wrong cap) | – | GSTAT.uv_cp. Driver disabled |
| VS operating range | 4.5–36 V | – | p. 9 |
| VCC_IO range | 2.2–5.5 V | – | p. 10 |

---

## 9. StallGuard2 vs StallGuard4

| Item | SG2 | SG4 | Cite |
|---|---|---|---|
| Chopper | SpreadCycle | StealthChop2 | p. 21, 50, 52 |
| Threshold | COOLCONF.sgt, signed −64…+63 (0 = start value) | SG4_THRS 0…255 (higher = more sensitive) | p. 51, 53, 113 |
| Result | SG_RESULT 0…1023 (DRV_STATUS 9:0) | SG4_RESULT 0…510 (0x75) | p. 52, 53 |
| Stall condition | SG_RESULT reaches 0 | SG4_RESULT ≤ SG4_THRS (p. 122). "falls below" (p. 53, 58) | p. 58, 116, 122 |
| Update | every fullstep. sfilt = every 4 fullsteps | every fullstep. sg4_filt_en = average of 4 | p. 52, 54 |
| Filter for stall detect | sfilt = 0 recommended | sg4_filt_en = 0 for hard obstacle | p. 52, 54 |
| Velocity gate | stall output only when TSTEP ≤ TCOOLTHRS | "only enabled in StealthChop2 mode, and when TCOOLTHRS ≥ TSTEP > TPWMTHRS" | p. 50, 54, 58, 90 |
| Min velocity | unreliable at very low velocity, "for many motors, less than 1Rps". Also poor near back-EMF ≈ VS | same | p. 52, 55 |
| DIAG0 output | GCONF.diag0_stall=1 (+ TCOOLTHRS set) | same. "DIAG is pulsed" | p. 52, 54, 81 |
| Status flag | DRV_STATUS.stallguard (24). SPI_STATUS bit 2 | same | p. 23, 115 |

- TCOOLTHRS reset is 0, so the stall output is gated off until it is set (p. 81, 90).
- THIGH crossing disables stall detection for 2–3 electrical periods (p. 91).
- Disable CoolStep during SG2 homing (spurious stall) (p. 57).
- SG2 tuning: SG_RESULT ≈ 0–100 at max load before stall. No-load vs max-load difference ≥ 100 (p. 52).
- SG4 tuning: start SG4_THRS at half of the lowest SG4_RESULT before stall (p. 54).

---

## 10. Initialisation / quick start

| Step | Source |
|---|---|
| Keep DRV_ENN high while configuring after power-up/reset | p. 16, 64 |
| Clear GSTAT flags (write 1s) after boot to detect later faults | p. 68, 82 |
| Set CURRENT_RANGE (and IREF) for max motor current | p. 69 (Fig. 30) |
| Set GLOBALSCALER for max motor current at IRUN = 31 | p. 69 |
| IRUN up to 31. IHOLD 70 % of IRUN or lower | p. 69 |
| IRUNDELAY 1…15. IHOLDDELAY 1…15. TPOWERDOWN up to 255 | p. 69 |
| SpreadCycle: GCONF.en_pwm_mode = 0. CHOPCONF TOFF = 5, TBL = 2, HSTRT = 0, HEND = 0 | p. 71 (Fig. 32) |
| SpreadCycle tuning: increase HEND (max 15) for zero crossing. Decrease TOFF (min 2) for noise at standstill. Decrease HEND / increase HSTRT (max 7) for noise at speed | p. 71 |
| Hysteresis examples: HEND=6, HSTRT=0 (eff. 4, no decrement) or HEND=0, HSTRT=6 (eff. 4) | p. 45 |
| TOFF starting calc: TOFF = (tOFF × fCLK − 12)/32. 12 MHz, 25 kHz → 3.4 | p. 43 |
| StealthChop2 basic: TOFF = 3, TBL = 2, HSTART = 4, HEND = 0. PWM_FREQ for 20–40 kHz | p. 70 (Fig. 31) |
| CoolStep + SpreadCycle: SEMIN = 1, others 0. THIGH = TSTEP at VMAX. TCOOLTHRS slightly above TSTEP at selected velocity. Tune SGT | p. 73 (Fig. 34) |
| Enable StealthChop2 only in standstill at IHOLD = IRUN. Keep standstill ≥ 128 chopper periods | p. 39, 50 |
| Full register-write init sequence with values | NOT FOUND |

---

## 11. Errata

- There is no errata section or separate errata document in the DS. Errata document: NOT FOUND.
- Internal inconsistencies in the DS that affect the listed topics:

| # | Issue | Cite |
|---|---|---|
| 1 | GCONF.multistep_filt (bit 3) decode text is a copy of en_pwm_mode. Reset = 1 | p. 81 |
| 2 | PWM_OFS reset: 0x1D (p. 41, 117) vs "Reset default=30" (p. 119) | p. 41, 117, 119 |
| 3 | SG4_RESULT range 0…510 (p. 53) vs "Bits 9 and 0 will always show 0" (p. 122) | p. 53, 122 |
| 4 | SG4 stall: "falls below" (p. 53, 58) vs "≤ SG4_THRS" (p. 122) | |
| 5 | SG4 DIAG gate "TCOOLTHRS ≥ TSTEP > TPWMTHRS" (p. 54) vs stall gate "TSTEP ≤ TCOOLTHRS" (p. 58) | p. 54, 58 |
| 6 | VS UVLO: EC 3.75/3.9/4.05 V falling (p. 11) vs "below 4.15V (max)" (p. 67) | p. 11, 67 |
| 7 | GSTAT clear: SPI_STATUS says "clear by reading GSTAT" (p. 23). The register says W1C (p. 81, 82) | p. 23, 81, 82 |
| 8 | ot recovery: auto re-enable < ≈145 °C (p. 65) vs "disabled until otpw is also cleared" (p. 115) | p. 65, 115 |
| 9 | TOFF=1: "works with minimum blank time of 24 clocks" (p. 43) vs "use only with TBL ≥ 2" (p. 112) | p. 43, 112 |
| 10 | Fig. 4 SPI timing labels the first SDO bit "BIT 28" (expected 39) | p. 24 |
| 11 | OVERVOLTAGE_VTH reset 0xF25 "38V": 0xF25 × 9.732 mV = 37.73 V (derived) | p. 98 |
| 12 | Text mentions GCONF diag0_nint_step, but there is no such bit in the GCONF map | p. 62, 75, 80 |
| 13 | IRUN hint "Choose sense resistors…". The chip has no sense resistors (ICS) | p. 87 |

---

## Not found

1. Combined current equation IFS × GLOBALSCALER × (CS+1)/32 as a single formula (only the separate factors are given).
2. tZC value (SDO disable after CSN high).
3. tDO at VCC_IO = 5 V (only 3.3 V is specified).
4. Power-up delay from VS/VCC_IO valid until SPI is accessible (only TWAKE from sleep).
5. Signedness / two's-complement format of ADC_AIN and ADC_VSUPPLY.
6. AIN low-pass filtering (stated only for VSUPPLY and TEMP).
7. VSUPPLY measurement range / internal divider ratio (only "36 V equals 1.125 V").
8. Reset values of DRV_STATUS, ADC_VSUPPLY_AIN, ADC_TEMP, DIRECT_MODE.
9. Whether the SG2 stallguard flag / DIAG0 stall output is latched or momentary.
10. Numeric minimum velocity / TCOOLTHRS for StallGuard (qualitative only).
11. OCP retry interval / timing between the three retries.
12. Open-load detection current threshold.
13. Charge-pump UVLO threshold value.
14. otpw hysteresis.
15. Which GCONF bit routes vm_uvlo to DIAG0 ("depending on configured pin settings").
16. Full register-write init sequence with values.
17. Errata document.
18. Module R1 (R_IREF) tolerance.

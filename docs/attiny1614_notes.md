# ATtiny1614 notes

Sources:
- DS = ATtiny1614/1616/1617 Complete Datasheet DS40002204A (05/2020). `p. N` = PDF page. Printed footer "DS40002204A-page N" is the same number throughout.
- ER = Silicon Errata and Data Sheet Clarification DS80000886C (09/2021). `ER p. N` = PDF page, same as the printed footer. ER is newer than DS and takes precedence.
- Values marked `(derived)` are arithmetic on cited values. They are not stated in the source.

## VERIFY items

| Spec item | Answer | Source |
|---|---|---|
| §4.1 errata "TCB FRQPW not working with prescaled TCB clock" | **Applies to ATtiny1614, Rev. A and Rev. B.** ER 2.8.3: "The TCB Input Capture Frequency and Pulse-Width Measurement mode may lock to Freeze state if CLKSEL in TCB.CTRLA is set to any other value than 0x0." Workaround: "Only use CLKSEL equal to 0x0 when using Input Capture Frequency and Pulse-Width Measurement mode." | ER p. 2, p. 9 |
| §4.1 errata "drift above 85 °C after oscillator stop at VDD > 4.5 V" | **NOT FOUND** in ER DS80000886C (it lists every erratum for Rev. A and Rev. B) or in DS. There is no oscillator-drift erratum for ATtiny1614/1616/1617. The only oscillator/clock-related erratum is ER 2.2.1 (OSCLOCK fuse, see Errata). | ER p. 2–3; DS §40 p. 584 |
| §4.1 CPU 8 MHz = OSC20M 16 MHz (FREQSEL=0x1) with prescaler /2 | Supported: FREQSEL 0x1 = "Run at 16 MHz" (p. 37). MCLKCTRLB.PDIV 0x0 = division 2, PEN=1 enables it (p. 82). Register value 0x01 (derived). Under CCP IOREG (p. 79). | p. 37, 79, 82 |
| §4.1 16-bit TCB at 8 MHz overflows at 8.19 ms | 65536 / 8 MHz = 8.192 ms (derived). TCB MAX = 0xFFFF (p. 225). FRQPW behaviour when CNT reaches MAX: **NOT FOUND**. | p. 225 |
| §4.1 oscillator accuracy acceptable for ±5 % | OSC20M 16/20 MHz: ±2.0 % for T=[0,70] °C, VDD=[4.5,5.5] V (factory calibrated, 5 V); ±5.0 % over the full operation range. Note 3: "based on characterization and not covered by production test limits". | p. 511 |
| §4.2 which async channel can take PB0 | **ASYNCCH1**, value 0x0A = PORTB_PIN0. ASYNCCH0 = PORTA, ASYNCCH2 = PORTC, ASYNCCH3 = PIT/AC (no PORTB). Synchronous alternative: SYNCCH1 value 0x08 = PORTB_PIN0. | p. 121, 122 |
| §4.2 route channel to TCB0 | EVSYS.ASYNCUSER0 (user 0 = TCB0) = 0x4 (ASYNCCH1). TCB1 = ASYNCUSER11. Then TCB0.EVCTRL.CAPTEI=1. | p. 123, 236 |
| §4.2 start on falling edge → CCMP = LOW time | **Confirmed by EDGE table (Table in §21.5.3).** FRQPW, EDGE=1: "On the 1st Negative: Clear and restart counter / On the following Positive: Input Capture / On the 2nd Negative: Stop counter, interrupt". So CCMP = falling→rising = LOW time, and CNT at stop = falling→falling = period. | p. 236 |
| §4.2 FRQPW capture semantics | See the TCB section: CAPT is set on the 2nd start-type edge; read CNT before CCMP; reading CCMP clears CAPT and re-arms. ER 2.8.2: the flag is cleared by reading **CCMPH** (not CCMPL). | p. 228–229, 238; ER p. 9 |
| §4.8 MCU BOD "≈ 4.3 V" | **No 4.3 V level.** Levels: BODLEVEL0 1.8 V, BODLEVEL2 2.6 V, BODLEVEL7 4.2 V (typ). BODLEVEL7 = min 3.9 / typ 4.2 / max 4.5 V. Set by fuse only (BOD.CTRLB.LVL is read-only). | p. 36, 158, 510 |
| §5 fuses: OSCCFG 16 MHz, BOD enabled/sampled, WDT by SW, UPDI kept | OSCCFG.FREQSEL=0x1; BODCFG.ACTIVE 0x1 Enabled / 0x2 Sampled; WDTCFG=0x00 → WDT off at reset, SW-configurable, LOCK not auto-set; SYSCFG0.RSTPINCFG=0x1 UPDI. See Fuses section. | p. 35–39, 172 |
| §4.10 WDT ≈ 250 ms | PERIOD 0x6 = 256CLK = 0.25 s. CLK_WDT is from OSCULP32K: ±30 % full range (characterization). | p. 174, 512 |
| §3.2 14-pin SOIC pin numbers | Match DS: PA4=2, PA5=3, PA6=4, PA7=5, PB3=6, PB2=7, PB1=8, PB0=9, PA0=10, PA1=11, PA2=12, PA3=13, VDD=1, GND=14. | p. 14 |
| §3.2 SPI0 default pins | PA1 MOSI, PA2 MISO, PA3 SCK, PA4 SS (PORTMUX.CTRLB.SPI0=0). Confirmed. | p. 18, 128 |
| §4.4 SCK ≤ ~4 MHz (MCU side) | MCU SPI master fSCK max 10 MHz. At CLK_PER 8 MHz: DIV4 → 2 MHz; DIV4+CLK2X → 4 MHz (derived). TMC2240 limit is not in this doc. | p. 357, 516 |

## 1. Memory map / peripheral base addresses (Table 7-1, p. 44–45)

| Peripheral | Base |
|---|---|
| VPORTA | 0x0000 |
| VPORTB | 0x0004 |
| GPIO (GPIOR0–3) | 0x001C |
| CPU | 0x0030 |
| RSTCTRL | 0x0040 |
| SLPCTRL | 0x0050 |
| CLKCTRL | 0x0060 |
| BOD | 0x0080 |
| VREF | 0x00A0 |
| WDT | 0x0100 |
| CPUINT | 0x0110 |
| CRCSCAN | 0x0120 |
| RTC | 0x0140 |
| EVSYS | 0x0180 |
| CCL | 0x01C0 |
| PORTMUX | 0x0200 |
| PORTA | 0x0400 |
| PORTB | 0x0420 |
| SPI0 | 0x0820 (p. 45) |
| TCA0 | 0x0A00 (p. 45) |
| TCB0 | 0x0A40 (p. 45) |
| TCB1 | 0x0A50 (p. 45) |
| SYSCFG | 0x0F00 (p. 45) |
| NVMCTRL | 0x1000 |
| SIGROW | 0x1100 |
| FUSES | 0x1280 |
| USERROW | 0x1300 |

- VPORTC/PORTC only on devices with ≥20 pins (p. 45 note 1).
- Memory (p. 19–20): SRAM 2 KB @ 0x3800; EEPROM 256 B @ 0x1400; Flash 16 KB, mapped @ 0x8000 for LD/ST and @ 0x0000 for LPM; page 64 B.
- I/O 0x0000–0x003F (64 I/O regs, IN/OUT); ext. I/O 0x0040–0x0FFF (p. 20).
- Signature ATtiny1614 = 0x1E 0x94 0x22 (p. 21).
- SYSCFG.REVID @ offset 0x01 → 0x0F01: "0x00 = A, 0x01 = B" (p. 47–48).

## 2. CCP (§8.5.7, §8.7.1)

| Item | Value | Cite |
|---|---|---|
| CPU.CCP | offset 0x04 → 0x0034, reset 0x00 | p. 56–57 |
| SPM signature | 0x9D "Allow Self-Programming" | p. 57 |
| IOREG signature | 0xD8 "Unlock protected I/O registers" | p. 57 |
| Window | "Within four instructions" | p. 55 |
| Interrupts during window | ignored; they stay pending | p. 55, 57 |
| Readback | CCP[0]=1 while IOREG active; CCP[1]=1 while SPM active | p. 57 |
| Cancelled by | CPU write to I/O or data memory, LD/ST to Flash/NVMCTRL/EEPROM, SLEEP | p. 55 |
| CPU.SP | 0x003D/0x003E | p. 56 |
| CPU.SREG | offset 0x0F → 0x003F; bit 7 I, 6 T, 5 H, 4 S, 3 V, 2 N, 1 Z, 0 C; reset 0x00 | p. 56, 59 |

Protected registers (key IOREG unless noted):

| Register | Cite |
|---|---|
| CLKCTRL.MCLKCTRLA, MCLKCTRLB, MCLKLOCK, OSC20MCTRLA, OSC20MCALIBA, OSC20MCALIBB, OSC32KCTRLA, XOSC32KCTRLA | p. 79 |
| RSTCTRL.SWRR | p. 99 |
| CPUINT.CTRLA bits IVSEL, CVT | p. 108 |
| BOD.CTRLA.SLEEP only (SAMPFREQ and ACTIVE are not under CCP) | p. 155, 157 |
| WDT.CTRLA (PERIOD, WINDOW), WDT.STATUS.LOCK (SYNCBUSY is not under CCP) | p. 172, 175 |
| NVMCTRL.CTRLA (key SPM) | p. 65 (§9.3.6) |
| EVSYS: "Not applicable" | p. 117 |

16-bit register access (§8.5.6, p. 54–55):
- Write: low byte first (goes to TEMP), then high byte (copies both).
- Read: low byte first (high byte latched into TEMP), then high byte (read from TEMP).
- TEMP is shared per peripheral. Disable interrupts during 16-bit access, or have the ISR save and restore TEMP.

## 3. CLKCTRL (base 0x0060)

| Reg | Addr | Bits | Reset | Cite |
|---|---|---|---|---|
| MCLKCTRLA | 0x0060 | 7 CLKOUT; 1:0 CLKSEL | 0x00 | p. 81 |
| MCLKCTRLB | 0x0061 | 4:1 PDIV[3:0]; 0 PEN | 0x11 | p. 82 |
| MCLKLOCK | 0x0062 | 0 LOCKEN | from OSCLOCK fuse | p. 83 |
| MCLKSTATUS | 0x0063 | 7 EXTS, 6 XOSC32KS, 5 OSC32KS, 4 OSC20MS, 0 SOSC | 0x00 | p. 84 |
| OSC20MCTRLA | 0x0070 | 1 RUNSTDBY | 0x00 | p. 85 |
| OSC20MCALIBA | 0x0071 | 5:0 CAL20M | from fuse | p. 86 |
| OSC20MCALIBB | 0x0072 | 7 LOCK (R); 3:0 TEMPCAL20M | from fuse | p. 87 |
| OSC32KCTRLA | 0x0078 | 1 RUNSTDBY | 0x00 | p. 88 |
| XOSC32KCTRLA | 0x007C | 5:4 CSUT, 2 SEL, 1 RUNSTDBY, 0 ENABLE | 0x00 | p. 89 |

CLKSEL (p. 81):

| Value | Name | Source |
|---|---|---|
| 0x0 | OSC20M | 16/20 MHz internal |
| 0x1 | OSCULP32K | 32.768 kHz internal ULP |
| 0x2 | XOSC32K | 32.768 kHz crystal |
| 0x3 | EXTCLK | external clock |

PDIV (p. 82):

| Value | Division |
|---|---|
| 0x0 | 2 |
| 0x1 | 4 |
| 0x2 | 8 |
| 0x3 | 16 |
| 0x4 | 32 |
| 0x5 | 64 |
| 0x8 | 6 |
| 0x9 | 10 |
| 0xA | 12 |
| 0xB | 24 |
| 0xC | 48 |
| other | Reserved |

- PEN=0 → CLK_PER = CLK_MAIN, regardless of PDIV (p. 82).
- Reset value 0x11 = PDIV 0x8 (/6) + PEN.
- After reset: OSC20M with /6 → CLK_PER 2.66 MHz at 16 MHz or 3.3 MHz at 20 MHz (Table 10-1, p. 77).
- For 8 MHz: FREQSEL=16 MHz, write CCP=0xD8, then MCLKCTRLB=0x01 (PDIV=0x0 /2, PEN=1) (derived).
- Figure 10-2 lists "Div 1, 2, 4, 8, 16, 32, 64, 6, 10, 24, 48" and omits 12. The register table includes 0xA=12 (p. 76 vs p. 82).
- Changing CAL20M can overshoot: keep CLK_MAIN ≤ ¼ of max while changing (p. 77).
- OSC20M start-up 8 µs typ, within 2 % (p. 512).
- SIGROW frequency-error bytes (signed, "compressed Q1.10"):

| Byte | Addr | Cite |
|---|---|---|
| OSC16ERR3V | 0x1122 | p. 30 |
| OSC16ERR5V | 0x1123 | p. 31 |
| OSC20ERR3V | 0x1124 | p. 32 |
| OSC20ERR5V | 0x1125 | p. 33 |

  Usage example (USART): `baud *= (1024 + err); baud /= 1024` (p. 78).

## 4. Fuses (FUSE base 0x1280; summary p. 34)

| Fuse | Offset | Abs addr (derived) | Fields |
|---|---|---|---|
| WDTCFG | 0x00 | 0x1280 | 7:4 WINDOW[3:0], 3:0 PERIOD[3:0] → loaded into WDT.CTRLA |
| BODCFG | 0x01 | 0x1281 | 7:5 LVL[2:0], 4 SAMPFREQ, 3:2 ACTIVE[1:0], 1:0 SLEEP[1:0] |
| OSCCFG | 0x02 | 0x1282 | 7 OSCLOCK, 1:0 FREQSEL[1:0] |
| TCD0CFG | 0x04 | 0x1284 | CMPxEN / CMPx |
| SYSCFG0 | 0x05 | 0x1285 | 7:6 CRCSRC[1:0], 3:2 RSTPINCFG[1:0], 0 EESAVE |
| SYSCFG1 | 0x06 | 0x1286 | 2:0 SUT[2:0] |
| APPEND | 0x07 | 0x1287 | APPEND[7:0] |
| BOOTEND | 0x08 | 0x1288 | BOOTEND[7:0] |
| LOCKBIT | 0x0A | 0x128A | 0xC5 = unlocked |

- "When writing the fuses, all reserved bits must be written to '1'" (p. 25).
- Fuses can only be programmed by UPDI. They take effect after reset (p. 25).

OSCCFG.FREQSEL (p. 37):

| Value | Meaning |
|---|---|
| 0x1 | Run at 16 MHz with corresponding factory calibration |
| 0x2 | Run at 20 MHz with corresponding factory calibration |
| Other | Reserved |

- OSCLOCK=1 locks OSC20M calibration (p. 37). **Do not use. See ER 2.2.1.**

BODCFG (p. 36):

| Field | Value | Meaning |
|---|---|---|
| LVL | 0x0 | BODLEVEL0 1.8V |
| LVL | 0x2 | BODLEVEL2 2.6V |
| LVL | 0x7 | BODLEVEL7 4.2V |
| SAMPFREQ | 0x0 | 1 kHz |
| SAMPFREQ | 0x1 | 125 Hz |
| ACTIVE | 0x0 | Disabled |
| ACTIVE | 0x1 | Enabled |
| ACTIVE | 0x2 | Sampled |
| ACTIVE | 0x3 | Enabled with wake-up halted until BOD is ready |
| SLEEP | 0x0 | Disabled |
| SLEEP | 0x1 | Enabled |
| SLEEP | 0x2 | Sampled |
| SLEEP | 0x3 | Reserved |

- BODCFG example LVL7 + ACTIVE Enabled + SAMPFREQ 1 kHz + SLEEP Disabled = 0xE4 (derived). LVL7 + ACTIVE Sampled = 0xE8 (derived).
- BOD voltages: BODLEVEL7 3.9/4.2/4.5 V min/typ/max; BODLEVEL2 2.4/2.6/2.9; BODLEVEL0 1.7/1.8/2.0; hysteresis BODLEVEL7 80 mV typ (p. 510–511).

WDTCFG:
- Same PERIOD/WINDOW encodings as WDT.CTRLA (p. 35, 174).
- 0x00 = WDT off at boot.
- Non-zero PERIOD in the fuse auto-sets WDT.STATUS.LOCK, so software cannot change it (p. 170, 172).

SYSCFG0 (p. 39):

| Field | Value | Meaning |
|---|---|---|
| RSTPINCFG | 0x0 | GPIO |
| RSTPINCFG | 0x1 | UPDI |
| RSTPINCFG | 0x2 | RESET |
| RSTPINCFG | Other | Reserved |
| CRCSRC | 0x0 | FLASH |
| CRCSRC | 0x1 | BOOT |
| CRCSRC | 0x2 | BOOTAPP |
| CRCSRC | 0x3 | NOCRC |
| EESAVE | 0 | EEPROM erased during chip erase |
| EESAVE | 1 | EEPROM not erased |

- SYSCFG0 "Reset: 0xC4" in DS (p. 39).
- SYSCFG1.SUT (p. 40): 0x0 0 ms, 0x1 1 ms, 0x2 2 ms, 0x3 4 ms, 0x4 8 ms, 0x5 16 ms, 0x6 32 ms, 0x7 64 ms.

Factory defaults (ER 3.1.1, p. 14). ER says the DS "reset values" are actually factory-programmed values:

| Fuse | Factory default |
|---|---|
| WDTCFG | 0x00 |
| BODCFG | 0x00 |
| OSCCFG | "0x10" / `b00000010` (inconsistent within ER; binary = 0x02 = 20 MHz) |
| TCD0CFG | 0x00 |
| SYSCFG0 | 0xF6 (`b11110110`, RSTPINCFG=01 UPDI, EESAVE=0) |
| SYSCFG1 | 0x07 |
| APPEND | 0x00 |
| BOOTEND | 0x00 |
| LOCKBIT | 0xC5 |

- avr-gcc ELF fuse placement (FUSES section / `__fuse`): **NOT FOUND** in DS or ER.

## 5. PORT / VPORT

PORTx registers (offsets p. 136; PORTA 0x0400, PORTB 0x0420):

| Reg | Off | PORTA | PORTB | Note |
|---|---|---|---|---|
| DIR | 0x00 | 0x0400 | 0x0420 | |
| DIRSET | 0x01 | 0x0401 | 0x0421 | write 1 → set |
| DIRCLR | 0x02 | 0x0402 | 0x0422 | |
| DIRTGL | 0x03 | 0x0403 | 0x0423 | |
| OUT | 0x04 | 0x0404 | 0x0424 | |
| OUTSET | 0x05 | 0x0405 | 0x0425 | |
| OUTCLR | 0x06 | 0x0406 | 0x0426 | |
| OUTTGL | 0x07 | 0x0407 | 0x0427 | |
| IN | 0x08 | 0x0408 | 0x0428 | writing 1 toggles OUT (p. 145) |
| INTFLAGS | 0x09 | 0x0409 | 0x0429 | write 1 to clear (p. 146) |
| PINnCTRL | 0x10+n | 0x0410–0x0417 | 0x0430–0x0437 (PB0–PB3 = 0x0430–0x0433) | |

PINnCTRL (p. 147):

| Bit | Field | Meaning |
|---|---|---|
| 7 | INVEN | input and output inverted |
| 3 | PULLUPEN | pull-up enabled when the pin is input |
| 2:0 | ISC[2:0] | input/sense, values below |

- Pull-up is disconnected when the pin is an output (p. 133).
- RP = 20/35/50 kΩ min/typ/max (p. 514).

ISC values (p. 147):

| Value | Name | Meaning |
|---|---|---|
| 0x0 | INTDISABLE | interrupt off, input buffer on |
| 0x1 | BOTHEDGES | |
| 0x2 | RISING | |
| 0x3 | FALLING | |
| 0x4 | INPUT_DISABLE | IN not updated, event output = 0 (p. 135) |
| 0x5 | LEVEL | low level |
| other | Reserved | |

- INVEN toggling "causes an edge on the pin, which can be detected by all peripherals using this pin, and is seen by interrupts or events" (p. 133).
- Port events: every pin is an async level generator = pin value if the input buffer is enabled (p. 135).
- Px2 and Px6 have full async sensing; the others are partial (p. 18 note 2). PB2 is fully async.
- Partially async pins: min pulse 1 CLK_PER, 3 CLK_PER dead-time (p. 135).

VPORT (offsets p. 148). Same function as the PORT register (p. 134).

| VPORT reg | Off | VPORTA | VPORTB |
|---|---|---|---|
| DIR | 0x00 | 0x00 | 0x04 |
| OUT | 0x01 | 0x01 | 0x05 |
| IN | 0x02 | 0x02 | 0x06 |
| INTFLAGS | 0x03 | 0x03 | 0x07 |

- SBI/CBI/SBIS/SBIC work on 0x00–0x1F only. SBI/CBI "only operate on the specified bit", so they are safe on flag registers (p. 22).

## 6. PORTMUX (base 0x0200)

| Reg | Addr | Bits | Cite |
|---|---|---|---|
| CTRLA | 0x0200 | 5 LUT1, 4 LUT0, 2 EVOUT2, 1 EVOUT1, 0 EVOUT0 | p. 127 |
| CTRLB | 0x0201 | 4 TWI0, 2 SPI0, 0 USART0 (1 = alternate) | p. 128 |
| CTRLC | 0x0202 | 5:0 TCA05..TCA00 | p. 129 |
| CTRLD | 0x0203 | 1 TCB1, 0 TCB0 | p. 130 |

SPI0 pins (Table 5-1, p. 18):

| Signal | Default (SPI0=0) | Alternate (SPI0=1) |
|---|---|---|
| MOSI | PA1 | PC2 |
| MISO | PA2 | PC1 |
| SCK | PA3 | PC0 |
| SS | PA4 | PC3 |

- PORTC is not present on the 14-pin device (p. 45), so only the default pins are usable.
- Other 14-pin functions (p. 18): PA3 = TCB1 WO; PA5 = TCB0 WO; PB0 = TCA0 WO0; PB1 = TCA0 WO1; PB2 = TCA0 WO2 / TOSC2 / EVOUT1; PB3 = TOSC1; PA2 = EVOUT0; PA0 = RESET/UPDI.

## 7. SPI0 (base 0x0820)

| Reg | Addr | Bits | Cite |
|---|---|---|---|
| CTRLA | 0x0820 | 6 DORD, 5 MASTER, 4 CLK2X, 2:1 PRESC[1:0], 0 ENABLE | p. 357 |
| CTRLB | 0x0821 | 7 BUFEN, 6 BUFWR, 2 SSD, 1:0 MODE[1:0] | p. 358 |
| INTCTRL | 0x0822 | 7 RXCIE, 6 TXCIE, 5 DREIE, 4 SSIE, 0 IE | p. 359 |
| INTFLAGS (normal) | 0x0823 | 7 IF, 6 WRCOL | p. 360 |
| INTFLAGS (buffer) | 0x0823 | 7 RXCIF, 6 TXCIF, 5 DREIF, 4 SSIF, 0 BUFOVF | p. 361 |
| DATA | 0x0824 | DATA[7:0] | p. 362 |

- All reset values 0x00.
- DORD: 0 = MSb first, 1 = LSb first (p. 357).
- PRESC (p. 357): 0x0 DIV4 CLK_PER/4; 0x1 DIV16; 0x2 DIV64; 0x3 DIV128. CLK2X=1 doubles SCK in master mode.
- MODE (p. 358):

| Value | Leading edge | Trailing edge |
|---|---|---|
| 0x0 | Rising, sample | Falling, setup |
| 0x1 | Rising, setup | Falling, sample |
| 0x2 | Falling, sample | Rising, setup |
| 0x3 | Falling, setup | Rising, sample |

  "When the leading edge is rising, the SCK signal is low when idle" (p. 358).
- BUFWR: 0 = "first data transferred will be a dummy sample". BUFWR has no effect in master mode (p. 349, 358).
- IF: "set when a serial transfer is complete". Cleared by executing the vector, or by reading INTFLAGS with IF set and then accessing DATA (p. 360).
- WRCOL: set if DATA is written before the byte is shifted out. Cleared by reading INTFLAGS, then accessing DATA (p. 360).
- Normal mode: TX single-buffered, RX double-buffered. A write during a transfer corrupts data and sets WRCOL (p. 349–350).
- Master pin directions (Table 25-1, p. 349): MOSI, SCK and SS are user-defined (set DIR=1 for SPI to drive them). MISO is forced to input.
- SS in master mode (p. 350–351):

| SSD | SS config | Behaviour |
|---|---|---|
| 0 | input | Must be held high. Low → MASTER cleared, IF set, SPI becomes slave. Software must set MASTER again. |
| 0 | output | "can be used as a regular I/O pin ... will not affect the SPI system" |
| 1 | any | SPI does not use SS; regular I/O |

- For PA4 = software CS: DIR=1 (output), or SSD=1.
- SCK event generator exists; SPI has no event users (p. 355).
- Timing (Table 36-19, p. 516): master fSCK max 10 MHz; tSCK min 100 ns; tMIS 10 ns typ; tMIH 10 ns typ; tMOS 0.5·tSCK typ; tMOH 1.0 ns typ.
- SPI errata in ER: none (ER p. 2–3).

## 8. EVSYS (base 0x0180; summary p. 118)

| Reg | Addr |
|---|---|
| ASYNCSTROBE | 0x0180 |
| SYNCSTROBE | 0x0181 |
| ASYNCCH0..3 | 0x0182..0x0185 |
| SYNCCH0..1 | 0x018A..0x018B |
| ASYNCUSER0..12 | 0x0192..0x019E |
| SYNCUSER0..1 | 0x01A2..0x01A3 |

ASYNCCHn generator values (p. 121). PORT pin values exist only on these channels:

| Value | ASYNCCH0 | ASYNCCH1 | ASYNCCH2 | ASYNCCH3 |
|---|---|---|---|---|
| 0x00 | OFF | OFF | OFF | OFF |
| 0x01–0x09 | common: CCL_LUT0, CCL_LUT1, AC0_OUT, TCD0_CMPBCLR, TCD0_CMPASET, TCD0_CMPBSET, TCD0_PROGEV, RTC_OVF, RTC_CMP | (same) | (same) | (same) |
| 0x0A | PORTA_PIN0 | **PORTB_PIN0** | PORTC_PIN0 | PIT_DIV8192 |
| 0x0B | PORTA_PIN1 | PORTB_PIN1 | PORTC_PIN1 | PIT_DIV4096 |
| 0x0C | PORTA_PIN2 | PORTB_PIN2 | PORTC_PIN2 | PIT_DIV2048 |
| 0x0D | PORTA_PIN3 | PORTB_PIN3 | PORTC_PIN3 | PIT_DIV1024 |
| 0x0E–0x11 | PORTA_PIN4..7 | PORTB_PIN4..7 | PORTC_PIN4, PIN5, AC1_OUT, AC2_OUT | PIT_DIV512..64 |
| 0x12 | UPDI | AC1_OUT | — | AC1_OUT |
| 0x13 | AC1_OUT | AC2_OUT | - | AC2_OUT |
| 0x14 | AC2_OUT | - | - | - |

SYNCCHn values (p. 122):

| Value | SYNCCH0 | SYNCCH1 |
|---|---|---|
| 0x01 | TCB0 | TCB0 |
| 0x02 | TCA0_OVF_LUNF | TCA0_OVF_LUNF |
| 0x03 | TCA0_HUNF | TCA0_HUNF |
| 0x04–0x06 | TCA0_CMP0..2 | TCA0_CMP0..2 |
| 0x07–0x0C | PORTC_PIN0..5 | 0x07 none; 0x08–0x0F = **PORTB_PIN0**..PIN7 (0x08 = PB0) |
| 0x0D–0x14 | PORTA_PIN0..7 | 0x10 = TCB1 |
| 0x15 | TCB1 | - |

ASYNCUSERn index (p. 123):

| n | User |
|---|---|
| 0 | **TCB0** |
| 1 | ADC0 |
| 2 | CCL_LUT0EV0 |
| 3 | CCL_LUT1EV0 |
| 4 | CCL_LUT0EV1 |
| 5 | CCL_LUT1EV1 |
| 6 | TCD0_EV0 |
| 7 | TCD0_EV1 |
| 8 | EVOUT0 |
| 9 | EVOUT1 |
| 10 | EVOUT2 |
| 11 | **TCB1** |
| 12 | ADC1 |

ASYNCUSER values (p. 123):

| Value | Channel |
|---|---|
| 0x0 | OFF |
| 0x1 | SYNCCH0 |
| 0x2 | SYNCCH1 |
| 0x3 | ASYNCCH0 |
| 0x4 | ASYNCCH1 |
| 0x5 | ASYNCCH2 |
| 0x6 | ASYNCCH3 |

- SYNCUSERn (p. 124): 0 = TCA0, 1 = USART0. Values 0x0 OFF, 0x1 SYNCCH0, 0x2 SYNCCH1.
- **PB0 → TCB0** (derived from the above):
  - Async path: ASYNCCH1 (0x0183) = 0x0A, ASYNCUSER0 (0x0192) = 0x4.
  - Sync alternative: SYNCCH1 (0x018B) = 0x08, ASYNCUSER0 = 0x2.
- STROBE: writing a bit inverts that channel for one system clock cycle, which generates a single event (p. 119–120). Software events need the peripheral clock (p. 117).
- Default: all users and channels OFF (p. 117). CCP: "Not applicable" (p. 117).
- EVSYS errata in ER: none (ER p. 2–3).

## 9. TCB (TCB0 0x0A40, TCB1 0x0A50; summary p. 233)

| Reg | Off | TCB0 | TCB1 | Bits |
|---|---|---|---|---|
| CTRLA | 0x00 | 0x0A40 | 0x0A50 | 6 RUNSTDBY, 4 SYNCUPD, 2:1 CLKSEL[1:0], 0 ENABLE |
| CTRLB | 0x01 | 0x0A41 | 0x0A51 | 6 ASYNC, 5 CCMPINIT, 4 CCMPEN, 2:0 CNTMODE[2:0] |
| EVCTRL | 0x04 | 0x0A44 | 0x0A54 | 6 FILTER, 4 EDGE, 0 CAPTEI |
| INTCTRL | 0x05 | 0x0A45 | 0x0A55 | 0 CAPT |
| INTFLAGS | 0x06 | 0x0A46 | 0x0A56 | 0 CAPT |
| STATUS | 0x07 | 0x0A47 | 0x0A57 | 0 RUN (R) |
| DBGCTRL | 0x08 | 0x0A48 | 0x0A58 | 0 DBGRUN |
| TEMP | 0x09 | 0x0A49 | 0x0A59 | TEMP[7:0] |
| CNT | 0x0A | 0x0A4A | 0x0A5A | 16-bit |
| CCMP | 0x0C | 0x0A4C | 0x0A5C | 16-bit |

- All reset values 0x00 (p. 234–243).
- CLKSEL (p. 234):

| Value | Name | Clock |
|---|---|---|
| 0x0 | CLKDIV1 | CLK_PER |
| 0x1 | CLKDIV2 | CLK_PER/DIV2 |
| 0x3 | CLKTCA | "Use TCA_CLK from TCA0" |
| 0x4 | - | Reserved |

  - **DS inconsistency:** the RUNSTDBY text on the same page says "CLKSEL is set to 0x2 (CLK_TCA)". The field is 2 bits, so 0x4 cannot exist.
  - For FRQPW use 0x0 only (ER 2.8.3).
- RUNSTDBY: runs in Standby; not applicable with CLK_TCA (p. 234).
- SYNCUPD: restart TCB when TCA0 restarts or overflows; not applicable with CLKDIV2 (p. 234). ER 2.8.4: a TCA RESTART command does not restart TCB.
- CNTMODE (p. 235):

| Value | Name | Mode |
|---|---|---|
| 0x0 | INT | Periodic Interrupt |
| 0x1 | TIMEOUT | Time-out Check |
| 0x2 | CAPT | Input Capture on Event |
| 0x3 | FRQ | Input Capture Frequency Measurement |
| 0x4 | PW | Input Capture Pulse-Width Measurement |
| 0x5 | FRQPW | Input Capture Frequency and Pulse-Width Measurement |
| 0x6 | SINGLE | Single-Shot |
| 0x7 | PWM8 | 8-Bit PWM |

- CCMPEN = waveform output on pin (DIR must be output). CCMPINIT = initial pin level. ASYNC = Single-Shot only (p. 235).
- FILTER: 4-sample noise canceler on the system clock, adds 4 system clock cycles of delay (p. 231, 236).
- CAPTEI = enable input capture event (p. 236).
- Event input: sync, edge-detected, "needs to last for at least one CLK_PER cycle" (p. 232). The event pulse must be > 1 system clock cycle (p. 225). ER 2.8.1: high/low ≥ selected TCB clock period for TIMEOUT and FRQPW.
- Periodic Interrupt (p. 225–226):
  - Counts to CCMP (TOP), restarts from BOTTOM, sets CAPT at TOP.
  - If CCMP is set below CNT, it counts to MAX and wraps.
  - INTFLAGS.CAPT: "Set when the counter reaches TOP" (p. 238).
- CAPT clear: write 1, or read the capture register in capture modes (p. 238). ER 2.8.2: the clear happens on reading **CCMPH**, not CCMPL.
- Clear INTFLAGS after configuring, because a flag may be set during configuration (p. 231). Changing mode while enabled is not recommended (p. 231).
- Sleep: halted in Standby unless RUNSTDBY; halted in Power-Down (p. 232).
- Event generator: TCBn CAPT pulse, one CLK_PER (p. 231).

### FRQPW (CNTMODE 0x5) exact semantics

| Item | DS text / answer | Cite |
|---|---|---|
| Sequence EDGE=0 | "On the 1st Positive: Clear and restart counter / On the following Negative: Input Capture / On the 2nd Positive: Stop counter, interrupt" | p. 236 |
| Sequence EDGE=1 | "On the 1st Negative: Clear and restart counter / On the following Positive: Input Capture / On the 2nd Negative: Stop counter, interrupt" | p. 236 |
| Counter reset | On the 1st start-type edge (positive if EDGE=0, negative if EDGE=1) → "Clear and restart counter" | p. 236 |
| CCMP | Captured on the opposite edge: CNT copied to CCMP = pulse width (EDGE=1 → LOW time) | p. 228, 236 |
| CNT | Stops on the 2nd start-type edge → CNT = period | p. 228, 236 |
| CAPT flag | "Set on the second edge (positive or negative) when the counter is stopped; the flag clears when the capture is read" | p. 238 |
| Re-arm | "CAPT Interrupt flag is automatically cleared after the low byte of ... CCMP has been read, and the timer/counter is ready for a new capture sequence" (ER 2.8.2: actually on reading CCMPH) | p. 228; ER p. 9 |
| Read order | "the Count (TCBn.CNT) register must be read before the Compare/Capture (TCBn.CCMP) register, since it is reset to BOTTOM at the next positive edge" | p. 228 |
| Edges while waiting | Figure 21-8: "Ignored until CPU reads CCMP register" | p. 229 |
| Overflow | TCB has no overflow flag (INTFLAGS has only CAPT, p. 238). Behaviour when CNT reaches MAX (0xFFFF) in FRQPW: **NOT FOUND** | p. 233, 238 |
| Prescaler | Use CLKSEL=0x0 only (ER 2.8.3, Rev A and B: "may lock to Freeze state") | ER p. 9 |
| Recommended read (derived) | In the CAPT ISR or poll: read CNTL, CNTH (period), then CCMPL, CCMPH (pulse). Reading both CCMP bytes covers ER 2.8.2. CNT and CCMP share TEMP (p. 241), so read each 16-bit value low then high and do not interleave. | p. 54–55, 228, 241; ER p. 9 |

16-bit access rules:
- TEMP is shared by CNT and CCMP (p. 241).
- Low byte first on read and write (p. 54–55).
- ER 2.8.5: in PWM8 mode, CNT and CCMP still behave as 16-bit registers (use 16-bit access).

## 10. TCA0 normal/single mode (base 0x0A00; summary p. 188)

| Reg | Addr | Bits / note | Cite |
|---|---|---|---|
| CTRLA | 0x0A00 | 3:1 CLKSEL[2:0], 0 ENABLE | p. 189 |
| CTRLB | 0x0A01 | 6 CMP2EN, 5 CMP1EN, 4 CMP0EN, 3 ALUPD, 2:0 WGMODE[2:0] | p. 190 |
| CTRLC | 0x0A02 | 2:0 CMPnOV | p. 191 |
| CTRLD | 0x0A03 | 0 SPLITM | p. 192 |
| CTRLECLR | 0x0A04 | 3:2 CMD[1:0], 1 LUPD, 0 DIR | p. 193 |
| CTRLESET | 0x0A05 | 3:2 CMD[1:0], 1 LUPD, 0 DIR | p. 194 |
| CTRLFCLR | 0x0A06 | 3 CMP2BV, 2 CMP1BV, 1 CMP0BV, 0 PERBV | p. 195 |
| CTRLFSET | 0x0A07 | same as CTRLFCLR | p. 196 |
| EVCTRL | 0x0A09 | 3:1 EVACT, 0 CNTEI | p. 197 |
| INTCTRL | 0x0A0A | 6 CMP2, 5 CMP1, 4 CMP0, 0 OVF | p. 198 |
| INTFLAGS | 0x0A0B | 6 CMP2, 5 CMP1, 4 CMP0, 0 OVF (write 1 to clear) | p. 199 |
| DBGCTRL | 0x0A0E | 0 DBGRUN | p. 200 |
| TEMP | 0x0A0F | shared 16-bit temp | p. 201 |
| CNT | 0x0A20 | reset 0x00 | p. 202 |
| PER | 0x0A26 | reset 0xFFFF | p. 203 |
| CMP0/1/2 | 0x0A28 / 0x0A2A / 0x0A2C | | p. 204 |
| PERBUF | 0x0A36 | reset 0xFFFF | p. 205 |
| CMP0/1/2BUF | 0x0A38 / 0x0A3A / 0x0A3C | | p. 206 |

CLKSEL (p. 189):

| Value | Name | Value | Name |
|---|---|---|---|
| 0x0 | DIV1 | 0x4 | DIV16 |
| 0x1 | DIV2 | 0x5 | DIV64 |
| 0x2 | DIV4 | 0x6 | DIV256 |
| 0x3 | DIV8 | 0x7 | DIV1024 |

All are fTCA = fCLK_PER/N.

WGMODE (Table 20-6, p. 190):

| Value | Name | TOP | UPDATE | OVF |
|---|---|---|---|---|
| 0x0 | NORMAL | PER | TOP | TOP |
| 0x1 | FRQ | CMP0 | TOP | TOP |
| 0x3 | SINGLESLOPE | PER | BOTTOM | BOTTOM |
| 0x5 | DSTOP | PER | BOTTOM | TOP |
| 0x6 | DSBOTH | PER | BOTTOM | TOP and BOTTOM |
| 0x7 | DSBOTTOM | PER | BOTTOM | BOTTOM |

0x2 and 0x4 are Reserved.

- CMD (CTRLESET/CLR, p. 193–194): 0x0 NONE; 0x1 UPDATE; 0x2 RESTART; 0x3 RESET ("ignored if the timer/counter is enabled"). RESTART sets counter, direction and compare outputs to 0 (p. 184).
- Normal mode: counts up to TOP=PER, wraps to 0 at the next tick (p. 180).
- Writing PER unbuffered below CNT → wraparound via MAX (p. 181).
- PERBUF/CMPnBUF are applied on UPDATE (p. 180).
- 16-bit rules: TEMP shared, low byte first (p. 54–55, 201).
- CMPnEN overrides the PORT output; pin DIR must be output (p. 190).
- Sleep: runs in Idle (p. 187).
- TCA0 OVF vector = 8 (p. 46).
- ER 2.7.1: RESTART (command or event) resets DIR to up in NORMAL/FRQ. Workaround: none (ER p. 8).

## 11. RTC / PIT (base 0x0140; summary p. 300)

| Reg | Addr | Bits | Cite |
|---|---|---|---|
| CTRLA | 0x0140 | 7 RUNSTDBY, 6:3 PRESCALER[3:0], 0 RTCEN | p. 300 |
| STATUS | 0x0141 | 3 CMPBUSY, 2 PERBUSY, 1 CNTBUSY, 0 CTRLABUSY | p. 302 |
| INTCTRL | 0x0142 | 1 CMP, 0 OVF | p. 302 |
| INTFLAGS | 0x0143 | 1 CMP, 0 OVF | p. 300 |
| TEMP | 0x0144 | | p. 300 |
| DBGCTRL | 0x0145 | 0 DBGRUN | p. 300 |
| CLKSEL | 0x0147 | 1:0 CLKSEL | p. 307 |
| CNT | 0x0148 | 16-bit | p. 300 |
| PER | 0x014A | 16-bit | p. 300 |
| CMP | 0x014C | 16-bit | p. 300 |
| PITCTRLA | 0x0150 | 6:3 PERIOD[3:0], 0 PITEN | p. 311 |
| PITSTATUS | 0x0151 | 0 CTRLBUSY | p. 312 |
| PITINTCTRL | 0x0152 | 0 PI | p. 313 |
| PITINTFLAGS | 0x0153 | 0 PI (write 1 to clear) | p. 314 |
| PITDBGCTRL | 0x0155 | 0 DBGRUN | p. 300 |

RTC.CLKSEL (p. 307):

| Value | Name | Source |
|---|---|---|
| 0x0 | INT32K | 32.768 kHz from OSCULP32K |
| 0x1 | INT1K | 1.024 kHz from OSCULP32K |
| 0x2 | TOSC32K | XOSC32K or external clock on TOSC1 |
| 0x3 | EXTCLK | EXTCLK pin |

- Change the clock source only while the RTC/PIT is disabled (p. 75).

PITCTRLA.PERIOD (p. 311), in RTC clock cycles:

| Value | Name | Value | Name |
|---|---|---|---|
| 0x0 | OFF | 0x8 | CYC512 |
| 0x1 | CYC4 | 0x9 | CYC1024 |
| 0x2 | CYC8 | 0xA | CYC2048 |
| 0x3 | CYC16 | 0xB | CYC4096 |
| 0x4 | CYC32 | 0xC | CYC8192 |
| 0x5 | CYC64 | 0xD | CYC16384 |
| 0x6 | CYC128 | 0xE | CYC32768 |
| 0x7 | CYC256 | 0xF | Reserved |

- 1 ms tick: no exact option.
  - INT32K + CYC32 = 0.9765625 ms (derived).
  - INT1K + CYC4 = 3.906 ms (derived).
  - Accuracy follows OSCULP32K: ±3 % at 25 °C/3 V, ±10 % at 0–70 °C, ±30 % over the full range (p. 512).
- PIT setup (p. 296): set CLKSEL; PITINTCTRL.PI=1; PERIOD; PITEN=1.
- Check STATUS / PITSTATUS busy bits before writing, including on first configuration ("RTC peripheral is used internally during device start-up") (p. 296, 300).
- First PIT interrupt comes anywhere from ~0 to one full period after enable (p. 297).
- CLK_PER must be ≥ 4× CLK_RTC to read the counter (p. 295).
- PIT runs in all sleep modes (p. 299).
- Vectors: RTC_CNT = 6, RTC_PIT = 7 (p. 45–46).
- ER 2.6.1: any write to RTC.CTRLA resets the 15-bit prescaler (RTC and PIT). Workaround: none.
- ER 2.6.2: RTCEN=0 stops the PIT; PITEN=0 stops the RTC. Workaround: "Do not disable the RTC or the PIT if any of the modules are used." (ER p. 8)

## 12. WDT (base 0x0100)

| Reg | Addr | Bits | Reset | Cite |
|---|---|---|---|---|
| CTRLA | 0x0100 | 7:4 WINDOW[3:0], 3:0 PERIOD[3:0] | from FUSE.WDTCFG | p. 174 |
| STATUS | 0x0101 | 7 LOCK (CCP), 0 SYNCBUSY (R, not CCP) | 0x00 | p. 175 |

PERIOD / WINDOW values (p. 174):

| Value | Name | Time | Value | Name | Time |
|---|---|---|---|---|---|
| 0x0 | OFF | - | 0x6 | 256CLK | **0.25 s** |
| 0x1 | 8CLK | 0.008 s | 0x7 | 512CLK | 0.5 s |
| 0x2 | 16CLK | 0.016 s | 0x8 | 1KCLK | 1 s |
| 0x3 | 32CLK | 0.031 s | 0x9 | 2KCLK | 2 s |
| 0x4 | 64CLK | 0.063 s | 0xA | 4KCLK | 4 s |
| 0x5 | 128CLK | 0.125 s | 0xB | 8KCLK | 8 s |

Other values: Reserved.

- Clock: 1.024 kHz CLK_WDT_OSC from OSCULP32K, "not very accurate" (p. 170). OSCULP32K is ±30 % over the full range (p. 512).
- Enable: write a non-zero PERIOD. WINDOW≠0 → window mode: closed period WINDOW, then open period PERIOD (p. 170–171).
- Window mode: the first closed period starts after the first WDR. A WDR during the closed period causes a system reset (p. 171).
- CCP: CTRLA and STATUS.LOCK need IOREG (p. 172).
- LOCK: write-1 only; cleared only in debug mode; auto-set if the fuse PERIOD ≠ 0 (p. 172, 175).
- Sync: do not write CTRLA while SYNCBUSY=1 (p. 172).
- WDR takes 2–3 WDT clock cycles to sync. A WDR issued during that sync is ignored (p. 172).
- Reset is issued if WDR does not come before the time-out (p. 170). WDR opcode details: refers to the external Instruction Set Manual (§34, p. 499).
- WDT runs in all sleep modes while its clock is active (p. 172).
- WDT errata in ER: none.

## 13. BOD (base 0x0080)

| Reg | Addr | Bits | Reset | Cite |
|---|---|---|---|---|
| CTRLA | 0x0080 | 4 SAMPFREQ (R), 3:2 ACTIVE (R), 1:0 SLEEP (R/W, CCP) | from fuse | p. 157 |
| CTRLB | 0x0081 | 2:0 LVL (R) | from fuse | p. 158 |
| VLMCTRLA | 0x0088 | 1:0 VLMLVL | 0x00 | p. 159 |
| INTCTRL | 0x0089 | 2:1 VLMCFG, 0 VLMIE | 0x00 | p. 160 |
| INTFLAGS | 0x008A | 0 VLMIF | 0x00 | p. 161 |
| STATUS | 0x008B | 0 VLMS (1 = below VLM) | 0x00 | p. 162 |

- ACTIVE values (p. 157): 0x0 DIS; 0x1 ENABLED (continuous); 0x2 SAMPLED; 0x3 ENWAKE.
- SLEEP values (p. 157): 0x0 DIS; 0x1 ENABLED; 0x2 SAMPLED; 0x3 Reserved.
- LVL (p. 158): 0x0 BODLEVEL0 1.8V; 0x2 BODLEVEL2 2.6V; 0x7 BODLEVEL7 4.2V (typ).
- Runtime vs fuse: "BOD level and operating mode in Active and Idle sleep mode are set by fuses and cannot be changed by software." Only SLEEP can be changed at runtime (p. 154–155).
- VLMLVL (p. 159): 0x0 = 5 % above BOD; 0x1 = 15 %; 0x2 = 25 %; other Reserved.
  - Electrical typ values differ (p. 511): VLMLVL 0x0 → 4 %, 0x1 → 13 %, 0x2 → 25 %.
- VLMCFG (p. 160): 0x0 BELOW; 0x1 ABOVE; 0x2 CROSS.
- VLM follows the BOD mode: off if BOD is disabled, sampled if BOD is sampled (p. 154).
- Vector BOD_VLM = 2 (p. 45).
- Timing (p. 511): detection time 7 µs (continuous), 1 ms (sampled 1 kHz), 8 ms (sampled 125 Hz); start-up 40 µs typ.
- Max CLK_CPU 20 MHz at VDD 4.5–5.5 V (−40..105 °C) is guaranteed down to BODLEVEL7 (p. 506 note 3).
- Chip erase forces BOD ON; it fails if VDD < VBOD (p. 506).
- BOD errata in ER: none.

## 14. RSTCTRL (base 0x0040)

| Reg | Addr | Bits | Cite |
|---|---|---|---|
| RSTFR | 0x0040 | 5 UPDIRF, 4 SWRF, 3 WDRF, 2 EXTRF, 1 BORF, 0 PORF | p. 101 |
| SWRR | 0x0041 | 0 SWRE (CCP IOREG; reads 0) | p. 102 |

- RSTFR: write 1 to clear. A POR clears all flags except PORF. "After a POR, only the POR flag is set" (p. 101).
- Software reset: write CCP=0xD8, then SWRR=0x01 (derived from p. 97, 99, 102). The reset is immediate (p. 97).
- Fuses are reloaded on every reset type (Table 12-1, p. 98).

## 15. Interrupts / CPUINT

Vectors (Table 7-2, p. 45–46). Word address = 2 × vector number.

| Vec | Word addr | Source |
|---|---|---|
| 0 | 0x00 | RESET |
| 2 | 0x04 | BOD_VLM |
| 3 | 0x06 | PORTA_PORT |
| 4 | 0x08 | PORTB_PORT |
| 6 | 0x0C | RTC_CNT |
| 7 | 0x0E | RTC_PIT |
| 8 | 0x10 | TCA0_LUNF/TCA0_OVF |
| 9–12 | 0x12–0x18 | TCA0_HUNF, CMP0, CMP1, CMP2 |
| 13 | 0x1A | TCB0_INT |
| 14 | 0x1C | TCB1_INT |
| 26 | 0x34 | SPI0_INT |
| 30 | 0x3C | NVMCTRL_EE |

- Jump to handler: 3 cycles (jmp) for Flash > 8 KB (p. 104). Implied 2-word vectors (derived).
- avr-libc vector names (e.g. `TCB0_INT_vect`): **NOT FOUND**.

CPUINT (base 0x0110; p. 109):

| Reg | Addr | Bits |
|---|---|---|
| CTRLA | 0x0110 | 6 IVSEL, 5 CVT, 0 LVL0RR |
| STATUS | 0x0111 | 7 NMIEX, 1 LVL1EX, 0 LVL0EX |
| LVL0PRI | 0x0112 | |
| LVL1VEC | 0x0113 | |

- IVSEL and CVT are CCP-protected (p. 108).
- Init order (p. 104): (optional CPUINT config) → peripheral INTCTRL → SREG.I=1 (SEI).
- Flags are not auto-cleared on vector entry (p. 104). Exception: SPI IF is cleared by hardware when the vector executes (p. 360).
- SREG.I is not cleared on ISR entry and not set by RETI (p. 59).
- Two levels: 0 normal, 1 high (one vector selectable via LVL1VEC) (p. 103).

## 16. Electrical

| Item | Value | Cite |
|---|---|---|
| VDD operating | 1.8–5.5 V | p. 506 |
| Temp | −40..105 °C standard; −40..125 °C extended | p. 506 |
| Max CLK_CPU | 20 MHz @ VDD 4.5–5.5 V, −40..105 °C; 16 MHz @ 4.5–5.5 V, −40..125 °C; 10 MHz @ 2.7–5.5 V (105 °C); 8 MHz @ 2.7–5.5 V (125 °C); 5 MHz @ 1.8–5.5 V | p. 506 |
| OSC20M accuracy (5 V) | ±2.0 %, T=[0,70] °C, VDD=[4.5,5.5] V, factory calibrated | p. 511 |
| OSC20M accuracy (3 V) | ±2.0 % (0–70 °C, VDD 1.8–4.5 V); ±3.0 % at 25 °C 3.0 V; ±4.0 % at 0–70 °C 1.8–3.6 V | p. 511 |
| OSC20M full operation range | ±5.0 % | p. 511 |
| OSC20M note | accuracy rows with note 3 "based on characterization and not covered by production test limits"; accuracy is "relative to the factory-stored frequency value" | p. 511–512 |
| OSC20M user cal range | 14.5–17.5 MHz (16 MHz); 18.5–21.5 MHz (20 MHz); step 1.5 % | p. 511–512 |
| OSCULP32K | ±3 % (25 °C 3 V), ±10 % (0–70 °C), ±30 % full range | p. 512 |
| VIL | −0.2 .. 0.3×VDD | p. 513 |
| VIH | 0.7×VDD .. VDD+0.2 V | p. 513 |
| VIL2/VIH2 (RESET pin as I/O) | same thresholds | p. 513 |
| VOL @5 V, 15 mA | ≤ 1 V | p. 513 |
| VOH @5 V, 15 mA | ≥ 4 V | p. 513 |
| Pin group current | 100 mA max sink / source per port | p. 513 |
| Pull-up RP | 20 / 35 / 50 kΩ | p. 514 |
| SPI master fSCK | 10 MHz max | p. 516 |

- Thresholds at 5 V (derived): VIL max 1.5 V, VIH min 3.5 V.

## 17. Errata

DS §40.1 (p. 584) contains only a pointer: "Errata can be found in the ATtiny1614/1616/1617 Silicon Errata and Data Sheet Clarification (www.microchip.com/DS80000886)." The full list below is from ER DS80000886C, which takes precedence. Revisions covered: Rev. A, Rev. B (REVID 0x00 = A, 0x01 = B, p. 48).

| # | Module | Title | Rev A | Rev B | Workaround | ER p. |
|---|---|---|---|---|---|---|
| 2.2.1 | Device | Writing the OSCLOCK Fuse in FUSE.OSCCFG to '1' Prevents Automatic Loading of Calibration Values ("device will run with an uncalibrated OSC20M") | X | X | Do not use OSCLOCK; lock via CLKCTRL.OSC20MCALIBB.LOCK=1 | 4 |
| 2.3.1 | AC | AC Interrupt Flag Not Set Unless Interrupt is Enabled | X | X | Enable ACn.INTCTRL.CMP or poll ACn.STATUS.STATE | 4 |
| 2.3.2 | AC | False Triggers May Occur Under Certain Conditions (slew > 2 V/µs below 0.5 V CM; > 10 V/µs above; > 10 V/µs in LP mode) | X | - | None | 4–5 |
| 2.3.3 | AC | False Triggering When Sweeping Negative Input of the AC When the Low-Power Mode is Disabled | X | - | Enable AC.CTRLA.LPMODE | 5 |
| 2.4.1 | ADC | SAMPDLY and ASDV Does Not Work Together With SAMPLEN | X | X | With SAMPLEN > 0, clear CTRLD.SAMPDLY and ASDV | 5 |
| 2.4.2 | ADC | Pending Event Stuck When Disabling the ADC | X | X | Clear EVCTRL.STARTEI and wait for the conversion before disabling | 5 |
| 2.4.3 | ADC | ADC Functionality Cannot be Ensured with CLKADC Above 1.5 MHz and a Setting of 25% Duty Cycle | X | X | CALIB.DUTYCYC=0 if CLKADC > 1.5 MHz | 5–6 |
| 2.4.4 | ADC | ADC Performance Degrades with CLKADC Above 1.5 MHz and VDD < 2.7V | X | X | None | 6 |
| 2.4.5 | ADC | ADC Interrupt Flags Cleared When Reading RESH | X | X | In 8-bit mode read RESH, or clear the flag directly | 6 |
| 2.4.6 | ADC | Changing ADC Control Bits During Free-Running Mode not Working | X | X | Disable free-running before changing CTRLB/CTRLC/SAMPCTRL/MUXPOS/WINLT/WINHT | 6 |
| 2.4.7 | ADC | One Extra Measurement Performed After Disabling ADC Free-Running Mode | X | X | Write CTRLA.ENABLE=0 | 6 |
| 2.4.8 | ADC | ADC Wake-Up with WCMP | X | X | Use INITDLY before the next conversion | 7 |
| 2.5.1 | CCL | Connecting LUTs in Linked Mode Requires OUTEN Set to '1' | X | X | Link via event channel, or do not use that I/O pin elsewhere | 7 |
| 2.5.2 | CCL | D-latch is Not Functional | X | X | None | 7 |
| 2.5.3 | CCL | The CCL Must be Disabled to Change the Configuration of a Single LUT | X | X | None | 7 |
| 2.6.1 | RTC | Any Write to the RTC.CTRLA Register Resets the RTC and PIT Prescaler | X | X | None | 8 |
| 2.6.2 | RTC | Disabling the RTC Stops the PIT (and PITEN=0 stops the RTC) | X | X | Do not disable RTC or PIT if either is used | 8 |
| 2.7.1 | TCA | Restart Will Reset Counter Direction in NORMAL and FRQ Mode | X | X | None | 8 |
| 2.8.1 | TCB | Minimum Event Duration Must Exceed the Selected Clock Period (TIMEOUT and FRQPW modes) | X | X | Event high/low ≥ selected CLKSEL clock period | 8–9 |
| 2.8.2 | TCB | The TCB Interrupt Flag is Cleared When Reading CCMPH (instead of CCMPL) | X | X | Read both CCMPL and CCMPH | 9 |
| 2.8.3 | TCB | TCB Input Capture Frequency and Pulse-Width Measurement Mode Not Working with Prescaled Clock ("may lock to Freeze state if CLKSEL ... any other value than 0x0") | X | X | Only use CLKSEL = 0x0 in FRQPW | 9 |
| 2.8.4 | TCB | The TCA Restart Command Does Not Force a Restart of TCB (SYNCUPD; restarts only on TCA OVF) | X | X | None | 9 |
| 2.8.5 | TCB | CCMP and CNT Registers Operate as 16-Bit Registers in 8-Bit PWM Mode | X | X | Use 16-bit access | 9–10 |
| 2.9.1 | TCD | TCD Event Output Lines May Give False Events | X | X | Use delayed event, ≥ 1 cycle delay | 10 |
| 2.9.2 | TCD | TCD Auto-Update Not Working | X | - | None | 10 |
| 2.9.3 | TCD | Asynchronous Input Events Not Working When TCD Counter Prescaler is Used | X | X | Use SYNCPRES instead of CNTPRES, or sync input events | 10 |
| 2.9.4 | TCD | Halting TCD and Wait for SW Restart Does Not Work if Compare Value A is '0' or Dual Slope Mode is Used (in body only; missing from summary table) | X | X | CMPASET ≠ 0 and no dual slope | 10–11 |
| 2.10.1 | TWI | TIMEOUT Bits in the TWI.MCTRLA Register are Not Accessible | X | X | Write MSTATUS.BUSSTATE = 0x1 at init | 11 |
| 2.10.2 | TWI | TWI Master Mode Wrongly Detects the Start Bit as a Stop Bit | X | X | Wait ≥ 2 clock cycles after ENABLE before writing MADDR | 11 |
| 2.10.3 | TWI | TWI Smart Mode Gives Extra Clock Pulse | X | X | None | 11 |
| 2.10.4 | TWI | The TWI Master Enable Quick Command is Not Accessible | X | X | None | 11–12 |
| 2.11.1 | USART | TXD Pin Override Not Released When Disabling the Transmitter | X | X | Keep RXEN=1 while clearing TXEN, or write any USART register afterwards | 12 |
| 2.11.2 | USART | Full Range Duty Cycle Not Supported When Validating LIN Sync Field | X | X | None | 12 |
| 2.11.3 | USART | Frame Error on a Previous Message May Cause False Start Bit Detection | X | X | Wait for RXD high before reading RXDATA | 12 |
| 2.11.4 | USART | Open-Drain Mode Does Not Work When TXD is Configured as Output | X | X | Set TXD pin DIR=0 in open-drain mode | 13 |

Data sheet clarifications (ER §3):
- 3.1.1 Fuse factory defaults (see Fuses section) (ER p. 14).
- 3.2.1 Sleep mode activity tables (ER p. 14–16):
  - TCBn is active in Standby only with RUNSTBY.
  - The RTC runs in Power-Down only as the PIT.
  - The BOD oscillator runs only in Sampled mode.
- 3.3.1 USART TX is double-buffered (ER p. 16).

Flags per module of interest:

| Module | Errata |
|---|---|
| TCB | 2.8.1, 2.8.2, 2.8.3, 2.8.4, 2.8.5 (all Rev A and B). Affects the PWM measurement: CLKSEL=0x0 required; read CCMPL+CCMPH; input high/low ≥ 1 CLK_PER. |
| TCA | 2.7.1 |
| SPI | none |
| EVSYS | none |
| PORT | none |
| CCL | 2.5.1, 2.5.2, 2.5.3 |
| BOD | none |
| WDT | none |
| RTC | 2.6.1, 2.6.2 |
| CLKCTRL / oscillator | 2.2.1 (OSCLOCK fuse) only. **No drift-after-stop / >85 °C / VDD > 4.5 V erratum.** |
| NVM / fuses | 2.2.1 (OSCLOCK); 3.1.1 (defaults clarification) |
| UPDI | none |

## Not found

1. Oscillator erratum "drift above 85 °C after oscillator stop at VDD > 4.5 V": not in DS or in ER DS80000886C (Rev. A/B) for ATtiny1614/1616/1617.
2. TCB FRQPW behaviour when CNT reaches MAX (0xFFFF) before the stop edge (wrap / stop / flag). The TCB has no overflow flag; only CAPT exists.
3. avr-gcc / avr-libc fuse placement in the ELF (FUSES section, `__fuse`, FUSEMEM).
4. avr-libc interrupt vector names (`*_vect`). DS gives only peripheral source names (TCB0_INT etc.).
5. Errata content in DS §40.1 itself: pointer only. Covered by ER DS80000886C.

Conflicts / oddities to watch:
- TCB.CTRLA.CLKSEL: the value table lists CLKTCA = 0x3 and Reserved = 0x4, but the RUNSTDBY text says 0x2 = CLK_TCA (p. 234). Not relevant if CLKSEL = 0x0.
- ER 3.1.1 OSCCFG factory default: "0x10" hex vs `b00000010` binary.
- DS §6.10 says reserved fuse bits must be written to '1' (p. 25), but the ER factory defaults have reserved bits at 0.
- VLM threshold: register text says 5 / 15 / 25 %; electrical typ says 4 / 13 / 25 % (p. 159 vs 511).
- No 4.3 V BOD level exists. The nearest is BODLEVEL7, 4.2 V typ (3.9–4.5 V).

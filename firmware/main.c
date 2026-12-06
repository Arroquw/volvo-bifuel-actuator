/* main.c - ATtiny1614 + TMC2240 replacement controller for the 8623R007 LPG
 * distributor actuator. Behaviour: LPG_ACTUATOR_SPEC.md. Register facts:
 * docs/attiny1614_notes.md ("AT p.N", "ER" = errata DS80000886C) and
 * docs/tmc2240_notes.md ("TMC p.N").
 *
 * Clock: OSC20M at 16 MHz (fuse) / 2 = 8 MHz CLK_PER (spec §4.1).
 * TCB0: PWM input, FRQPW mode via EVSYS ASYNCCH1 <- PB0.
 * TCB1: 1 ms tick.  TCA0: STEP pulse generator.  SPI0: TMC2240.
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/wdt.h>
#include <util/atomic.h>
#include <stdint.h>
#include "config.h"

#define F_CPU 8000000UL
#include <util/delay.h>

/* ---------------- Fuses (AT p.34-40, ER 3.1.1) ---------------- */
FUSES = {
    .WDTCFG  = 0x00,  /* WDT off at reset, software configurable, not locked (AT p.35, 172) */
    .BODCFG  = 0xE4,  /* LVL7 4.2 V typ (no 4.3 V level exists), ACTIVE enabled, SLEEP disabled (AT p.36) */
    .OSCCFG  = 0x01,  /* FREQSEL 16 MHz, OSCLOCK 0 (ER 2.2.1). VERIFY: reserved bits; ER 3.1.1 is self-contradictory ("0x10" vs b00000010), AT p.25 says write 1 */
    .reserved_1 = { 0xFF },  /* 0x1283 is not a fuse; reserved bits written as 1 (AT p.25) */
    .TCD0CFG = 0x00,
    .SYSCFG0 = 0xF6,  /* factory value: RSTPINCFG = UPDI, CRCSRC = NOCRC, EESAVE 0 (ER 3.1.1) */
    .SYSCFG1 = 0x07,  /* SUT 64 ms, factory value (ER 3.1.1). VERIFY: reserved bits 7:3 = 0 vs AT p.25 "write 1" */
    .APPEND  = 0x00,
    .BOOTEND = 0x00,
};

/* ---------------- Pins (spec §3.2) ---------------- */
#define PIN_CS      PIN4_bm   /* PA4, active low */
#define PIN_EN      PIN5_bm   /* PA5, DRV_ENN: high = driver off */
#define PIN_DIR     PIN6_bm   /* PA6 */
#define PIN_STEP    PIN7_bm   /* PA7 */
#define PIN_PWM     PIN0_bm   /* PB0 */
#define PIN_READY   PIN1_bm   /* PB1, high = READY OK */
#define PIN_DIAG    PIN2_bm   /* PB2, DIAG0 open drain, active low (TMC p.80) */

/* ---------------- TMC2240 registers (TMC p.75-79) ---------------- */
#define REG_GCONF           0x00
#define REG_GSTAT           0x01
#define REG_IOIN            0x04
#define REG_DRV_CONF        0x0A
#define REG_GLOBAL_SCALER   0x0B
#define REG_IHOLD_IRUN      0x10
#define REG_TPOWERDOWN      0x11
#define REG_TPWMTHRS        0x13
#define REG_TCOOLTHRS       0x14
#define REG_THIGH           0x15
#define REG_ADC_VSUPPLY_AIN 0x50
#define REG_CHOPCONF        0x6C
#define REG_COOLCONF        0x6D
#define REG_DRV_STATUS      0x6F
#define REG_WRITE           0x80

/* GCONF bits (TMC p.80) */
#define GCONF_DIAG0_STALL   (1UL << 7)
/* GSTAT: bits 0..4 = reset, drv_err, uv_cp, register_reset, vm_uvlo (TMC p.82) */
#define GSTAT_ALL           0x1FUL
#define GSTAT_RESET         0x01UL
#define GSTAT_UV_CP         0x04UL
#define GSTAT_REG_RESET     0x08UL
/* SPI_STATUS byte (TMC p.23) */
#define SPIST_RESET         0x01
#define SPIST_DRV_ERR       0x02
/* IOIN (TMC p.85) */
#define IOIN_ADC_ERR        (1UL << 15)
/* DRV_STATUS (TMC p.114-116) */
#define DS_S2VSA            (1UL << 12)
#define DS_S2VSB            (1UL << 13)
#define DS_OT               (1UL << 25)
#define DS_OTPW             (1UL << 26)
#define DS_S2GA             (1UL << 27)
#define DS_S2GB             (1UL << 28)
#define DS_OLA              (1UL << 29)
#define DS_OLB              (1UL << 30)
#define DS_SHORT            (DS_S2VSA | DS_S2VSB | DS_S2GA | DS_S2GB)

#define CHOPCONF_VAL ((uint32_t)TMC_TOFF | ((uint32_t)TMC_HSTRT << 4) | ((uint32_t)TMC_HEND << 7) \
    | ((uint32_t)TMC_TBL << 15) | ((uint32_t)TMC_TPFD << 20) | ((uint32_t)TMC_MRES << 24) \
    | (1UL << 28) /* intpol */)  /* chm = 0 SpreadCycle, diss2g/diss2vs = 0 (TMC p.110-112) */
#define COOLCONF_VAL (((uint32_t)(TMC_SGT & 0x7F)) << 16)  /* semin = 0: CoolStep off (TMC p.57, 113) */

_Static_assert((256 >> TMC_MRES) == MICROSTEPS, "MRES does not match MICROSTEPS");
_Static_assert(SPEED_START_STEPS_S >= 16, "start speed too low for 16-bit TCA0 period");
_Static_assert(ACCEL_STEPS_S2 >= 1000, "ramp step dv = ACCEL/1000 per ms must be >= 1");
_Static_assert(SPEED_STOP_MAX_STEPS_S >= SPEED_START_STEPS_S, "stop speed below start speed");
/* Largest braking overshoot past a goal: stopdist at fast speed + dv, plus 2 (update_motion). */
#define MAX_OVERSHOOT_STEPS ((((SPEED_FAST_STEPS_S + ACCEL_STEPS_S2 / 1000L) * (SPEED_FAST_STEPS_S + ACCEL_STEPS_S2 / 1000L)) \
                              / (2L * (ACCEL_STEPS_S2 / 1000L) * 1000L)) + SPEED_FAST_STEPS_S / 1000L + 4L)
_Static_assert(STROKE_STEPS + HOME_MARGIN_STEPS + REHOME_OVERDRIVE_STEPS + MAX_OVERSHOOT_STEPS
               + (POS_OFFSET_STEPS < 0 ? -(POS_OFFSET_STEPS) : (POS_OFFSET_STEPS)) < 32767L,
               "step positions must fit int16_t");
_Static_assert(SPEED_FAST_STEPS_S >= SPEED_SLOW_STEPS_S && SPEED_FAST_STEPS_S >= SPEED_HOME_STEPS_S,
               "fast must be the highest speed (overshoot and uint16 bounds assume it)");
_Static_assert(SPEED_FAST_STEPS_S + ACCEL_STEPS_S2 / 1000L < 65535L, "v + dv must fit uint16_t");
_Static_assert(SPEED_FAST_STEPS_S <= 10000L, "step ISR budget: keep the step period >= 100 us at 8 MHz");
_Static_assert(SPEED_FAST_STEPS_S >= SPEED_STOP_MAX_STEPS_S && SPEED_SLOW_STEPS_S >= SPEED_STOP_MAX_STEPS_S
               && SPEED_HOME_STEPS_S >= SPEED_STOP_MAX_STEPS_S, "travel speeds below the stop speed");
_Static_assert(TMC_GLOBALSCALER >= 32 && TMC_GLOBALSCALER <= 255, "GLOBALSCALER 1..31 not allowed");
_Static_assert(TMC_TCOOLTHRS < (1UL << 20), "TCOOLTHRS is 20 bit");
_Static_assert(!HOME_REQUIRE_STALL || (HOME_USE_STALL && STALL_DETECT_ENABLE
               && SPEED_HOME_STEPS_S >= STALL_MIN_SPEED_STEPS_S),
               "HOME_REQUIRE_STALL needs StallGuard active at homing speed");

/* ---------------- Shared with ISRs ---------------- */
static volatile uint32_t ms_now;
static volatile int16_t  step_pos;      /* current position, microsteps */
static volatile int16_t  step_goal;     /* ISR stops when it reaches this */
static volatile int8_t   step_dir;      /* +1 extend, -1 retract */
static volatile uint8_t  step_running;
static volatile uint16_t cap_period, cap_low;
static volatile uint32_t cap_ms;
static volatile uint8_t  cap_seq;
static volatile uint8_t  diag_flag;

/* ---------------- Main-loop state ---------------- */
enum { ST_INIT, ST_HOMING, ST_RUN, ST_REHOME, ST_DRV_OFF, ST_LATCHED };
enum { OFF_NONE, OFF_SHORT, OFF_OT, OFF_BROWNOUT, OFF_TMC_RESET, OFF_WAIT_VBAT, OFF_HOME_FAIL };
enum { BAND_NONE, BAND_FAULT_LOW, BAND_ZERO, BAND_LINEAR, BAND_MAX, BAND_FAULT_HIGH };

static uint8_t  state = ST_INIT;
static uint8_t  off_reason = OFF_NONE;
static uint32_t state_ms;
static uint8_t  init_done;          /* homed after power-up / brown-out / driver fault */
static uint8_t  init_fail;          /* last TMC config read-back failed */
static uint8_t  home_fail;          /* last full home saw no stall (HOME_REQUIRE_STALL) */
static uint8_t  boot_home = 1;      /* homing is the power-up / brown-out initialisation: READY may be high */
static uint16_t short_retry_ms = SHORT_RETRY_MS;
static uint8_t  ready;

static uint8_t  tmc_status;         /* last SPI_STATUS byte */
static uint32_t drv_status;
#if OPEN_LOAD_DETECT
static uint8_t  ol_count;
#endif

static uint16_t ubatt_mv;
static uint8_t  uv7, uv8 = 0, c7, c8, c9, fast;

static uint8_t  pwm_seq_seen;
static uint32_t pwm_last_cap_ms;    /* last capture of any kind */
static uint8_t  pwm_stuck_low;      /* PB0 level at timeout: 1 = short (100 %), 0 = open (0 %) */
static uint8_t  pwm_freq_bad;
static uint16_t duty_buf[3];
static uint8_t  duty_n, duty_i;
static uint16_t duty;               /* median, 0.01 % units */
static uint8_t  band = BAND_NONE;
static uint8_t  pwm_fault;
static uint32_t pwm_fault_ms;       /* start of current PWM fault */

static uint8_t  stall_n;
static uint32_t stall_ms[STALL_COUNT_LIMIT];
static uint8_t  stall_exhausted;
static uint32_t last_stall_ms;
static uint8_t  homed_since_stall;
static uint32_t homed_ms;           /* end of last successful full home */

static int16_t  target;             /* commanded position */
static int16_t  move_goal;          /* goal given to the motion ramp */
static uint16_t vmax, v;            /* steps/s */
static uint8_t  braking;
static int16_t  brake_goal;         /* move_goal at the previous braking call */
static int16_t  move_start;
static uint32_t last_rehome_ms;

static uint8_t  fault_any;
static uint32_t fault_ms;

/* ================= Clock, IO ================= */

static void init_clock(void)
{
    /* PDIV 0x0 = /2, PEN = 1 -> 0x01, CCP protected (AT p.79, 82) */
    _PROTECTED_WRITE(CLKCTRL.MCLKCTRLB, CLKCTRL_PEN_bm);
}

static void init_io(void)
{
    /* Safe defaults first: CS high, EN high (driver off), STEP low, READY low. */
    PORTA.OUTSET = PIN_CS | PIN_EN;
    PORTA.OUTCLR = PIN_STEP | PIN_DIR;
    PORTA.DIRSET = PIN1_bm | PIN3_bm | PIN_CS | PIN_EN | PIN_DIR | PIN_STEP;  /* MOSI, SCK, ... */
    PORTB.OUTCLR = PIN_READY;
    PORTB.DIRSET = PIN_READY;
    /* PB0 input, input buffer on (ISC 0) for the event (AT p.135). External pull-up. */
    PORTB.PIN0CTRL = PORT_ISC_INTDISABLE_gc;
    /* PB2 DIAG0: external 10k pull-up; interrupt on falling edge (AT p.147). */
    PORTB.PIN2CTRL = PORT_ISC_FALLING_gc;
    /* PB3 unused: input with pull-up (spec §3.2, §4.10). */
    PORTB.PIN3CTRL = PORT_PULLUPEN_bm;
}

/* ================= Timers ================= */

static void init_tick(void)
{
    /* TCB1 periodic interrupt: CLK_PER 8 MHz, TOP 7999 -> 1 kHz (AT p.225, 235) */
    TCB1.CCMP = 7999;
    TCB1.CTRLB = TCB_CNTMODE_INT_gc;
    TCB1.INTFLAGS = TCB_CAPT_bm;
    TCB1.INTCTRL = TCB_CAPT_bm;
    TCB1.CTRLA = TCB_CLKSEL_CLKDIV1_gc | TCB_ENABLE_bm;
}

ISR(TCB1_INT_vect)
{
    TCB1.INTFLAGS = TCB_CAPT_bm;
    ms_now++;
}

static uint32_t millis(void)
{
    uint32_t t;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { t = ms_now; }
    return t;
}

static void init_tcb_pwm(void)
{
    /* PB0 -> ASYNCCH1 (0x0A) -> ASYNCUSER0 = TCB0 (0x4) (AT p.121-123) */
    EVSYS.ASYNCCH1 = EVSYS_ASYNCCH1_PORTB_PIN0_gc;
    EVSYS.ASYNCUSER0 = EVSYS_ASYNCUSER0_ASYNCCH1_gc;
    /* FRQPW, EDGE = 1: falling edge restarts, rising edge captures LOW time into
     * CCMP, next falling edge stops CNT = period and sets CAPT (AT p.236).
     * CLKSEL must be 0x0 (ER 2.8.3). */
    TCB0.CTRLB = TCB_CNTMODE_FRQPW_gc;
    TCB0.EVCTRL = TCB_EDGE_bm | TCB_CAPTEI_bm;
    TCB0.INTFLAGS = TCB_CAPT_bm;
    TCB0.INTCTRL = TCB_CAPT_bm;
    TCB0.CTRLA = TCB_CLKSEL_CLKDIV1_gc | TCB_ENABLE_bm;
}

ISR(TCB0_INT_vect)
{
    /* CNT before CCMP (AT p.228). Reading CCMP (both bytes) clears CAPT and
     * re-arms (ER 2.8.2). */
    uint16_t per = TCB0.CNT;
    uint16_t low = TCB0.CCMP;
    cap_period = per;
    cap_low = low;
    cap_ms = ms_now;
    cap_seq++;
}

static void init_step_timer(void)
{
    /* TCA0 normal mode, CLK_PER/8 = 1 MHz, OVF interrupt; started per move (AT p.189-190) */
    TCA0.SINGLE.CTRLB = TCA_SINGLE_WGMODE_NORMAL_gc;
    TCA0.SINGLE.INTCTRL = TCA_SINGLE_OVF_bm;
    TCA0.SINGLE.CTRLA = TCA_SINGLE_CLKSEL_DIV8_gc;
}

ISR(TCA0_OVF_vect)
{
    TCA0.SINGLE.INTFLAGS = TCA_SINGLE_OVF_bm;
    if (step_dir > 0 ? step_pos >= step_goal : step_pos <= step_goal) {
        TCA0.SINGLE.CTRLA = TCA_SINGLE_CLKSEL_DIV8_gc;   /* stop */
        step_running = 0;
        return;
    }
    /* STEP high >= tCLK + 20 ns = 104 ns worst case (TMC p.12): 3 cycles = 375 ns */
    VPORTA.OUT |= PIN_STEP;
    __asm__ __volatile__("nop\n nop\n");
    VPORTA.OUT &= ~PIN_STEP;
    step_pos += step_dir;
}

ISR(PORTB_PORT_vect)
{
    PORTB.INTFLAGS = PIN_DIAG;
    diag_flag = 1;
}

/* ================= SPI / TMC2240 ================= */

static void init_spi(void)
{
    /* Master, MSB first, CLK_PER/4 * 2 = 4 MHz (TMC max 10 MHz, TMC p.12),
     * mode 3 (TMC p.24), SSD = 1: CS driven by software (AT p.350-358). */
    SPI0.CTRLB = SPI_SSD_bm | SPI_MODE_3_gc;
    SPI0.CTRLA = SPI_MASTER_bm | SPI_CLK2X_bm | SPI_PRESC_DIV4_gc | SPI_ENABLE_bm;
}

static uint8_t spi_byte(uint8_t b)
{
    SPI0.DATA = b;
    while (!(SPI0.INTFLAGS & SPI_IF_bm))
        ;
    return SPI0.DATA;   /* reading INTFLAGS then DATA clears IF (AT p.360) */
}

/* One 40-bit datagram. Returns the data of the previous datagram (TMC p.22-23). */
static uint32_t tmc_xfer(uint8_t addr, uint32_t data)
{
    uint32_t r;
    PORTA.OUTCLR = PIN_CS;
    tmc_status = spi_byte(addr);
    r = (uint32_t)spi_byte(data >> 24) << 24;
    r |= (uint32_t)spi_byte(data >> 16) << 16;
    r |= (uint32_t)spi_byte(data >> 8) << 8;
    r |= spi_byte(data);
    PORTA.OUTSET = PIN_CS;
    _delay_us(1);       /* tCSH >= 4 tCLK = 336 ns worst case (TMC p.12) */
    return r;
}

static void tmc_write(uint8_t addr, uint32_t val)
{
    tmc_xfer(addr | REG_WRITE, val);
}

static uint32_t tmc_read(uint8_t addr)
{
    tmc_xfer(addr, 0);
    return tmc_xfer(addr, 0);
}

static void tmc_set_current(uint8_t irun)
{
    tmc_write(REG_IHOLD_IRUN, (uint32_t)TMC_IHOLD | ((uint32_t)irun << 8)
              | ((uint32_t)TMC_IHOLDDELAY << 16) | ((uint32_t)TMC_IRUNDELAY << 24));
}

/* Configure with the driver disabled (TMC p.16, 64). Returns 1 if read-back matches. */
static uint8_t tmc_config(void)
{
    PORTA.OUTSET = PIN_EN;
    tmc_read(REG_GSTAT);                    /* clear-by-read variant (TMC p.23) */
    tmc_write(REG_GSTAT, GSTAT_ALL);        /* W1C variant (TMC p.81-82) */
    tmc_write(REG_GCONF, GCONF_DIAG0_STALL);  /* SpreadCycle, DIAG0 open drain active low on stall */
    tmc_write(REG_DRV_CONF, 0);             /* CURRENT_RANGE 0 (1 A), SLOPE_CONTROL 0 (TMC p.86) */
    tmc_write(REG_GLOBAL_SCALER, TMC_GLOBALSCALER);
    tmc_set_current(TMC_IRUN);
    tmc_write(REG_TPOWERDOWN, TMC_TPOWERDOWN);
    tmc_write(REG_TPWMTHRS, 0);
    tmc_write(REG_TCOOLTHRS, STALL_DETECT_ENABLE ? TMC_TCOOLTHRS : 0);
    tmc_write(REG_THIGH, 0);
    tmc_write(REG_COOLCONF, COOLCONF_VAL);
    tmc_write(REG_CHOPCONF, CHOPCONF_VAL);

    if (tmc_read(REG_CHOPCONF) != CHOPCONF_VAL)
        return 0;
    if (tmc_read(REG_GCONF) != GCONF_DIAG0_STALL)
        return 0;
    if (tmc_read(REG_IOIN) & IOIN_ADC_ERR)  /* ADC needed for Ubatt (TMC p.85) */
        return 0;
    return 1;
}

/* ================= Supply voltage (spec §4.8) ================= */

static void read_vbat(void)
{
    uint32_t r = tmc_read(REG_ADC_VSUPPLY_AIN);
    uint16_t ain = (r >> 16) & 0x1FFF;      /* ADC_AIN bits 28:16 (TMC p.96) */
    /* VERIFY: "12 bit + sign" (TMC p.13) but the exact format is NOT FOUND in the notes.
     * Bit 12 treated as sign; if it is unsigned, VBAT > ~30 V reads as 0 -> brown-out (safe side). */
    if (ain & 0x1000)
        ain = 0;
    ubatt_mv = (uint16_t)(((uint32_t)ain * VBAT_MV_NUM) / VBAT_MV_DEN) + SS14_DROP_MV;

    c7 = ubatt_mv < UBATT_RESET_MV ? (c7 < 255 ? c7 + 1 : c7) : 0;
    c8 = ubatt_mv < UBATT_LOW_MV ? (c8 < 255 ? c8 + 1 : c8) : 0;
    c9 = ubatt_mv > UBATT_OK_MV ? (c9 < 255 ? c9 + 1 : c9) : 0;
    if (c7 >= UBATT_DEBOUNCE_SAMPLES) uv7 = 1;
    if (c8 >= UBATT_DEBOUNCE_SAMPLES) uv8 = 1;
    if (c9 >= UBATT_DEBOUNCE_SAMPLES) { uv7 = 0; uv8 = 0; }

    if (ubatt_mv > UBATT_FAST_UP_MV) fast = 1;
    if (ubatt_mv < UBATT_FAST_DOWN_MV) fast = 0;
}

/* ================= PWM input (spec §2.1, §2.2, §4.2) ================= */

static uint8_t band_of(int16_t d)
{
    if (d <= 300) return BAND_FAULT_LOW;
    if (d < 500) return BAND_ZERO;
    if (d <= 9500) return BAND_LINEAR;
    if (d <= 9700) return BAND_MAX;
    return BAND_FAULT_HIGH;
}

static uint16_t median3(uint16_t a, uint16_t b, uint16_t c)
{
    if (a > b) { uint16_t t = a; a = b; b = t; }
    if (b > c) b = c;
    return a > b ? a : b;
}

static void read_pwm(uint32_t now)
{
    uint8_t seq;
    uint16_t per, low;
    uint32_t cms;

    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        seq = cap_seq; per = cap_period; low = cap_low; cms = cap_ms;
    }
    if (seq != pwm_seq_seen) {
        pwm_seq_seen = seq;
        uint8_t ok = per >= PWM_PERIOD_MIN && per <= PWM_PERIOD_MAX
                     && (cms - pwm_last_cap_ms) <= PWM_CAPTURE_GAP_MAX_MS;
        pwm_last_cap_ms = cms;
        if (!ok) {
            if (pwm_freq_bad < 255) pwm_freq_bad++;
            if (pwm_freq_bad >= PWM_FREQ_BAD_LIMIT) { duty_n = 0; band = BAND_NONE; }
        } else {
            pwm_freq_bad = 0;
            duty_buf[duty_i] = (uint16_t)(((uint32_t)low * 10000UL) / per);
            duty_i = duty_i < 2 ? duty_i + 1 : 0;
            if (duty_n < 3) duty_n++;
            if (duty_n == 3) {
                duty = median3(duty_buf[0], duty_buf[1], duty_buf[2]);
                /* 0.2 % hysteresis on the boundary being crossed only (spec §4.2).
                 * Band order: FAULT_LOW < ZERO < LINEAR < MAX < FAULT_HIGH. */
                uint8_t b = band_of(duty);
                if (band == BAND_NONE) {
                    band = b;
                } else if (b > band) {
                    uint8_t c = band_of(duty - DUTY_HYST);
                    if (c > band) band = c;
                } else if (b < band) {
                    uint8_t c = band_of(duty + DUTY_HYST);
                    if (c < band) band = c;
                }
            }
        }
    }

    /* No capture for > 20 ms: line stuck. PB0 low = short (100 %), high = open
     * (0 %); both are a PWM fault (spec §4.2). */
    /* signed: a capture taken after `now` was read (tick + capture between
     * millis() and the snapshot) gives cms = now + 1, not a 49-day gap */
    uint8_t timeout = (int32_t)(now - pwm_last_cap_ms) > (int32_t)PWM_TIMEOUT_MS;
    if (timeout) {
        duty_n = 0;
        band = BAND_NONE;
        pwm_stuck_low = !(VPORTB.IN & PIN_PWM);
    }

    uint8_t f = timeout || pwm_freq_bad >= PWM_FREQ_BAD_LIMIT || duty_n < 3
                || band == BAND_FAULT_LOW || band == BAND_FAULT_HIGH || band == BAND_NONE;
    if (f && !pwm_fault) pwm_fault_ms = now;
    pwm_fault = f;
}

static int16_t duty_target(void)
{
    if (band == BAND_ZERO) return 0;
    if (band == BAND_MAX) return STROKE_STEPS;
    int16_t d = duty;
    if (d < 500) d = 500;
    if (d > 9500) d = 9500;
    return (int16_t)(((int32_t)(d - 500) * STROKE_STEPS) / 9000);
}

/* ================= Motion ================= */

static int16_t pos_get(void)
{
    int16_t p;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { p = step_pos; }
    return p;
}

static void motion_stop_now(void)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        TCA0.SINGLE.CTRLA = TCA_SINGLE_CLKSEL_DIV8_gc;
        step_running = 0;
        step_goal = step_pos;
    }
    v = 0;
    braking = 0;
}

static uint8_t motion_idle(void)
{
    return !step_running;
}

/* Called every 1 ms. Linear ramp to vmax, decelerates to stop at move_goal;
 * reverses or shortens via a braking phase that may overshoot slightly. */
static void update_motion(void)
{
    int16_t pos = pos_get();

    if (!step_running) {
        v = 0;
        braking = 0;
        if (pos == move_goal || (PORTA.OUT & PIN_EN))
            return;
        int8_t d = move_goal > pos ? 1 : -1;
        if ((d > 0) == DIR_LEVEL_EXTEND) PORTA.OUTSET = PIN_DIR; else PORTA.OUTCLR = PIN_DIR;
        v = SPEED_START_STEPS_S;
        move_start = pos;
        uint16_t per = (uint16_t)(1000000UL / v - 1);   /* divide with interrupts on */
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
            step_dir = d;
            step_goal = move_goal;
            step_running = 1;
            TCA0.SINGLE.CNT = 0;
            TCA0.SINGLE.PER = per;
            TCA0.SINGLE.PERBUF = per;  /* no stale buffered PER */
            TCA0.SINGLE.INTFLAGS = TCA_SINGLE_OVF_bm;
            TCA0.SINGLE.CTRLA = TCA_SINGLE_CLKSEL_DIV8_gc | TCA_SINGLE_ENABLE_bm;
        }
        return;
    }

    int8_t d = step_dir;
    uint16_t dv = ACCEL_STEPS_S2 / 1000;
    /* Stopping distance for the deceleration actually applied (dv per 1 ms call),
     * taken at the speed this call may reach so braking does not start 1 ms late. */
    uint32_t vn = (uint32_t)v + dv;
    uint32_t stopdist = (vn * vn) / (2UL * dv * 1000UL) + vn / 1000 + 1;
    int32_t remaining = (int32_t)(move_goal - pos) * d;

    if (remaining < (int32_t)stopdist || braking) {
        /* Once braking for a goal, keep braking: stopdist shrinks as v drops, and
         * re-accelerating would reach the goal above start speed and overshoot.
         * Resume only if the goal itself moved far enough away. */
        if (remaining < (int32_t)stopdist) braking = 1;
        else if (move_goal != brake_goal) braking = 0;
        brake_goal = move_goal;
        if (v > SPEED_START_STEPS_S + dv) v -= dv; else v = SPEED_START_STEPS_S;
        if ((remaining <= 0 && v == SPEED_START_STEPS_S)
            || (remaining == 0 && v <= SPEED_STOP_MAX_STEPS_S)) {
            ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { step_goal = step_pos; }
            return;     /* stops; next call restarts toward move_goal */
        }
        /* The ISR stops dead at step_goal. Give it move_goal only when it is slow
         * enough to stop there, or the goal is beyond the overshoot point. Otherwise
         * (goal passed, or moved closer inside the stopping distance) keep stepping
         * in the current direction until slow enough, then come back. */
        uint8_t to_goal = remaining > 0
                          && (v <= SPEED_STOP_MAX_STEPS_S || remaining > (int32_t)stopdist + 2);
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
            step_goal = to_goal ? move_goal : step_pos + d * (int16_t)(stopdist + 2);
        }
    } else {
        /* Ramp toward vmax in both directions: vmax drops when Ubatt < 11.9 V or otpw. */
        if (v + dv < vmax) v += dv;
        else if (v > vmax + dv) v -= dv;
        else v = vmax;
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { step_goal = move_goal; }
    }
    uint16_t per = (uint16_t)(1000000UL / v - 1);   /* ~85 us: keep it outside the ATOMIC block */
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        TCA0.SINGLE.PERBUF = per;   /* applied at next TOP (AT p.180) */
    }
}

/* ================= Homing ================= */

#define HOME_DIR        (HOME_AT_RETRACT ? -1 : 1)
#define HOME_STOP_POS   ((HOME_AT_RETRACT ? 0 : STROKE_STEPS) + POS_OFFSET_STEPS)
#define HOME_END_TARGET (HOME_AT_RETRACT ? 0 : STROKE_STEPS)

static void enter(uint8_t s, uint32_t now)
{
    state = s;
    state_ms = now;
}

static void driver_off(uint8_t reason, uint32_t now)
{
    motion_stop_now();
    PORTA.OUTSET = PIN_EN;
    off_reason = reason;
    init_done = 0;
    if (reason != OFF_BROWNOUT)
        boot_home = 0;          /* after a driver fault: READY low until homed again */
    enter(ST_DRV_OFF, now);
}

static void start_home(uint8_t full, uint32_t now)
{
    motion_stop_now();
    tmc_set_current(TMC_IRUN_HOME);
    diag_flag = 0;
    if (full) {
        /* Position unknown: drive full stroke + margin toward the stop (spec §4.5). */
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { step_pos = 0; }
        move_goal = HOME_DIR * (int16_t)(STROKE_STEPS + HOME_MARGIN_STEPS);
        enter(ST_HOMING, now);
    } else {
        /* Opportunistic: overdrive past the stop (spec §4.6). */
        move_goal = HOME_STOP_POS + HOME_DIR * (int16_t)REHOME_OVERDRIVE_STEPS;
        enter(ST_REHOME, now);
    }
    vmax = SPEED_HOME_STEPS_S;
    move_start = pos_get();     /* reference for HOME_DIAG_MIN_STEPS */
}

static void finish_home(uint32_t now)
{
    motion_stop_now();
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { step_pos = HOME_STOP_POS; }
    move_goal = HOME_STOP_POS;
    tmc_set_current(TMC_IRUN);
    if (state == ST_HOMING) {
        init_done = 1;
        boot_home = 0;
        homed_since_stall = 1;
        homed_ms = now;
        home_fail = 0;
        short_retry_ms = SHORT_RETRY_MS;
    }
    last_rehome_ms = now;
    diag_flag = 0;
    enter(ST_RUN, now);
}

/* ================= Faults (spec §2.3, §4.7) ================= */

static void record_stall(uint32_t now)
{
    uint8_t i;
    for (i = STALL_COUNT_LIMIT - 1; i > 0; i--)
        stall_ms[i] = stall_ms[i - 1];
    stall_ms[0] = now;
    if (stall_n < STALL_COUNT_LIMIT) stall_n++;
    if (stall_n >= STALL_COUNT_LIMIT && now - stall_ms[STALL_COUNT_LIMIT - 1] <= STALL_WINDOW_MS)
        stall_exhausted = 1;
    last_stall_ms = now;
    homed_since_stall = 0;
}

/* Every 10 ms while the TMC is configured: status flags. */
static void read_tmc_status(uint32_t now)
{
    uint32_t gstat = tmc_read(REG_GSTAT);
    drv_status = tmc_read(REG_DRV_STATUS);

    /* TMC reset / register reset / charge-pump UV: output stage off or config
     * lost (TMC p.23, 82). Re-initialise, which also clears GSTAT. */
    if ((tmc_status & SPIST_RESET) || (gstat & (GSTAT_RESET | GSTAT_UV_CP | GSTAT_REG_RESET))) {
        driver_off(OFF_TMC_RESET, now);
        return;
    }
    if (drv_status & DS_OT) {
        driver_off(OFF_OT, now);
        return;
    }
    if ((drv_status & DS_SHORT) || (tmc_status & SPIST_DRV_ERR)) {
        driver_off(OFF_SHORT, now);
        return;
    }
#if OPEN_LOAD_DETECT
    /* Reliable only in SpreadCycle at constant velocity after >= 4 full steps (TMC p.39, 67). */
    if (state == ST_RUN && step_running && !braking && v == vmax
        && (uint16_t)((pos_get() - move_start) * step_dir) >= 4 * MICROSTEPS) {
        if (drv_status & (DS_OLA | DS_OLB)) {
            if (++ol_count >= OPEN_LOAD_PERSIST) {
                motion_stop_now();
                PORTA.OUTSET = PIN_EN;
                enter(ST_LATCHED, now);
            }
        } else {
            ol_count = 0;
        }
    }
#endif
}

/* DIAG0 is also low during a TMC reset (TMC p.57). Before taking DIAG0 as a
 * stall or the home stop, check the TMC did not just reset. */
static uint8_t tmc_reset_seen(void)
{
    uint32_t gstat = tmc_read(REG_GSTAT);
    return (tmc_status & SPIST_RESET) || (gstat & (GSTAT_RESET | GSTAT_UV_CP | GSTAT_REG_RESET));
}

/* ================= Main state machine ================= */

static void update_state(uint32_t now, uint8_t tick10)
{
    switch (state) {
    case ST_INIT:
        PORTA.OUTSET = PIN_EN;
        if (init_fail && now - state_ms < INIT_RETRY_MS)
            break;
        if (!tmc_config()) {
            init_fail = 1;          /* READY low at once, retry (spec §4.7 "homing fails") */
            state_ms = now;
            break;
        }
        init_fail = 0;
        drv_status = tmc_read(REG_DRV_STATUS);  /* no stale flags from before the re-init */
        c9 = 0;                     /* need a fresh Ubatt > 9 V confirmation */
        c7 = 0;                     /* and fresh < 7 V samples: AIN may not have settled after a TMC reset */
        off_reason = OFF_WAIT_VBAT;
        enter(ST_DRV_OFF, now);
        break;

    case ST_DRV_OFF:
        if (tick10) {
            drv_status = tmc_read(REG_DRV_STATUS);
            read_vbat();
            /* Ubatt < 7 V is a reset whatever the driver was off for: re-initialise
             * as at power-up once > 9 V (datasheet, spec §2.3, §4.5 item 5). An ot fault
             * keeps its own recovery (waits for ot and otpw to clear).  */
            if (uv7 && off_reason != OFF_BROWNOUT && off_reason != OFF_OT)
                off_reason = OFF_BROWNOUT;
            /* TMC reset: re-initialise, but a short / TMC-reset fault keeps its back-off */
            if ((tmc_status & SPIST_RESET) && off_reason != OFF_SHORT && off_reason != OFF_TMC_RESET) {
                if (off_reason == OFF_BROWNOUT)
                    boot_home = 1;  /* TMC reset in the dip (its UVLO overlaps the BOD) */
                enter(ST_INIT, now);
                break;
            }
        }
        if ((off_reason == OFF_SHORT || off_reason == OFF_TMC_RESET) && now - state_ms >= short_retry_ms) {
            /* First retry 50 ms after the short (spec §2.3); while it persists the
             * wait doubles up to SHORT_RETRY_MAX_MS (user decision). A repeating TMC
             * reset / uv_cp uses the same back-off so it cannot loop at full rate. */
            short_retry_ms = short_retry_ms * 2 > SHORT_RETRY_MAX_MS ? SHORT_RETRY_MAX_MS : short_retry_ms * 2;
            enter(ST_INIT, now);
        } else if (off_reason == OFF_HOME_FAIL && now - state_ms >= INIT_RETRY_MS) {
            enter(ST_INIT, now);    /* keep retrying in the background (spec §4.7) */
        } else if (off_reason == OFF_OT && !(drv_status & (DS_OT | DS_OTPW))) {
            enter(ST_INIT, now);    /* ot recovery text differs, wait for both (TMC p.65, 115) */
        } else if (off_reason == OFF_BROWNOUT && c9 >= UBATT_DEBOUNCE_SAMPLES && !uv7) {
            boot_home = 1;          /* initialisation as at power-up (datasheet) */
            enter(ST_INIT, now);    /* Ubatt > 9 V: re-initialise (spec §2.3, §4.8) */
        } else if (off_reason == OFF_WAIT_VBAT && (drv_status & DS_OT)) {
            off_reason = OFF_OT;    /* do not enable into overtemperature: wait as for ot */
            boot_home = 0;
        } else if (off_reason == OFF_WAIT_VBAT && c9 >= UBATT_DEBOUNCE_SAMPLES && !uv7) {
            off_reason = OFF_NONE;
            PORTA.OUTCLR = PIN_EN;  /* enable only after config (spec §4.4) */
            /* VERIFY: whether uv_cp can clear while DRV_ENN is high, and the charge-pump
             * start-up time, are not in the notes. Clear only uv_cp now that the driver
             * is enabled, so a TMC reset in between is still seen. */
            _delay_us(2);           /* TEN max 1.5 us (TMC p.11) */
            tmc_write(REG_GSTAT, GSTAT_UV_CP);
            if (tmc_status & SPIST_RESET) {
                driver_off(OFF_TMC_RESET, now);
                break;
            }
            start_home(1, now);     /* then go to position (spec §4.5) */
        }
        break;

    case ST_HOMING:
    case ST_REHOME:
        if (tick10) {
            read_vbat();
            read_tmc_status(now);
            if (state != ST_HOMING && state != ST_REHOME) break;
            if (uv7) { driver_off(OFF_BROWNOUT, now); break; }
        }
        /* DIAG before HOME_DIAG_MIN_STEPS of travel is ignored: it can be a late
         * pulse from the previous stall (TSTEP stays fast up to 2^20 clk, TMC p.50). */
        if ((uint16_t)((pos_get() - move_start) * HOME_DIR) < HOME_DIAG_MIN_STEPS) {
            diag_flag = 0;
        } else if (!(VPORTB.IN & PIN_DIAG)) {
            /* VERIFY: DIAG0 latched vs pulsed is NOT FOUND (TMC notes). If it went low
             * inside the ignore window and stayed low, no new edge comes: use the level. */
            diag_flag = 1;
        }
        if (state == ST_HOMING && HOME_USE_STALL && diag_flag) {
            if (tmc_reset_seen()) {     /* not the home stop */
                driver_off(OFF_TMC_RESET, now);
                break;
            }
            finish_home(now);
        } else if (motion_idle() && pos_get() == move_goal) {
            if (state == ST_HOMING && HOME_REQUIRE_STALL) {
                home_fail = 1;      /* full travel, no stall: motor not turning (spec §4.7) */
                driver_off(OFF_HOME_FAIL, now);
            } else {
                finish_home(now);
            }
        }
        break;

    case ST_RUN:
        if (tick10) {
            read_vbat();
            read_tmc_status(now);
            if (state != ST_RUN) break;
            if (uv7) { driver_off(OFF_BROWNOUT, now); break; }   /* spec §4.8 */
        }
        if (diag_flag) {
            diag_flag = 0;
            if (STALL_DETECT_ENABLE && step_running) {      /* spec §4.7 */
                if (tmc_reset_seen()) {     /* not a stall */
                    driver_off(OFF_TMC_RESET, now);
                    break;
                }
                record_stall(now);
                start_home(1, now);
                break;
            }
        }
        /* Target (spec §2.2, §2.3, §4.3, §4.8) */
        if (uv8 || (pwm_fault && now - pwm_fault_ms >= FAULT_DELAY_MS))
            target = FAULT_POS_STEPS;
        else if (!pwm_fault)
            target = duty_target();
        /* else: hold last target during the first 500 ms of a PWM fault */

        vmax = (fast && !(drv_status & DS_OTPW)) ? SPEED_FAST_STEPS_S : SPEED_SLOW_STEPS_S;
        move_goal = target;

        /* Opportunistic re-home (spec §4.6) */
        if (!pwm_fault && !uv8 && target == HOME_END_TARGET && motion_idle()
            && pos_get() == target && now - last_rehome_ms >= REHOME_MIN_INTERVAL_MS)
            start_home(0, now);
        break;

    case ST_LATCHED:
        PORTA.OUTSET = PIN_EN;  /* open load: until power cycle (user decision) */
        break;
    }
}

/* READY (spec §4.9): high when initialised, PWM valid, Ubatt ok, no driver fault.
 * Faults must persist 500 ms; stall exhaustion, failed init and open load act at once. */
static void set_ready(uint32_t now)
{
    /* 10 s without a stall, counted from the successful re-home (user decision) */
    if (stall_exhausted && homed_since_stall && state == ST_RUN && now - homed_ms >= STABLE_MS)
        stall_exhausted = 0;

    uint8_t immediate = stall_exhausted || state == ST_LATCHED || init_fail || home_fail;
    /* READY is high from power-up (user decision 2026-12-06, original datasheet
     * lists READY low only for faults): also during the power-up / brown-out
     * homing, but not while re-homing after a driver fault. */
    uint8_t ok = (init_done || (boot_home && state == ST_HOMING)) && !pwm_fault && !uv8 && !uv7 && !immediate
                 && (state == ST_RUN || state == ST_HOMING || state == ST_REHOME);

    if (!ok && !fault_any) fault_ms = now;
    fault_any = !ok;

    if (ok)
        ready = 1;
    else if (immediate || now - fault_ms >= FAULT_DELAY_MS)
        ready = 0;

    if (ready) PORTB.OUTSET = PIN_READY; else PORTB.OUTCLR = PIN_READY;
}

int main(void)
{
    init_clock();
    init_io();
    init_spi();
    init_tick();
    init_tcb_pwm();
    init_step_timer();

    /* WDT 0.25 s (AT p.174), CCP protected; wait SYNCBUSY (AT p.172) */
    while (WDT.STATUS & WDT_SYNCBUSY_bm)
        ;
    _PROTECTED_WRITE(WDT.CTRLA, WDT_PERIOD_256CLK_gc);

    sei();

    uint32_t last_ms = millis();
    uint32_t last10 = last_ms;
    pwm_last_cap_ms = last_ms;
    pwm_fault_ms = last_ms;
    fault_ms = last_ms;
    last_rehome_ms = last_ms;
    state_ms = last_ms;
    off_reason = OFF_NONE;

    for (;;) {
        uint32_t now = millis();
        if (now == last_ms)
            continue;
        last_ms = now;
        uint8_t tick10 = (now - last10) >= 10;
        if (tick10)
            last10 = now;

        read_pwm(now);
        update_state(now, tick10);
        if (state == ST_RUN || state == ST_HOMING || state == ST_REHOME)
            update_motion();
        set_ready(now);
        wdt_reset();    /* only after a completed 1 ms pass (spec §4.10) */
    }
}

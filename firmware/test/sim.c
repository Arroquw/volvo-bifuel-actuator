/* sim.c - host-side simulation harness for firmware/main.c.
 *
 * main.c is compiled unchanged (included below with main renamed) against the
 * fake AVR headers in test/fake/. The harness models:
 *   - PORTA/PORTB set/clear registers, SPI0 byte exchange and the CS frame
 *   - a fake TMC2240 (register file, SPI_STATUS, ADC from Ubatt, injectable
 *     short / overtemperature / reset / stall)
 *   - the ECM PWM signal as TCB0 FRQPW captures (one per 2 periods, 16-bit wrap)
 *   - TCA0 step timer (1 MHz, PER/PERBUF), TCB1 1 ms tick
 *   - the physical piston, with a hard stop at the retracted end
 * Time advances 1 ms each time the firmware calls wdt_reset() (end of a pass).
 *
 * Every scenario also checks invariants each ms (check_invariants): no STEP with
 * EN off, READY not high > 500 ms outside RUN/HOMING or with the driver off,
 * step rate / speed / target / position limits, no overshoot past an unchanged goal.
 * Supply scenarios use ISO 16750-2:2012 profiles (values from public summaries;
 * the crank ripple is read as 2 Vpp, UNCONFIRMED; slow ramp is accelerated).
 *
 * Assumptions of the model (not verified on hardware):
 *   - TCB0 FRQPW period wraps at 16 bit (VERIFY item in config.h)
 *   - DIAG0 only pulses on a stall/reset; a latched DIAG0 is not modelled
 *   - StallGuard fires at the hard stop only above STALL_MIN_SPEED_STEPS_S
 *   - a dead module reads all 0xFF or all 0x00 and cannot drive the motor
 *   - Ubatt above ~30 V saturates the fake ADC at 0xFFF (sign bit: VERIFY)
 *   - interrupts only happen between main-loop passes, so 16/32-bit tearing
 *     cannot show up here (covered by the AVR-side audit instead)
 *
 * Usage: sim <scenario> [csv-file]     sim list
 *   SIM_WRAP=N   firmware ms counter starts N ms before its 32-bit wrap
 *   SIM_SEED=N   random seed (fuzz, shorten, ripple)   SIM_FUZZ_S=S   fuzz length
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define main fw_main
#include "../main.c"
#undef main

/* ================= register storage ================= */
CLKCTRL_t sim_clkctrl;
TCB_t sim_tcb0, sim_tcb1;
TCA_t sim_tca0;
EVSYS_t sim_evsys;
WDT_t sim_wdt;
static PORT_t porta, portb;
static VPORT_t vporta, vportb;
static SPI_t spi = { .DATA = 0xFFFF };
#define SPI_SENTINEL 0xFFFF

/* ================= fake TMC2240 ================= */
static uint32_t tmc_reg[128];
static uint32_t tmc_latched;            /* data returned in the next datagram */
static uint8_t  tmc_cmd[5], tmc_resp[5], tmc_idx, tmc_in_frame;
static uint8_t  cs_prev = PIN4_bm, en_prev = PIN5_bm;

/* scenario-controlled */
static int      in_ubatt_mv = 13500;
static int      in_short;               /* persistent coil short (trips when driver on) */
static int      in_ot;
static int      in_spi_dead;            /* 0 ok, 1 MISO reads 0xFF, 2 MISO reads 0x00 (module dead) */
static int      in_adc_err;             /* IOIN ADC_ERR set */
static uint32_t tmc_flags;              /* latched DRV_STATUS fault bits */

static void tmc_power_on_reset(void)
{
    memset(tmc_reg, 0, sizeof tmc_reg);
    tmc_reg[0x00] = 0x00000008;         /* GCONF reset (TMC p.80) */
    tmc_reg[0x01] = 0x1D;               /* GSTAT after boot (TMC p.82) */
    tmc_reg[0x04] = 0x40000000;         /* IOIN VERSION 0x40, ADC ok */
    tmc_reg[0x10] = 0x04011F08;
    tmc_reg[0x6C] = 0x10410150;         /* CHOPCONF, TOFF = 0 */
    tmc_flags = 0;
}

static int tmc_driver_on(void)
{
    return !in_spi_dead && (porta.DIR & PIN5_bm) && !(porta.OUT & PIN5_bm) && (tmc_reg[0x6C] & 0xF) != 0;
}

/* Module loses power (or SPI breaks): every byte reads `mode`. Coming back is a
 * power-on reset of the TMC2240. */
static void tmc_set_dead(int mode)
{
    if (in_spi_dead && !mode) tmc_power_on_reset();
    in_spi_dead = mode;
}

static uint32_t tmc_read_reg(uint8_t a)
{
    if (a == 0x50) {
        int mv = in_ubatt_mv - 350;
        if (mv < 0) mv = 0;
        uint32_t ain = (uint32_t)((long)mv * 10000L / 74028L);
        if (ain > 0xFFF) ain = 0xFFF;
        return ain << 16;
    }
    if (a == 0x04)
        return tmc_reg[0x04] | (in_adc_err ? IOIN_ADC_ERR : 0);
    if (a == 0x6F)
        return tmc_flags | (in_ot ? (DS_OT | DS_OTPW) : 0);
    return tmc_reg[a];
}

static void tmc_frame_end(void)
{
    if (tmc_idx != 5) return;
    uint8_t a = tmc_cmd[0] & 0x7F;
    uint32_t d = ((uint32_t)tmc_cmd[1] << 24) | ((uint32_t)tmc_cmd[2] << 16)
               | ((uint32_t)tmc_cmd[3] << 8) | tmc_cmd[4];
    if (tmc_cmd[0] & 0x80) {
        if (a == 0x01) tmc_reg[1] &= ~d;            /* GSTAT W1C */
        else tmc_reg[a] = d;
        if (a == 0x6C && (d & 0xF) == 0) tmc_flags &= ~DS_SHORT;  /* TOFF=0 clears */
        tmc_latched = d;
    } else {
        tmc_latched = tmc_read_reg(a);
    }
}

static uint8_t tmc_byte(uint8_t out)
{
    if (!tmc_in_frame) return 0xFF;
    if (in_spi_dead) { tmc_idx = 99; return in_spi_dead == 1 ? 0xFF : 0x00; }
    if (tmc_idx == 0) {
        uint32_t g = tmc_reg[1];
        tmc_resp[0] = (uint8_t)((g & 1) | (g & 2));  /* reset_flag, driver_error */
        tmc_resp[1] = tmc_latched >> 24;
        tmc_resp[2] = tmc_latched >> 16;
        tmc_resp[3] = tmc_latched >> 8;
        tmc_resp[4] = tmc_latched;
    }
    uint8_t r = tmc_idx < 5 ? tmc_resp[tmc_idx] : 0;
    if (tmc_idx < 5) tmc_cmd[tmc_idx] = out;
    tmc_idx++;
    return r;
}

/* ================= register access emulation ================= */
static void fold(PORT_t *p)
{
    p->OUT |= p->OUTSET;  p->OUTSET = 0;
    p->OUT &= ~p->OUTCLR; p->OUTCLR = 0;
    p->DIR |= p->DIRSET;  p->DIRSET = 0;
    p->DIR &= ~p->DIRCLR; p->DIRCLR = 0;
    if (p == &porta) {
        uint8_t cs = porta.OUT & PIN4_bm, en = porta.OUT & PIN5_bm;
        if (cs_prev && !cs) { tmc_in_frame = 1; tmc_idx = 0; }
        if (!cs_prev && cs) { tmc_frame_end(); tmc_in_frame = 0; }
        if (en && !en_prev) tmc_flags &= ~DS_SHORT;     /* ENN cycle clears (TMC p.65) */
        cs_prev = cs;
        en_prev = en;
    }
}

PORT_t  *sim_porta(void)  { fold(&porta); return &porta; }
PORT_t  *sim_portb(void)  { fold(&portb); return &portb; }
VPORT_t *sim_vporta(void) { return &vporta; }
VPORT_t *sim_vportb(void) { return &vportb; }

/* spi_byte() does: write DATA, poll INTFLAGS, read DATA. */
static int spi_phase;
SPI_t *sim_spi(void)
{
    fold(&porta);
    if (spi_phase == 0) {
        if (spi.DATA != SPI_SENTINEL) {
            spi.DATA = tmc_byte((uint8_t)spi.DATA);
            spi.INTFLAGS = SPI_IF_bm;
            spi_phase = 1;
        }
    } else if (spi_phase == 1) {
        spi_phase = 2;                  /* this access reads DATA */
    } else {
        spi.DATA = SPI_SENTINEL;        /* next byte is about to be written */
        spi.INTFLAGS = 0;
        spi_phase = 0;
    }
    return &spi;
}

/* ================= simulated world ================= */
static uint32_t t_ms;                   /* simulated time */
static long     sim_atomic_spins;

enum { PWM_RUN, PWM_HIGH, PWM_LOW };
static int    pwm_mode = PWM_RUN;
static double pwm_hz = 140.0;
static double pwm_duty = 50.0;          /* % LOW time */
static double pwm_next_us = -1;

static uint32_t tca_acc;
static int      tca_on;
static long     phys;                   /* physical piston position, microsteps */
static long     phys_max = 100000;      /* no hard stop at the extended end */

static FILE    *csv;
static int      fails;
static const char *scen_name;
static void   (*scen_fn)(uint32_t t);
static uint32_t scen_end;

#define EXPECT(cond, ...) do { if (!(cond)) { fails++; \
    printf("  FAIL t=%lu ms: ", (unsigned long)t_ms); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* Undriven pins: EN pulled up (R4, off), READY output stage off (low). */
static int  rdy(void)  { fold(&portb); return (portb.DIR & PIN1_bm) && (portb.OUT & PIN1_bm); }
static int  en_on(void) { fold(&porta); return (porta.DIR & PIN5_bm) && !(porta.OUT & PIN5_bm); }
static long perr(void) { return (long)step_pos - phys; }

static void stall_pulse(void)
{
    vportb.IN &= ~PIN2_bm;
    if ((portb.PIN2CTRL & 0x07) == PORT_ISC_FALLING_gc) {
        portb.INTFLAGS |= PIN2_bm;
        sim_isr_portb();
    }
    vportb.IN |= PIN2_bm;
}

static void tmc_reset_event(void)
{
    tmc_power_on_reset();
    stall_pulse();                      /* DIAG0 low during reset (TMC p.57) */
}

static void pwm_set(int mode, double hz, double duty)
{
    if (mode == PWM_RUN && (pwm_mode != PWM_RUN || pwm_next_us < 0))
        pwm_next_us = t_ms * 1000.0 + 2e6 / hz;
    pwm_mode = mode; pwm_hz = hz; pwm_duty = duty;
    if (mode == PWM_HIGH) vportb.IN |= PIN0_bm;
    if (mode == PWM_LOW) vportb.IN &= ~PIN0_bm;
}

static void sim_pwm(double t0_us, double t1_us)
{
    if (pwm_mode != PWM_RUN) return;
    double per_us = 1e6 / pwm_hz;
    while (pwm_next_us <= t1_us) {
        if (pwm_next_us > t0_us) {
            uint32_t per = (uint32_t)(per_us * 8.0 + 0.5);
            uint32_t low = (uint32_t)(per * pwm_duty / 100.0 + 0.5);
            sim_tcb0.CNT = (uint16_t)per;           /* assumed: 16-bit wrap */
            sim_tcb0.CCMP = (uint16_t)low;
            sim_isr_tcb0();
        }
        pwm_next_us += 2.0 * per_us;
    }
}

static void stall_pulse(void);
static int steps_this_ms, push_steps;
static void sim_steps(void)
{
    if (!(sim_tca0.SINGLE.CTRLA & TCA_SINGLE_ENABLE_bm)) { tca_on = 0; return; }
    if (!tca_on) { tca_on = 1; tca_acc = 0; }
    tca_acc += 1000;
    while ((sim_tca0.SINGLE.CTRLA & TCA_SINGLE_ENABLE_bm) && tca_acc >= (uint32_t)sim_tca0.SINGLE.PER + 1) {
        tca_acc -= (uint32_t)sim_tca0.SINGLE.PER + 1;
        sim_tca0.SINGLE.PER = sim_tca0.SINGLE.PERBUF;   /* buffered update at TOP */
        int16_t before = step_pos;
        sim_isr_tca0_ovf();
        int16_t d = step_pos - before;
        if (d) {
            fold(&porta);
            int dir_ext = ((porta.OUT & PIN6_bm) != 0) == DIR_LEVEL_EXTEND;
            EXPECT((d > 0) == dir_ext, "DIR pin does not match step direction");
            EXPECT(en_on(), "STEP pulse while EN is off");
            steps_this_ms++;
            if (tmc_driver_on()) {
                phys += d;
                if (phys < 0) {                     /* retracted hard stop */
                    phys = 0;
                    /* StallGuard at the stop: only above TCOOLTHRS speed (TMC p.52),
                     * after about one full step of pushing. */
                    if (++push_steps >= MICROSTEPS && STALL_DETECT_ENABLE
                        && v >= STALL_MIN_SPEED_STEPS_S) {
                        push_steps = 0;
                        stall_pulse();
                    }
                } else {
                    push_steps = 0;
                }
                if (phys > phys_max) phys = phys_max;
            }
            if (in_short && tmc_driver_on()) { tmc_flags |= DS_S2GA; tmc_reg[1] |= 2; }
        }
    }
}

/* Rules that must hold in every scenario, checked once per ms. */
static uint32_t not_run_since, en_off_since;
static void check_invariants(void)
{
    int run_like = state == ST_RUN || state == ST_HOMING || state == ST_REHOME;
    if (run_like) not_run_since = t_ms;
    if (en_on()) en_off_since = t_ms;
    if (rdy()) {
        EXPECT(t_ms - not_run_since <= FAULT_DELAY_MS + 10, "READY high %lu ms outside RUN/HOMING (state %d)",
               (unsigned long)(t_ms - not_run_since), state);
        EXPECT(t_ms - en_off_since <= FAULT_DELAY_MS + 10, "READY high with driver off for %lu ms",
               (unsigned long)(t_ms - en_off_since));
    }
    /* A move must not run past a goal that did not change during the move
     * (overshoot is only allowed after the goal jumped behind a fast move). */
    static int16_t last_goal;
    static int goal_moved, was_running;
    if (was_running && step_running && move_goal != last_goal) goal_moved = 1;
    if (!step_running) goal_moved = 0;
    if (step_running && !goal_moved && (state == ST_RUN || state == ST_REHOME))
        EXPECT((int32_t)(step_pos - move_goal) * step_dir <= 0, "overshoot: pos %d past unchanged goal %d",
               step_pos, move_goal);
    /* A move that ends by reaching its goal must end slowly (no slam stop).
     * Deliberate stops (faults, homing end) go through motion_stop_now(), v = 0. */
    if (was_running && !step_running && step_pos == step_goal)
        EXPECT(v <= SPEED_STOP_MAX_STEPS_S, "move ended at %d with v %u (> stop max %u)",
               step_pos, v, (unsigned)SPEED_STOP_MAX_STEPS_S);
    last_goal = move_goal;
    was_running = step_running;
    EXPECT(steps_this_ms <= SPEED_FAST_STEPS_S / 1000 + 2, "%d steps in 1 ms", steps_this_ms);
    EXPECT(v <= SPEED_FAST_STEPS_S, "v %u above fast speed", v);
    EXPECT(target >= 0 && target <= STROKE_STEPS, "target %d out of stroke", target);
    EXPECT(step_pos >= -(STROKE_STEPS + HOME_MARGIN_STEPS + REHOME_OVERDRIVE_STEPS)
           && step_pos <= STROKE_STEPS + HOME_MARGIN_STEPS, "step_pos %d out of range", step_pos);
    if (fails > 50) { printf("  too many failures, stopping\n"); exit(1); }
}

static void sim_advance_ms(void)
{
    double t0 = t_ms * 1000.0;
    t_ms++;
    if (scen_fn) scen_fn(t_ms);
    if (in_short && tmc_driver_on()) { tmc_flags |= DS_S2GA; tmc_reg[1] |= 2; }
    sim_pwm(t0, t_ms * 1000.0);
    steps_this_ms = 0;
    sim_steps();
    check_invariants();
    sim_isr_tcb1();                     /* ms_now = t_ms */
    if (csv)
        fprintf(csv, "%lu,%d,%.2f,%.1f,%d,%d,%d,%ld,%d,%d,%u\n", (unsigned long)t_ms, in_ubatt_mv,
                pwm_mode == PWM_RUN ? pwm_duty : (pwm_mode == PWM_HIGH ? 0.0 : 100.0), pwm_hz,
                target, step_pos, (int)phys, perr(), rdy(), en_on(), state);
    if (t_ms >= scen_end) {
        printf("%-12s %s (%d failure%s)\n", scen_name, fails ? "FAIL" : "PASS", fails, fails == 1 ? "" : "s");
        if (csv) fclose(csv);
        exit(fails ? 1 : 0);
    }
}

void sim_wdt_reset(void)
{
    sim_atomic_spins = 0;
    sim_advance_ms();
}

int sim_atomic(void)
{
    if (++sim_atomic_spins > 100000) {  /* firmware spinning on millis() */
        sim_atomic_spins = 0;
        sim_advance_ms();
    }
    return 1;
}

/* ================= scenarios ================= */
/* Common: Ubatt 13.5 V, 140 Hz 50 %, piston starts somewhere mid-stroke. */
#define POS50  ((int)(((int32_t)4500 * STROKE_STEPS) / 9000))
#define BOOTED 8000   /* homing (~4.8 s) + move done */

static void common_booted_checks(uint32_t t)
{
    if (t == BOOTED) {
        EXPECT(state == ST_RUN, "not in RUN after boot (state %d)", state);
        EXPECT(rdy(), "READY low after boot");
        EXPECT(step_pos == POS50, "pos %d, expected %d", step_pos, POS50);
        EXPECT(perr() == 0, "position error %ld after homing", perr());
    }
}

static uint32_t boot_rdy_t;
static void s_boot(uint32_t t)
{
    if (t == 1) EXPECT(!rdy() && !en_on(), "READY/EN not safe at reset");
    if (rdy() && !boot_rdy_t) { boot_rdy_t = t; EXPECT(state == ST_HOMING && t < 200, "READY first high at %lu ms in state %d", (unsigned long)t, state); }
    if (t == 1000) {
        EXPECT(rdy(), "READY not high during power-up homing (user decision: high from power-up)");
        EXPECT(state == ST_HOMING && en_on(), "not homing with driver on (state %d)", state);
    }
    common_booted_checks(t);
}

static void s_bands(uint32_t t)
{
    common_booted_checks(t);
    if (t == 8001) pwm_set(PWM_RUN, 140, 4.0);
    if (t == 9000) { EXPECT(target == 0, "4 %% -> target %d", target); EXPECT(rdy(), "READY low at 4 %%"); }
    if (t == 9001) pwm_set(PWM_RUN, 140, 96.0);
    if (t == 10500) { EXPECT(target == STROKE_STEPS, "96 %% -> target %d", target); EXPECT(rdy(), "READY low at 96 %%"); }
    if (t == 11001) pwm_set(PWM_RUN, 140, 2.0);
    if (t == 11400) { EXPECT(rdy(), "READY dropped before 500 ms (2 %%)"); EXPECT(target == STROKE_STEPS, "target moved within 500 ms"); }
    if (t == 11700) { EXPECT(!rdy(), "READY still high 700 ms into 2 %%"); EXPECT(target == FAULT_POS_STEPS, "2 %% not fault pos"); }
    if (t == 12001) pwm_set(PWM_RUN, 140, 50.0);
    if (t == 12200) { EXPECT(rdy(), "READY not back after valid PWM"); EXPECT(target == POS50, "target %d", target); }
    if (t == 13001) pwm_set(PWM_RUN, 140, 98.0);
    if (t == 13700) EXPECT(!rdy(), "98 %% did not fault");
    if (t == 14001) pwm_set(PWM_RUN, 140, 4.0);
    if (t == 15001) pwm_set(PWM_RUN, 140, 95.1);   /* jump onto a boundary it never crossed */
    if (t == 15300) EXPECT(target >= STROKE_STEPS - 2, "95.1 %% after 4 %% -> target %d", target);
    if (t == 16001) pwm_set(PWM_RUN, 140, 5.10);   /* inside hysteresis of 5 %% from above */
    if (t == 16300) EXPECT(target > 0, "5.10 %% from 95 %% -> target %d (want linear)", target);
    if (t == 17001) pwm_set(PWM_RUN, 140, 4.85);   /* 0.15 %% below 5 %%: hold LINEAR */
    if (t == 17300) EXPECT(target == 0 || band == BAND_LINEAR, "hysteresis: band %d target %d", band, target);
}

static void s_pwmloss(uint32_t t)
{
    common_booted_checks(t);
    if (t == 8001) pwm_set(PWM_HIGH, 140, 0);
    if (t == 8400) EXPECT(rdy() && target == POS50, "reacted before 500 ms");
    if (t == 8600) { EXPECT(!rdy(), "READY high 600 ms after open line"); EXPECT(target == FAULT_POS_STEPS, "not fault pos"); }
    if (t == 9001) pwm_set(PWM_RUN, 140, 50);
    if (t == 9200) EXPECT(rdy() && target == POS50, "no recovery after PWM back");
    if (t == 10001) pwm_set(PWM_LOW, 140, 0);
    if (t == 10600) EXPECT(!rdy() && target == FAULT_POS_STEPS, "stuck-low line not a fault");
    if (t == 11001) pwm_set(PWM_RUN, 140, 50);
    if (t == 11200) EXPECT(rdy(), "no recovery after stuck low");
}

static void s_freq(uint32_t t)
{
    common_booted_checks(t);
    if (t == 8001) pwm_set(PWM_RUN, 125, 50);
    if (t == 8700) EXPECT(!rdy(), "125 Hz accepted");
    if (t == 9001) pwm_set(PWM_RUN, 140, 50);
    if (t == 9200) EXPECT(rdy(), "no recovery at 140 Hz");
    if (t == 10001) pwm_set(PWM_RUN, 155, 50);
    if (t == 10700) EXPECT(!rdy(), "155 Hz accepted");
    if (t == 11001) pwm_set(PWM_RUN, 134, 50);
    if (t == 11300) EXPECT(rdy(), "134 Hz (in tolerance) rejected");
    if (t == 12001) pwm_set(PWM_RUN, 65, 50);       /* period wraps 16-bit into the valid window */
    if (t == 12700) EXPECT(!rdy(), "65 Hz (wrapped period) accepted");
    if (t == 13001) pwm_set(PWM_RUN, 146, 50);
    if (t == 13300) EXPECT(rdy(), "146 Hz rejected");
}

static void s_lowv(uint32_t t)
{
    common_booted_checks(t);
    if (t == 8001) in_ubatt_mv = 7800;
    if (t == 8015) EXPECT(target == POS50, "reacted to < 8 V before debounce");
    if (t == 8060) EXPECT(target == FAULT_POS_STEPS, "< 8 V: not full extend after debounce");
    if (t == 8400) EXPECT(rdy(), "READY low before 500 ms");
    if (t == 8600) EXPECT(!rdy(), "READY high 600 ms after < 8 V");
    if (t == 8601) in_ubatt_mv = 8500;              /* between 8 and 9 V: stay */
    if (t == 8900) EXPECT(target == FAULT_POS_STEPS && !rdy(), "returned before > 9 V");
    if (t == 9001) in_ubatt_mv = 9500;
    if (t == 9100) EXPECT(target == POS50 && rdy(), "no return after > 9 V");
    if (t == 10001) in_ubatt_mv = 6500;
    if (t == 10100) EXPECT(!en_on(), "driver still on at < 7 V");
    if (t == 10700) EXPECT(!rdy(), "READY high in brown-out");
    if (t == 11001) in_ubatt_mv = 12000;
    if (t == 11200) EXPECT(state == ST_HOMING, "no re-home after brown-out (state %d)", state);
    if (t == 18000) { EXPECT(rdy() && step_pos == POS50, "not back after brown-out"); EXPECT(perr() == 0, "pos error %ld", perr()); }
}

static int16_t sp_a;
static void s_speed(uint32_t t)
{
    common_booted_checks(t);
    if (t == 8001) pwm_set(PWM_RUN, 140, 4.0);      /* 1632 -> 0 at 13.5 V */
    if (t == 8200) sp_a = step_pos;
    if (t == 8400) { int d = sp_a - step_pos; EXPECT(d > 580 && d < 650, "fast: %d steps/200 ms (want ~614)", d); }
    if (t == 9001) { in_ubatt_mv = 11000; pwm_set(PWM_RUN, 140, 95.0); }
    if (t == 9300) sp_a = step_pos;
    if (t == 9500) { int d = step_pos - sp_a; EXPECT(d > 290 && d < 325, "slow: %d steps/200 ms (want ~307)", d); }
    if (t == 12001) in_ubatt_mv = 13500;            /* speed change mid-move must ramp */
}

static int en_falls, en_last;
static uint32_t en_off_t, en_init_t;
static void s_short(uint32_t t)
{
    common_booted_checks(t);
    int e = en_on();
    /* Spec §2.3: re-initialise 50 ms after the short. The driver is enabled ~30 ms
     * later, after the fresh Ubatt > 9 V debounce that every INIT pass requires. */
    if (t > 8000 && !e && en_last && !en_off_t) en_off_t = t;
    if (en_off_t && !en_init_t && state == ST_INIT) {
        en_init_t = t;
        EXPECT(t - en_off_t + 1 >= 50 && t - en_off_t <= 52,
               "first re-init %lu ms after short (want 50)", (unsigned long)(t - en_off_t));
    }
    if (t > 8000 && e && !en_last) en_falls++;
    en_last = e;
    if (t == 8001) in_short = 1;
    if (t == 8030) EXPECT(!en_on(), "driver still on with short");
    if (t >= 8600 && t < 12000) EXPECT(!rdy(), "READY high with persistent short (flicker during retries?)");
    if (t == 12000) { EXPECT(en_falls >= 4 && en_falls <= 12, "%d re-enables in 4 s (back-off)", en_falls); in_short = 0; }
    if (t == 19000) { EXPECT(rdy() && step_pos == POS50, "no recovery after short released"); EXPECT(perr() == 0, "pos error %ld", perr()); }
}

static uint32_t t_exh, t_homed;
static int prev_st;
static void s_stall(uint32_t t)
{
    common_booted_checks(t);
    /* Stall during a fast move, with 40 lost steps: must re-home and end with no error. */
    if (t == 8001) pwm_set(PWM_RUN, 140, 90.0);
    if (t == 8200) { EXPECT(step_running, "not moving"); phys -= 40; stall_pulse(); }
    if (t == 8210) EXPECT(state == ST_HOMING, "stall did not start re-home");
    if (t == 8500) EXPECT(rdy(), "single stall dropped READY");
    if (t == 16000) { EXPECT(perr() == 0, "pos error %ld after stall re-home", perr()); EXPECT(stall_n == 1, "stall_n %d", stall_n); }
    /* Stall exhaustion (spec §4.7): stall again as soon as each re-home ends and a
     * move starts, until exhausted. READY must drop at once, then return 10 s
     * (user decision) after the next successful re-home with no further stall. */
    if (t > 16000 && !t_exh && stall_exhausted) t_exh = t;
    if (t > 16000 && !t_exh && state == ST_RUN && step_running && v >= SPEED_SLOW_STEPS_S) {
        stall_pulse();
        printf("  info t=%lu: stall injected\n", (unsigned long)t);
    }
    if (t == t_exh + 2 && t_exh) EXPECT(!rdy(), "READY still high right after stall exhaustion");
    if (t_exh && !t_homed && state == ST_RUN && prev_st == ST_HOMING) t_homed = t;
    prev_st = state;
    if (t_homed && t == t_homed + 9900) EXPECT(!rdy(), "READY back before 10 s stable (%lu ms)", (unsigned long)(t - t_homed));
    if (t_homed && t == t_homed + 10100) EXPECT(rdy(), "READY not back 10.1 s after re-home");
    if (t > 16000 && state == ST_RUN && !step_running && t % 500 == 0)
        pwm_set(PWM_RUN, 140, step_pos > STROKE_STEPS / 2 ? 10.0 : 90.0);
    if (t == 60000) {
        EXPECT(t_exh, "3 stalls in 10 s never exhausted");
        EXPECT(t_homed, "no re-home after exhaustion");
        EXPECT(perr() == 0, "pos error %ld", perr());
    }
}

static void s_tmcreset(uint32_t t)
{
    common_booted_checks(t);
    if (t == 7990) pwm_set(PWM_RUN, 140, 90.0);
    if (t == 8001) tmc_reset_event();               /* DIAG0 pulses low during reset */
    if (t == 8030) { EXPECT(!en_on() || state == ST_HOMING, "reset not handled"); EXPECT(stall_n == 0, "TMC reset counted as stall"); }
    if (t == 16000) { EXPECT(rdy() && perr() == 0, "not recovered after TMC reset (err %ld)", perr()); EXPECT((tmc_reg[0x6C] & 0xF) != 0, "CHOPCONF not restored"); }
}

static int rehomes, prev_state;
static void s_rehome(uint32_t t)
{
    if (t == 1) pwm_set(PWM_RUN, 140, 4.0);
    if (state == ST_REHOME && prev_state != ST_REHOME) rehomes++;
    prev_state = state;
    if (t == 20000) phys += 60;                     /* piston further out than believed */
    if (t == 40000) EXPECT(perr() == 0, "opportunistic re-home did not fix %ld", perr());
    if (t == 70000) EXPECT(rehomes >= 2, "only %d opportunistic re-homes in 70 s", rehomes);
}

static void s_ot(uint32_t t)
{
    common_booted_checks(t);
    if (t == 8001) in_ot = 1;
    if (t == 8030) EXPECT(!en_on(), "driver on at ot");
    if (t == 8700) EXPECT(!rdy(), "READY high at ot");
    if (t == 10001) in_ot = 0;
    if (t == 17000) EXPECT(rdy() && perr() == 0, "no recovery after ot");
}

/* ---- dead / broken TMC module ---- */
static int dead_mode;
static uint32_t dead_t0;
static void s_deadspi_boot(uint32_t t)
{
    if (t == 0) tmc_set_dead(dead_mode);
    if (t < 5000) EXPECT(!en_on() && !rdy(), "EN on or READY high with SPI dead at boot");
    if (t == 5000) tmc_set_dead(0);
    if (t == 13000) {
        EXPECT(state == ST_RUN && rdy(), "not running 8 s after module came alive (state %d)", state);
        EXPECT(step_pos == POS50 && perr() == 0, "pos %d err %ld", step_pos, perr());
    }
}
static void s_dead_ff(uint32_t t)   { dead_mode = 1; s_deadspi_boot(t); }
static void s_dead_00(uint32_t t)   { dead_mode = 2; s_deadspi_boot(t); }

static void s_deadspi_run(uint32_t t)
{
    common_booted_checks(t);
    if (t == 7990) pwm_set(PWM_RUN, 140, 90.0);
    if (t == 8001) { tmc_set_dead(dead_mode); dead_t0 = t; }
    if (dead_t0 && t == dead_t0 + 50) EXPECT(!en_on(), "driver still enabled 50 ms after module died");
    if (dead_t0 && t >= dead_t0 + FAULT_DELAY_MS + 60 && t < 12000) EXPECT(!rdy(), "READY high with module dead");
    if (t == 12000) tmc_set_dead(0);
    if (t == 21000) { EXPECT(state == ST_RUN && rdy(), "no recovery (state %d)", state); EXPECT(perr() == 0, "pos err %ld", perr()); }
}
static void s_deadrun_ff(uint32_t t) { dead_mode = 1; s_deadspi_run(t); }
static void s_deadrun_00(uint32_t t) { dead_mode = 2; s_deadspi_run(t); }

/* ---- awkward power-up conditions ---- */
static void s_boot_nopwm(uint32_t t)
{
    if (t == 0) pwm_set(PWM_HIGH, 140, 0);
    if (t < 9000) EXPECT(!rdy(), "READY high at boot without PWM");
    if (t == 9000) EXPECT(state == ST_RUN && step_pos == FAULT_POS_STEPS && perr() == 0,
                          "no PWM at boot: state %d pos %d err %ld", state, step_pos, perr());
    if (t == 9001) pwm_set(PWM_RUN, 140, 50);
    if (t == 9300) EXPECT(rdy(), "READY not high after PWM appeared");
    if (t == 13000) EXPECT(step_pos == POS50 && perr() == 0, "pos %d err %ld", step_pos, perr());
}

static void s_boot_faultband(uint32_t t)
{
    if (t == 0) pwm_set(PWM_RUN, 140, 2.0);
    if (t < 9000) EXPECT(!rdy(), "READY high at boot with 2 %% duty");
    if (t == 9000) EXPECT(step_pos == FAULT_POS_STEPS, "2 %% at boot: pos %d", step_pos);
}

static void s_boot_lowv(uint32_t t)
{
    if (t == 0) in_ubatt_mv = 8500;     /* between 8 and 9 V: must wait for > 9 V */
    if (t < 5000) EXPECT(!en_on() && !rdy(), "driver on / READY high at 8.5 V boot");
    if (t == 2500) in_ubatt_mv = 6000;
    if (t == 5000) in_ubatt_mv = 13500;
    if (t == 13000) EXPECT(state == ST_RUN && rdy() && step_pos == POS50 && perr() == 0,
                           "not running after Ubatt came up (state %d pos %d err %ld)", state, step_pos, perr());
}

static void s_boot_atstop(uint32_t t)
{
    if (t == 0) phys = 0;               /* already against the retracted stop */
    common_booted_checks(t);
}

static void s_boot_extended(uint32_t t)
{
    if (t == 0) phys = STROKE_STEPS;    /* fully extended: longest homing travel */
    if (t == 10000) EXPECT(state == ST_RUN && rdy() && step_pos == POS50 && perr() == 0,
                           "state %d pos %d err %ld", state, step_pos, perr());
}

/* ---- random long run with invariants and liveness checks ----
 * Chaos phases (random inputs and faults) alternate with 25 s quiet phases
 * (13.5 V, 140 Hz 50 %, no faults). At the end of each quiet phase the actuator
 * must be in RUN, READY high, at the 50 % position with no position error.
 * Every ms during chaos: a clearly invalid input held > 700 ms must have READY low. */
static uint64_t rng = 88172645463325252ULL;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (uint32_t)(rng >> 32); }
static double   rndf(double a, double b) { return a + (b - a) * (rnd() / 4294967296.0); }

static uint32_t fz_short_det, fz_bo_ms;
static uint32_t fz_phase_end, fz_next_ev, fz_dip_end, fz_dead_end, fz_bad_since, fz_episodes, fz_events;
static int      fz_quiet = 1, fz_dip_restore;

static int fz_input_clearly_bad(void)
{
    if (pwm_mode != PWM_RUN) return 1;
    if (pwm_hz < 130 || pwm_hz > 150) return 1;
    if (pwm_duty < 2.6 || pwm_duty > 97.4) return 1;   /* outside the 0.2 % hysteresis */
    if (in_ubatt_mv < 7800 || in_ot || in_spi_dead) return 1;
    return 0;
}

static void fz_event(uint32_t t)
{
    uint32_t r = rnd() % 100;
    fz_events++;
    if (r < 30) {
        static const double edge[] = { 3.0, 5.0, 95.0, 97.0 };
        double d = (rnd() & 1) ? rndf(0, 100) : edge[rnd() % 4] + rndf(-0.4, 0.4);
        pwm_set(PWM_RUN, pwm_mode == PWM_RUN ? pwm_hz : 140, d);
    } else if (r < 35) {
        pwm_set(PWM_RUN, rndf(110, 170), pwm_mode == PWM_RUN ? pwm_duty : 50);
    } else if (r < 40) {
        pwm_set((rnd() & 1) ? PWM_HIGH : PWM_LOW, 140, 0);
    } else if (r < 55) {
        in_ubatt_mv = (int)rndf(6000, 15500);
    } else if (r < 62) {
        if (!fz_dip_end) { fz_dip_restore = in_ubatt_mv; in_ubatt_mv = (int)rndf(4500, 8500); fz_dip_end = t + 5 + rnd() % 60; }
    } else if (r < 67) {
        in_short = !in_short;
    } else if (r < 70) {
        in_ot = !in_ot;
    } else if (r < 72) {
        tmc_reset_event();
    } else if (r < 90) {
        if (state == ST_RUN && step_running) {      /* real stall: lost steps + DIAG */
            phys -= step_dir * (long)(rnd() % 40);
            if (phys < 0) phys = 0;
            stall_pulse();
        }
    } else if (r < 93) {
        if (!fz_dead_end) { tmc_set_dead(1 + (rnd() & 1)); fz_dead_end = t + 10 + rnd() % 500; }
    }
    fz_next_ev = t + 20 + rnd() % 800;
}

static void s_fuzz(uint32_t t)
{
    if (t == 0) {
        fz_phase_end = 10000;           /* boot */
        return;
    }
    if (fz_dip_end && t >= fz_dip_end) { in_ubatt_mv = fz_dip_restore; fz_dip_end = 0; }
    if (fz_dead_end && t >= fz_dead_end) { tmc_set_dead(0); fz_dead_end = 0; }

    if (t >= fz_phase_end) {
        if (fz_quiet) {
            /* liveness at the end of a quiet phase */
            EXPECT(state == ST_RUN && rdy(), "not running after 25 s quiet (state %d, off_reason %d, ready %d)",
                   state, off_reason, rdy());
            EXPECT(step_pos == POS50 && perr() == 0, "after quiet: pos %d (want %d) err %ld", step_pos, POS50, perr());
            fz_quiet = 0;
            fz_episodes++;
            fz_phase_end = t + 2000 + rnd() % 30000;
            fz_next_ev = t;
        } else {
            fz_quiet = 1;
            fz_phase_end = t + 25000;
            in_short = 0; in_ot = 0; in_ubatt_mv = 13500;
            if (fz_dip_end) fz_dip_end = 0;
            if (fz_dead_end) { tmc_set_dead(0); fz_dead_end = 0; }
            pwm_set(PWM_RUN, 140, 50.0);
        }
    }
    if (!fz_quiet && t >= fz_next_ev) fz_event(t);

    /* A coil short is only detectable once the driver is on: count from then. */
    /* ...and a brown-out (Ubatt < 7 V, debounced) is a reset: re-initialisation
     * runs with READY high as at power-up until the short is detected again. */
    fz_bo_ms = (in_ubatt_mv < UBATT_RESET_MV + 20 || in_spi_dead) ? fz_bo_ms + 1 : 0;  /* dead module: ADC reads 0 V (0x00) or sign bit (0xFF) */   /* dead module reads 0 V */
    if (!in_short || fz_bo_ms >= 20) fz_short_det = 0;     /* 3 samples x 10 ms can see a 21 ms dip */
    else if (!fz_short_det && en_on()) fz_short_det = t;
    if (fz_short_det && t - fz_short_det > FAULT_DELAY_MS + 200)
        EXPECT(!rdy(), "READY high %lu ms after a detectable coil short", (unsigned long)(t - fz_short_det));
    if (!fz_input_clearly_bad()) fz_bad_since = t;
    if (t - fz_bad_since > FAULT_DELAY_MS + 200)
        EXPECT(!rdy(), "READY high with invalid input for %lu ms (pwm mode %d %.1f Hz %.2f %%, %d mV, short %d ot %d dead %d)",
               (unsigned long)(t - fz_bad_since), pwm_mode, pwm_hz, pwm_duty, in_ubatt_mv, in_short, in_ot, in_spi_dead);
    if (t + 1 == scen_end)
        printf("  info: %lu episodes, %lu events\n", (unsigned long)fz_episodes, (unsigned long)fz_events);
}

/* ---- supply profiles (ISO 16750-2:2012, values via the research summary) ----
 * Applied from T_SUP (actuator booted at 50 %). The firmware samples Ubatt every
 * 10 ms and needs 3 samples in a row, so only effects >= ~30 ms matter. */
#define T_SUP 8001u
#include <math.h>

/* Piecewise linear: pairs {t_ms relative to T_SUP, mV}. */
static int pwl(const int (*p)[2], int n, uint32_t rt)
{
    if ((long)rt <= p[0][0]) return p[0][1];
    for (int i = 1; i < n; i++)
        if ((long)rt <= p[i][0])
            return p[i-1][1] + (int)((long)(p[i][1] - p[i-1][1]) * ((long)rt - p[i-1][0]) / (p[i][0] - p[i-1][0]));
    return p[n-1][1];
}

/* Starting profile §4.6.3: UB -> US6 in tf, hold t6, -> US in t7, US for t8 with
 * 2 Hz sine (2 V, read as peak-to-peak: UNCONFIRMED), -> UB in tr. */
static int crank_mv(uint32_t rt, int us6, int us, int t8, int tr)
{
    const int ub = 14000, tf = 5, t6 = 15, t7 = 50;
    int p[6][2] = { {0, ub}, {tf, us6}, {tf + t6, us6}, {tf + t6 + t7, us},
                    {tf + t6 + t7 + t8, us}, {tf + t6 + t7 + t8 + tr, ub} };
    int mv = pwl(p, 6, rt);
    if ((long)rt > tf + t6 + t7 && (long)rt < tf + t6 + t7 + t8)
        mv += (int)(1000.0 * sin(2 * M_PI * 2.0 * (rt - (tf + t6 + t7)) / 1000.0));
    return mv;
}

static uint32_t sup_en_on_events, sup_rdy_low_ms;
static int sup_en_last = 1;
static void sup_track(uint32_t t)
{
    int e = en_on();
    if (e && !sup_en_last) sup_en_on_events++;
    sup_en_last = e;
    if (!rdy()) sup_rdy_low_ms++;
    (void)t;
}

/* Level I (9.5 V plateau, 8 V dip for 15 ms): must ride through. */
static void s_crank1(uint32_t t)
{
    common_booted_checks(t);
    if (t >= T_SUP) {
        in_ubatt_mv = crank_mv(t - T_SUP, 8000, 9500, 1000, 40);
        EXPECT(en_on() && rdy(), "crank level I: driver off or READY low");
        if (t > T_SUP + 50) EXPECT(target == POS50, "crank level I moved target to %d", target);
    }
}

/* Levels II/III/IV: plateau below 7 V +/- 1 V -> brown-out, no re-init until the
 * supply is back above 9 V, then home and return. */
static int ck_us6, ck_us, ck_t8, ck_tr;
static void s_crank_bo(uint32_t t)
{
    common_booted_checks(t);
    if (t < T_SUP) return;
    uint32_t rt = t - T_SUP, plateau_end = 5 + 15 + 50 + ck_t8;
    in_ubatt_mv = crank_mv(rt, ck_us6, ck_us, ck_t8, ck_tr);
    sup_track(t);
    if (rt == 100) EXPECT(!en_on(), "no brown-out at %d mV", in_ubatt_mv);
    if (rt > 100 && rt < plateau_end) EXPECT(!en_on() && sup_en_on_events == 0, "driver re-enabled during crank plateau");
    if (rt > 700 && rt < plateau_end) EXPECT(!rdy(), "READY high during crank");
    if (rt == plateau_end + ck_tr + 9000) {
        EXPECT(state == ST_RUN && rdy() && step_pos == POS50 && perr() == 0,
               "not back 9 s after crank (state %d pos %d err %ld)", state, step_pos, perr());
        EXPECT(sup_en_on_events == 1, "%lu driver enables after crank (want 1)", (unsigned long)sup_en_on_events);
    }
}
static void s_crank2(uint32_t t) { ck_us6 = 4500; ck_us = 6500; ck_t8 = 10000; ck_tr = 100; s_crank_bo(t); }
static void s_crank3(uint32_t t) { ck_us6 = 3000; ck_us = 5000; ck_t8 = 1000;  ck_tr = 100; s_crank_bo(t); }
static void s_crank4(uint32_t t) { ck_us6 = 6000; ck_us = 6500; ck_t8 = 10000; ck_tr = 100; s_crank_bo(t); }

/* Short drop §4.6.1: 4.5 V for 100 ms, edges 10 ms. */
static void s_drop(uint32_t t)
{
    static const int p[4][2] = { {0, 13500}, {10, 4500}, {110, 4500}, {120, 13500} };
    common_booted_checks(t);
    if (t < T_SUP) return;
    in_ubatt_mv = pwl(p, 4, t - T_SUP);
    sup_track(t);
    if (t == T_SUP + 100) EXPECT(!en_on(), "no brown-out during 100 ms drop to 4.5 V");
    if (t == T_SUP + 9000) EXPECT(state == ST_RUN && rdy() && step_pos == POS50 && perr() == 0 && sup_en_on_events == 1,
                                  "not recovered after drop (state %d pos %d err %ld enables %lu)",
                                  state, step_pos, perr(), (unsigned long)sup_en_on_events);
}

/* Superimposed AC §4.4 as the 100 Hz sampler sees it: random samples. */
static int rp_mid, rp_pp;
static void s_ripple_common(uint32_t t)
{
    common_booted_checks(t);
    if (t < T_SUP) return;
    in_ubatt_mv = rp_mid - rp_pp / 2 + (int)(rnd() % (uint32_t)(rp_pp + 1));
    if (t % 1500 == 0) pwm_set(PWM_RUN, 140, (t / 1500) & 1 ? 10.0 : 90.0);
    EXPECT(en_on() && rdy(), "driver off / READY low with ripple %d +/- %d mV", rp_mid, rp_pp / 2);
}
static void s_ripple16(uint32_t t) { rp_mid = 16000; rp_pp = 4000; s_ripple_common(t); }
static void s_ripple12(uint32_t t) { rp_mid = 12000; rp_pp = 2000; s_ripple_common(t); }  /* fast/slow edge */

/* Jump start §4.3.1.2: 24 V for 60 s. Load dump with central clamp §4.6.4 test B:
 * 35 V, tr 10 ms, td 400 ms. Above ~30 V the TMC ADC saturates (sim: 0xFFF);
 * VERIFY on the real chip (ADC_AIN sign bit), firmware reads a set sign bit as 0 V. */
static void s_jump24(uint32_t t)
{
    common_booted_checks(t);
    if (t < T_SUP) return;
    in_ubatt_mv = t < T_SUP + 60000 ? 24000 : 13500;
    if (t % 1500 == 0) pwm_set(PWM_RUN, 140, (t / 1500) & 1 ? 10.0 : 90.0);
    EXPECT(en_on() && rdy(), "driver off / READY low at 24 V");
}
static void s_loaddump(uint32_t t)
{
    common_booted_checks(t);
    if (t < T_SUP) return;
    uint32_t rt = (t - T_SUP) % 3000;   /* a pulse every 3 s (standard: 1 min) */
    double mv = rt < 10 ? 14000 + 21000.0 * rt / 10 : 14000 + 21000.0 * exp(-((double)rt - 10.0) / 174.0); /* 90->10 % in 400 ms */
    in_ubatt_mv = (int)mv;
    if (t % 1500 == 0) pwm_set(PWM_RUN, 140, (t / 1500) & 1 ? 10.0 : 90.0);
    EXPECT(en_on() && rdy(), "driver off / READY low during load dump (%d mV)", in_ubatt_mv);
}

/* Slow ramp §4.5 (accelerated): 13.5 V -> 0 -> 13.5 V in 25 mV steps every 250 ms.
 * Each threshold must be crossed exactly once each way: no chatter. */
static int sr_last_mv = 13500;
static uint32_t sr_rdy_edges, sr_bo_t, sr_ok_t;
static int sr_rdy_last = 1;
static void s_slowramp(uint32_t t)
{
    common_booted_checks(t);
    if (t < T_SUP) return;
    uint32_t rt = t - T_SUP, step = rt / 250;
    int mv = step <= 540 ? 13500 - 25 * (int)step : 25 * (int)(step - 540);
    if (mv > 13500) mv = 13500;
    in_ubatt_mv = mv;
    sup_track(t);
    int r = rdy();
    if (r != sr_rdy_last) sr_rdy_edges++;
    sr_rdy_last = r;
    if (!en_on() && !sr_bo_t) { sr_bo_t = t; EXPECT(sr_last_mv < 7100 && sr_last_mv > 6800, "brown-out at %d mV", sr_last_mv); }
    if (sr_bo_t && en_on() && !sr_ok_t) { sr_ok_t = t; EXPECT(mv > 9000 && mv < 9200, "re-enabled at %d mV", mv); }
    if (mv < 7900 && mv > 7100 && step <= 540 && rt % 250 == 249) EXPECT(target == FAULT_POS_STEPS, "7-8 V: not fully extended at %d mV", mv);
    sr_last_mv = mv;
    if (t + 1 == scen_end) {
        EXPECT(sr_rdy_edges == 2, "READY changed %lu times over the ramp (want 2: chatter?)", (unsigned long)sr_rdy_edges);
        EXPECT(sup_en_on_events == 1, "%lu driver enables (want 1)", (unsigned long)sup_en_on_events);
        EXPECT(state == ST_RUN && rdy() && step_pos == POS50 && perr() == 0, "not back at end of ramp");
    }
}

/* Reset behaviour §4.6.2: 13.5 V, then 95 %, 90 % ... 0 % of it for 5 s each,
 * back to 13.5 V for 10 s in between. */
static void s_resetsteps(uint32_t t)
{
    common_booted_checks(t);
    if (t < T_SUP) return;
    uint32_t rt = t - T_SUP, k = rt / 15000, ph = rt % 15000;
    if (k > 20) { in_ubatt_mv = 13500; return; }
    int low = 13500 * (int)(19 - k) / 20 + 0;         /* 95 % .. 0 % */
    if (k == 19) low = 0;
    in_ubatt_mv = ph < 5000 ? low : 13500;
    if (ph == 4999) {
        if (low > 9100)      EXPECT(en_on() && rdy() && target == POS50, "%d mV: should be normal", low);
        else if (low > 8100) EXPECT(en_on() && rdy(), "%d mV: should still be ready", low);
        else if (low < 7900 && low > 7100) EXPECT(en_on() && !rdy() && target == FAULT_POS_STEPS, "%d mV: want extended, READY low", low);
        else if (low < 6900) EXPECT(!en_on() && !rdy(), "%d mV: want brown-out", low);
    }
    if (ph == 14999)
        EXPECT(state == ST_RUN && rdy() && step_pos == POS50 && perr() == 0,
               "10 s after the %d mV step: state %d pos %d err %ld", low, state, step_pos, perr());
}

/* ---- TMC2240 reports ADC_ERR in IOIN: Ubatt cannot be measured ---- */
static void s_adcerr(uint32_t t)
{
    if (t == 0) in_adc_err = 1;
    if (t >= 1 && t < 5000) EXPECT(!en_on() && !rdy(), "driver on / READY high with ADC_ERR");
    if (t == 5000) in_adc_err = 0;
    if (t == 14000) EXPECT(state == ST_RUN && rdy() && step_pos == POS50 && perr() == 0,
                           "not running after ADC_ERR cleared (state %d)", state);
}

/* Goal shortened mid-move at fast speed, inside the stopping distance: the
 * actuator must brake past the new goal and come back, not stop dead. */
static int sh_cycle, sh_done, sh_trig, sh_start;
static double sh_duty;
static void s_shorten(uint32_t t)
{
    common_booted_checks(t);
    if (t < 8001) return;
    uint32_t ph = (t - 8001) % 2500;
    if (ph == 0) {
        pwm_set(PWM_RUN, 140, 10.0);
        sh_done = 0;
        sh_trig = 60 + (int)(rnd() % 400);          /* random trigger distance */
        sh_duty = rndf(84.0, 89.9);                 /* random shortening, 5..165 steps */
        sh_start = 1100 + (int)(rnd() % 15);
    }
    if ((int)ph == sh_start) pwm_set(PWM_RUN, 140, 90.0);       /* fast extend, random phase */
    if (ph > 1100 && !sh_done && pwm_duty == 90.0 && target > STROKE_STEPS / 2
        && (int32_t)(target - step_pos) < sh_trig) {
        pwm_set(PWM_RUN, 140, sh_duty);
        sh_done = 1;
    }
    if (ph == 2499) {
        EXPECT(step_pos == target && perr() == 0, "cycle %d: pos %d target %d err %ld", sh_cycle, step_pos, target, perr());
        sh_cycle++;
    }
}

/* TMC2240 reset in the middle of power-up homing: DIAG0 goes low (TMC p.57),
 * which must not be taken as the home stop. READY must stay low until a real
 * home has completed. */
static void s_homereset(uint32_t t)
{
    if (t == 1500) EXPECT(rdy(), "READY not high during power-up homing");
    if (t == 2004) { EXPECT(state == ST_HOMING, "not homing at 2 s"); tmc_reset_event(); }  /* between 10 ms status reads */
    if (t > 2004 && t < 2020) EXPECT(state != ST_RUN, "TMC reset taken as the home stop");
    /* driver fault: READY low after 500 ms and stays low while re-homing */
    if (t >= 2004 + FAULT_DELAY_MS + 20 && state != ST_RUN) EXPECT(!rdy(), "READY high while re-homing after a TMC reset");
    if (t == 14000) EXPECT(state == ST_RUN && rdy() && step_pos == POS50 && perr() == 0,
                           "not recovered (state %d pos %d err %ld)", state, step_pos, perr());
}

/* Brown-out re-initialisation must behave like power-up (READY high while
 * homing), also when the TMC2240 itself reset in the dip (its UVLO overlaps
 * the MCU BOD), and when the dip happens while the driver is off for a fault. */
static int bo_seen_homing;
static void bo_check(uint32_t t, uint32_t back)
{
    if (t > back + 100 && state == ST_HOMING) {
        bo_seen_homing = 1;
        EXPECT(rdy(), "READY low during brown-out re-initialisation homing");
    }
    if (t == back + 9000) {
        EXPECT(bo_seen_homing, "no re-initialisation homing after the brown-out");
        EXPECT(state == ST_RUN && rdy() && step_pos == POS50 && perr() == 0,
               "not recovered (state %d pos %d err %ld)", state, step_pos, perr());
    }
}
static void s_bo_tmcreset(uint32_t t)
{
    common_booted_checks(t);
    if (t == 8001) in_ubatt_mv = 6000;
    if (t == 8105) tmc_power_on_reset();            /* TMC UVLO in the dip */
    if (t == 9001) in_ubatt_mv = 13500;
    if (t > 9001) bo_check(t, 9001);
}
static void s_bo_infault(uint32_t t)
{
    common_booted_checks(t);
    if (t == 8001) in_short = 1;                    /* driver off for a short */
    if (t == 8300) in_ubatt_mv = 6000;              /* then the supply dips < 7 V */
    if (t == 8800) in_short = 0;
    if (t == 9001) in_ubatt_mv = 13500;
    if (t > 9001) bo_check(t, 9001);
}

static const struct { const char *name; void (*fn)(uint32_t); uint32_t end; const char *what; } scen[] = {
    { "boot",     s_boot,     9000,  "power-up: safe defaults, homing, READY" },
    { "bands",    s_bands,    18000, "duty bands, 500 ms rule, hysteresis" },
    { "pwmloss",  s_pwmloss,  12000, "PWM line stuck high/low" },
    { "freq",     s_freq,     14000, "frequency window incl. 16-bit wrap" },
    { "lowv",     s_lowv,     19000, "8 V / 7 V / 9 V handling" },
    { "speed",    s_speed,    14000, "8 / 4 mm/s speed select" },
    { "shorten",  s_shorten,  508001, "goal shortened inside the stopping distance at full speed" },
    { "short",    s_short,    20000, "coil short, back-off, recovery" },
    { "stall",    s_stall,    61000, "stall re-home, stall exhaustion" },
    { "tmcreset", s_tmcreset, 17000, "TMC2240 reset during a move" },
    { "homereset", s_homereset, 15000, "TMC2240 reset during power-up homing" },
    { "rehome",   s_rehome,   71000, "opportunistic re-home at 0 mm" },
    { "ot",       s_ot,       18000, "overtemperature" },
    { "dead_ff",  s_dead_ff,  14000, "boot with SPI reading 0xFF (module unpowered), then alive" },
    { "dead_00",  s_dead_00,  14000, "boot with SPI reading 0x00, then alive" },
    { "deadrun_ff", s_deadrun_ff, 22000, "module dies (0xFF) while moving, comes back" },
    { "deadrun_00", s_deadrun_00, 22000, "module dies (0x00) while moving, comes back" },
    { "boot_nopwm", s_boot_nopwm, 14000, "power-up with PWM line idle, PWM appears later" },
    { "boot_fault", s_boot_faultband, 10000, "power-up with 2 % duty" },
    { "boot_lowv",  s_boot_lowv, 14000, "power-up at 8.5 V / 6 V, then 13.5 V" },
    { "boot_stop",  s_boot_atstop, 9000, "power-up with piston on the retracted stop" },
    { "boot_ext",   s_boot_extended, 11000, "power-up with piston fully extended" },
    { "adcerr",   s_adcerr,   15000, "TMC ADC_ERR at boot: stay off, boot when it clears" },
    { "fuzz",     s_fuzz,     600000, "random inputs/faults + invariants (SIM_SEED, SIM_FUZZ_S)" },
    { "crank1",   s_crank1,   12000, "ISO 16750-2 start level I (8 V dip, 9.5 V): ride through" },
    { "crank2",   s_crank2,   28500, "start level II (4.5 V, 6.5 V 10 s): brown-out, recover" },
    { "crank3",   s_crank3,   19500, "start level III (3 V, 5 V 1 s): brown-out, recover" },
    { "crank4",   s_crank4,   28500, "start level IV (6 V, 6.5 V 10 s): brown-out, recover" },
    { "drop",     s_drop,     18000, "short drop to 4.5 V for 100 ms" },
    { "bo_tmcreset", s_bo_tmcreset, 18500, "brown-out with TMC reset in the dip: re-init as power-up" },
    { "bo_infault",  s_bo_infault,  18500, "brown-out while driver off for a short: re-init as power-up" },
    { "ripple16", s_ripple16, 30000, "16 V +/- 2 V ripple (as sampled)" },
    { "ripple12", s_ripple12, 30000, "12 V +/- 1 V ripple: fast/slow switch chatter" },
    { "jump24",   s_jump24,   72000, "jump start 24 V for 60 s" },
    { "loaddump", s_loaddump, 30000, "load dump clamped at 35 V, repeated" },
    { "slowramp", s_slowramp, 290000, "slow ramp 13.5 -> 0 -> 13.5 V (25 mV steps)" },
    { "resetsteps", s_resetsteps, 330000, "reset test: 95 %..0 % steps of 13.5 V" },
};

int main(int argc, char **argv)
{
    unsigned i;
    if (argc < 2 || !strcmp(argv[1], "list")) {
        for (i = 0; i < sizeof scen / sizeof scen[0]; i++)
            printf("%-10s %s\n", scen[i].name, scen[i].what);
        return argc < 2;
    }
    for (i = 0; i < sizeof scen / sizeof scen[0]; i++)
        if (!strcmp(argv[1], scen[i].name)) break;
    if (i == sizeof scen / sizeof scen[0]) { fprintf(stderr, "unknown scenario\n"); return 2; }
    scen_name = scen[i].name; scen_fn = scen[i].fn; scen_end = scen[i].end;
    if (argc > 2) {
        csv = fopen(argv[2], "w");
        if (csv) fprintf(csv, "t_ms,ubatt_mv,duty,hz,target,pos,phys,pos_err,ready,en,state\n");
    }
    tmc_power_on_reset();
    porta.OUT = 0; portb.OUT = 0;       /* MCU reset: outputs low/tri-state */
    vportb.IN = PIN0_bm | PIN2_bm;      /* PWM idle high, DIAG pulled up */
    phys = 1000;
    pwm_set(PWM_RUN, 140, 50.0);
    if (scen_fn == s_fuzz && getenv("SIM_FUZZ_S"))
        scen_end = (uint32_t)atol(getenv("SIM_FUZZ_S")) * 1000;
    /* SIM_WRAP=N: the firmware's ms counter starts N ms before its 32-bit wrap
     * (49.7 days of uptime). Scenario times stay relative to power-up. */
    if (getenv("SIM_WRAP"))
        ms_now = (uint32_t)0 - (uint32_t)atol(getenv("SIM_WRAP"));
    if (getenv("SIM_SEED")) rng ^= strtoull(getenv("SIM_SEED"), 0, 0) * 0x9E3779B97F4A7C15ULL;
    if (!rng) rng = 1;
    scen_fn(0);                         /* scenario initial conditions */
    fw_main();
    return 0;
}

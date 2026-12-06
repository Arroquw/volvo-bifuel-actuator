/* config.h - every bench-tunable (TBD) and unverified (VERIFY) constant.
 * All positions are in microsteps. Positive direction = extend.
 * Sources: LPG_ACTUATOR_SPEC.md (spec), docs/tmc2240_notes.md (TMC p.N),
 * docs/attiny1614_notes.md (AT p.N).
 */
#ifndef CONFIG_H
#define CONFIG_H

/* ---------------- Mechanics (spec §3.4, §4.3) ---------------- */

/* TMC CHOPCONF.MRES: 4 = 16 microsteps (TMC p.110-112). Spec §4.4 suggests 1/16. */
#define TMC_MRES                4
#define MICROSTEPS              16

/* TBD: full steps per mm of piston travel. Placeholder 24 from the Koltec manual
 * (~0.04 mm per step) and the old PoC (PITCH 0.042 mm). Measure per spec §6.1. */
#define FULLSTEPS_PER_MM        24
#define STEPS_PER_MM            (FULLSTEPS_PER_MM * MICROSTEPS)

/* Commanded stroke 0..8.5 mm (spec §2.2). */
#define STROKE_STEPS            ((85L * STEPS_PER_MM) / 10)

/* TBD: 1 = home against the retracted stop (0 mm end), 0 = extended stop (spec §4.5).
 * Placeholder 1: the plunger spring pushes the piston out and the user saw it
 * pop out above ~80 % duty, so an extended hard stop may not exist. */
#define HOME_AT_RETRACT         1

/* TBD: position counter value at the home hard stop, relative to the end of the
 * commanded stroke it sits at (0 mm or 8.5 mm). Compensates Topran vs original
 * geometry (spec §4.3, §6.3). For a retracted stop this must be <= 0. */
#define POS_OFFSET_STEPS        0

/* TBD: "fully extended" fault position (spec §4.3): 8.5 mm or the extended stop. */
#define FAULT_POS_STEPS         STROKE_STEPS

/* TBD: DIR pin level that moves the piston toward extend. */
#define DIR_LEVEL_EXTEND        1

/* TBD: homing travel beyond the full stroke (spec §4.5 "full stroke + margin"). */
#define HOME_MARGIN_STEPS       (1 * STEPS_PER_MM)

/* ---------------- Speeds and ramp (spec §2, §4.4) ---------------- */

#define SPEED_FAST_STEPS_S      (8L * STEPS_PER_MM)      /* Ubatt > 12 V */
#define SPEED_SLOW_STEPS_S      (4L * STEPS_PER_MM)      /* 9..12 V, or otpw */
/* TBD: homing speed (spec §4.5 "low speed"). */
#define SPEED_HOME_STEPS_S      (2L * STEPS_PER_MM)
/* TBD: ramp start/stop speed. Must be >= 16 so the TCA0 period fits 16 bit. */
#define SPEED_START_STEPS_S     (STEPS_PER_MM / 2)
/* TBD: a move may stop dead at its goal at or below this speed (1 mm/s). When the
 * goal moves closer inside the stopping distance, the ramp cannot reach start
 * speed in time: above this speed it overshoots and comes back instead.
 * The actual stop speed can be up to this + ACCEL_STEPS_S2/1000 (one ramp step). */
#define SPEED_STOP_MAX_STEPS_S  (1L * STEPS_PER_MM)
/* TBD: acceleration, steps/s^2. Spec §4.4: 0 -> 8 mm/s in ~100 ms. */
#define ACCEL_STEPS_S2          (80L * STEPS_PER_MM)

/* ---------------- Motor current (spec §4.4, TMC p.47, 86-88) ---------------- */
/* Module R_IREF = 12 kOhm, CURRENT_RANGE 0 -> IFS = 11.75/12 = 0.979 A peak (TMC p.47).
 * I = IFS * GLOBALSCALER/256 * (CS+1)/32  (factors from TMC p.46, 87; combined formula derived).
 * GLOBALSCALER 128 -> 0.4895 A scale (TMC: >128 recommended, 1..31 not allowed). */
#define TMC_GLOBALSCALER        128
#define TMC_IRUN                19      /* 20/32 * 0.4895 = 0.306 A peak (spec: ~0.30 A, above V/R) */
#define TMC_IHOLD               9       /* 10/32 * 0.4895 = 0.153 A peak (spec: ~50 % IRUN) */
#define TMC_IRUN_HOME           11      /* 12/32 * 0.4895 = 0.184 A peak (spec: 50-70 % IRUN) */
#define TMC_IHOLDDELAY          1       /* TMC reset value */
#define TMC_IRUNDELAY           4       /* TMC reset value */
#define TMC_TPOWERDOWN          10      /* TMC reset value, ~0.21 s at 12.5 MHz */

/* SpreadCycle chopper (spec §4.4). TBD: tune on bench.
 * TOFF 5 / TBL 2 from TMC p.71 quick start; HEND field 6 + HSTRT field 0 =
 * effective hysteresis 4 (TMC p.45 example). TPFD 4 = TMC reset value. */
#define TMC_TOFF                5
#define TMC_HSTRT               0
#define TMC_HEND                6
#define TMC_TBL                 2
#define TMC_TPFD                4

/* ---------------- StallGuard2 (spec §4.7) ---------------- */
/* TBD: 1 = stop/re-home on DIAG0 stall during normal moves. */
#define STALL_DETECT_ENABLE     1
/* TBD: COOLCONF.sgt, signed -64..63, lower = more sensitive (TMC p.113). */
#define TMC_SGT                 0
/* TBD: StallGuard is only active above this speed (TMC: unreliable at low speed, p.52).
 * TCOOLTHRS = fCLK / (steps/s * 256/MICROSTEPS)  (TSTEP definition TMC p.89; derived). */
#define STALL_MIN_SPEED_STEPS_S (3L * STEPS_PER_MM)
#define TMC_FCLK_HZ             12500000UL      /* internal osc typ (TMC p.12) */
#define TMC_TCOOLTHRS           (TMC_FCLK_HZ / ((unsigned long)STALL_MIN_SPEED_STEPS_S * (256 / MICROSTEPS)))
/* 1 = homing also ends on a stall. Homing speed is below STALL_MIN_SPEED, so in
 * practice homing is count-based until this is tuned. */
#define HOME_USE_STALL          1
/* TBD: DIAG0 ignored during homing until this much travel (4 full steps). */
#define HOME_DIAG_MIN_STEPS     (4 * MICROSTEPS)
/* TBD: 1 = homing FAILS if no stall is seen within stroke + margin (motor not
 * turning: open coil, disconnected motor). Needs StallGuard working at homing
 * speed and current (spec §6.6): requires SPEED_HOME >= STALL_MIN_SPEED. */
#define HOME_REQUIRE_STALL      0

#define STALL_COUNT_LIMIT       3       /* spec §4.7: >= 3 stalls ... */
#define STALL_WINDOW_MS         10000UL /* ... within ~10 s */
#define STABLE_MS               10000UL /* user decision: 10 s without stall */

/* ---------------- Open load (spec §4.7) ---------------- */
/* VERIFY: ola/olb trip when the coil current does not reach the target (TMC p.39, 67).
 * IRUN is set above V/R on purpose (spec §4.4), so the flags are expected to fire
 * in normal moves. User decision: off until bench test spec §6.7 shows it is usable.
 * When on: a confirmed open load latches READY low + driver off until power cycle. */
#define OPEN_LOAD_DETECT        0
#define OPEN_LOAD_PERSIST       3       /* consecutive 10 ms reads */

/* ---------------- Opportunistic re-home (spec §4.6) ---------------- */
/* TBD: overdrive into the stop, spec: 0.2-0.5 mm. */
#define REHOME_OVERDRIVE_STEPS  ((3L * STEPS_PER_MM) / 10)
/* TBD: at most once per N ms. */
#define REHOME_MIN_INTERVAL_MS  30000UL

/* ---------------- Supply (spec §3.3, §4.8) ---------------- */
/* AIN = VBAT * 4.3/104.3 (spec §3.3). ADC_AIN LSB = 305.2 uV (TMC p.96).
 * VBAT[mV] = ADC * 0.3052 * 104.3 / 4.3 = ADC * 7.4028 (derived). */
#define VBAT_MV_NUM             74028UL
#define VBAT_MV_DEN             10000UL
#define SS14_DROP_MV            350     /* spec §3.3 */
#define UBATT_RESET_MV          7000
#define UBATT_LOW_MV            8000
#define UBATT_OK_MV             9000
#define UBATT_FAST_UP_MV        12100   /* > 12 V with ~0.2 V hysteresis */
#define UBATT_FAST_DOWN_MV      11900
#define UBATT_DEBOUNCE_SAMPLES  3       /* user decision: 3 x 10 ms */

/* ---------------- PWM input (spec §2, §4.2) ---------------- */
/* 8 MHz TCB clock: 133 Hz -> 60150 ticks, 147 Hz -> 54422 ticks (spec §4.2). */
#define PWM_PERIOD_MIN          54422U
#define PWM_PERIOD_MAX          60150U
/* VERIFY: FRQPW behaviour when CNT reaches 0xFFFF is not documented (AT p.233, 238).
 * One capture completes every 2 periods (AT p.229), so a valid pair of captures is
 * <= 2 * 7.52 ms apart. A longer gap rejects a capture whose period may have wrapped. */
#define PWM_CAPTURE_GAP_MAX_MS  17
#define PWM_TIMEOUT_MS          20      /* spec §4.2: no capture > ~20 ms */
#define PWM_FREQ_BAD_LIMIT      2       /* "consecutive periods" */
#define DUTY_HYST               20      /* 0.20 % in 0.01 % units */

/* ---------------- Fault timing (spec §2.3, §4.9) ---------------- */
#define FAULT_DELAY_MS          500UL
#define SHORT_RETRY_MS          50UL    /* first retry after a short (spec §2.3) */
#define SHORT_RETRY_MAX_MS      1000UL  /* user decision: back-off doubles up to this */
#define INIT_RETRY_MS           1000UL  /* retry after failed TMC config */

#endif

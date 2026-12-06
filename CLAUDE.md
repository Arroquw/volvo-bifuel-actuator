# CLAUDE.md

Firmware for an ATtiny1614 that replaces the electronics of an LPG distributor stepper actuator (8623R007), driving a TMC2240 over SPI.

## Sources (read all before writing code)
- `LPG_ACTUATOR_SPEC.md`: required behaviour, pin map, firmware design. Authoritative for *what* the firmware does.
- `sch/SCH_Schematic1_1-P1_2026-12-06.svg` / `.png` / `sch/SCH_Schematic1_2026-12-06.pdf`: hardware as built (EasyEDA exports). Read the notes in spec §3.0 and `docs/schematic_notes.md`. `sch/schematic.png` is an older render.
- `docs/stepper_motor_datasheet.pdf`: original actuator behaviour.
- `docs/russian-koltec-manual.pdf`: LPG system context.
- `docs/BIGTREETECH TMC2240 v1.0 User Manual.pdf`: TMC2240 user manual.
- `docs/tmc2240_datasheet.pdf`: TMC2240 datasheet.
- `docs/ATtiny1614-16-17-DataSheet-DS40002204A.pdf`: authoritative for registers, bit fields and timing.
- If any are not in `docs/`, ask for them; do not work from memory.
- Leave the `.ino` files in `src/` alone, context for those files: `engine_pwm_emulation.ino`: This one can be used to simulate the PWM signal coming from the ECM. The others are old files based on an arduino nano project aimed to do the same for a `TMC2209`, but are now deprecated.

## Workflow
1. In parallel, start: `datasheet-extractor` on the TMC2240 datasheet → `docs/tmc2240_notes.md`; `datasheet-extractor` on the ATtiny1614 datasheet → `docs/attiny1614_notes.md`; one general agent to check Rust support for the ATtiny1614 (yes/no with evidence).
2. Write the firmware yourself from the spec and the notes files. Do not hand implementation to subagents.
3. Before reporting done: run `spec-reviewer`, fix every `BUG` and `GAP`, then run it once more.

## Language
- Use Rust if a working toolchain + PAC for the ATtiny1614 (AVRxt / tinyAVR 1-series) exists. Check this first and report what you found.
- If Rust support is missing or immature, use C (avr-gcc + avr-libc). Do not build custom target or PAC infrastructure to force Rust.

## How to write code
- Follow the spec exactly. If the spec is unclear, contradicts a datasheet, or seems wrong, stop and ask. Do not improvise behaviour.
- Never guess register addresses, bit positions, ADC scaling or timing. Take them from the notes files, or the datasheets if the notes say NOT FOUND. Spec items marked **VERIFY** must be resolved against a datasheet; if that's not possible, leave a named constant with `// VERIFY:` and list it in your summary.
- Spec items marked **TBD** (steps/mm, stroke, home direction, offsets, StallGuard thresholds) go in one config file as named constants with `// TBD:` comments.
- Minimal, flat code: few files, plain functions, direct register access. No HAL layers, traits/classes, generics, or abstractions "for later".
- Safe defaults at reset: driver disabled (EN high) and READY low until the TMC2240 is configured and Ubatt > 9 V is confirmed. From then READY is high, including during the power-up / brown-out homing, and goes low only on fault conditions (spec §4.5, §4.9; user decision 2026-12-06).
- No dynamic memory, no floating point.

## Do not
- Do not run or add formatters or linters (rustfmt, cargo fmt, clippy, clang-format, clang-tidy). Do not reformat existing code or add lint configs.
- Do not modify the spec or the source documents in `docs/`. The `*_notes.md` files are the only exception, and only the extractor / schematic reader writes them.
- Do not run upload/flash commands. Building is fine and expected.

## When done
- The project must compile. Give the build commands
- The ATTINY is updated using UPDI, a CH342 based USB TTL has been ordered to flash it and separate test ATTINY chips as well, but they have not arrived yet so do not bother with flashing yet. A CH340a is available if needed, but no ATTINY chip yet.
- Summarise every assumption, every open `VERIFY`/`TBD` item, and any deviation from the spec.

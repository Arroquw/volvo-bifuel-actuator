# Build: make            (override the toolchain with AVR_BIN=/path/to/bin/)
# Outputs: actuator.elf, actuator.hex (flash), actuator_fuses.hex (fuse section)
# Flashing is intentionally not provided here (no hardware yet).

AVR_BIN ?= $(HOME)/.arduino15/packages/arduino/tools/avr-gcc/7.3.0-atmel3.6.1-arduino7/bin/
CC      = $(AVR_BIN)avr-gcc
OBJCOPY = $(AVR_BIN)avr-objcopy
SIZE    = $(AVR_BIN)avr-size

MCU    = attiny1614
CFLAGS = -mmcu=$(MCU) -std=gnu11 -Os -Wall -Wextra -ffunction-sections -fdata-sections
LDFLAGS = -mmcu=$(MCU) -Wl,--gc-sections

all: actuator.hex actuator_fuses.hex size

actuator.elf: main.c config.h
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ main.c

actuator.hex: actuator.elf
	$(OBJCOPY) -O ihex -R .eeprom -R .fuse -R .lock -R .signature $< $@

actuator_fuses.hex: actuator.elf
	$(OBJCOPY) -O ihex -j .fuse --change-section-lma .fuse=0 $< $@

size: actuator.elf
	$(SIZE) $<

clean:
	rm -f actuator.elf actuator.hex actuator_fuses.hex

.PHONY: all size clean

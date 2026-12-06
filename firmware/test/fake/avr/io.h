/* Host-side fake of <avr/io.h> for the firmware test harness (test/sim.c).
 * Only what main.c uses. Every register block is reached through a sim_*()
 * function so the harness can emulate OUTSET/OUTCLR, SPI transfers and CS edges.
 * Constant values copied from avr-libc iotn1614.h. */
#ifndef FAKE_AVR_IO_H
#define FAKE_AVR_IO_H
#include <stdint.h>

typedef struct { uint8_t DIR, DIRSET, DIRCLR, OUT, OUTSET, OUTCLR, IN, INTFLAGS,
                 PIN0CTRL, PIN1CTRL, PIN2CTRL, PIN3CTRL, PIN4CTRL, PIN5CTRL, PIN6CTRL, PIN7CTRL; } PORT_t;
typedef struct { uint8_t DIR, OUT, IN, INTFLAGS; } VPORT_t;
typedef struct { uint8_t MCLKCTRLA, MCLKCTRLB; } CLKCTRL_t;
typedef struct { uint8_t CTRLA, CTRLB, EVCTRL, INTCTRL, INTFLAGS, STATUS; uint16_t CNT, CCMP; } TCB_t;
typedef struct { uint8_t CTRLA, CTRLB, INTCTRL, INTFLAGS; uint16_t CNT, PER, PERBUF; } TCA_SINGLE_t;
typedef struct { TCA_SINGLE_t SINGLE; } TCA_t;
typedef struct { uint8_t CTRLA, CTRLB, INTFLAGS; uint16_t DATA; } SPI_t;  /* DATA 16 bit: sentinel */
typedef struct { uint8_t ASYNCCH1, ASYNCUSER0; } EVSYS_t;
typedef struct { uint8_t CTRLA, STATUS; } WDT_t;

PORT_t  *sim_porta(void);
PORT_t  *sim_portb(void);
VPORT_t *sim_vporta(void);
VPORT_t *sim_vportb(void);
SPI_t   *sim_spi(void);
extern CLKCTRL_t sim_clkctrl;
extern TCB_t sim_tcb0, sim_tcb1;
extern TCA_t sim_tca0;
extern EVSYS_t sim_evsys;
extern WDT_t sim_wdt;

#define PORTA   (*sim_porta())
#define PORTB   (*sim_portb())
#define VPORTA  (*sim_vporta())
#define VPORTB  (*sim_vportb())
#define SPI0    (*sim_spi())
#define CLKCTRL sim_clkctrl
#define TCB0    sim_tcb0
#define TCB1    sim_tcb1
#define TCA0    sim_tca0
#define EVSYS   sim_evsys
#define WDT     sim_wdt

#define _PROTECTED_WRITE(reg, value) ((reg) = (value))

#define FUSES static const struct { uint8_t WDTCFG, BODCFG, OSCCFG, reserved_1[1], TCD0CFG, \
    SYSCFG0, SYSCFG1, APPEND, BOOTEND; } sim_fuses __attribute__((unused))

/* Interrupt vectors become plain functions called by the harness. */
#define TCB0_INT_vect   sim_isr_tcb0
#define TCB1_INT_vect   sim_isr_tcb1
#define TCA0_OVF_vect   sim_isr_tca0_ovf
#define PORTB_PORT_vect sim_isr_portb

#define PIN0_bm 0x01
#define PIN1_bm 0x02
#define PIN2_bm 0x04
#define PIN3_bm 0x08
#define PIN4_bm 0x10
#define PIN5_bm 0x20
#define PIN6_bm 0x40
#define PIN7_bm 0x80

#define CLKCTRL_PEN_bm                0x01
#define PORT_ISC_INTDISABLE_gc        0x00
#define PORT_ISC_FALLING_gc           0x03
#define PORT_PULLUPEN_bm              0x08
#define TCB_ENABLE_bm                 0x01
#define TCB_CLKSEL_CLKDIV1_gc         0x00
#define TCB_CNTMODE_INT_gc            0x00
#define TCB_CNTMODE_FRQPW_gc          0x05
#define TCB_CAPT_bm                   0x01
#define TCB_EDGE_bm                   0x10
#define TCB_CAPTEI_bm                 0x01
#define EVSYS_ASYNCCH1_PORTB_PIN0_gc  0x0A
#define EVSYS_ASYNCUSER0_ASYNCCH1_gc  0x04
#define TCA_SINGLE_ENABLE_bm          0x01
#define TCA_SINGLE_CLKSEL_DIV8_gc     (0x03 << 1)
#define TCA_SINGLE_WGMODE_NORMAL_gc   0x00
#define TCA_SINGLE_OVF_bm             0x01
#define SPI_ENABLE_bm                 0x01
#define SPI_PRESC_DIV4_gc             0x00
#define SPI_CLK2X_bm                  0x10
#define SPI_MASTER_bm                 0x20
#define SPI_MODE_3_gc                 0x03
#define SPI_SSD_bm                    0x04
#define SPI_IF_bm                     0x80
#define WDT_SYNCBUSY_bm               0x01
#define WDT_PERIOD_256CLK_gc          0x06

#endif

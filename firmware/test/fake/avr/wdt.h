#ifndef FAKE_AVR_WDT_H
#define FAKE_AVR_WDT_H
/* The firmware kicks the watchdog once per completed 1 ms pass: the harness
 * uses that call to advance simulated time by 1 ms. */
void sim_wdt_reset(void);
#define wdt_reset() sim_wdt_reset()
#endif

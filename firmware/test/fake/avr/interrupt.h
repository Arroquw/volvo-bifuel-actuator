#ifndef FAKE_AVR_INTERRUPT_H
#define FAKE_AVR_INTERRUPT_H
#define ISR(vect) void vect(void); void vect(void)
#define sei() ((void)0)
#define cli() ((void)0)
#endif

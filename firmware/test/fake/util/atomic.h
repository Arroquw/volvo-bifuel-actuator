#ifndef FAKE_UTIL_ATOMIC_H
#define FAKE_UTIL_ATOMIC_H
/* Single-threaded host: no masking needed. sim_atomic() also detects the
 * firmware spinning on millis() before the first pass and advances time. */
int sim_atomic(void);
#define ATOMIC_RESTORESTATE 0
#define ATOMIC_BLOCK(type) for (int sim_once_ = (sim_atomic(), 1); sim_once_; sim_once_ = 0)
#endif

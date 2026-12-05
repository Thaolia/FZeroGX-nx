/* CPU and GPU clocks (clkrst, firmware 8.0+). The system runs an application at its handheld or
 * docked profile (CPU 1020 MHz, GPU 307 MHz handheld, 768 MHz docked); the game needs more than
 * that for 60 FPS. The rates are logged at start whatever the option, and raised to the highest
 * ones Nintendo's own profiles use (CPU 1785 MHz, GPU 768 MHz) when asked. */
#ifndef FZGX_NX_CLOCK_H
#define FZGX_NX_CLOCK_H

/* Opens clkrst, logs the current and possible rates, raises the clocks when boost is non-zero. */
void fzgx_clock_start(int boost);
/* Logs the rates (one line) and sets them again if the system changed them (dock change, sleep). */
void fzgx_clock_poll(void);
/* Puts the clocks back as they were and closes clkrst. */
void fzgx_clock_stop(void);

#endif

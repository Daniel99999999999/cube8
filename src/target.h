#ifndef CUBE_TARGET_H
#define CUBE_TARGET_H

#include <avr/io.h>

#define CUBE_ATMEGA32A   1
#define CUBE_ATMEGA1284P 2
#define CUBE_ATMEGA644PA 3

/* PlatformIO passes the same selection as a -D flag and as -mmcu. */
#ifndef CUBE_MCU
#define CUBE_MCU CUBE_ATMEGA32A
#endif

#if CUBE_MCU == CUBE_ATMEGA32A && defined(__AVR_ATmega32A__)
#define CUBE_CLASSIC 1
#elif (CUBE_MCU == CUBE_ATMEGA1284P && defined(__AVR_ATmega1284P__)) || \
      (CUBE_MCU == CUBE_ATMEGA644PA && defined(__AVR_ATmega644PA__))
#define CUBE_CLASSIC 0
#else
#error "Unsupported target or CUBE_MCU does not match -mmcu"
#endif

#if F_CPU != 14745600L
#error "Recalculate scan and tick timing for this oscillator"
#endif

#if CUBE_CLASSIC
#define HAL_JTAG_REG MCUCSR
#define HAL_SLEEP_REG MCUCR
#define HAL_IRQ1     TIMSK
#define HAL_FLAGS1   TIFR
#define HAL_TICK_VECT TIMER2_COMP_vect
#else
#define HAL_JTAG_REG MCUCR
#define HAL_SLEEP_REG SMCR
#define HAL_IRQ1     TIMSK1
#define HAL_FLAGS1   TIFR1
#define HAL_TICK_VECT TIMER2_COMPA_vect
#endif

/* Difference between the two ISR entry-to-OE paths in avr-gcc 7.3 -Os.
   The ATmega1284P additionally saves RAMPZ in COMPA. Check with tests/timing.py. */
#if CUBE_MCU == CUBE_ATMEGA1284P
#define HAL_GATE_DELAY 17
#else
#define HAL_GATE_DELAY 14
#endif

#endif

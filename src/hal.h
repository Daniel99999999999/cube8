#ifndef CUBE_HAL_H
#define CUBE_HAL_H

#include "frame.h"

enum { BUTTON_MAIN = 1, BUTTON_AUX = 2 };
enum { STATUS_RED = 4, STATUS_GREEN = 8, STATUS_PROGRAM = 16 };

void hal_init(void);
uint16_t hal_wait_tick(void);
uint8_t hal_buttons(void);
uint8_t hal_command(void);
void hal_status(uint8_t mask);

/* One producer, at most one outstanding frame. show() transfers ownership. */
Frame *hal_acquire(void);
void hal_show(uint8_t brightness);

#endif

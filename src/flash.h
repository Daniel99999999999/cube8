#ifndef CUBE_FLASH_H
#define CUBE_FLASH_H

#ifdef __AVR__
#include <avr/pgmspace.h>
#define FLASH PROGMEM
#define READ_BYTE(address) pgm_read_byte(address)
#else
#define FLASH
#define READ_BYTE(address) (*(address))
#endif

#endif

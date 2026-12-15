#ifndef CUBE_SCAN_H
#define CUBE_SCAN_H

#include <stddef.h>
#include "frame.h"

/* Timer1 CTC at F_CPU. Each slot contains a fixed blank and one weighted pulse. */
#define SCAN_BLANK 256
#if CUBE_PLANES == 4
#define SCAN_UNIT 423
#else
#define SCAN_UNIT 7117
#endif
#define SCAN_SLOTS (8 * CUBE_PLANES)

typedef struct {
    Frame frame;
    uint16_t enable_at[CUBE_PLANES];
    uint8_t enabled;
} Page;

typedef struct {
    Page page[2];
    volatile uint8_t front;
    volatile uint8_t pending;
    uint8_t slot;  /* accessed only by the Timer1 compare A handler */
} Display;

static inline uint16_t scan_top(uint8_t plane)
{
    return (uint16_t)(SCAN_BLANK + (SCAN_UNIT << plane) - 1);
}

/* Single producer. Between acquisition and publication no swap is possible. */
static inline Page *scan_acquire(Display *d)
{
    if (d->pending) return NULL;
    return &d->page[d->front ^ 1];
}

static inline const Page *scan_next(Display *d, uint8_t slot)
{
    if (slot == 0 && d->pending) {
        d->front ^= 1;
        d->pending = 0;
    }
    d->slot = (uint8_t)((slot + 1) & (SCAN_SLOTS - 1));
    return d->front ? &d->page[1] : &d->page[0];
}

void scan_prepare(Page *page, uint8_t percent);

#endif

#include "scan.h"

void scan_prepare(Page *page, uint8_t percent)
{
    page->enabled = percent != 0;
    if (percent > 100) percent = 100;
#if CUBE_PLANES == 4
    /* Keep the shortest pulse >= 106 clocks. Compress the levels only in
       the bottom quarter of the range, before publication, never in the ISR. */
    if (percent && percent < 25) {
        frame_scale(&page->frame, (uint8_t)(percent * 4));
        percent = 25;
    }
#endif
    if (!percent) percent = 100; /* off is enforced by the output gate */
    const uint16_t unit = (uint16_t)((SCAN_UNIT * (uint32_t)percent + 50) / 100);
    for (uint8_t p = 0; p < CUBE_PLANES; ++p) {
        page->enable_at[p] = (uint16_t)(scan_top(p) - (unit << p));
    }
}

#include "effects.h"
#include "flash.h"

uint8_t diagnostic_period(uint8_t test)
{
    static const uint8_t ticks[TEST_COUNT] FLASH = {50,50,5,12,50,40,40,50,8,65};
    return test < TEST_COUNT ? READ_BYTE(&ticks[test]) : 50;
}

void diagnostic_render(Frame *f, uint8_t test, uint16_t step)
{
    frame_clear(f);
    const int x = step & 7;
    const int y = (step >> 3) & 7;
    const int z = (step >> 6) & 7;
    switch (test) {
    case TEST_ON: frame_fill(f, 15); break;
    case TEST_VOXEL: frame_set(f, x, y, z, 15); break;
    case TEST_COLUMN:
        for (int i = 0; i < 8; ++i) frame_set(f, x, y, i, 15);
        break;
    case TEST_LAYER: frame_plane(f, AXIS_Z, x, 15); break;
    case TEST_LATCH: frame_plane(f, AXIS_Y, x, 15); break;
    case TEST_LEVEL: frame_fill(f, step & 15); break;
    case TEST_GRADIENT:
        for (int i = 0; i < 16; ++i)
            for (int j = 0; j < 8; ++j)
                frame_set(f, i & 7, j, 3 + i / 8, (uint8_t)i);
        break;
    case TEST_GHOST:
        frame_set(f, (step & 1) ? 7 : 0, (step & 1) ? 7 : 0, x, 15);
        break;
    case TEST_AXES:
        frame_line(f, (Point){0,0,0}, (Point){7,0,0}, 15);
        frame_line(f, (Point){0,0,0}, (Point){0,5,0}, 10);
        frame_line(f, (Point){0,0,0}, (Point){0,0,3}, 5);
        break;
    default: break;
    }
}

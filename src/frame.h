#ifndef CUBE_FRAME_H
#define CUBE_FRAME_H

#include <stdbool.h>
#include <stdint.h>

#ifndef CUBE_PLANES
#define CUBE_PLANES 4
#endif
#if CUBE_PLANES != 1 && CUBE_PLANES != 4
#error "Use 1 plane for mono or 4 for BAM"
#endif

typedef struct {
    uint8_t bits[CUBE_PLANES][8][8]; /* [weight index][z][y], x = bit */
} Frame;

_Static_assert(sizeof(Frame) == 64 * CUBE_PLANES, "Unexpected frame padding");

typedef enum { AXIS_X, AXIS_Y, AXIS_Z } Axis;
typedef struct { int8_t x, y, z; } Point;

void frame_fill(Frame *f, uint8_t level);
void frame_set(Frame *f, int x, int y, int z, uint8_t level);
uint8_t frame_get(const Frame *f, int x, int y, int z);
void frame_toggle(Frame *f, int x, int y, int z);
void frame_line(Frame *f, Point a, Point b, uint8_t level);
void frame_plane(Frame *f, Axis axis, int pos, uint8_t level);
void frame_box(Frame *f, Point a, Point b, uint8_t level);
void frame_sphere(Frame *f, Point center, uint8_t radius, uint8_t level);
void frame_shift(Frame *f, Axis axis, int direction);
void frame_mirror(Frame *f, Axis axis);
void frame_rotate(Frame *f, Axis axis);
void frame_fade(Frame *f, uint8_t amount);
void frame_scale(Frame *f, uint8_t percent);

static inline void frame_clear(Frame *f)
{
    frame_fill(f, 0);
}

static inline void frame_clear_voxel(Frame *f, int x, int y, int z)
{
    frame_set(f, x, y, z, 0);
}

#endif

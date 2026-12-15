#include "frame.h"
#include <stdlib.h>
#include <string.h>

static bool valid(int x, int y, int z)
{
    return (unsigned)x < 8 && (unsigned)y < 8 && (unsigned)z < 8;
}

static uint8_t encode(uint8_t level)
{
#if CUBE_PLANES == 1
    return level != 0;
#else
    return level > 15 ? 15 : level;
#endif
}

void frame_fill(Frame *f, uint8_t level)
{
    level = encode(level);
    for (uint8_t p = 0; p < CUBE_PLANES; ++p) {
        memset(f->bits[p], (level & (1 << p)) ? 0xff : 0, sizeof f->bits[p]);
    }
}

void frame_set(Frame *f, int x, int y, int z, uint8_t level)
{
    if (!valid(x, y, z)) return;
    const uint8_t mask = (uint8_t)(1 << x);
    level = encode(level);
    for (uint8_t p = 0; p < CUBE_PLANES; ++p) {
        uint8_t *row = &f->bits[p][z][y];
        if (level & (1 << p)) *row |= mask;
        else *row &= (uint8_t)~mask;
    }
}

uint8_t frame_get(const Frame *f, int x, int y, int z)
{
    if (!valid(x, y, z)) return 0;
    const uint8_t mask = (uint8_t)(1 << x);
    uint8_t level = 0;
    for (uint8_t p = 0; p < CUBE_PLANES; ++p) {
        if (f->bits[p][z][y] & mask) level |= (uint8_t)(1 << p);
    }
    return CUBE_PLANES == 1 && level ? 15 : level;
}

void frame_toggle(Frame *f, int x, int y, int z)
{
    frame_set(f, x, y, z, frame_get(f, x, y, z) ? 0 : 15);
}

static void plot(Frame *f, Point a, uint8_t level)
{
    frame_set(f, a.x, a.y, a.z, level);
}

void frame_line(Frame *f, Point a, Point b, uint8_t level)
{
    if (!valid(a.x, a.y, a.z) || !valid(b.x, b.y, b.z)) return;
    int n = abs(b.x - a.x);
    if (abs(b.y - a.y) > n) n = abs(b.y - a.y);
    if (abs(b.z - a.z) > n) n = abs(b.z - a.z);
    plot(f, a, level);
    /* Interpolate along the longest axis. A single point skips the division. */
    for (int i = 1; i <= n; ++i) {
        frame_set(f, (a.x * (n - i) + b.x * i + n / 2) / n,
                     (a.y * (n - i) + b.y * i + n / 2) / n,
                     (a.z * (n - i) + b.z * i + n / 2) / n, level);
    }
}

/* Right-handed local basis. The last coordinate lies on the selected axis. */
static Point position(Axis axis, int8_t u, int8_t v, int8_t w)
{
    if (axis == AXIS_X) return (Point){w, u, v};
    if (axis == AXIS_Y) return (Point){v, w, u};
    return (Point){u, v, w};
}

void frame_plane(Frame *f, Axis axis, int pos, uint8_t level)
{
    if ((unsigned)axis > AXIS_Z || (unsigned)pos >= 8) return;
    for (int8_t u = 0; u < 8; ++u)
        for (int8_t v = 0; v < 8; ++v)
            plot(f, position(axis, u, v, (int8_t)pos), level);
}

void frame_box(Frame *f, Point a, Point b, uint8_t level)
{
    if (!valid(a.x, a.y, a.z) || !valid(b.x, b.y, b.z)) return;
    for (uint8_t i = 0; i < 4; ++i) {
        const Point u = (i & 1) ? a : b;
        const Point v = (i & 2) ? a : b;
        frame_line(f, (Point){a.x,u.y,v.z}, (Point){b.x,u.y,v.z}, level);
        frame_line(f, (Point){u.x,a.y,v.z}, (Point){u.x,b.y,v.z}, level);
        frame_line(f, (Point){u.x,v.y,a.z}, (Point){u.x,v.y,b.z}, level);
    }
}

void frame_sphere(Frame *f, Point center, uint8_t radius, uint8_t level)
{
    if (!valid(center.x, center.y, center.z) || radius > 7) return;
    for (int z = 0; z < 8; ++z)
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x) {
                const int dx = x - center.x, dy = y - center.y, dz = z - center.z;
                const int d2 = dx*dx + dy*dy + dz*dz;
                if (abs(d2 - radius*radius) <= radius) frame_set(f, x, y, z, level);
            }
}

static uint8_t sample(const Frame *f, Point a)
{
    return frame_get(f, a.x, a.y, a.z);
}

void frame_shift(Frame *f, Axis axis, int direction)
{
    if ((unsigned)axis > AXIS_Z || (direction != 1 && direction != -1)) return;
    for (int8_t i = 0; i < 8; ++i) {
        const int8_t w = direction > 0 ? (int8_t)(7 - i) : i;
        for (int8_t u = 0; u < 8; ++u)
            for (int8_t v = 0; v < 8; ++v) {
                const Point src = position(axis, u, v, (int8_t)(w - direction));
                plot(f, position(axis, u, v, w), sample(f, src));
            }
    }
}

static void exchange(Frame *f, Point a, Point b)
{
    const uint8_t value = sample(f, a);
    plot(f, a, sample(f, b));
    plot(f, b, value);
}

void frame_mirror(Frame *f, Axis axis)
{
    if ((unsigned)axis > AXIS_Z) return;
    for (int8_t w = 0; w < 4; ++w)
        for (int8_t u = 0; u < 8; ++u)
            for (int8_t v = 0; v < 8; ++v)
                exchange(f, position(axis, u, v, w), position(axis, u, v, (int8_t)(7-w)));
}

void frame_rotate(Frame *f, Axis axis)
{
    if ((unsigned)axis > AXIS_Z) return;
    for (int8_t w = 0; w < 8; ++w)
        for (int8_t u = 0; u < 4; ++u)
            for (int8_t v = 0; v < 4; ++v) {
                const Point a = position(axis, u, v, w);
                const int8_t opposite_u = (int8_t)(7-u), opposite_v = (int8_t)(7-v);
                exchange(f, a, position(axis, opposite_v, u, w));
                exchange(f, a, position(axis, opposite_u, opposite_v, w));
                exchange(f, a, position(axis, v, opposite_u, w));
            }
}

static void remap(Frame *f, const uint8_t map[16])
{
    for (int z = 0; z < 8; ++z)
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                frame_set(f, x, y, z, map[frame_get(f, x, y, z)]);
}

void frame_fade(Frame *f, uint8_t amount)
{
    uint8_t map[16];
    for (uint8_t i = 0; i < 16; ++i) map[i] = i > amount ? (uint8_t)(i - amount) : 0;
    remap(f, map);
}

void frame_scale(Frame *f, uint8_t percent)
{
    if (percent >= 100) return;
    if (!percent) {
        frame_clear(f);
        return;
    }
    uint8_t map[16];
    for (uint8_t i = 0; i < 16; ++i) map[i] = (uint8_t)((i * percent + 50) / 100);
    remap(f, map);
}

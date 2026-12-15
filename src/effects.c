/* New, frame-at-a-time implementations of geometric effects. The original
 * cube8 sequence by Christian Moen and Ståle Kristoffersen (2011) is in
 * legacy/cube8, including its CC BY-NC-SA 3.0 notice. See docs/ANALIZA.md. */
#include "effects.h"
#include "flash.h"
#include <stdlib.h>
#include <string.h>

/* Update interval in 10 ms ticks and duration in seconds. */
typedef struct { uint8_t period, seconds; } Timing;
static const Timing timing[EFFECT_COUNT] FLASH = {
    [RAIN] = {8,12}, [SPARKS] = {5,9}, [PLANES] = {7,10}, [BOX] = {10,9},
    [SPIRAL] = {5,9}, [HELIX] = {5,10}, [WAVE] = {6,10}, [RIPPLE] = {6,10},
    [BALL] = {12,9}, [FIREWORKS] = {7,13}, [SNAKE] = {6,12}, [COMET] = {5,10},
    [ATOM] = {5,10}, [BURST] = {7,9}, [LIFE] = {22,15}, [TEXT] = {9,11},
    [SPIN] = {7,10}, [STARS] = {6,9}, [SWARM] = {12,10}, [WALKER] = {12,10},
    [TRANSFER] = {5,10}, [FILLER] = {3,12}, [HEIGHTS] = {9,10}, [WORM] = {7,10},
    [BLINK] = {8,6}, [STAIRS] = {8,9}, [SUSPEND] = {9,12}, [LOADBAR] = {9,9},
    [FLY] = {11,12}, [CASCADE] = {5,12}, [BOUNCE] = {7,9}, [SYMBOL] = {9,10},
    [ORBIT] = {6,10}, [CORNER] = {7,11}
};

uint8_t effect_period(uint8_t effect)
{
    return effect < EFFECT_COUNT ? READ_BYTE(&timing[effect].period) : 1;
}

uint8_t effect_seconds(uint8_t effect)
{
    return effect < EFFECT_COUNT ? READ_BYTE(&timing[effect].seconds) : 1;
}

static uint16_t random_word(Animation *a)
{
    uint16_t v = a->seed;
    if (v == 0) v = 0x9e37;
    v ^= (uint16_t)(v << 7);
    v ^= v >> 9;
    v ^= (uint16_t)(v << 8);
    a->seed = v;
    return v;
}

static int8_t wave(uint16_t phase)
{
    static const uint8_t sine[32] FLASH = {
        4,4,5,5,6,6,7,7,7,7,7,6,6,5,5,4,
        3,3,2,2,1,1,0,0,0,0,0,1,1,2,2,3
    };
    return (int8_t)READ_BYTE(&sine[phase & 31]);
}

static int8_t bounce(uint16_t step)
{
    const int8_t n = (int8_t)(step % 14);
    return n <= 7 ? n : (int8_t)(14 - n);
}

static void dot(Frame *f, uint16_t id, uint8_t level)
{
    frame_set(f, id & 7, (id >> 3) & 7, (id >> 6) & 7, level);
}

static void droplets(Frame *f, uint16_t step)
{
    /* Twelve staggered drops with a dim tail. No previous frame is needed. */
    for (uint8_t i = 0; i < 12; ++i) {
        const uint16_t time = (uint16_t)(step + (uint16_t)(5*i));
        const uint16_t id = (uint16_t)((uint16_t)(i*41) + (time / 11)*23);
        const int x = id & 7, y = (id >> 3) & 7;
        const int z = 7 - (int)(time % 11);
        frame_set(f, x, y, z, 15);
        frame_set(f, x, y, z+1, 6);
        frame_set(f, x, y, z+2, 2);
    }
}

static void braid(Frame *f, uint16_t step, bool pair)
{
    for (int8_t z = 0; z < 8; ++z) {
        const uint16_t phase = (uint16_t)(step + (uint16_t)(4*z));
        const int8_t x = wave(phase), y = wave(phase + 8);
        const int8_t far_x = (int8_t)(7-x), far_y = (int8_t)(7-y);
        frame_set(f, x, y, z, 15);
        if (pair) {
            frame_set(f, far_x, far_y, z, 11);
            if (!(z & 1)) {
                frame_line(f, (Point){x,y,z}, (Point){far_x,far_y,z}, 4);
                frame_set(f, x, y, z, 15);
                frame_set(f, far_x, far_y, z, 11);
            }
        }
    }
}

static void surface(Frame *f, uint16_t step, bool radial)
{
    static const uint8_t distance[4][4] FLASH = {
        {3,6,10,14}, {6,8,12,15}, {10,12,14,17}, {14,15,17,20}
    };
    for (int x = 0; x < 8; ++x)
        for (int y = 0; y < 8; ++y) {
            const int dx = x < 4 ? 3-x : x-4;
            const int dy = y < 4 ? 3-y : y-4;
            const int offset = radial ? READ_BYTE(&distance[dx][dy]) : x*3 + y;
            const int z = wave((uint16_t)(step - (uint16_t)offset));
            frame_set(f, x, y, z, 15);
            frame_set(f, x, y, z-1, 3);
        }
}

static void firework(Frame *f, uint16_t step, bool rocket)
{
    const uint8_t phase = (uint8_t)(step % 18);
    const int x = 2 + (int)((step / 18) & 3);
    const int y = 2 + (int)((step / 36) & 3);
    if (rocket && phase < 6) {
        frame_set(f, x, y, phase, 15);
        frame_set(f, x, y, phase-1, 5);
        return;
    }
    const int age = rocket ? phase - 6 : phase;
    const int radius = rocket ? (age + 1) / 2 : (age + 2) / 3;
    const int height = rocket ? 5 - age*age/24 : 3;
    const uint8_t level = (uint8_t)(15 - age*3/4);
    for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dz = -1; dz <= 1; ++dz)
                if (dx || dy || dz)
                    frame_set(f, x+dx*radius, y+dy*radius, height+dz*radius, level);
}

static void trail(Animation *a, Frame *f, uint16_t step, bool worm)
{
    Point *tail = a->state.tail;
    if (!step) {
        for (uint8_t i = 0; i < 12; ++i) tail[i] = (Point){3,3,3};
    }
    for (uint8_t i = 11; i > 0; --i) tail[i] = tail[i-1];
    if (worm) {
        tail[0] = (Point){wave(step), wave(step*3), 7};
        for (int8_t i = 0; i < 8; ++i) tail[i].z = (int8_t)(7-i);
    } else {
        const uint16_t r = random_word(a);
        int8_t *coord = r%3 == 0 ? &tail[0].x : r%3 == 1 ? &tail[0].y : &tail[0].z;
        const int delta = (*coord == 0 || (*coord < 7 && (r & 8))) ? 1 : -1;
        *coord = (int8_t)(*coord + delta);
    }
    for (int i = worm ? 7 : 11; i >= 0; --i)
        frame_set(f, tail[i].x, tail[i].y, tail[i].z, (uint8_t)(15-i));
}

static void life(Animation *a, Frame *f, uint16_t step)
{
    /* B3/S23 with 26 neighbours on a torus, including the negative edges. */
    uint8_t (*cells)[8] = a->state.life;
    bool changed = false;
    if (step) {
        for (int z = 0; z < 8; ++z)
            for (int y = 0; y < 8; ++y)
                for (int x = 0; x < 8; ++x) {
                    const bool alive = (cells[z][y] & (1 << x)) != 0;
                    uint8_t count = 0;
                    for (int dz = -1; dz <= 1; ++dz)
                        for (int dy = -1; dy <= 1; ++dy) {
                            const uint8_t row = cells[(z+dz+8)&7][(y+dy+8)&7];
                            for (int dx = -1; dx <= 1; ++dx)
                                if (row & (1 << ((x+dx+8)&7))) ++count;
                        }
                    if (alive) --count;
                    const bool next = count == 3 || (alive && count == 2);
                    if (next) frame_set(f, x, y, z, 15);
                    changed |= next != alive;
                }
    }
    if (!changed) {
        frame_clear(f);
        for (uint8_t i = 0; i < 52; ++i) dot(f, random_word(a), 15);
    }
    memcpy(cells, f->bits[0], sizeof a->state.life);
}

/* Five columns per glyph, LSB at the bottom. Message: CUBE 8. */
static const uint8_t message[] FLASH = {
    0x3e,0x41,0x41,0x41,0x22,0, 0x7e,1,1,1,0x7e,0,
    0x7f,0x49,0x49,0x49,0x36,0, 0x7f,0x49,0x49,0x49,0x41,0,
    0,0,0,0,0,0, 0x36,0x49,0x49,0x49,0x36,0
};

static void lettering(Frame *f, uint16_t step, bool fly)
{
    for (uint8_t col = 0; col < 8; ++col) {
        const uint8_t i = fly ? (uint8_t)((step/8)%6*6 + col%6)
                              : (uint8_t)((step+col)%sizeof message);
        if (fly && col >= 5) break;
        const uint8_t bits = READ_BYTE(&message[i]);
        for (int z = 0; z < 7; ++z)
            if (bits & (1 << z))
                frame_set(f, fly ? col+1 : col, fly ? 7-(step&7) : 0, z, 15);
    }
}

static void spinning(Frame *f, uint16_t step, bool symbol)
{
    const int8_t x = wave(step), y = wave(step+8);
    if (!symbol) {
        for (int8_t z = 1; z < 7; ++z)
            frame_line(f, (Point){x,y,z}, (Point){(int8_t)(7-x),(int8_t)(7-y),z},
                       z == 1 || z == 6 ? 15 : 6);
        return;
    }
    static const uint8_t face[8] FLASH = {0x3c,0x42,0x99,0xa5,0x81,0xa5,0x42,0x3c};
    for (int col = 0; col < 8; ++col)
        for (int z = 0; z < 8; ++z)
            if (READ_BYTE(&face[z]) & (1 << col))
                frame_set(f, ((7-col)*x + col*(7-x)+3)/7,
                             ((7-col)*y + col*(7-y)+3)/7, z, 15);
}

static void figure(Frame *f, uint16_t step, bool walker)
{
    const int8_t y = bounce(step);
    if (walker) {
        const int8_t stride = (int8_t)(1 + (step & 1));
        frame_line(f, (Point){3,y,2}, (Point){3,y,6}, 15);
        for (int side = -1; side <= 1; side += 2) {
            const Point foot = {(int8_t)(3+side*stride),y,0};
            const Point hand = {(int8_t)(3+side*2),y,(int8_t)(4+side*(stride*2-3))};
            frame_line(f, (Point){3,y,2}, foot, 12);
            frame_line(f, (Point){3,y,4}, hand, 10);
        }
    } else {
        /* A pair of fluttering, geometric space creatures. */
        for (int x = 1; x <= 5; x += 4) {
            frame_set(f, x, y, 4, 15);
            frame_set(f, x+1, y, 4, 15);
            for (int side = -1; side <= 1; side += 2) {
                frame_set(f, x+side, y, 5, 9);
                frame_set(f, x+side, y, 3-(int)(step&1), 12);
            }
        }
    }
}

static void columns(Animation *a, Frame *f, uint16_t step, uint8_t effect)
{
    const int phase = (int)(step % 28);
    for (int i = 0; i < 64; ++i) {
        const int x = i & 7, y = i >> 3;
        uint8_t *height = &a->state.heights[i];
        if (!step) *height = (uint8_t)(random_word(a) & 7);
        int z = *height;
        if (effect == HEIGHTS) {
            const int target = (i*37 + (int)((step/9)&7)*13 + (i*i >> 3)) & 7;
            z += (z < target) - (z > target);
            *height = (uint8_t)z;
        } else if (effect == TRANSFER) {
            const bool high = (*height & 1) != 0;
            const int move = (step / 8) & 63;
            z = (i == move) ? (int)(step & 7) : 0;
            if (high) z = 7-z;
            if (i == move && (step & 7) == 7) *height ^= 1;
        } else if (effect == SUSPEND) {
            if (phase < z) z = phase;
            if (phase > 14) z += phase-14;
            if (z > 7) z = 7;
            if ((step / 28) & 1) z = 7-z;
        } else {
            const int delay = (i*29 + 11) & 63;
            z = (int)(step % 72) - delay;
            if (z < 0) z = 0;
            if (z > 7) z = 7;
            if ((step/72) & 1) z = 7-z;
        }
        frame_set(f, x, y, z, 15);
    }
}

void effect_render(Animation *a, Frame *f, uint8_t effect, uint16_t step)
{
    frame_clear(f);
    const int8_t t = bounce(step);
    switch (effect) {
    case RAIN: droplets(f, step); break;
    case SPARKS:
        for (uint8_t i = 0; i <= t*3; ++i) dot(f, random_word(a), 15);
        break;
    case PLANES: frame_plane(f, (Axis)((step / 14) % 3), t, 15); break;
    case BOX: {
        const int8_t d = t/2;
        const int8_t far = (int8_t)(7-d);
        frame_box(f, (Point){d,d,d}, (Point){far,far,far}, (uint8_t)(15-2*d));
        break;
    }
    case SPIRAL: case HELIX: braid(f, step, effect == HELIX); break;
    case WAVE: case RIPPLE: surface(f, step, effect == RIPPLE); break;
    case BALL: frame_sphere(f, (Point){3,3,3}, (uint8_t)(1+t/2), 15); break;
    case FIREWORKS: case BURST: firework(f, step, effect == FIREWORKS); break;
    case SNAKE: case WORM: trail(a, f, step, effect == WORM); break;
    case COMET: case ORBIT:
        for (int i = 12; i >= 0; --i) {
            const uint16_t phase = (uint16_t)(step-(uint16_t)i);
            frame_set(f, wave(phase), wave(phase+8),
                      effect == COMET ? wave(phase*3) : bounce(step/3),
                      (uint8_t)(15-i));
        }
        break;
    case ATOM:
        frame_box(f, (Point){3,3,3}, (Point){4,4,4}, 6);
        frame_set(f, wave(step), wave(step+8), 3, 15);
        frame_set(f, 4, wave(step+10), wave(step+18), 15);
        frame_set(f, wave(step+20), 4, wave(step+28), 15);
        break;
    case LIFE: life(a, f, step); break;
    case TEXT: case FLY: lettering(f, step, effect == FLY); break;
    case SPIN: case SYMBOL: spinning(f, step, effect == SYMBOL); break;
    case STARS:
        for (uint8_t i = 0; i < 36; ++i) {
            const int8_t glow = wave((uint16_t)(step + (uint16_t)(i*9)));
            if (glow) dot(f, (uint16_t)(i*137 + i*i), (uint8_t)(1+2*glow));
        }
        break;
    case SWARM: case WALKER: figure(f, step, effect == WALKER); break;
    case TRANSFER: case HEIGHTS: case SUSPEND: case CASCADE:
        columns(a, f, step, effect);
        break;
    case FILLER: {
        const uint16_t phase = step % 128;
        const uint16_t count = (phase <= 64 ? phase : 128-phase) * 8;
        for (uint16_t i = 0; i < count; ++i) dot(f, (uint16_t)(i*317+97), 15);
        break;
    }
    case BLINK: frame_fill(f, (uint8_t)(2*t)); break;
    case STAIRS:
        for (int z = 0; z < 8; ++z)
            for (int y = 0; y < 8; ++y)
                if (z+y <= bounce(step/2)*2)
                    for (int x = 0; x < 8; ++x) frame_set(f, x, y, z, 15);
        break;
    case LOADBAR:
        for (int z = 0; z <= t; ++z) frame_plane(f, AXIS_Z, z, 15);
        break;
    case BOUNCE: frame_set(f, t, bounce(step*2), bounce(step*3), 15); break;
    case CORNER: {
        const uint8_t side = (uint8_t)(step/14);
        const Point start = {(side&1) ? 7:0, (side&2) ? 7:0, (side&4) ? 7:0};
        const int8_t far = (int8_t)(7-t);
        const Point end = {start.x ? far:t, start.y ? far:t, start.z ? far:t};
        frame_box(f, start, end, 15);
        break;
    }
    default: break;
    }
}

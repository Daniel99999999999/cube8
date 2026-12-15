#ifndef CUBE_EFFECTS_H
#define CUBE_EFFECTS_H

#include "frame.h"

typedef enum {
    RAIN, SPARKS, PLANES, BOX, SPIRAL, HELIX, WAVE, RIPPLE, BALL, FIREWORKS,
    SNAKE, COMET, ATOM, BURST, LIFE, TEXT, SPIN, STARS, SWARM, WALKER,
    TRANSFER, FILLER, HEIGHTS, WORM, BLINK, STAIRS, SUSPEND, LOADBAR, FLY,
    CASCADE, BOUNCE, SYMBOL, ORBIT, CORNER, EFFECT_COUNT
} Effect;

typedef enum {
    TEST_OFF, TEST_ON, TEST_VOXEL, TEST_COLUMN, TEST_LAYER, TEST_LATCH,
    TEST_LEVEL, TEST_GRADIENT, TEST_GHOST, TEST_AXES, TEST_COUNT
} Diagnostic;

typedef struct {
    uint16_t seed;
    union {
        uint8_t life[8][8];
        uint8_t heights[64];
        Point tail[12];
    } state;
} Animation;

uint8_t effect_period(uint8_t effect);
uint8_t effect_seconds(uint8_t effect);
void effect_render(Animation *anim, Frame *f, uint8_t effect, uint16_t step);
void diagnostic_render(Frame *f, uint8_t test, uint16_t step);
uint8_t diagnostic_period(uint8_t test);

#endif

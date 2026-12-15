#ifndef CUBE_PLAYER_H
#define CUBE_PLAYER_H

#include "effects.h"

typedef enum { SEQUENCE, REPEAT, RANDOM_ORDER } PlayMode;

typedef struct {
    Animation animation;
    uint16_t frame_due, end_due, step, paused_at;
    uint8_t effect, test, brightness, speed;
    uint8_t candidate, stable, debounce;
    uint8_t order;
    bool diagnostics, paused, off, dirty;
} Player;

void player_init(Player *p, bool diagnostics, uint16_t now);
void player_input(Player *p, uint16_t now, uint8_t buttons, uint8_t command);
bool player_due(const Player *p, uint16_t now);
void player_render(Player *p, Frame *f, uint16_t now);

#endif

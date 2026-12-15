#include "player.h"
#include "hal.h"
#include <string.h>

/* Deadlines stay within half the unsigned clock range, including at wrap. */
static bool elapsed(uint16_t now, uint16_t deadline)
{
    return (uint16_t)(now - deadline) < 0x8000;
}

static void restart(Player *p, uint16_t now)
{
    p->step = 0;
    p->frame_due = now;
    const uint16_t seconds = effect_seconds(p->effect);
    p->end_due = (uint16_t)(now + 100 * seconds);
    p->dirty = true;
    p->paused = false;
    p->off = false;
}

void player_init(Player *p, bool diagnostics, uint16_t now)
{
    memset(p, 0, sizeof *p);
    p->brightness = 100;
    p->speed = 2;
    p->diagnostics = diagnostics;
    restart(p, now);
}

static void advance(Player *p, uint16_t now, bool previous)
{
    uint8_t *id = p->diagnostics ? &p->test : &p->effect;
    const uint8_t count = p->diagnostics ? TEST_COUNT : EFFECT_COUNT;
    *id = (uint8_t)((*id + (previous ? count - 1 : 1)) % count);
    restart(p, now);
}

static uint8_t button_event(Player *p, uint8_t sample)
{
    /* Three consecutive 10 ms samples per change. Emit press edges only. */
    if (p->candidate != sample) {
        p->candidate = sample;
        p->debounce = 1;
    } else if (p->debounce < 3) {
        ++p->debounce;
        if (p->debounce == 3) {
            const uint8_t pressed = sample & (uint8_t)~p->stable;
            p->stable = sample;
            if (pressed && sample == (BUTTON_MAIN | BUTTON_AUX)) return ' ';
            if (pressed & BUTTON_MAIN) return 'n';
            if (pressed & BUTTON_AUX) return 'd';
        }
    }
    return 0;
}

void player_input(Player *p, uint16_t now, uint8_t buttons, uint8_t command)
{
    const uint8_t key = button_event(p, buttons);
    if (key) command = key;
    switch (command) {
    case 'n': advance(p, now, false); break;
    case 'p': advance(p, now, true); break;
    case 'd':
        p->diagnostics = !p->diagnostics;
        p->test = TEST_OFF;
        restart(p, now);
        break;
    case ' ':
        if (p->paused) {
            const uint16_t duration = (uint16_t)(now - p->paused_at);
            p->frame_due += duration;
            p->end_due += duration;
        } else {
            p->paused_at = now;
        }
        p->paused = !p->paused;
        break;
    case 'b':
        if (p->off) restart(p, now);
        else { p->off = true; p->dirty = true; }
        break;
    case 'r': p->order = RANDOM_ORDER; break;
    case 'l': p->order = REPEAT; break;
    case 's': p->order = SEQUENCE; break;
    case '+': if (p->brightness < 100) p->brightness = (uint8_t)(p->brightness + 5); break;
    case '-': if (p->brightness >= 5) p->brightness = (uint8_t)(p->brightness - 5); break;
    case '>': if (p->speed < 4) ++p->speed; break;
    case '<': if (p->speed > 1) --p->speed; break;
    default:
        if (command >= 'A' && command < 'A' + 26) {
            p->effect = (uint8_t)(command - 'A');
            p->diagnostics = false;
            restart(p, now);
        } else if (command >= '0' && command <= '7') {
            p->effect = (uint8_t)(26 + command - '0');
            p->diagnostics = false;
            restart(p, now);
        }
        break;
    }
}

bool player_due(const Player *p, uint16_t now)
{
    if (p->dirty) return true;
    if (p->paused || p->off) return false;
    return elapsed(now, p->frame_due) || (!p->diagnostics && elapsed(now, p->end_due));
}

void player_render(Player *p, Frame *f, uint16_t now)
{
    p->dirty = false;
    if (p->off) {
        frame_clear(f);
        return;
    }
    uint8_t interval;
    if (p->diagnostics) {
        diagnostic_render(f, p->test, p->step);
        interval = diagnostic_period(p->test);
    } else {
        if (elapsed(now, p->end_due)) {
            if (p->order == RANDOM_ORDER) {
                /* A separate PRNG step even for deterministic effects. */
                p->animation.seed = (uint16_t)(p->animation.seed * 25173 + 13849);
                const uint8_t jump = (uint8_t)(1 + (p->animation.seed >> 8) % (EFFECT_COUNT-1));
                p->effect = (uint8_t)((p->effect + jump) % EFFECT_COUNT);
            } else if (p->order == SEQUENCE) {
                p->effect = (uint8_t)((p->effect+1) % EFFECT_COUNT);
            }
            restart(p, now);
            p->dirty = false;
        }
        effect_render(&p->animation, f, p->effect, p->step);
        interval = (uint8_t)((2 * effect_period(p->effect) + p->speed/2) / p->speed);
    }
    ++p->step;
    p->frame_due = (uint16_t)(now + interval);
}

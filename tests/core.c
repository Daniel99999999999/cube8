#include "player.h"
#include "hal.h"
#include "scan.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

#ifdef __AVR__
#include <stdlib.h>
/* avr-libc's minimal assert has no line reporting in the CPU simulator. */
static volatile uint16_t fault_line;
#undef assert
#define assert(condition) do { if (!(condition)) { fault_line = __LINE__; abort(); } } while (0)
#endif

static int lit(const Frame *f)
{
    int n = 0;
    for (int z = 0; z < 8; ++z)
        for (int y = 0; y < 8; ++y)
            for (int x = 0; x < 8; ++x)
                if (frame_get(f, x, y, z)) ++n;
    return n;
}

static void graphics(void)
{
    Frame f;
    frame_clear(&f);
    for (int level = 0; level < 16; ++level) {
        for (int i = 0; i < 512; ++i) {
            const int x = i & 7, y = (i >> 3) & 7, z = i >> 6;
            frame_set(&f, x, y, z, (uint8_t)level);
            assert(frame_get(&f, x, y, z) == (CUBE_PLANES == 1 && level ? 15 : level));
        }
    }
    frame_clear(&f);
    frame_set(&f, -1, 0, 0, 15);
    frame_set(&f, 0, 8, 0, 15);
    frame_set(&f, 0, 0, 256, 15);
    assert(!lit(&f));
    frame_set(&f, 7, 3, 5, 255);
    assert(f.bits[0][5][3] == 128 && frame_get(&f, 7, 3, 5) == 15);
    frame_toggle(&f, 7, 3, 5);
    assert(!lit(&f));
    frame_line(&f, (Point){0,7,0}, (Point){0,0,7}, 15);
    assert(lit(&f) == 8);
    frame_line(&f, (Point){1,2,3}, (Point){1,2,3}, 15);
    assert(lit(&f) == 9);
    frame_clear_voxel(&f, 1, 2, 3);
    const Frame copy = f;
    for (int axis = 0; axis < 3; ++axis) {
        for (int i = 0; i < 4; ++i) frame_rotate(&f, (Axis)axis);
        assert(!memcmp(&copy, &f, sizeof f));
        frame_mirror(&f, (Axis)axis);
        frame_mirror(&f, (Axis)axis);
        assert(!memcmp(&copy, &f, sizeof f));
    }
    frame_shift(&f, AXIS_X, 1);
    assert(frame_get(&f, 1, 0, 7) == 15);
    frame_shift(&f, AXIS_X, -1);
    assert(!memcmp(&copy, &f, sizeof f));
    frame_shift(&f, AXIS_X, -1);
    assert(!lit(&f));
    frame_box(&f, (Point){7,7,7}, (Point){0,0,0}, 15);
    assert(lit(&f) == 80);
    frame_fade(&f, 15);
    assert(!lit(&f));
    frame_sphere(&f, (Point){3,4,5}, 0, 15);
    assert(lit(&f) == 1);
}

static void refresh(void)
{
    Display d = {0};
    for (int b = 0; b <= 100; ++b) {
        Page *next = scan_acquire(&d);
        assert(next);
        frame_fill(&next->frame, 15);
        scan_prepare(next, (uint8_t)b);
        assert(next->enabled == (b != 0));
        const uint16_t unit = (uint16_t)(scan_top(0) - next->enable_at[0]);
        for (uint8_t plane = 0; plane < CUBE_PLANES; ++plane) {
            assert(next->enable_at[plane] >= SCAN_BLANK-1);
            assert(scan_top(plane) - next->enable_at[plane] == (unit << plane));
        }
        const Page *current = &d.page[d.front];
        assert(d.slot == 0);
        for (uint8_t i = 0; i < SCAN_SLOTS; ++i) {
            assert(d.slot == i);
            assert(scan_next(&d, i) == current);
            if (i == SCAN_SLOTS/2) d.pending = 1;
            if (d.pending) assert(!scan_acquire(&d));
        }
        assert(scan_next(&d, d.slot) == next);
        assert(!d.pending);
        for (uint8_t i = 1; i < SCAN_SLOTS; ++i) assert(scan_next(&d, i) == next);
    }
}

static void animations(void)
{
    Animation a = {0};
    Frame f;
    for (uint8_t id = 0; id < EFFECT_COUNT; ++id) {
        assert(effect_period(id) && effect_seconds(id));
        unsigned changes = 0;
        frame_clear(&f);
        for (uint16_t step = 0; step < 160; ++step) {
            const Frame previous = f;
            effect_render(&a, &f, id, step);
            if (memcmp(&f, &previous, sizeof f)) ++changes;
        }
        if (changes < 2) fprintf(stderr, "Static effect %d\n", id);
        assert(changes > 1);
    }
    /* The only three neighbours of the origin cross the negative edges. */
    memset(&a, 0, sizeof a);
    a.state.life[0][0] = 128;
    a.state.life[0][7] = 1;
    a.state.life[7][0] = 1;
    effect_render(&a, &f, LIFE, 1);
    assert(frame_get(&f, 0, 0, 0) == 15);
    for (uint16_t step = 0; step < 512; ++step) {
        diagnostic_render(&f, TEST_VOXEL, step);
        assert(lit(&f) == 1 && frame_get(&f, step&7, (step>>3)&7, step>>6));
    }
    diagnostic_render(&f, TEST_OFF, 0);
    assert(!lit(&f));
    diagnostic_render(&f, TEST_ON, 0);
    assert(lit(&f) == 512);
    diagnostic_render(&f, TEST_COLUMN, 0);
    assert(lit(&f) == 8);
    diagnostic_render(&f, TEST_LAYER, 0);
    assert(lit(&f) == 64);
    diagnostic_render(&f, TEST_LATCH, 0);
    assert(lit(&f) == 64);
}

static void scheduler(void)
{
    Player p;
    Frame f;
    player_init(&p, false, 65532);
    assert(player_due(&p, 65532));
    player_render(&p, &f, 65532);
    assert(!player_due(&p, 3) && player_due(&p, 4));
    player_input(&p, 3, 0, ' ');
    assert(!player_due(&p, 2000));
    player_input(&p, 2000, 0, ' ');
    assert(!player_due(&p, 2000) && player_due(&p, 2001));
    for (int i = 0; i < 5; ++i) player_input(&p, (uint16_t)(2001+i), BUTTON_MAIN, 0);
    assert(p.effect == SPARKS);
    player_input(&p, 2007, 0, 'd');
    assert(p.diagnostics && p.test == TEST_OFF);
    player_input(&p, 2008, 0, 'p');
    assert(p.test == TEST_COUNT - 1);
    player_input(&p, 2009, 0, 'b');
    player_render(&p, &f, 2009);
    assert(!lit(&f) && !player_due(&p, 2010));
    player_input(&p, 2010, 0, 'A');
    assert(!p.diagnostics && !p.off && p.effect == RAIN);
    player_render(&p, &f, p.end_due);
    assert(p.effect == SPARKS);
    player_input(&p, p.end_due, 0, 'l');
    player_render(&p, &f, p.end_due);
    assert(p.effect == SPARKS);
}

int main(void)
{
    graphics();
    refresh();
    animations();
    scheduler();
    printf("OK: %d plane(s), %d effects, %d slots\n", CUBE_PLANES, EFFECT_COUNT, SCAN_SLOTS);
    return 0;
}

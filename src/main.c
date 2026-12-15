#include "hal.h"
#include "player.h"

#ifndef CUBE_START_DIAG
#define CUBE_START_DIAG 0
#endif

int main(void)
{
    static Player player;
    player_init(&player, CUBE_START_DIAG != 0, 0);
    hal_init();
    for (;;) {
        const uint16_t now = hal_wait_tick();
        player_input(&player, now, hal_buttons(), hal_command());
        hal_status(player.off || player.paused ? STATUS_RED :
                   player.diagnostics ? STATUS_PROGRAM : STATUS_GREEN);
        if (!player_due(&player, now)) continue;
        Frame *frame = hal_acquire();
        if (frame) {
            player_render(&player, frame, now);
            hal_show(player.off ? 0 : player.brightness);
        }
    }
}

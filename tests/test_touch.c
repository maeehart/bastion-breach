#include "game.h"
#include "hud_gl.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); return 1; } \
} while (0)

static int project_pad(const TdGame *g, int vw, int vh, int tx, int ty, float *sx, float *sy) {
    const float *m = g->world.cam.view_proj;
    float wx = (float)tx + 0.5f, wy = (float)ty + 0.5f;
    float wz = g->world.tile_height[(uint32_t)ty * TD_MAP_W + (uint32_t)tx] + 0.20f;
    float cx = m[0] * wx + m[4] * wy + m[8] * wz + m[12];
    float cy = m[1] * wx + m[5] * wy + m[9] * wz + m[13];
    float cw = m[3] * wx + m[7] * wy + m[11] * wz + m[15];
    if (cw <= 0.1f) return 0;
    *sx = ((cx / cw) * 0.5f + 0.5f) * (float)vw;
    *sy = (0.5f - (cy / cw) * 0.5f) * (float)vh;
    return 1;
}

int main(void) {
    TdGame g;
    TdPlayerInput in[TD_MAX_PLAYERS];
    const int vw = 2388, vh = 1080;
    int tx = -1, ty = -1, picked_x = -1, picked_y = -1;
    float sx = 0.0f, sy = 0.0f;
    int gold;

    CHECK(td_game_init(&g, (float)vw / (float)vh, 0x70C4u), "touch init failed");
    td_game_start_campaign(&g, 1, 0);
    td_game_step(&g, NULL, 1.0f / 60.0f);
    for (int y = 2; y < (int)TD_MAP_H - 2 && tx < 0; ++y) {
        for (int x = 2; x < (int)TD_MAP_W - 2; ++x) {
            uint32_t idx = (uint32_t)y * TD_MAP_W + (uint32_t)x;
            if (g.cell_kind[idx] == TD_CELL_PAD && g.cell_tower[idx] < 0) {
                tx = x; ty = y;
                break;
            }
        }
    }
    CHECK(tx >= 0 && project_pad(&g, vw, vh, tx, ty, &sx, &sy), "project a real elevated pad");
    CHECK(td_hud_pick_pad(&g, vw, vh, sx, sy, &picked_x, &picked_y) == 1,
          "screen-space picker finds the visible pad");
    CHECK(picked_x == tx && picked_y == ty, "picker returns the exact pad tile");
    CHECK(td_hud_pick_pad(&g, vw, vh, sx + 12.0f, sy + 12.0f, &picked_x, &picked_y) == 1,
          "picker tolerates a small fat-finger offset");
    CHECK(picked_x == tx && picked_y == ty, "fat-finger offset keeps the same pad");

    memset(in, 0, sizeof(in));
    gold = g.players[0].gold;
    in[0].pointer_tap = 1;
    in[0].pointer_wx = (float)tx + 0.5f;
    in[0].pointer_wy = (float)ty + 0.5f;
    td_game_step(&g, in, 1.0f / 60.0f);
    CHECK(g.cell_tower[(uint32_t)ty * TD_MAP_W + (uint32_t)tx] >= 0,
          "one tap builds on the picked pad");
    CHECK(g.players[0].gold == gold - td_tower_def(TD_TOWER_GATLING)->cost,
          "touch build charges the exact Gatling cost");
    CHECK(!td_tutorial_waiting_for_build(&g), "touch build releases the tutorial countdown");

    td_game_destroy(&g);
    printf("ALL BASTION TOUCH TESTS PASSED (elevated pad picking, fat-finger tolerance, one-tap build, tutorial gate release)\n");
    return 0;
}

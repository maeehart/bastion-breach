#include "game.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define CHECK(cond, msg) do { \
    if (!(cond)) { fprintf(stderr, "FAIL: %s (line %d)\n", (msg), __LINE__); return 1; } \
} while (0)

static int find_open_pad(const TdGame *g, int *out_tx, int *out_ty) {
    for (int ty = 3; ty < (int)TD_MAP_H - 3; ++ty) {
        for (int tx = 3; tx < (int)TD_MAP_W - 3; ++tx) {
            uint32_t idx = (uint32_t)ty * TD_MAP_W + (uint32_t)tx;
            if (g->cell_kind[idx] == TD_CELL_PAD && g->cell_tower[idx] < 0) {
                *out_tx = tx; *out_ty = ty;
                return 1;
            }
        }
    }
    return 0;
}

static int test_all_six_maps_geometry_and_pads(void) {
    TdGame g;
    CHECK(td_game_init(&g, 16.0f / 9.0f, 0x1111u), "init failed");
    td_game_start_campaign(&g, 2, 0);

    for (int m = 0; m < (int)TD_MAP_COUNT; ++m) {
        int pads = 0, paths = 0;
        td_game_load_map(&g, m, 1);
        CHECK(g.lane_count >= 1 && g.lane_count <= (int)TD_MAX_LANES, "valid lane count");
        for (int l = 0; l < g.lane_count; ++l) {
            CHECK(g.lanes[l].count >= 4, "lane must have >=4 waypoints");
        }
        for (uint32_t i = 0u; i < TD_MAP_TILES; ++i) {
            if (g.cell_kind[i] == TD_CELL_PAD) pads++;
            if (g.cell_kind[i] == TD_CELL_PATH) paths++;
        }
        CHECK(pads >= 18, "each map must provide plenty of elevated build pads");
        CHECK(paths >= 45, "each map must have a rich multi-bend path");
        CHECK(g.core_hp == 20 && g.core_max_hp == 20, "fresh core HP = 20");
    }

    td_game_destroy(&g);
    return 0;
}

static int test_build_upgrade_sell_and_coop_economy(void) {
    TdGame g;
    int tx = -1, ty = -1, tx2 = -1, ty2 = -1;
    int gold0, tw_idx, cost_mk2, sell_val;

    CHECK(td_game_init(&g, 16.0f / 9.0f, 0x2222u), "init failed");
    td_game_start_campaign(&g, 4, 0);
    CHECK(td_joined_count(&g) == 4, "4P co-op must join all 4 builders");
    for (int p = 0; p < 4; ++p) {
        CHECK(g.players[p].gold >= 130, "each co-op builder starts with build gold");
        CHECK((g.world.flags[p] & (MK_ENT_ACTIVE | MK_ENT_ALIVE)) == (MK_ENT_ACTIVE | MK_ENT_ALIVE),
              "all 4 co-op heroes active & alive");
    }

    CHECK(find_open_pad(&g, &tx, &ty), "open pad 1");
    gold0 = g.players[0].gold;
    CHECK(td_try_build_tower(&g, 0, tx, ty, TD_TOWER_GATLING), "P1 build gatling");
    CHECK(g.players[0].gold == gold0 - td_tower_def(TD_TOWER_GATLING)->cost, "exact gold deducted");
    tw_idx = g.cell_tower[(uint32_t)ty * TD_MAP_W + (uint32_t)tx];
    CHECK(tw_idx >= 0 && g.towers[tw_idx].level == 1u, "tower registered at MK1");

    /* Cannot double-build on occupied pad */
    CHECK(!td_try_build_tower(&g, 1, tx, ty, TD_TOWER_CANNON), "occupied pad rejected");

    /* Co-op teammate P2 builds independently on another pad */
    CHECK(find_open_pad(&g, &tx2, &ty2), "open pad 2");
    CHECK(td_try_build_tower(&g, 1, tx2, ty2, TD_TOWER_CRYO), "P2 builds cryo simultaneously");

    /* Upgrade P1's tower MK1 -> MK2 -> MK3 */
    g.players[0].gold = 600;
    cost_mk2 = td_tower_upgrade_cost(&g.towers[tw_idx]);
    CHECK(cost_mk2 > 0, "valid MK2 cost");
    CHECK(td_try_upgrade_tower(&g, 0, tw_idx), "upgrade to MK2");
    CHECK(g.towers[tw_idx].level == 2u, "tower is MK2");
    CHECK(td_try_upgrade_tower(&g, 0, tw_idx), "upgrade to MK3");
    CHECK(g.towers[tw_idx].level == 3u, "tower is MK3");
    CHECK(!td_try_upgrade_tower(&g, 0, tw_idx), "cannot upgrade past MK3");

    /* Sell returns 75% and clears pad */
    sell_val = td_tower_sell_value(&g.towers[tw_idx]);
    gold0 = g.players[0].gold;
    CHECK(td_try_sell_tower(&g, 0, tw_idx), "sell tower");
    CHECK(g.players[0].gold == gold0 + sell_val, "exact 75% sell refund");
    CHECK(g.cell_tower[(uint32_t)ty * TD_MAP_W + (uint32_t)tx] == -1, "pad freed on sell");

    td_game_destroy(&g);
    return 0;
}

static int test_tower_combat_overclock_emp_and_wave_clear(void) {
    TdGame g;
    TdPlayerInput in[TD_MAX_PLAYERS];
    int built = 0;

    CHECK(td_game_init(&g, 16.0f / 9.0f, 0x3333u), "init failed");
    td_game_start_campaign(&g, 2, 0);
    memset(in, 0, sizeof(in));
    g.players[0].gold = 2000;
    g.players[1].gold = 2000;

    /* Build all 6 tower types along Map 1 pads */
    for (int ty = 3; ty < (int)TD_MAP_H - 3 && built < 12; ++ty) {
        for (int tx = 3; tx < (int)TD_MAP_W - 3 && built < 12; ++tx) {
            uint32_t idx = (uint32_t)ty * TD_MAP_W + (uint32_t)tx;
            if (g.cell_kind[idx] == TD_CELL_PAD && g.cell_tower[idx] < 0) {
                int kind = built % TD_TOWER_COUNT;
                if (td_try_build_tower(&g, built & 1, tx, ty, kind)) {
                    td_try_upgrade_tower(&g, built & 1, g.cell_tower[idx]);
                    built++;
                }
            }
        }
    }
    CHECK(built >= 6, "built all 6 tower archetypes");

    /* Stand P1 next to tower 0 -> overclock boosts fire rate! */
    g.world.px[0] = g.towers[0].wx;
    g.world.py[0] = g.towers[0].wy;
    td_game_step(&g, in, 1.0f / 60.0f);
    CHECK(g.players[0].overclock_tower >= 0 && g.towers[g.players[0].overclock_tower].overclock_t > 0.0f,
          "Engineer hero must overclock adjacent tower");

    /* Call wave 1 early (+$25 bonus) and verify towers wipe the entire wave cleanly */
    {
        int g0 = g.players[0].gold, g1 = g.players[1].gold;
        int p2_total0 = g.players[1].total_gold;
        CHECK(td_call_next_wave_early(&g, 0), "call wave early");
        CHECK(g.players[0].gold == g0 + 25 && g.players[1].gold == g1 + 25,
              "early wave bonus awarded to all co-op players");

        /* Trigger hero EMP on cooldown */
        CHECK(td_trigger_emp(&g, 0), "hero EMP fires");
        CHECK(g.players[0].emp_cd > 10.0f, "EMP enters cooldown");
        CHECK(!td_trigger_emp(&g, 0), "EMP blocked while on cooldown");

        /* Toggle 2x speed and simulate wave 1 to completion */
        g.game_speed = 2.0f;
        for (int f = 0; f < 1800 && g.wave_active; ++f) {
            td_game_step(&g, in, 1.0f / 60.0f);
        }
        CHECK(!g.wave_active && g.wave == 1, "defense array must clear wave 1 and advance to wave 2");
        CHECK(g.total_kills >= 10, "kills counted");
        CHECK(g.core_hp == 20, "fortified defense kept core intact");
        CHECK(g.players[1].total_gold >= p2_total0 + 100, "co-op gold sharing rewarded P2");
    }

    td_game_destroy(&g);
    return 0;
}

static int test_core_breach_defeat_and_touch_tap(void) {
    TdGame g;
    TdPlayerInput in[TD_MAX_PLAYERS];
    int tx = -1, ty = -1;

    CHECK(td_game_init(&g, 16.0f / 9.0f, 0x4444u), "init failed");
    td_game_start_campaign(&g, 1, 0);
    memset(in, 0, sizeof(in));

    /* Tap-to-build on an open pad directly builds & selects the tower */
    CHECK(find_open_pad(&g, &tx, &ty), "open pad for tap");
    in[0].pointer_tap = 1;
    in[0].pointer_wx = (float)tx + 0.5f;
    in[0].pointer_wy = (float)ty + 0.5f;
    td_game_step(&g, in, 1.0f / 60.0f);
    CHECK(g.cell_tower[(uint32_t)ty * TD_MAP_W + (uint32_t)tx] >= 0, "tap on open pad builds tower");

    /* Second tap on same tower upgrades it */
    g.players[0].gold = 500;
    td_game_step(&g, in, 1.0f / 60.0f);
    CHECK(g.towers[g.cell_tower[(uint32_t)ty * TD_MAP_W + (uint32_t)tx]].level == 2u,
          "second tap on selected tower upgrades it");

    /* Undefended low-HP core must cleanly trigger GAME OVER */
    td_game_load_map(&g, 0, 1);
    g.core_hp = 1;
    g.world.px[0] = 3.0f; g.world.py[0] = 3.0f; /* hero far away */
    td_call_next_wave_early(&g, 0);
    g.game_speed = 2.0f;
    memset(in, 0, sizeof(in));
    for (int f = 0; f < 3000 && g.phase == TD_PHASE_PLAYING; ++f) {
        td_game_step(&g, in, 1.0f / 60.0f);
    }
    CHECK(g.phase == TD_PHASE_GAME_OVER && g.core_hp == 0, "leaked creep drops core HP to 0 -> GAME OVER");

    td_game_destroy(&g);
    return 0;
}

int main(void) {
    if (test_all_six_maps_geometry_and_pads() != 0) return 1;
    if (test_build_upgrade_sell_and_coop_economy() != 0) return 1;
    if (test_tower_combat_overclock_emp_and_wave_clear() != 0) return 1;
    if (test_core_breach_defeat_and_touch_tap() != 0) return 1;
    printf("ALL BASTION BREACH TOWER DEFENSE TESTS PASSED (6 maps/lanes/pads, 4P co-op build/upgrade/sell economy, 6 towers + overclock + EMP + wave clear, touch tap-to-build/upgrade, core breach defeat)\n");
    return 0;
}

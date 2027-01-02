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
        CHECK(g.core_hp == g.core_max_hp && g.core_max_hp == (m == 0 ? 20 : 15),
              "Outpost tutorial Core = 20; later map Cores = 15");
        CHECK(g.wave_count == TD_WAVES_PER_MAP && g.wave_count == 8, "8 campaign waves per map");
    }

    td_game_destroy(&g);
    return 0;
}

static int test_build_upgrade_sell_and_coop_economy(void) {
    TdGame g, g_solo;
    int tx = -1, ty = -1, tx2 = -1, ty2 = -1;
    int gold0, tw_idx, cost_mk2, sell_val;

    CHECK(td_game_init(&g_solo, 16.0f / 9.0f, 0x2221u), "solo init failed");
    td_game_start_campaign(&g_solo, 1, 0);
    CHECK(td_game_init(&g, 16.0f / 9.0f, 0x2222u), "init failed");
    td_game_start_campaign(&g, 4, 0);
    CHECK(td_joined_count(&g) == 4, "4P co-op must join all 4 builders");
    /* Tight co-op budget splitting: each 4P player starts with less than solo, but enough to build */
    CHECK(g.players[0].gold < g_solo.players[0].gold, "4P starting gold per player must be tighter than solo");
    for (int p = 0; p < 4; ++p) {
        CHECK(g.players[p].gold >= 70, "each co-op builder can afford at least a starter tower");
        CHECK((g.world.flags[p] & (MK_ENT_ACTIVE | MK_ENT_ALIVE)) == (MK_ENT_ACTIVE | MK_ENT_ALIVE),
              "all 4 co-op heroes active & alive");
    }
    td_game_destroy(&g_solo);

    CHECK(find_open_pad(&g, &tx, &ty), "open pad 1");
    gold0 = g.players[0].gold;
    CHECK(td_try_build_tower(&g, 0, tx, ty, TD_TOWER_GATLING), "P1 build gatling");
    CHECK(g.players[0].gold == gold0 - td_tower_def(TD_TOWER_GATLING)->cost, "exact gold deducted");
    tw_idx = g.cell_tower[(uint32_t)ty * TD_MAP_W + (uint32_t)tx];
    CHECK(tw_idx >= 0 && g.towers[tw_idx].level == 1u, "tower registered at MK1");

    /* Cannot double-build on occupied pad */
    CHECK(!td_try_build_tower(&g, 1, tx, ty, TD_TOWER_CANNON), "occupied pad rejected");

    /* Co-op teammate P2 builds independently on another pad */
    g.players[1].gold = 200;
    CHECK(find_open_pad(&g, &tx2, &ty2), "open pad 2");
    CHECK(td_try_build_tower(&g, 1, tx2, ty2, TD_TOWER_CRYO), "P2 builds cryo simultaneously");

    /* Upgrade P1's tower MK1 -> MK2 -> MK3 */
    g.players[0].gold = 600;
    cost_mk2 = td_tower_upgrade_cost(&g.towers[tw_idx]);
    CHECK(cost_mk2 > td_tower_def(TD_TOWER_GATLING)->cost, "MK2 upgrade costs > base tower");
    CHECK(td_try_upgrade_tower(&g, 0, tw_idx), "upgrade to MK2");
    CHECK(g.towers[tw_idx].level == 2u, "tower is MK2");
    CHECK(td_try_upgrade_tower(&g, 0, tw_idx), "upgrade to MK3");
    CHECK(g.towers[tw_idx].level == 3u, "tower is MK3");
    CHECK(!td_try_upgrade_tower(&g, 0, tw_idx), "cannot upgrade past MK3");

    /* Sell returns 65% and clears pad */
    sell_val = td_tower_sell_value(&g.towers[tw_idx]);
    CHECK(sell_val == (g.towers[tw_idx].invested_gold * 65) / 100, "65% sell refund");
    gold0 = g.players[0].gold;
    CHECK(td_try_sell_tower(&g, 0, tw_idx), "sell tower");
    CHECK(g.players[0].gold == gold0 + sell_val, "exact 65% sell refund applied");
    CHECK(g.cell_tower[(uint32_t)ty * TD_MAP_W + (uint32_t)tx] == -1, "pad freed on sell");

    td_game_destroy(&g);
    return 0;
}

static int test_separate_per_player_build_selection(void) {
    TdGame g;
    TdPlayerInput in[TD_MAX_PLAYERS];

    CHECK(td_game_init(&g, 16.0f / 9.0f, 0x2999u), "init failed");
    td_game_start_campaign(&g, 4, 0);
    memset(in, 0, sizeof(in));

    /* All 4 players cycle/select completely independently in the same frame */
    in[0].direct_tower_sel = TD_TOWER_GATLING + 1;
    in[1].tower_next_pressed = 1; /* 0 -> 1 (Cannon) */
    in[2].tower_prev_pressed = 1; /* 0 -> 5 (Flamer) */
    in[3].direct_tower_sel = TD_TOWER_SNIPER + 1;
    td_game_step(&g, in, 1.0f / 60.0f);

    CHECK(g.players[0].selected_tower == TD_TOWER_GATLING, "P1 kept Gatling");
    CHECK(g.players[1].selected_tower == TD_TOWER_CANNON,  "P2 independently moved to Cannon");
    CHECK(g.players[2].selected_tower == TD_TOWER_FLAMER,  "P3 independently wrapped to Flamer");
    CHECK(g.players[3].selected_tower == TD_TOWER_SNIPER,  "P4 independently selected Sniper");

    /* P2 cycling again must not touch P1, P3, or P4 */
    memset(in, 0, sizeof(in));
    in[1].tower_next_pressed = 1; /* 1 -> 2 (Cryo) */
    td_game_step(&g, in, 1.0f / 60.0f);
    CHECK(g.players[0].selected_tower == TD_TOWER_GATLING, "P1 unaffected by P2");
    CHECK(g.players[1].selected_tower == TD_TOWER_CRYO,    "P2 moved to Cryo");
    CHECK(g.players[2].selected_tower == TD_TOWER_FLAMER,  "P3 unaffected by P2");
    CHECK(g.players[3].selected_tower == TD_TOWER_SNIPER,  "P4 unaffected by P2");

    /* Each player's build_pressed builds THAT player's chosen tower type */
    for (int p = 0; p < 4; ++p) {
        int ptx = -1, pty = -1;
        g.players[p].gold = 500;
        CHECK(find_open_pad(&g, &ptx, &pty), "open pad for player build");
        g.world.px[p] = (float)ptx + 0.5f;
        g.world.py[p] = (float)pty + 0.5f;
        memset(in, 0, sizeof(in));
        in[p].build_pressed = 1;
        td_game_step(&g, in, 1.0f / 60.0f);
        {
            int twi = g.cell_tower[(uint32_t)pty * TD_MAP_W + (uint32_t)ptx];
            CHECK(twi >= 0, "player built on hovered pad");
            CHECK((int)g.towers[twi].kind == g.players[p].selected_tower,
                  "built tower must match THAT player's separate selected_tower");
            CHECK((int)g.towers[twi].owner_idx == p, "tower owner matches builder");
        }
    }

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

    /* Stand P1 next to tower 0 -> overclock boosts fire rate & cures jam! */
    g.towers[0].jammed_timer = 2.0f;
    g.world.px[0] = g.towers[0].wx;
    g.world.py[0] = g.towers[0].wy;
    td_game_step(&g, in, 1.0f / 60.0f);
    CHECK(g.players[0].overclock_tower >= 0 && g.towers[g.players[0].overclock_tower].overclock_t > 0.0f,
          "Engineer hero must overclock adjacent tower");
    CHECK(g.towers[0].jammed_timer == 0.0f, "Engineer overclock immediately reboots jammed tower");

    /* Call wave 1 early (risk-scaled bonus) and verify towers wipe wave + pay 5% interest */
    {
        int g0 = g.players[0].gold, g1 = g.players[1].gold;
        int bonus = td_early_wave_bonus(&g);
        int p2_total0 = g.players[1].total_gold;
        CHECK(bonus >= 10, "early wave bonus positive during prep");
        CHECK(td_call_next_wave_early(&g, 0), "call wave early");
        CHECK(g.players[0].gold == g0 + bonus && g.players[1].gold == g1 + bonus,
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
        CHECK(g.total_kills >= 6, "kills counted");
        CHECK(g.core_hp == g.core_max_hp, "fortified defense kept core intact");
        CHECK(g.players[1].total_gold > p2_total0, "co-op gold sharing + interest rewarded P2");
    }

    td_game_destroy(&g);
    return 0;
}

static int test_new_enemy_archetypes_and_wave_intel(void) {
    TdGame g;
    TdPlayerInput in[TD_MAX_PLAYERS];

    CHECK(td_game_init(&g, 16.0f / 9.0f, 0x5555u), "init failed");
    td_game_start_campaign(&g, 1, 0);
    memset(in, 0, sizeof(in));

    /* Every campaign wave (1..8) and Endless wave (9+) provides readable Wave Intel */
    for (int w = 0; w <= TD_WAVES_PER_MAP; ++w) {
        const char *intel = td_wave_preview_text(&g, w);
        CHECK(intel && strlen(intel) >= 8u, "non-empty wave intel text");
    }

    /* Stealth targeting rules: unrevealed Cloaked evades MK1/MK2, caught by MK3 or when revealed */
    {
        TdCreep cloaked;
        memset(&cloaked, 0, sizeof(cloaked));
        cloaked.active = 1u;
        cloaked.kind = TD_CREEP_CLOAKED;
        cloaked.revealed_timer = 0.0f;
        CHECK(!td_creep_is_targetable(&cloaked, 1), "unrevealed cloaked evades MK1");
        CHECK(!td_creep_is_targetable(&cloaked, 2), "unrevealed cloaked evades MK2");
        CHECK(td_creep_is_targetable(&cloaked, 3),  "MK3 sensors detect cloaked");
        cloaked.revealed_timer = 1.5f;
        CHECK(td_creep_is_targetable(&cloaked, 1),  "revealed cloaked targetable by MK1");
    }

    /* Verify Wave 4 deploys Shielders + Blinkers, and Wave 7 deploys Combined-Arms Blitz */
    g.wave = 3;
    g.players[0].gold = 0;
    td_call_next_wave_early(&g, 0);
    {
        int saw_shield = 0, saw_blinker = 0;
        for (uint32_t i = g.spawn_head; i < g.spawn_tail; ++i) {
            if (g.spawn_q[i].kind == TD_CREEP_SHIELDER) saw_shield = 1;
            if (g.spawn_q[i].kind == TD_CREEP_BLINKER)  saw_blinker = 1;
        }
        CHECK(saw_shield && saw_blinker, "Wave 4 must deploy Shielders and Blinkers");
    }

    td_game_load_map(&g, 0, 1);
    g.wave = 6;
    g.players[0].gold = 0;
    td_call_next_wave_early(&g, 0);
    {
        int saw_brute = 0, saw_disruptor = 0, saw_cloaked = 0, saw_splitter = 0, saw_healer = 0;
        for (uint32_t i = g.spawn_head; i < g.spawn_tail; ++i) {
            if (g.spawn_q[i].kind == TD_CREEP_BRUTE)     saw_brute = 1;
            if (g.spawn_q[i].kind == TD_CREEP_DISRUPTOR) saw_disruptor = 1;
            if (g.spawn_q[i].kind == TD_CREEP_CLOAKED)   saw_cloaked = 1;
            if (g.spawn_q[i].kind == TD_CREEP_SPLITTER)  saw_splitter = 1;
            if (g.spawn_q[i].kind == TD_CREEP_HEALER)    saw_healer = 1;
        }
        CHECK(saw_brute && saw_disruptor && saw_cloaked && saw_splitter && saw_healer,
              "Wave 7 must deploy Brutes, Disruptors, Cloaked, Splitters, and Healers");
    }

    /* Verify Disruptor jams an adjacent tower and EMP reboots it */
    {
        int ptx = -1, pty = -1, twi;
        g.players[0].gold = 500;
        CHECK(find_open_pad(&g, &ptx, &pty), "pad for jam test");
        CHECK(td_try_build_tower(&g, 0, ptx, pty, TD_TOWER_GATLING), "build tower for jam test");
        twi = g.cell_tower[(uint32_t)pty * TD_MAP_W + (uint32_t)ptx];
        /* Move Hero away from tower so Overclock doesn't shield it from jam */
        g.world.px[0] = 2.0f; g.world.py[0] = 2.0f;
        /* Step until a Disruptor is active, then place it right by the tower with ready pulse */
        for (int f = 0; f < 400; ++f) {
            int found = 0;
            td_game_step(&g, in, 1.0f / 60.0f);
            for (int c = 0; c < (int)TD_MAX_CREEPS; ++c) {
                if (g.creeps[c].active && g.creeps[c].kind == TD_CREEP_DISRUPTOR) {
                    uint32_t eid = g.creeps[c].ent_id;
                    g.world.px[eid] = g.towers[twi].wx + 0.8f;
                    g.world.py[eid] = g.towers[twi].wy;
                    g.creeps[c].ability_cd = 0.01f;
                    found = 1;
                    break;
                }
            }
            if (found) break;
        }
        td_game_step(&g, in, 1.0f / 30.0f);
        CHECK(g.towers[twi].jammed_timer > 0.0f, "Disruptor pulse must jam nearby undefended tower");
        /* Move Hero within EMP range and trigger EMP to reboot jammed tower */
        g.world.px[0] = g.towers[twi].wx + 3.5f;
        g.world.py[0] = g.towers[twi].wy;
        g.players[0].emp_cd = 0.0f;
        CHECK(td_trigger_emp(&g, 0), "EMP fires to reboot tower");
        CHECK(g.towers[twi].jammed_timer == 0.0f, "EMP reboots jammed towers in radius");
    }

    td_game_destroy(&g);
    return 0;
}

static int test_gradual_onboarding_and_counter_intel(void) {
    TdGame g;
    TdPlayerInput in[TD_MAX_PLAYERS];
    int i, saw_runner = 0, saw_stalker = 0, saw_armored = 0, saw_shielder = 0;

    CHECK(td_game_init(&g, 16.0f / 9.0f, 0x7007u), "onboarding init failed");
    td_game_start_campaign(&g, 1, 0);
    memset(in, 0, sizeof(in));
    CHECK(g.core_max_hp == 20 && g.wave_prep_timer >= 12.0f,
          "Outpost starts with a forgiving Core and reading time");
    CHECK(g.players[0].gold >= 180, "Outpost funds an opening tower combination");
    for (i = 0; i < TD_WAVES_PER_MAP; ++i) {
        CHECK(strlen(td_wave_counter_text(&g, i)) >= 8u, "every wave has actionable counter intel");
    }
    for (i = 0; i < TD_CREEP_COUNT; ++i) {
        CHECK(strlen(td_creep_counter_text(i)) >= 8u, "every enemy has a vulnerability/counter hint");
    }
    CHECK(strstr(td_wave_counter_text(&g, 2), "TESLA") != NULL,
          "armored wave explicitly names its energy counter");

    {
        int ptx = -1, pty = -1;
        for (i = 0; i < 900; ++i) td_game_step(&g, in, 1.0f / 60.0f);
        CHECK(td_tutorial_waiting_for_build(&g) && !g.wave_active && g.spawn_tail == 0u,
              "first wave waits indefinitely instead of punishing reading time");
        CHECK(find_open_pad(&g, &ptx, &pty), "pad for first tutorial tower");
        CHECK(td_try_build_tower(&g, 0, ptx, pty, TD_TOWER_GATLING), "build releases tutorial gate");
        for (i = 0; i < 60; ++i) td_game_step(&g, in, 1.0f / 60.0f);
        CHECK(!td_tutorial_waiting_for_build(&g) && g.wave_prep_timer < 12.0f && g.wave_prep_timer > 0.0f,
              "first tower starts the opening countdown");
        td_game_load_map(&g, 0, 1);
    }

    g.players[0].gold = 0;
    CHECK(td_call_next_wave_early(&g, 0), "start tutorial wave 1");
    CHECK(g.spawn_tail - g.spawn_head == 6u, "wave 1 is only six enemies solo");
    for (i = (int)g.spawn_head; i < (int)g.spawn_tail; ++i) {
        CHECK(g.spawn_q[i].kind == TD_CREEP_SWARMER, "wave 1 contains Swarmers only");
        CHECK(g.spawn_q[i].hp_scale <= 0.75f, "wave 1 HP is deliberately gentle");
        CHECK(g.spawn_q[i].delay >= 1.0f, "wave 1 spawns slowly enough to read");
    }
    for (i = 0; i < 60; ++i) td_game_step(&g, in, 1.0f / 60.0f);
    CHECK((g.seen_creep_mask & (1u << TD_CREEP_SWARMER)) != 0u,
          "first Swarmer records its tutorial introduction");
    CHECK(strstr(g.event_banner, "GATLING") != NULL, "first spawn shows the basic counter");

    td_game_load_map(&g, 0, 1);
    g.wave = 1;
    g.players[0].gold = 0;
    td_call_next_wave_early(&g, 0);
    for (i = (int)g.spawn_head; i < (int)g.spawn_tail; ++i) {
        if (g.spawn_q[i].kind == TD_CREEP_RUNNER) saw_runner = 1;
        if (g.spawn_q[i].kind == TD_CREEP_STALKER) saw_stalker = 1;
        CHECK(g.spawn_q[i].kind != TD_CREEP_ARMORED && g.spawn_q[i].kind != TD_CREEP_SHIELDER,
              "wave 2 does not introduce armor or shields early");
    }
    CHECK(saw_runner && saw_stalker, "wave 2 introduces speed types together");

    td_game_load_map(&g, 0, 1);
    g.wave = 2;
    g.players[0].gold = 0;
    td_call_next_wave_early(&g, 0);
    for (i = (int)g.spawn_head; i < (int)g.spawn_tail; ++i) {
        if (g.spawn_q[i].kind == TD_CREEP_ARMORED) saw_armored = 1;
        if (g.spawn_q[i].kind == TD_CREEP_SHIELDER) saw_shielder = 1;
    }
    CHECK(saw_armored && !saw_shielder, "wave 3 isolates the armored counter lesson");

    td_game_load_map(&g, TD_MAP_COUNT - 1, 1);
    g.players[0].gold = 0;
    td_call_next_wave_early(&g, 0);
    CHECK(g.spawn_tail - g.spawn_head <= 12u, "later-map opening group remains readable");
    for (i = (int)g.spawn_head; i < (int)g.spawn_tail; ++i) {
        CHECK(g.spawn_q[i].hp_scale <= 1.75f, "later-map opening HP is softened");
    }

    td_game_destroy(&g);
    return 0;
}

static int build_gatling_near_lane(TdGame *g) {
    int best_tx = -1, best_ty = -1;
    float best_d2 = 1.0e30f;
    for (int ty = 2; ty < (int)TD_MAP_H - 2; ++ty) {
        for (int tx = 2; tx < (int)TD_MAP_W - 2; ++tx) {
            uint32_t idx = (uint32_t)ty * TD_MAP_W + (uint32_t)tx;
            float pad_d2 = 1.0e30f;
            if (g->cell_kind[idx] != TD_CELL_PAD || g->cell_tower[idx] >= 0) continue;
            for (int l = 0; l < g->lane_count; ++l) {
                for (int w = 0; w < g->lanes[l].count; ++w) {
                    float dx = (float)tx + 0.5f - g->lanes[l].wx[w];
                    float dy = (float)ty + 0.5f - g->lanes[l].wy[w];
                    float d2 = dx * dx + dy * dy;
                    if (d2 < pad_d2) pad_d2 = d2;
                }
            }
            if (pad_d2 < best_d2) {
                best_d2 = pad_d2;
                best_tx = tx; best_ty = ty;
            }
        }
    }
    return (best_tx >= 0) ? td_try_build_tower(g, 0, best_tx, best_ty, TD_TOWER_GATLING) : 0;
}

static int test_simple_opening_is_playable(void) {
    TdGame g;
    TdPlayerInput in[TD_MAX_PLAYERS];
    CHECK(td_game_init(&g, 16.0f / 9.0f, 0x9A01u), "simple opening init failed");
    td_game_start_campaign(&g, 1, 0);
    memset(in, 0, sizeof(in));
    CHECK(build_gatling_near_lane(&g), "first ordinary Gatling");
    CHECK(build_gatling_near_lane(&g), "second ordinary Gatling");
    CHECK(g.players[0].gold >= 0, "opening build stays within the starting budget");
    g.players[0].gold = 0; /* No further builds or upgrades during the check. */
    CHECK(td_call_next_wave_early(&g, 0), "start simple opening wave");
    g.game_speed = 2.0f;
    for (int f = 0; f < 5000 && (g.wave_active || g.wave == 0); ++f) {
        td_game_step(&g, in, 1.0f / 60.0f);
    }
    CHECK(g.wave == 1 && !g.wave_active, "two basic Gatlings clear the tutorial wave");
    CHECK(g.total_kills == 6, "all six tutorial Swarmers are defeated");
    CHECK(g.core_hp >= 18, "simple opening defense loses at most two Core HP");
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

static int test_pause_restart_anti_phantom(void) {
    TdGame g;
    TdPlayerInput in[TD_MAX_PLAYERS];

    CHECK(td_game_init(&g, 16.0f / 9.0f, 0x6666u), "init failed");
    td_game_start_campaign(&g, 2, 2); /* Map 3, 2P co-op */
    g.core_hp = 7;
    memset(in, 0, sizeof(in));

    /* Press Start -> enters PAUSED with entry lockout active */
    in[0].start_pressed = 1;
    td_game_step(&g, in, 1.0f / 60.0f);
    CHECK(g.phase == TD_PHASE_PAUSED && g.pause.entry_guard > 0.30f, "pause opened with guard");

    /* Immediate phantom down+confirm right after pause must be absorbed */
    memset(in, 0, sizeof(in));
    in[1].down_pressed = 1;
    in[1].confirm_pressed = 1;
    td_game_step(&g, in, 1.0f / 60.0f);
    CHECK(g.phase == TD_PHASE_PAUSED && g.pause.cursor == 0 && g.map_idx == 2,
          "phantom input during entry guard blocked");

    /* Wait past 0.35s entry guard, move down twice to RESTART GAME (index 2) */
    memset(in, 0, sizeof(in));
    for (int f = 0; f < 25; ++f) td_game_step(&g, in, 1.0f / 60.0f);
    in[0].down_pressed = 1;
    td_game_step(&g, in, 1.0f / 60.0f);
    td_game_step(&g, in, 1.0f / 60.0f);
    CHECK(g.pause.cursor == 2, "cursor at RESTART GAME");

    /* Single confirm press ARMS restart but does NOT wipe game yet */
    memset(in, 0, sizeof(in));
    in[0].confirm_pressed = 1;
    td_game_step(&g, in, 1.0f / 60.0f);
    CHECK(g.phase == TD_PHASE_PAUSED && mk_pause_is_armed(&g.pause, 2) && g.map_idx == 2,
          "1st press arms RESTART GAME without immediate reset");

    /* Immediate phantom bounce within 0.30s must NOT confirm */
    td_game_step(&g, in, 1.0f / 60.0f);
    CHECK(g.phase == TD_PHASE_PAUSED && mk_pause_is_armed(&g.pause, 2), "bounce press blocked");

    /* Wait past 0.30s bounce guard, then 2nd deliberate press restarts full campaign at Map 1 preserving 2P! */
    memset(in, 0, sizeof(in));
    for (int f = 0; f < 22; ++f) td_game_step(&g, in, 1.0f / 60.0f);
    in[0].confirm_pressed = 1;
    td_game_step(&g, in, 1.0f / 60.0f);
    CHECK(g.phase == TD_PHASE_PLAYING && g.map_idx == 0 && g.core_hp == 20 && td_joined_count(&g) == 2,
          "2nd deliberate press restarts full campaign from Map 1 keeping 2P co-op");

    td_game_destroy(&g);
    return 0;
}

int main(void) {
    if (test_all_six_maps_geometry_and_pads() != 0) return 1;
    if (test_build_upgrade_sell_and_coop_economy() != 0) return 1;
    if (test_separate_per_player_build_selection() != 0) return 1;
    if (test_tower_combat_overclock_emp_and_wave_clear() != 0) return 1;
    if (test_new_enemy_archetypes_and_wave_intel() != 0) return 1;
    if (test_gradual_onboarding_and_counter_intel() != 0) return 1;
    if (test_simple_opening_is_playable() != 0) return 1;
    if (test_core_breach_defeat_and_touch_tap() != 0) return 1;
    if (test_pause_restart_anti_phantom() != 0) return 1;
    printf("ALL BASTION BREACH v1.2.0 TESTS PASSED (gradual counters/onboarding, 6 maps/8 waves, 4P economy + build selection, 12 enemy archetypes + stealth/jam/EMP, overclock + wave clear + interest, touch tap & defeat, anti-phantom pause/restart)\n");
    return 0;
}

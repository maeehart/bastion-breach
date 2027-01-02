#include "game.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline float clampf(float v, float lo, float hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline int clampi(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

static inline uint32_t td_rgba(uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
    return (a << 24) | (b << 16) | (g << 8) | r;
}

static inline uint16_t pack_yaw_u16(float yaw) {
    const float two_pi = 6.28318530717958647692f;
    float t = fmodf(yaw, two_pi);
    if (t < 0.0f) t += two_pi;
    return (uint16_t)((t / two_pi) * 65535.0f + 0.5f);
}

static uint32_t rng_next(TdGame *g) {
    uint32_t x = g->rng ? g->rng : 0x51A7BEEFu;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g->rng = x;
    return x;
}

static float rng_f01(TdGame *g) {
    return (float)(rng_next(g) & 0x00FFFFFFu) * (1.0f / 16777216.0f);
}

static float rng_range(TdGame *g, float lo, float hi) {
    return lo + (hi - lo) * rng_f01(g);
}

static void push_sound(TdGame *g, int snd_id) {
    uint32_t next = (g->snd_tail + 1u) % TD_MAX_SND_Q;
    if (next == g->snd_head) return;
    g->snd_q[g->snd_tail] = snd_id;
    g->snd_tail = next;
}

int td_game_pop_sound(TdGame *g) {
    int s;
    if (!g || g->snd_head == g->snd_tail) return TD_SND_NONE;
    s = g->snd_q[g->snd_head];
    g->snd_head = (g->snd_head + 1u) % TD_MAX_SND_Q;
    return s;
}

/* ============================================================================
 * Tower & Map Catalogs
 * ============================================================================ */

static const TdTowerDef TOWERS[TD_TOWER_COUNT] = {
    /* GATLING — shreds Energy Shields & fast packs */
    { "GATLING TURRET", "GAT", "PHYS / SHLDS",  70,  5.5f,  12.5f, 0.24f, 24.0f, 0.0f,
      0xFF42C8FFu, 0xFF66EAFFu },
    /* CANNON — explosive physical AoE */
    { "MORTAR CANNON",  "CAN", "AOE SPLASH",   105,  6.3f,  46.0f, 1.30f, 15.0f, 2.70f,
      0xFF3882FFu, 0xFF68B8FFu },
    /* CRYO — slow + stealth reveal + blink lock */
    { "CRYO EMITTER",   "CRY", "SLOW + SCAN",   90,  5.2f,   9.5f, 0.74f, 18.0f, 2.45f,
      0xFFFFE670u, 0xFFFFF4B8u },
    /* TESLA — anti-armor chain lightning */
    { "TESLA COIL",     "TES", "ANTI-ARMOR",   130,  5.8f,  29.0f, 0.84f,  0.0f, 0.0f,
      0xFFFF88A8u, 0xFFFFCCEEu },
    /* SNIPER — long-range armor-piercing priority killer */
    { "RAIL SNIPER",    "SNP", "PRIORITY KILL",145, 11.8f, 102.0f, 1.85f,  0.0f, 0.0f,
      0xFF88FF64u, 0xFFC4FFAAu },
    /* FLAMER — reveals stealth + melts armor (+25% dmg taken) */
    { "PLASMA FLAMER",  "FLM", "MELT + SCAN",  100,  4.4f,  17.0f, 0.37f, 13.5f, 1.70f,
      0xFF3060FFu, 0xFF55C8FFu }
};

static const TdMapInfo MAPS[TD_MAP_COUNT] = {
    { "OUTPOST ALPHA",   "STARPORT HANGAR & COOLANT CHANNELS", "TUTORIAL: ONE NEW COUNTER PER WAVE",
      0xFF4C443Eu, 0xFF564D46u, 0xFF282E38u, 0xFF313844u, 0xFF748494u, 0xFF625A54u, 0xFF7A5620u, 190 },
    { "CANYON CANAL",    "HYDRO-PLANT TWIN CROSSINGS",         "DUAL BRIDGES OVER RIVER",
      0xFF464C40u, 0xFF4F5648u, 0xFF283034u, 0xFF313A3Fu, 0xFF708A78u, 0xFF5A6258u, 0xFF6A681Eu, 155 },
    { "CRYO VAULT",      "SUB-ZERO NITROGEN CHASM",            "DUAL PORTAL X-CROSSOVER",
      0xFF5C5248u, 0xFF685C52u, 0xFF36363Cu, 0xFF404048u, 0xFF9AA89Au, 0xFF6A5E54u, 0xFF9C7222u, 165 },
    { "MAGMA FOUNDRY",   "MOLTEN SMELTER BRIDGES",             "270-DEGREE CORE PENINSULA",
      0xFF3A3A44u, 0xFF444450u, 0xFF222430u, 0xFF2A2C3Au, 0xFF666E82u, 0xFF464856u, 0xFF1E52CCu, 175 },
    { "SINGULARITY LAB", "QUANTUM 3-TIER CITADEL",             "TWIN LANES AROUND ARCHON",
      0xFF463B48u, 0xFF504452u, 0xFF262230u, 0xFF302B3Cu, 0xFF826C86u, 0xFF5E4E5Cu, 0xFF8E2A6Au, 185 },
    { "HIVE CITADEL",    "CRIMSON ALIEN BREACH FINALE",        "TWIN HIVE PORTALS + BOSSES",
      0xFF3B3444u, 0xFF443C4Eu, 0xFF241E2Eu, 0xFF2D2638u, 0xFF6C627Eu, 0xFF543C4Eu, 0xFF286C2Eu, 195 }
};

const TdTowerDef *td_tower_def(int kind) {
    if (kind < 0 || kind >= TD_TOWER_COUNT) kind = 0;
    return &TOWERS[kind];
}

const TdMapInfo *td_map_info(int map_idx) {
    if (map_idx < 0 || map_idx >= (int)TD_MAP_COUNT) map_idx = 0;
    return &MAPS[map_idx];
}

const char *td_wave_preview_text(const TdGame *g, int wave_idx) {
    static const char *PREVIEWS[TD_WAVES_PER_MAP] = {
        "NEXT W1: SWARMERS - FIRST CONTACT",
        "NEXT W2: RUNNERS + STALKERS - SPEED",
        "NEXT W3: ARMORED TROOPERS - HEAVY PLATING",
        "NEXT W4: SHIELDERS + BLINKERS - ENERGY / PHASE",
        "NEXT W5: SPLITTERS + CLOAKED - BROOD / STEALTH",
        "NEXT W6: DISRUPTORS + HEALERS - SUPPORT",
        "NEXT W7: BRUTES + COMBINED ARMS",
        "NEXT W8: HIVE MATRIARCH BOSS"
    };
    if (!g) return PREVIEWS[0];
    if (wave_idx < 0) wave_idx = 0;
    if (wave_idx < TD_WAVES_PER_MAP) return PREVIEWS[wave_idx];
    return "NEXT ENDLESS WAVE: APEX BOSS + MIXED ELITES!";
}

const char *td_wave_counter_text(const TdGame *g, int wave_idx) {
    static const char *COUNTERS[TD_WAVES_PER_MAP] = {
        "COUNTER: BUILD GATLING NEAR THE PATH",
        "COUNTER: GATLING + HERO FOCUS FIRE",
        "WEAK TO ENERGY: TESLA / FLAMER / SNIPER",
        "SHIELDS: PHYSICAL. BLINKS: CRYO / EMP",
        "SPLIT: CRYO FIRST. CLOAK: SCAN / FLAMER",
        "SUPPORT: SNIPE. JAM: OVERCLOCK / EMP",
        "BRUTES: FLAMER MELT + FOCUS FIRE",
        "BOSS: PHYSICAL SHIELD BREAK + EMP"
    };
    (void)g;
    if (wave_idx < 0) wave_idx = 0;
    if (wave_idx < TD_WAVES_PER_MAP) return COUNTERS[wave_idx];
    return "ENDLESS: ROTATE COUNTERS + SAVE FOR MK3!";
}

const char *td_creep_counter_text(int kind) {
    switch (kind) {
        case TD_CREEP_SWARMER:   return "SWARMERS: RAPID GATLING + HERO FIRE";
        case TD_CREEP_RUNNER:    return "RUNNERS: FAST! USE GATLING NEAR THE CORE";
        case TD_CREEP_STALKER:   return "STALKERS: FOCUS FIRE + CANNON SPLASH";
        case TD_CREEP_ARMORED:   return "ARMORED: PHYSICAL RESIST - USE TESLA / FLAMER";
        case TD_CREEP_SHIELDER:  return "SHIELDED: ENERGY RESISTS - USE GATLING / CANNON";
        case TD_CREEP_BLINKER:   return "BLINKER: CRYO SLOW OR EMP STOPS TELEPORTS";
        case TD_CREEP_SPLITTER:  return "SPLITTER: CRYO BEFORE KILL - THEN AOE";
        case TD_CREEP_CLOAKED:   return "CLOAKED: HERO SCAN / CRYO / FLAMER REVEALS";
        case TD_CREEP_DISRUPTOR: return "DISRUPTOR: SNIPE IT / STAND BY TOWER / EMP";
        case TD_CREEP_HEALER:    return "HEALER: SNIPE FIRST - BURST BEFORE IT HEALS";
        case TD_CREEP_BRUTE:     return "BRUTE: FLAMER MELT + TESLA / MK3 SNIPER";
        case TD_CREEP_BOSS:      return "MATRIARCH: PHYS BREAKS SHIELD - EMP JAM ROAR";
        default:                 return "NEW ENEMY: CHECK WAVE INTEL FOR ITS COUNTER";
    }
}

int td_tutorial_waiting_for_build(const TdGame *g) {
    if (!g || g->map_idx != 0 || g->wave != 0 || g->wave_active) return 0;
    for (int i = 0; i < (int)TD_MAX_TOWERS; ++i) {
        if (g->towers[i].active) return 0;
    }
    return 1;
}

int td_early_wave_bonus(const TdGame *g) {
    int b;
    if (!g || g->wave_active) return 0;
    b = (int)(g->wave_prep_timer * 2.4f + 0.5f);
    if (b < 8) b = 8;
    if (b > 20) b = 20;
    return b;
}

int td_creep_is_targetable(const TdCreep *cr, int tower_level) {
    if (!cr || !cr->active) return 0;
    if (cr->kind != TD_CREEP_CLOAKED) return 1;
    if (tower_level >= 3) return 1; /* MK3 towers have integrated sensor arrays! */
    return (cr->revealed_timer > 0.0f) ? 1 : 0;
}

int td_tower_upgrade_cost(const TdTower *t) {
    const TdTowerDef *d;
    if (!t || !t->active || t->level >= 3u) return 0;
    d = td_tower_def((int)t->kind);
    return (t->level == 1u) ? (int)((float)d->cost * 1.35f + 0.5f) : (int)((float)d->cost * 2.10f + 0.5f);
}

int td_tower_sell_value(const TdTower *t) {
    if (!t || !t->active) return 0;
    return (t->invested_gold * 65) / 100;
}

float td_tower_range(const TdTower *t) {
    const TdTowerDef *d;
    if (!t) return 5.0f;
    d = td_tower_def((int)t->kind);
    return d->range * (1.0f + (float)(t->level - 1u) * 0.13f);
}

float td_tower_damage(const TdTower *t) {
    const TdTowerDef *d;
    if (!t) return 10.0f;
    d = td_tower_def((int)t->kind);
    return d->damage * (t->level == 1u ? 1.0f : (t->level == 2u ? 1.58f : 2.38f));
}

float td_tower_fire_interval(const TdTower *t) {
    const TdTowerDef *d;
    float base;
    if (!t) return 0.5f;
    d = td_tower_def((int)t->kind);
    base = d->fire_interval * (t->level == 1u ? 1.0f : (t->level == 2u ? 0.86f : 0.74f));
    if (t->overclock_t > 0.0f) base *= 0.76f; /* +31% fire rate when boosted by an Engineer! */
    return base;
}

int td_joined_count(const TdGame *g) {
    int n = 0;
    if (!g) return 0;
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        if (g->players[p].joined) ++n;
    }
    return n;
}

/* ============================================================================
 * Roster & Input Helpers
 * ============================================================================ */

static const uint32_t DEFAULT_PLAYER_TINTS[TD_MAX_PLAYERS] = {
    0xFF00E6FFu, /* Markus yellow */
    0xFFFFF000u, /* Oliver cyan */
    0xFF6EFF5Au, /* Patrik green */
    0xFFD26EFFu  /* Laura magenta */
};

void td_player_apply_roster(TdPlayer *p, const AbRosterEntry *e, int roster_idx) {
    if (!p) return;
    p->roster_idx = roster_idx;
    if (!e) {
        int num = (roster_idx >= 0 && roster_idx < 9) ? (roster_idx + 1) : 1;
        snprintf(p->name, sizeof(p->name), "P%d", num);
        snprintf(p->initial, sizeof(p->initial), "%d", num);
        p->color_r = 255; p->color_g = 230; p->color_b = 0;
    } else {
        snprintf(p->name, sizeof(p->name), "%s", e->name);
        snprintf(p->initial, sizeof(p->initial), "%s", e->initial);
        p->color_r = e->r; p->color_g = e->g; p->color_b = e->b;
        p->pad_slot = e->pad_slot;
    }
    p->tint_abgr = td_rgba(p->color_r, p->color_g, p->color_b, 255u);
    p->ring_abgr = td_rgba(p->color_r, p->color_g, p->color_b, 255u);
}

void td_merge_input(TdPlayerInput *dst, const TdPlayerInput *src) {
    if (!dst || !src) return;
    if (fabsf(src->move_x) > fabsf(dst->move_x)) dst->move_x = src->move_x;
    if (fabsf(src->move_y) > fabsf(dst->move_y)) dst->move_y = src->move_y;
    dst->build_pressed      |= src->build_pressed;
    dst->sell_pressed       |= src->sell_pressed;
    dst->tower_next_pressed |= src->tower_next_pressed;
    dst->tower_prev_pressed |= src->tower_prev_pressed;
    dst->ability_pressed    |= src->ability_pressed;
    dst->speed_pressed      |= src->speed_pressed;
    dst->wave_pressed       |= src->wave_pressed;
    dst->confirm_pressed    |= src->confirm_pressed;
    dst->cancel_pressed     |= src->cancel_pressed;
    dst->start_pressed      |= src->start_pressed;
    dst->up_pressed         |= src->up_pressed;
    dst->down_pressed       |= src->down_pressed;
    dst->left_pressed       |= src->left_pressed;
    dst->right_pressed      |= src->right_pressed;
    if (src->direct_tower_sel > 0) dst->direct_tower_sel = src->direct_tower_sel;
    if (src->pointer_tap) {
        dst->pointer_tap = 1;
        dst->pointer_wx = src->pointer_wx;
        dst->pointer_wy = src->pointer_wy;
    }
    if (src->pointer_alt) {
        dst->pointer_alt = 1;
        dst->pointer_wx = src->pointer_wx;
        dst->pointer_wy = src->pointer_wy;
    }
}

void td_merge_phone_pads(TdPlayerInput in[TD_MAX_PLAYERS],
                         const TdPlayerInput pad_in[AB_ROSTER_SIZE]) {
    if (!in || !pad_in) return;
    for (int s = 0; s < AB_ROSTER_SIZE; ++s) td_merge_input(&in[0], &pad_in[s]);
}

void td_game_sync_controllers(TdGame *g, const AbControllerInfo pads[AB_ROSTER_SIZE]) {
    if (!g || !pads) return;
    memcpy(g->controllers, pads, sizeof(g->controllers));
    ab_roster_resolve(&g->roster, g->controllers);
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        int ridx = g->players[p].roster_idx;
        g->players[p].pad_slot = (ridx >= 0 && ridx < AB_ROSTER_SIZE)
                               ? g->roster.entries[ridx].pad_slot : -1;
    }
}

/* ============================================================================
 * Visual FX, Beams, Popups, Static Lights & Props
 * ============================================================================ */

static void set_event_banner(TdGame *g, const char *txt, float dur, uint32_t col) {
    snprintf(g->event_banner, sizeof(g->event_banner), "%s", txt ? txt : "");
    g->event_banner_timer = dur;
    g->event_banner_col = col;
}

static void spawn_fx(TdGame *g, uint16_t mesh_id, float x, float y, float z,
                     float vx, float vy, float vz, float s0, float s1, float life, uint32_t abgr) {
    TdFx *slot = NULL;
    for (uint32_t i = 0u; i < TD_MAX_FX; ++i) {
        if (!g->fx[i].active) { slot = &g->fx[i]; break; }
    }
    if (!slot) slot = &g->fx[rng_next(g) % TD_MAX_FX];
    slot->active  = 1u;
    slot->mesh_id = mesh_id;
    slot->x = x; slot->y = y; slot->z = z;
    slot->vx = vx; slot->vy = vy; slot->vz = vz;
    slot->scale0 = s0; slot->scale1 = s1;
    slot->yaw = rng_f01(g) * 6.2831853f;
    slot->age = 0.0f;
    slot->life = life > 0.02f ? life : 0.02f;
    slot->abgr = abgr;
}

static void spawn_beam(TdGame *g, float x0, float y0, float z0,
                       float x1, float y1, float z1, float life, float width, uint32_t abgr) {
    TdBeam *slot = NULL;
    for (uint32_t i = 0u; i < TD_MAX_BEAMS; ++i) {
        if (!g->beams[i].active) { slot = &g->beams[i]; break; }
    }
    if (!slot) slot = &g->beams[rng_next(g) % TD_MAX_BEAMS];
    slot->active = 1u;
    slot->x0 = x0; slot->y0 = y0; slot->z0 = z0;
    slot->x1 = x1; slot->y1 = y1; slot->z1 = z1;
    slot->age = 0.0f;
    slot->life = life;
    slot->width = width;
    slot->abgr = abgr;
}

static void spawn_pool(TdGame *g, int is_fire, int owner_idx, float x, float y, float radius, float dur, float dps) {
    TdPool *slot = NULL;
    for (uint32_t i = 0u; i < TD_MAX_POOLS; ++i) {
        if (!g->pools[i].active) { slot = &g->pools[i]; break; }
    }
    if (!slot) slot = &g->pools[0];
    slot->active    = 1u;
    slot->is_fire   = (uint8_t)(is_fire ? 1u : 0u);
    slot->owner_idx = (uint8_t)owner_idx;
    slot->x = x; slot->y = y;
    slot->z = mk_sample_ground_z(&g->world, x, y);
    slot->radius  = radius;
    slot->timer   = dur;
    slot->tick_cd = 0.12f;
    slot->dps     = dps;
}

static void spawn_popup(TdGame *g, float x, float y, float z, const char *txt, uint32_t abgr) {
    TdPopup *slot = NULL;
    for (uint32_t i = 0u; i < TD_MAX_POPUPS; ++i) {
        if (!g->popups[i].active) { slot = &g->popups[i]; break; }
    }
    if (!slot) slot = &g->popups[0];
    slot->active = 1u;
    slot->wx = x; slot->wy = y; slot->wz = z;
    slot->age = 0.0f;
    slot->life = 1.15f;
    slot->abgr = abgr;
    snprintf(slot->text, sizeof(slot->text), "%s", txt ? txt : "");
}

static void add_map_light(TdGame *g, float x, float y, float z, float rad,
                          float r, float gg, float b, float intensity) {
    MK_Light *l;
    if (g->static_light_count >= TD_MAX_STATIC_L) return;
    l = &g->static_lights[g->static_light_count++];
    l->wx = x; l->wy = y; l->wz = z;
    l->radius = rad;
    l->r = r; l->g = gg; l->b = b;
    l->intensity = intensity;
}

static void add_map_prop(TdGame *g, uint16_t mesh_id, float x, float y, float z,
                         float scale, float yaw, uint32_t abgr) {
    TdProp *pr;
    if (g->prop_count >= (int)TD_MAX_PROPS) return;
    pr = &g->props[g->prop_count++];
    pr->active = 1u;
    pr->mesh_id = mesh_id;
    pr->x = x; pr->y = y; pr->z = z;
    pr->scale = scale;
    pr->yaw = yaw;
    pr->abgr = abgr;
}

/* ============================================================================
 * Terrain Painting & 6 Distinct Hand-Crafted 38x24 Arenas
 * ============================================================================ */

static void set_tile_col(TdGame *g, uint32_t tx, uint32_t ty, uint32_t col) {
    if (tx >= TD_MAP_W || ty >= TD_MAP_H) return;
    g->tile_colors[ty * TD_MAP_W + tx] = col;
    g->tile_colors_dirty = 1;
}

static void set_tile_wall(TdGame *g, uint32_t tx, uint32_t ty, uint8_t flags, float h, uint32_t col_style) {
    if (tx >= TD_MAP_W || ty >= TD_MAP_H) return;
    mk_set_tile(&g->world, tx, ty, flags);
    mk_set_tile_height(&g->world, tx, ty, h);
    g->cell_kind[ty * TD_MAP_W + tx] = TD_CELL_DECOR;
    set_tile_col(g, tx, ty, col_style);
}

static void fill_liquid_rect(TdGame *g, uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1, uint32_t liq_col) {
    for (uint32_t y = y0; y <= y1 && y < TD_MAP_H; ++y) {
        for (uint32_t x = x0; x <= x1 && x < TD_MAP_W; ++x) {
            uint32_t idx = y * TD_MAP_W + x;
            if (g->cell_kind[idx] == TD_CELL_PATH || g->cell_kind[idx] == TD_CELL_SPAWN ||
                g->cell_kind[idx] == TD_CELL_CORE || g->cell_kind[idx] == TD_CELL_PAD) continue;
            mk_set_tile(&g->world, x, y, 0u); /* non-walkable moat */
            mk_set_tile_height(&g->world, x, y, -0.36f);
            g->cell_kind[idx] = TD_CELL_DECOR;
            set_tile_col(g, x, y, liq_col);
        }
    }
}

static void place_pad(TdGame *g, int tx, int ty, uint32_t pad_col) {
    uint32_t idx;
    if (tx <= 1 || ty <= 1 || tx >= (int)TD_MAP_W - 2 || ty >= (int)TD_MAP_H - 2) return;
    idx = (uint32_t)ty * TD_MAP_W + (uint32_t)tx;
    if (g->cell_kind[idx] == TD_CELL_PATH || g->cell_kind[idx] == TD_CELL_SPAWN ||
        g->cell_kind[idx] == TD_CELL_CORE) return;
    g->cell_kind[idx] = TD_CELL_PAD;
    mk_set_tile(&g->world, (uint32_t)tx, (uint32_t)ty, MK_TILE_WALKABLE);
    mk_set_tile_height(&g->world, (uint32_t)tx, (uint32_t)ty, 0.18f);
    set_tile_col(g, (uint32_t)tx, (uint32_t)ty, pad_col);
}

static void carve_lane_road(TdGame *g, const TdLane *ln, const TdMapInfo *mi) {
    for (int s = 0; s + 1 < ln->count; ++s) {
        int x0 = (int)floorf(ln->wx[s]),     y0 = (int)floorf(ln->wy[s]);
        int x1 = (int)floorf(ln->wx[s + 1]), y1 = (int)floorf(ln->wy[s + 1]);
        int dx = (x1 > x0) ? 1 : (x1 < x0 ? -1 : 0);
        int dy = (y1 > y0) ? 1 : (y1 < y0 ? -1 : 0);
        int x = x0, y = y0;
        for (int step = 0; step < 80; ++step) {
            /* 2-tile wide smooth tactical road centered on waypoint line */
            for (int oy = -1; oy <= 0; ++oy) {
                for (int ox = -1; ox <= 0; ++ox) {
                    int tx = x + ox, ty = y + oy;
                    if (tx >= 1 && ty >= 1 && tx < (int)TD_MAP_W - 1 && ty < (int)TD_MAP_H - 1) {
                        uint32_t idx = (uint32_t)ty * TD_MAP_W + (uint32_t)tx;
                        g->cell_kind[idx] = TD_CELL_PATH;
                        mk_set_tile(&g->world, (uint32_t)tx, (uint32_t)ty, MK_TILE_WALKABLE);
                        mk_set_tile_height(&g->world, (uint32_t)tx, (uint32_t)ty, 0.0f);
                        set_tile_col(g, (uint32_t)tx, (uint32_t)ty,
                                     ((tx + ty) & 1) ? mi->path_alt_abgr : mi->path_abgr);
                    }
                }
            }
            if (x == x1 && y == y1) break;
            if (x != x1) x += dx;
            else if (y != y1) y += dy;
        }
    }
    /* Mark portal spawn and core endpoints */
    if (ln->count >= 2) {
        int sx = clampi((int)floorf(ln->wx[0]), 1, (int)TD_MAP_W - 2);
        int sy = clampi((int)floorf(ln->wy[0]), 1, (int)TD_MAP_H - 2);
        int cx = clampi((int)floorf(ln->wx[ln->count - 1]), 1, (int)TD_MAP_W - 2);
        int cy = clampi((int)floorf(ln->wy[ln->count - 1]), 1, (int)TD_MAP_H - 2);
        g->cell_kind[(uint32_t)sy * TD_MAP_W + (uint32_t)sx] = TD_CELL_SPAWN;
        g->cell_kind[(uint32_t)cy * TD_MAP_W + (uint32_t)cx] = TD_CELL_CORE;
        set_tile_col(g, (uint32_t)sx, (uint32_t)sy, td_rgba(175, 48, 165, 255));
        set_tile_col(g, (uint32_t)cx, (uint32_t)cy, td_rgba(52, 168, 225, 255));
        g->core_x = ln->wx[ln->count - 1] - 0.5f;
        g->core_y = ln->wy[ln->count - 1] - 0.5f;
        g->core_z = 0.0f;
    }
}

/* Auto-populate clean elevated build pads flanking every lane bend & straightaway */
static void place_pads_along_lanes(TdGame *g, const TdMapInfo *mi) {
    /* Place well-spaced strategic turret pads (never touching each other) flanking every lane */
    for (int ty = 3; ty < (int)TD_MAP_H - 3; ++ty) {
        for (int tx = 3; tx < (int)TD_MAP_W - 3; ++tx) {
            uint32_t idx = (uint32_t)ty * TD_MAP_W + (uint32_t)tx;
            int near_path = 0, near_special = 0, near_pad = 0;
            if (g->cell_kind[idx] != TD_CELL_DECOR) continue;
            if (!(mk_get_tile(&g->world, tx, ty) & MK_TILE_WALKABLE)) continue;
            if (g->world.tile_height[idx] < -0.05f) continue;
            for (int oy = -1; oy <= 1; ++oy) {
                for (int ox = -1; ox <= 1; ++ox) {
                    int nx = tx + ox, ny = ty + oy;
                    uint8_t ck;
                    if (nx < 0 || ny < 0 || nx >= (int)TD_MAP_W || ny >= (int)TD_MAP_H) continue;
                    ck = g->cell_kind[(uint32_t)ny * TD_MAP_W + (uint32_t)nx];
                    if (ck == TD_CELL_PATH) near_path = 1;
                    if (ck == TD_CELL_SPAWN || ck == TD_CELL_CORE) near_special = 1;
                    if (ck == TD_CELL_PAD) near_pad = 1;
                }
            }
            if (near_path && !near_special && !near_pad) {
                place_pad(g, tx, ty, mi->pad_abgr);
            }
        }
    }
}

static void add_lane_pt(TdLane *ln, float x, float y) {
    if (ln->count >= (int)TD_MAX_WAYPOINTS) return;
    ln->wx[ln->count] = x;
    ln->wy[ln->count] = y;
    ln->count++;
}

static void weather_floors(TdGame *g) {
    for (uint32_t y = 1u; y < TD_MAP_H - 1u; ++y) {
        for (uint32_t x = 1u; x < TD_MAP_W - 1u; ++x) {
            uint32_t idx = y * TD_MAP_W + x;
            uint32_t c = g->tile_colors[idx];
            uint32_t a = (c >> 24) & 0xFFu;
            uint32_t h;
            int delta;
            if (a != 0xFFu && a != 0x00u) continue; /* preserve MK_TSTYLE_* */
            if (g->world.tile_height[idx] < -0.05f) continue; /* preserve liquid */
            if (g->cell_kind[idx] == TD_CELL_PAD || g->cell_kind[idx] == TD_CELL_SPAWN ||
                g->cell_kind[idx] == TD_CELL_CORE) continue;
            h = (x * 73856093u) ^ (y * 19349663u) ^ ((uint32_t)g->map_idx * 83492791u);
            h ^= h >> 13; h *= 0x5BD1E995u; h ^= h >> 15;
            delta = (int)(h % 13u) - 6;
            {
                int r = clampi((int)(c & 0xFFu) + delta, 12, 245);
                int gg = clampi((int)((c >> 8) & 0xFFu) + delta, 12, 245);
                int b = clampi((int)((c >> 16) & 0xFFu) + delta, 12, 245);
                g->tile_colors[idx] = td_rgba((uint32_t)r, (uint32_t)gg, (uint32_t)b, 255u);
            }
        }
    }
    g->tile_colors_dirty = 1;
}

static void build_map_geometry(TdGame *g, int map_idx) {
    const TdMapInfo *mi = td_map_info(map_idx);
    MK_World *w = &g->world;

    /* 1. Base walkable floor */
    for (uint32_t y = 0u; y < TD_MAP_H; ++y) {
        for (uint32_t x = 0u; x < TD_MAP_W; ++x) {
            uint32_t idx = y * TD_MAP_W + x;
            g->cell_kind[idx] = TD_CELL_DECOR;
            g->cell_tower[idx] = -1;
            mk_set_tile(w, x, y, MK_TILE_WALKABLE);
            mk_set_tile_height(w, x, y, 0.0f);
            set_tile_col(g, x, y, ((x + y) & 1u) ? mi->floor_alt_abgr : mi->floor_abgr);
        }
    }
    /* Perimeter bulkheads */
    for (uint32_t x = 0u; x < TD_MAP_W; ++x) {
        set_tile_wall(g, x, 0u, MK_TILE_HIGH_COVER, 0.0f, mi->wall_abgr);
        set_tile_wall(g, x, TD_MAP_H - 1u, MK_TILE_HIGH_COVER, 0.0f, mi->wall_abgr);
    }
    for (uint32_t y = 0u; y < TD_MAP_H; ++y) {
        set_tile_wall(g, 0u, y, MK_TILE_HIGH_COVER, 0.0f, mi->wall_abgr);
        set_tile_wall(g, TD_MAP_W - 1u, y, MK_TILE_HIGH_COVER, 0.0f, mi->wall_abgr);
    }

    g->lane_count = 0;
    memset(g->lanes, 0, sizeof(g->lanes));

    /* 2. Bespoke Lanes, Basins, Cover Architecture & Scenic Props per Map */
    if (map_idx == 0) {
        /* MAP 1: OUTPOST ALPHA — sweeping S-curve through Starport Hangar */
        TdLane *l0 = &g->lanes[0];
        g->lane_count = 1;
        add_lane_pt(l0,  3.0f, 19.0f);
        add_lane_pt(l0, 12.0f, 19.0f);
        add_lane_pt(l0, 12.0f,  6.0f);
        add_lane_pt(l0, 24.0f,  6.0f);
        add_lane_pt(l0, 24.0f, 18.0f);
        add_lane_pt(l0, 34.0f, 18.0f);
        add_lane_pt(l0, 34.0f, 11.0f);
        carve_lane_road(g, l0, mi);
        fill_liquid_rect(g, 2u, 2u, 7u, 11u, mi->liquid_abgr);
        fill_liquid_rect(g, 30u, 2u, 35u, 4u, mi->liquid_abgr);
        /* Shipping containers & sandbag barricades */
        set_tile_wall(g, 16u, 11u, MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(168, 72, 46, MK_TSTYLE_CONTAINER));
        set_tile_wall(g, 17u, 11u, MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(168, 72, 46, MK_TSTYLE_CONTAINER));
        set_tile_wall(g, 18u, 11u, MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(168, 72, 46, MK_TSTYLE_CONTAINER));
        set_tile_wall(g, 16u, 15u, MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(48, 108, 164, MK_TSTYLE_CONTAINER));
        set_tile_wall(g, 17u, 15u, MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(48, 108, 164, MK_TSTYLE_CONTAINER));
        set_tile_wall(g, 30u, 11u, MK_TILE_LOW_COVER, 0.0f, MK_TILE_RGBA_STYLE(146, 132, 102, MK_TSTYLE_SANDBAG_WALL));
        set_tile_wall(g, 30u, 12u, MK_TILE_LOW_COVER, 0.0f, MK_TILE_RGBA_STYLE(146, 132, 102, MK_TSTYLE_SANDBAG_WALL));
        add_map_prop(g, MK_MESH_SKIFF, 32.8f, 7.6f, 0.0f, 1.25f, -0.45f, td_rgba(128, 158, 186, 255));
        add_map_prop(g, MK_MESH_LAMP_POST, 9.0f, 14.5f, 0.0f, 1.1f, 0.0f, td_rgba(135, 162, 190, 255));
        add_map_prop(g, MK_MESH_LAMP_POST, 20.5f, 9.0f, 0.0f, 1.1f, 0.0f, td_rgba(135, 162, 190, 255));
        add_map_prop(g, MK_MESH_CRATE_STACK, 5.5f, 14.5f, 0.0f, 1.0f, 0.3f, td_rgba(162, 128, 86, 255));
        add_map_light(g,  9.0f, 14.5f, 3.2f, 13.0f, 0.80f, 0.92f, 1.00f, 3.8f);
        add_map_light(g, 20.5f,  9.0f, 3.2f, 13.0f, 1.00f, 0.86f, 0.65f, 3.8f);
        add_map_light(g, 33.5f, 11.0f, 3.0f, 14.0f, 0.40f, 0.88f, 1.00f, 4.4f);
        add_map_light(g,  3.5f, 18.5f, 2.8f, 11.0f, 0.98f, 0.36f, 0.86f, 3.6f);
    } else if (map_idx == 1) {
        /* MAP 2: CANYON CANAL — Dual lanes across Hydro-Plant Twin Bridges */
        TdLane *l0 = &g->lanes[0], *l1 = &g->lanes[1];
        g->lane_count = 2;
        add_lane_pt(l0,  3.0f, 18.0f);
        add_lane_pt(l0, 11.0f, 18.0f);
        add_lane_pt(l0, 11.0f, 16.0f);
        add_lane_pt(l0, 25.0f, 16.0f);
        add_lane_pt(l0, 25.0f, 12.0f);
        add_lane_pt(l0, 34.0f, 12.0f);
        add_lane_pt(l1,  3.0f,  6.0f);
        add_lane_pt(l1, 11.0f,  6.0f);
        add_lane_pt(l1, 11.0f,  8.0f);
        add_lane_pt(l1, 25.0f,  8.0f);
        add_lane_pt(l1, 25.0f, 12.0f);
        add_lane_pt(l1, 34.0f, 12.0f);
        carve_lane_road(g, l0, mi);
        carve_lane_road(g, l1, mi);
        /* Vertical emerald caustic river (carve_lane_road already protected the twin bridge tiles!) */
        fill_liquid_rect(g, 16u, 1u, 19u, 22u, mi->liquid_abgr);
        set_tile_wall(g, 6u, 11u, MK_TILE_LOW_COVER, 0.0f, MK_TILE_RGBA_STYLE(82, 138, 126, MK_TSTYLE_PUMP));
        set_tile_wall(g, 7u, 11u, MK_TILE_LOW_COVER, 0.0f, MK_TILE_RGBA_STYLE(82, 138, 126, MK_TSTYLE_PUMP));
        set_tile_wall(g, 29u, 6u, MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(110, 126, 120, MK_TSTYLE_PILLAR));
        set_tile_wall(g, 29u, 17u, MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(110, 126, 120, MK_TSTYLE_PILLAR));
        add_map_prop(g, MK_MESH_PIPE_ARCH, 17.5f, 11.5f, 0.0f, 1.25f, 1.57f, td_rgba(110, 172, 160, 255));
        add_map_prop(g, MK_MESH_LAMP_POST, 14.0f, 12.0f, 0.0f, 1.1f, 0.0f, td_rgba(110, 215, 190, 255));
        add_map_prop(g, MK_MESH_LAMP_POST, 22.0f, 12.0f, 0.0f, 1.1f, 0.0f, td_rgba(110, 215, 190, 255));
        add_map_light(g, 17.5f, 12.0f, 3.2f, 15.0f, 0.36f, 0.96f, 0.82f, 4.0f);
        add_map_light(g, 33.5f, 12.0f, 3.0f, 14.0f, 0.42f, 0.88f, 1.00f, 4.4f);
        add_map_light(g,  3.5f, 18.0f, 2.8f, 11.0f, 0.96f, 0.38f, 0.88f, 3.6f);
        add_map_light(g,  3.5f,  6.0f, 2.8f, 11.0f, 0.96f, 0.38f, 0.88f, 3.6f);
    } else if (map_idx == 2) {
        /* MAP 3: CRYO VAULT — Dual portals converging into central X-diamond killbox */
        TdLane *l0 = &g->lanes[0], *l1 = &g->lanes[1];
        g->lane_count = 2;
        add_lane_pt(l0,  3.0f, 19.0f);
        add_lane_pt(l0, 14.0f, 19.0f);
        add_lane_pt(l0, 14.0f, 12.0f);
        add_lane_pt(l0, 23.0f, 12.0f);
        add_lane_pt(l0, 23.0f,  5.0f);
        add_lane_pt(l0, 34.0f,  5.0f);
        add_lane_pt(l0, 34.0f, 12.0f);
        add_lane_pt(l1,  3.0f,  5.0f);
        add_lane_pt(l1, 14.0f,  5.0f);
        add_lane_pt(l1, 14.0f, 12.0f);
        add_lane_pt(l1, 23.0f, 12.0f);
        add_lane_pt(l1, 23.0f, 19.0f);
        add_lane_pt(l1, 34.0f, 19.0f);
        add_lane_pt(l1, 34.0f, 12.0f);
        carve_lane_road(g, l0, mi);
        carve_lane_road(g, l1, mi);
        fill_liquid_rect(g, 3u, 9u, 9u, 14u, mi->liquid_abgr);
        fill_liquid_rect(g, 17u, 2u, 20u, 7u, mi->liquid_abgr);
        fill_liquid_rect(g, 17u, 16u, 20u, 21u, mi->liquid_abgr);
        set_tile_wall(g, 28u, 11u, MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(110, 156, 196, MK_TSTYLE_SERVER_RACK));
        set_tile_wall(g, 29u, 11u, MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(110, 156, 196, MK_TSTYLE_SERVER_RACK));
        add_map_prop(g, MK_MESH_CONSOLE, 28.5f, 13.5f, 0.0f, 1.0f, 3.14f, td_rgba(120, 224, 255, 255));
        add_map_light(g, 18.5f, 12.0f, 3.4f, 16.0f, 0.56f, 0.90f, 1.00f, 4.4f);
        add_map_light(g, 33.5f, 12.0f, 3.0f, 14.0f, 0.45f, 0.92f, 1.00f, 4.4f);
        add_map_light(g,  3.5f, 19.0f, 2.8f, 11.0f, 0.98f, 0.35f, 0.88f, 3.6f);
        add_map_light(g,  3.5f,  5.0f, 2.8f, 11.0f, 0.98f, 0.35f, 0.88f, 3.6f);
    } else if (map_idx == 3) {
        /* MAP 4: MAGMA FOUNDRY — 270-degree loop around central smelter super-peninsula */
        TdLane *l0 = &g->lanes[0];
        g->lane_count = 1;
        add_lane_pt(l0,  3.0f, 12.0f);
        add_lane_pt(l0, 10.0f, 12.0f);
        add_lane_pt(l0, 10.0f, 19.0f);
        add_lane_pt(l0, 26.0f, 19.0f);
        add_lane_pt(l0, 26.0f,  5.0f);
        add_lane_pt(l0, 14.0f,  5.0f);
        add_lane_pt(l0, 14.0f, 12.0f);
        add_lane_pt(l0, 21.0f, 12.0f);
        add_lane_pt(l0, 21.0f,  9.0f);
        add_lane_pt(l0, 34.0f,  9.0f);
        add_lane_pt(l0, 34.0f, 15.0f);
        carve_lane_road(g, l0, mi);
        fill_liquid_rect(g, 2u, 2u, 7u, 8u, mi->liquid_abgr);
        fill_liquid_rect(g, 2u, 15u, 6u, 21u, mi->liquid_abgr);
        fill_liquid_rect(g, 29u, 16u, 35u, 21u, mi->liquid_abgr);
        set_tile_wall(g, 18u, 15u, MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(182, 92, 42, MK_TSTYLE_FORGE_MACH));
        set_tile_wall(g, 19u, 15u, MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(182, 92, 42, MK_TSTYLE_FORGE_MACH));
        add_map_prop(g, MK_MESH_PIPE_ARCH, 18.0f, 19.0f, 0.0f, 1.2f, 0.0f, td_rgba(165, 92, 54, 255));
        add_map_light(g, 18.0f, 12.0f, 3.2f, 16.0f, 1.00f, 0.56f, 0.22f, 4.4f);
        add_map_light(g,  5.0f,  5.0f, 2.2f, 12.0f, 1.00f, 0.40f, 0.16f, 3.8f);
        add_map_light(g, 33.5f, 15.0f, 3.0f, 14.0f, 0.42f, 0.88f, 1.00f, 4.4f);
        add_map_light(g,  3.5f, 12.0f, 2.8f, 11.0f, 0.98f, 0.35f, 0.88f, 3.6f);
    } else if (map_idx == 4) {
        /* MAP 5: SINGULARITY LAB — Twin concentric orbital lanes around central Archon Core */
        TdLane *l0 = &g->lanes[0], *l1 = &g->lanes[1];
        g->lane_count = 2;
        add_lane_pt(l0,  3.0f, 12.0f);
        add_lane_pt(l0,  8.0f, 12.0f);
        add_lane_pt(l0,  8.0f, 20.0f);
        add_lane_pt(l0, 31.0f, 20.0f);
        add_lane_pt(l0, 31.0f, 12.0f);
        add_lane_pt(l0, 20.0f, 12.0f);
        add_lane_pt(l1,  3.0f, 12.0f);
        add_lane_pt(l1,  8.0f, 12.0f);
        add_lane_pt(l1,  8.0f,  4.0f);
        add_lane_pt(l1, 31.0f,  4.0f);
        add_lane_pt(l1, 31.0f, 12.0f);
        add_lane_pt(l1, 20.0f, 12.0f);
        carve_lane_road(g, l0, mi);
        carve_lane_road(g, l1, mi);
        fill_liquid_rect(g, 11u, 7u, 15u, 16u, mi->liquid_abgr);
        fill_liquid_rect(g, 33u, 3u, 35u, 20u, mi->liquid_abgr);
        set_tile_wall(g, 18u, 8u,  MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(162, 112, 224, MK_TSTYLE_ARCHON_CORE));
        set_tile_wall(g, 18u, 15u, MK_TILE_HIGH_COVER, 0.0f, MK_TILE_RGBA_STYLE(162, 112, 224, MK_TSTYLE_ARCHON_CORE));
        add_map_light(g, 19.5f, 12.0f, 3.4f, 16.0f, 0.72f, 0.56f, 1.00f, 4.6f);
        add_map_light(g, 13.0f, 12.0f, 2.4f, 12.0f, 0.82f, 0.36f, 1.00f, 3.6f);
        add_map_light(g,  3.5f, 12.0f, 2.8f, 11.0f, 0.98f, 0.35f, 0.88f, 3.6f);
    } else {
        /* MAP 6: HIVE CITADEL — Twin organic breach portals assaulting fortified eastern bastion */
        TdLane *l0 = &g->lanes[0], *l1 = &g->lanes[1];
        g->lane_count = 2;
        add_lane_pt(l0,  3.0f, 19.0f);
        add_lane_pt(l0, 11.0f, 19.0f);
        add_lane_pt(l0, 11.0f, 14.0f);
        add_lane_pt(l0, 21.0f, 14.0f);
        add_lane_pt(l0, 21.0f, 19.0f);
        add_lane_pt(l0, 29.0f, 19.0f);
        add_lane_pt(l0, 29.0f, 12.0f);
        add_lane_pt(l0, 34.0f, 12.0f);
        add_lane_pt(l1,  3.0f,  5.0f);
        add_lane_pt(l1, 11.0f,  5.0f);
        add_lane_pt(l1, 11.0f, 10.0f);
        add_lane_pt(l1, 21.0f, 10.0f);
        add_lane_pt(l1, 21.0f,  5.0f);
        add_lane_pt(l1, 29.0f,  5.0f);
        add_lane_pt(l1, 29.0f, 12.0f);
        add_lane_pt(l1, 34.0f, 12.0f);
        carve_lane_road(g, l0, mi);
        carve_lane_road(g, l1, mi);
        fill_liquid_rect(g, 3u, 9u, 7u, 14u, mi->liquid_abgr);
        fill_liquid_rect(g, 14u, 2u, 18u, 6u, mi->liquid_abgr);
        fill_liquid_rect(g, 14u, 17u, 18u, 21u, mi->liquid_abgr);
        set_tile_wall(g, 25u, 11u, MK_TILE_LOW_COVER, 0.0f, MK_TILE_RGBA_STYLE(146, 132, 102, MK_TSTYLE_SANDBAG_WALL));
        set_tile_wall(g, 25u, 12u, MK_TILE_LOW_COVER, 0.0f, MK_TILE_RGBA_STYLE(146, 132, 102, MK_TSTYLE_SANDBAG_WALL));
        add_map_prop(g, MK_MESH_ALIEN_NEST, 3.0f, 17.2f, 0.0f, 1.05f, 0.2f, td_rgba(210, 62, 195, 255));
        add_map_prop(g, MK_MESH_ALIEN_NEST, 3.0f,  6.8f, 0.0f, 1.05f, -0.2f, td_rgba(210, 62, 195, 255));
        add_map_light(g,  3.5f, 19.0f, 2.8f, 12.0f, 1.00f, 0.30f, 0.85f, 4.0f);
        add_map_light(g,  3.5f,  5.0f, 2.8f, 12.0f, 1.00f, 0.30f, 0.85f, 4.0f);
        add_map_light(g, 18.0f, 12.0f, 3.4f, 14.0f, 0.56f, 1.00f, 0.42f, 3.6f);
        add_map_light(g, 33.5f, 12.0f, 3.2f, 15.0f, 0.42f, 0.90f, 1.00f, 4.6f);
    }

    /* 3. Elevated turret build pads along all lanes + organic floor weathering */
    place_pads_along_lanes(g, mi);
    weather_floors(g);
}

/* ============================================================================
 * Wave Composition & Creep Spawning
 * ============================================================================ */

static void enqueue_spawn(TdGame *g, uint8_t kind, uint8_t lane, float delay, float hp_scale) {
    if (g->spawn_tail >= TD_MAX_SPAWN_Q) return;
    TdSpawnItem *it = &g->spawn_q[g->spawn_tail++];
    it->kind = kind;
    it->lane = (uint8_t)(lane % (uint8_t)(g->lane_count > 0 ? g->lane_count : 1));
    it->delay = delay;
    it->hp_scale = hp_scale;
}

static void build_wave_queue(TdGame *g) {
    int wv = g->wave;
    int mp = g->map_idx;
    int joined = td_joined_count(g);
    float coop_hp = 1.0f + (float)(joined > 1 ? joined - 1 : 0) * 0.32f;
    float coop_cnt = 1.0f + (float)(joined > 1 ? joined - 1 : 0) * 0.16f;
    float endless_mul = (wv >= TD_WAVES_PER_MAP) ? powf(1.28f, (float)(wv - TD_WAVES_PER_MAP + 1)) : 1.0f;
    int scaling_wave = (wv < TD_WAVES_PER_MAP) ? wv : TD_WAVES_PER_MAP - 1;
    float base_hp = (0.70f + (float)mp * 0.20f + (float)scaling_wave * 0.16f)
                    * coop_hp * endless_mul;
    float delay_scale = (mp == 0) ? 1.0f : fmaxf(0.75f, 1.0f - (float)mp * 0.05f);
    int is_boss_wave = ((wv + 1) % TD_WAVES_PER_MAP == 0);
    int n, i;

    g->spawn_head = 0u;
    g->spawn_tail = 0u;
    g->spawn_timer = (mp == 0) ? 0.80f : 0.25f;

    if (wv == 0) {
        /* First contact: one basic enemy, slowly spaced, with no speed or armor mix. */
        n = (int)((float)(6 + mp) * coop_cnt + 0.5f);
        for (i = 0; i < n; ++i) {
            enqueue_spawn(g, TD_CREEP_SWARMER, (uint8_t)i, 1.05f * delay_scale, base_hp);
        }
    } else if (wv == 1) {
        /* Speed is the second lesson; armored units do not appear until wave 3. */
        n = (int)((float)(6 + mp) * coop_cnt + 0.5f);
        for (i = 0; i < n; ++i) {
            uint8_t k = (i % 3 == 0) ? TD_CREEP_STALKER : TD_CREEP_RUNNER;
            enqueue_spawn(g, k, (uint8_t)i, 0.95f * delay_scale, base_hp);
        }
    } else if (wv == 2) {
        /* Armored plating gets its own wave and an explicit energy-counter lesson. */
        n = (int)((float)(6 + mp) * coop_cnt + 0.5f);
        for (i = 0; i < n; ++i) {
            uint8_t k = (i % 3 == 0) ? TD_CREEP_SWARMER : TD_CREEP_ARMORED;
            enqueue_spawn(g, k, (uint8_t)i, 0.90f * delay_scale, base_hp);
        }
    } else if (wv == 3) {
        /* Shields teach physical damage; Blinkers teach Cryo/EMP control. */
        n = (int)((float)(6 + mp) * coop_cnt + 0.5f);
        for (i = 0; i < n; ++i) {
            uint8_t k = (i % 3 == 0) ? TD_CREEP_BLINKER
                      : ((i % 3 == 1) ? TD_CREEP_SHIELDER : TD_CREEP_RUNNER);
            enqueue_spawn(g, k, (uint8_t)i, 0.85f * delay_scale, base_hp);
        }
    } else if (wv == 4) {
        /* Broods and stealth arrive after the basic damage lessons are established. */
        n = (int)((float)(6 + mp) * coop_cnt + 0.5f);
        for (i = 0; i < n; ++i) {
            uint8_t k = (i % 3 == 0) ? TD_CREEP_CLOAKED
                      : ((i % 3 == 1) ? TD_CREEP_SPLITTER : TD_CREEP_STALKER);
            enqueue_spawn(g, k, (uint8_t)i, 0.80f * delay_scale, base_hp);
        }
    } else if (wv == 5) {
        /* Support units are introduced before the large combined-arms push. */
        n = (int)((float)(6 + mp) * coop_cnt + 0.5f);
        for (i = 0; i < n; ++i) {
            uint8_t k;
            switch (i % 6) {
                case 0: case 4: k = TD_CREEP_DISRUPTOR; break;
                case 1:         k = TD_CREEP_HEALER; break;
                case 3:         k = TD_CREEP_SHIELDER; break;
                default:        k = TD_CREEP_ARMORED; break;
            }
            enqueue_spawn(g, k, (uint8_t)i, 0.78f * delay_scale, base_hp);
        }
    } else if (wv == 6) {
        /* Brutes lead a smaller combined-arms wave using every previously taught counter. */
        n = (int)((float)(8 + mp) * coop_cnt + 0.5f);
        for (i = 0; i < n; ++i) {
            uint8_t k;
            switch (i % 6) {
                case 0:         k = TD_CREEP_BRUTE; break;
                case 1:         k = TD_CREEP_DISRUPTOR; break;
                case 2:         k = TD_CREEP_CLOAKED; break;
                case 3:         k = TD_CREEP_SPLITTER; break;
                case 4:         k = TD_CREEP_HEALER; break;
                default:        k = TD_CREEP_SHIELDER; break;
            }
            enqueue_spawn(g, k, (uint8_t)i, 0.68f * delay_scale, base_hp * 1.05f);
        }
    } else {
        /* Boss finale: Outpost uses one boss and a small escort; later maps add pressure. */
        int bosses = 1 + (wv / TD_WAVES_PER_MAP) + (mp >= (int)TD_MAP_COUNT - 2 ? 1 : 0);
        int escorts = (int)((float)(6 + mp * 2) * coop_cnt + 0.5f);
        float boss_mul = is_boss_wave ? ((mp == 0) ? 0.90f : 1.15f) : 1.05f;
        if (bosses > 3) bosses = 3;
        for (i = 0; i < escorts / 2; ++i) {
            uint8_t k = (i % 3 == 0) ? TD_CREEP_SHIELDER
                      : ((i % 3 == 1) ? TD_CREEP_CLOAKED : TD_CREEP_SPLITTER);
            enqueue_spawn(g, k, (uint8_t)i, 0.62f * delay_scale, base_hp);
        }
        for (i = 0; i < bosses; ++i) {
            enqueue_spawn(g, TD_CREEP_BOSS, (uint8_t)i, 1.10f * delay_scale, base_hp * boss_mul);
            enqueue_spawn(g, TD_CREEP_HEALER, (uint8_t)i, 0.60f * delay_scale, base_hp);
            enqueue_spawn(g, TD_CREEP_DISRUPTOR, (uint8_t)(i + 1), 0.65f * delay_scale, base_hp);
        }
        for (i = 0; i < escorts / 2; ++i) {
            uint8_t k = (i % 3 == 0) ? TD_CREEP_BRUTE
                      : ((i % 3 == 1) ? TD_CREEP_BLINKER : TD_CREEP_ARMORED);
            enqueue_spawn(g, k, (uint8_t)(i + 1), 0.64f * delay_scale, base_hp);
        }
    }
}

static uint32_t alloc_creep_ent(TdGame *g, float x, float y, float z, float radius,
                                float hp, uint16_t mesh_id, uint16_t arch) {
    MK_World *w = &g->world;
    uint32_t id = UINT32_MAX;
    for (uint32_t i = TD_MAX_PLAYERS; i < w->entity_count; ++i) {
        if ((w->flags[i] & MK_ENT_ACTIVE) == 0u && w->team[i] != MK_TEAM_SQUAD) {
            id = i;
            break;
        }
    }
    if (id == UINT32_MAX) {
        id = mk_spawn_entity(w, x, y, z, 0.0f, 0.0f, 0.0f, radius, hp, 0.0f,
                             MK_TEAM_ENEMY, 0u, mesh_id, arch);
        if (id != UINT32_MAX) mk_anim_snap_pose(w, id);
        return id;
    }
    w->px[id] = x; w->py[id] = y; w->pz[id] = z;
    w->vx[id] = 0.0f; w->vy[id] = 0.0f; w->vz[id] = 0.0f;
    w->yaw[id] = 0.0f;
    w->radius[id] = radius;
    w->hp[id] = hp;
    w->cooldown[id] = 0.0f;
    w->team[id] = MK_TEAM_ENEMY;
    w->flags[id] = MK_ENT_ACTIVE | MK_ENT_ALIVE;
    w->mesh_id[id] = mesh_id;
    w->cold[id].max_hp = hp;
    w->cold[id].archetype = arch;
    mk_anim_snap_pose(w, id);
    return id;
}

static int spawn_creep(TdGame *g, uint8_t kind, uint8_t lane, float hp_scale,
                       int start_wp, float override_x, float override_y, int has_override) {
    int slot = -1;
    TdCreep *cr;
    const TdLane *ln;
    float sx, sy, sz, hp, shield = 0.0f, spd, sc, rad, abil_cd = 2.6f;
    uint16_t mesh;
    uint32_t tint;
    int bounty, cdmg;
    uint32_t eid;

    for (int i = 0; i < (int)TD_MAX_CREEPS; ++i) {
        if (!g->creeps[i].active) { slot = i; break; }
    }
    if (slot < 0) return -1;
    if (lane >= (uint8_t)g->lane_count) lane = 0u;
    ln = &g->lanes[lane];
    if (ln->count < 2) return -1;

    sx = has_override ? override_x : (ln->wx[0] - 0.5f + rng_range(g, -0.22f, 0.22f));
    sy = has_override ? override_y : (ln->wy[0] - 0.5f + rng_range(g, -0.22f, 0.22f));
    sz = mk_sample_ground_z(&g->world, sx, sy);

    switch (kind) {
        case TD_CREEP_RUNNER:
            hp = 48.0f; spd = 4.50f; sc = 0.88f; rad = 0.38f; bounty = 8; cdmg = 1;
            mesh = MK_MESH_ALIEN_BUG; tint = td_rgba(255, 228, 72, 255); break;
        case TD_CREEP_STALKER:
            hp = 105.0f; spd = 2.95f; sc = 1.04f; rad = 0.44f; bounty = 10; cdmg = 1;
            mesh = MK_MESH_ALIEN_BUG; tint = td_rgba(128, 245, 118, 255); break;
        case TD_CREEP_ARMORED:
            hp = 190.0f; spd = 2.15f; sc = 1.06f; rad = 0.46f; bounty = 13; cdmg = 2;
            mesh = MK_MESH_ENEMY; tint = td_rgba(116, 152, 206, 255); break;
        case TD_CREEP_SHIELDER:
            hp = 110.0f; shield = 145.0f; spd = 2.35f; sc = 1.04f; rad = 0.46f; bounty = 14; cdmg = 2;
            mesh = MK_MESH_RANGER; tint = td_rgba(78, 218, 255, 255); break;
        case TD_CREEP_BLINKER:
            hp = 115.0f; spd = 3.15f; sc = 0.98f; rad = 0.42f; bounty = 14; cdmg = 1; abil_cd = 1.2f;
            mesh = MK_MESH_ALIEN_BUG; tint = td_rgba(205, 92, 255, 255); break;
        case TD_CREEP_SPLITTER:
            hp = 165.0f; spd = 2.25f; sc = 1.16f; rad = 0.52f; bounty = 15; cdmg = 2;
            mesh = MK_MESH_ALIEN_BUG; tint = td_rgba(142, 255, 64, 255); break;
        case TD_CREEP_CLOAKED:
            hp = 112.0f; spd = 3.25f; sc = 0.96f; rad = 0.40f; bounty = 14; cdmg = 2;
            mesh = MK_MESH_CIVILIAN; tint = td_rgba(44, 78, 92, 255); break;
        case TD_CREEP_DISRUPTOR:
            hp = 175.0f; spd = 2.10f; sc = 1.08f; rad = 0.48f; bounty = 17; cdmg = 2; abil_cd = 3.4f;
            mesh = MK_MESH_TRADER; tint = td_rgba(255, 138, 36, 255); break;
        case TD_CREEP_HEALER:
            hp = 165.0f; spd = 2.25f; sc = 1.02f; rad = 0.46f; bounty = 16; cdmg = 1; abil_cd = 2.5f;
            mesh = MK_MESH_MEDIC; tint = td_rgba(84, 245, 212, 255); break;
        case TD_CREEP_BRUTE:
            hp = 460.0f; spd = 1.60f; sc = 1.22f; rad = 0.62f; bounty = 26; cdmg = 4;
            mesh = MK_MESH_ALIEN_BRUTE; tint = td_rgba(255, 108, 48, 255); break;
        case TD_CREEP_BOSS:
            hp = 1850.0f; shield = 420.0f; spd = 1.28f; sc = 1.56f; rad = 0.84f; bounty = 85; cdmg = 8;
            mesh = MK_MESH_ALIEN_BRUTE; tint = td_rgba(245, 72, 238, 255); break;
        default: /* SWARMER */
            hp = 64.0f; spd = 2.85f; sc = 0.92f; rad = 0.40f; bounty = 7; cdmg = 1;
            mesh = MK_MESH_ALIEN_BUG; tint = td_rgba(248, 96, 168, 255); break;
    }

    hp *= hp_scale;
    shield *= hp_scale;
    eid = alloc_creep_ent(g, sx, sy, sz, rad, hp, mesh, (uint16_t)kind);
    if (eid == UINT32_MAX) return -1;

    mk_anim_set_scale(&g->world, eid, sc);
    mk_anim_set_stance(&g->world, eid, MK_STANCE_COMBAT);
    g->entity_tints[eid] = tint;

    cr = &g->creeps[slot];
    memset(cr, 0, sizeof(*cr));
    cr->active     = 1u;
    cr->kind       = kind;
    cr->lane       = lane;
    cr->wp_idx     = (uint8_t)clampi(start_wp, 1, ln->count - 1);
    cr->ent_id     = eid;
    cr->hp         = hp;
    cr->max_hp     = hp;
    cr->shield     = shield;
    cr->max_shield = shield;
    cr->base_speed = spd;
    cr->scale      = sc;
    cr->bounty     = bounty;
    cr->core_dmg   = cdmg;
    cr->base_tint  = tint;
    cr->ability_cd = abil_cd;

    if (g->map_idx == 0 && kind < TD_CREEP_COUNT && (g->seen_creep_mask & (1u << kind)) == 0u) {
        g->seen_creep_mask |= (1u << kind);
        set_event_banner(g, td_creep_counter_text((int)kind), 4.2f, td_rgba(255, 224, 110, 255));
    }
    if (kind == TD_CREEP_BOSS) {
        g->boss_creep_idx = slot;
        push_sound(g, TD_SND_BOSS_ROAR);
        set_event_banner(g, "WARNING: MATRIARCH - PHYS BREAKS SHIELD / EMP JAM!", 3.8f, td_rgba(255, 92, 245, 255));
    }
    return slot;
}

static void award_gold_kill(TdGame *g, int creep_idx, int owner_idx, int tower_idx) {
    TdCreep *cr = &g->creeps[creep_idx];
    MK_World *w = &g->world;
    uint32_t eid = cr->ent_id;
    int joined = td_joined_count(g);
    int total_bounty = cr->is_split_child ? 3 : cr->bounty;
    int shared, rem, popup_amt;
    char msg[24];

    if (!cr->active) return;
    cr->active = 0u;
    if (eid < w->entity_count) {
        w->flags[eid] &= (uint8_t)~(MK_ENT_ALIVE | MK_ENT_ACTIVE);
        w->hp[eid] = 0.0f;
    }
    if (g->boss_creep_idx == creep_idx) g->boss_creep_idx = -1;

    /* Tight, balanced co-op economy: split bounty cleanly without 2.5x inflation,
     * rotating rounding remainders + a small $2 last-hit skill bonus! */
    if (joined <= 1) {
        shared = total_bounty;
        rem = 0;
        popup_amt = total_bounty;
    } else {
        int pool = (total_bounty * 110) / 100;
        shared = pool / joined;
        rem = pool % joined;
        popup_amt = shared + (rem > 0 ? 1 : 0);
    }
    {
        int j_idx = 0;
        int rot = (joined > 0) ? (g->total_kills % joined) : 0;
        for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
            int extra;
            if (!g->players[p].joined) continue;
            extra = (rem > 0 && ((j_idx - rot + joined) % joined) < rem) ? 1 : 0;
            g->players[p].gold += shared + extra;
            g->players[p].total_gold += shared + extra;
            j_idx++;
        }
    }
    if (owner_idx >= 0 && owner_idx < (int)TD_MAX_PLAYERS && g->players[owner_idx].joined) {
        int bonus = (joined > 1 && !cr->is_split_child) ? 2 : 0;
        g->players[owner_idx].gold += bonus;
        g->players[owner_idx].total_gold += bonus;
        g->players[owner_idx].kills++;
    }
    if (tower_idx >= 0 && tower_idx < (int)TD_MAX_TOWERS && g->towers[tower_idx].active) {
        g->towers[tower_idx].kills++;
    }
    g->total_kills++;

    push_sound(g, cr->kind == TD_CREEP_BOSS ? TD_SND_EXPLODE : TD_SND_CREEP_DIE);
    {
        float x = w->px[eid], y = w->py[eid], z = w->pz[eid];
        int sparks = (cr->kind == TD_CREEP_BOSS) ? 14 : 6;
        for (int k = 0; k < sparks; ++k) {
            float a = rng_f01(g) * 6.2831853f;
            float s = rng_range(g, 2.2f, 6.0f);
            spawn_fx(g, MK_MESH_SPHERE, x, y, z + 0.55f, cosf(a) * s, sinf(a) * s, rng_range(g, 1.8f, 4.4f),
                     0.30f, 0.05f, rng_range(g, 0.22f, 0.42f), cr->base_tint);
        }
        if (cr->kind == TD_CREEP_BOSS) {
            g->cam_shake = fmaxf(g->cam_shake, 0.50f);
            spawn_fx(g, MK_MESH_RING, x, y, z + 0.08f, 0.0f, 0.0f, 0.0f, 1.0f, 7.5f, 0.48f, td_rgba(255, 110, 245, 255));
        }
        snprintf(msg, sizeof(msg), "+$%d", popup_amt);
        spawn_popup(g, x, y, z + 1.45f, msg, td_rgba(255, 232, 92, 255));
    }
}

static void trigger_tower_jam_pulse(TdGame *g, float wx, float wy, float wz, float radius, float dur) {
    int jammed_any = 0;
    spawn_fx(g, MK_MESH_RING, wx, wy, wz + 0.12f, 0.0f, 0.0f, 0.0f, 0.6f, radius * 2.0f, 0.40f, td_rgba(255, 140, 32, 255));
    for (int t = 0; t < (int)TD_MAX_TOWERS; ++t) {
        TdTower *tw = &g->towers[t];
        float dx, dy;
        if (!tw->active) continue;
        dx = tw->wx - wx;
        dy = tw->wy - wy;
        if (dx * dx + dy * dy <= radius * radius) {
            if (tw->overclock_t > 0.0f) {
                /* Engineer Overclock shields the tower from jamming! */
                spawn_popup(g, tw->wx, tw->wy, tw->wz + 1.9f, "SHIELDED!", td_rgba(110, 248, 255, 255));
            } else {
                tw->jammed_timer = fmaxf(tw->jammed_timer, dur);
                jammed_any = 1;
            }
        }
    }
    if (jammed_any) push_sound(g, TD_SND_EMP);
}

static void advance_creep_blink(TdGame *g, TdCreep *cr, float dist) {
    MK_World *w = &g->world;
    const TdLane *ln = &g->lanes[cr->lane];
    uint32_t eid = cr->ent_id;
    float ox = w->px[eid], oy = w->py[eid], oz = w->pz[eid];
    float rem = dist;

    spawn_fx(g, MK_MESH_RING, ox, oy, oz + 0.12f, 0.0f, 0.0f, 0.0f, 0.4f, 2.2f, 0.28f, td_rgba(210, 95, 255, 255));
    while (rem > 0.05f && (int)cr->wp_idx < ln->count) {
        float tx = ln->wx[cr->wp_idx] - 0.5f;
        float ty = ln->wy[cr->wp_idx] - 0.5f;
        float dx = tx - w->px[eid], dy = ty - w->py[eid];
        float d = sqrtf(dx * dx + dy * dy);
        if (d <= rem) {
            /* Stop 1.2 tiles short of Reactor Core so a blink never insta-kills unfairly */
            if ((int)cr->wp_idx + 1 >= ln->count) {
                float back = fminf(d, 1.2f);
                if (d > back) {
                    float mv = d - back;
                    w->px[eid] += (dx / d) * mv;
                    w->py[eid] += (dy / d) * mv;
                    cr->progress += mv;
                }
                break;
            }
            w->px[eid] = tx;
            w->py[eid] = ty;
            cr->progress += d;
            rem -= d;
            cr->wp_idx++;
        } else {
            w->px[eid] += (dx / d) * rem;
            w->py[eid] += (dy / d) * rem;
            cr->progress += rem;
            w->yaw[eid] = atan2f(dy, dx);
            rem = 0.0f;
        }
    }
    w->pz[eid] = mk_sample_ground_z(w, w->px[eid], w->py[eid]);
    spawn_beam(g, ox, oy, oz + 0.55f, w->px[eid], w->py[eid], w->pz[eid] + 0.55f, 0.18f, 0.22f, td_rgba(215, 110, 255, 255));
    spawn_fx(g, MK_MESH_RING, w->px[eid], w->py[eid], w->pz[eid] + 0.12f, 0.0f, 0.0f, 0.0f, 0.4f, 2.4f, 0.28f, td_rgba(225, 130, 255, 255));
    spawn_popup(g, w->px[eid], w->py[eid], w->pz[eid] + 1.55f, "BLINK!", td_rgba(220, 120, 255, 255));
}

static void damage_creep(TdGame *g, int creep_idx, float raw_dmg, int is_energy,
                         int owner_idx, int tower_idx) {
    TdCreep *cr;
    float dmg = raw_dmg;
    if (creep_idx < 0 || creep_idx >= (int)TD_MAX_CREEPS) return;
    cr = &g->creeps[creep_idx];
    if (!cr->active) return;

    /* Flamer burn synergy: burning creeps have melted armor and take +25% from ALL sources! */
    if (cr->burn_timer > 0.0f) dmg *= 1.25f;

    /* Energy Shield absorption: Energy resists 55% vs shields; Physical shreds shields at 130%! */
    if (cr->shield > 0.0f) {
        float sdmg = is_energy ? (dmg * 0.45f) : (dmg * 1.30f);
        cr->shield_regen_cd = 4.2f;
        if (sdmg <= cr->shield) {
            cr->shield -= sdmg;
            cr->flash_timer = 0.08f;
            return;
        }
        {
            float used_frac = cr->shield / (sdmg > 1e-4f ? sdmg : 1.0f);
            cr->shield = 0.0f;
            dmg *= (1.0f - clampf(used_frac, 0.0f, 1.0f));
            spawn_popup(g, g->world.px[cr->ent_id], g->world.py[cr->ent_id],
                        g->world.pz[cr->ent_id] + 1.6f, "SHIELD DOWN!", td_rgba(95, 232, 255, 255));
        }
    }

    /* Physical armor resistances: Armored resists 55% phys, Brute resists 30% phys; Energy pierces! */
    if (cr->kind == TD_CREEP_ARMORED && !is_energy) dmg *= 0.45f;
    else if (cr->kind == TD_CREEP_BRUTE && !is_energy) dmg *= 0.70f;

    cr->hp -= dmg;
    cr->flash_timer = 0.09f;
    if (cr->ent_id < g->world.entity_count) g->world.hp[cr->ent_id] = fmaxf(0.0f, cr->hp);

    /* Phase Blinker: teleports forward when hit (blocked if Cryo-slowed or EMP-stunned!) */
    if (cr->kind == TD_CREEP_BLINKER && cr->hp > 0.0f && cr->ability_cd <= 0.0f &&
        cr->slow_timer <= 0.0f && cr->stun_timer <= 0.0f) {
        cr->ability_cd = 4.6f;
        advance_creep_blink(g, cr, 3.0f);
    }

    /* Hive Matriarch 2-stage boss phases! */
    if (cr->kind == TD_CREEP_BOSS && cr->hp > 0.0f) {
        uint32_t eid = cr->ent_id;
        float bx = g->world.px[eid], by = g->world.py[eid], bz = g->world.pz[eid];
        if (cr->boss_phase == 0u && cr->hp <= cr->max_hp * 0.66f) {
            cr->boss_phase = 1u;
            cr->base_speed *= 1.22f;
            push_sound(g, TD_SND_BOSS_ROAR);
            set_event_banner(g, "MATRIARCH PHASE 2: BROOD SPLITTERS + FRENZY!", 2.8f, td_rgba(255, 110, 245, 255));
            spawn_fx(g, MK_MESH_RING, bx, by, bz + 0.08f, 0.0f, 0.0f, 0.0f, 1.0f, 5.5f, 0.38f, td_rgba(160, 255, 85, 255));
            spawn_creep(g, TD_CREEP_SPLITTER, cr->lane, 0.90f + (float)g->map_idx * 0.22f, (int)cr->wp_idx, bx + 0.55f, by + 0.4f, 1);
            spawn_creep(g, TD_CREEP_SPLITTER, cr->lane, 0.90f + (float)g->map_idx * 0.22f, (int)cr->wp_idx, bx - 0.55f, by - 0.4f, 1);
        } else if (cr->boss_phase == 1u && cr->hp <= cr->max_hp * 0.33f) {
            cr->boss_phase = 2u;
            cr->shield = cr->max_shield * 0.60f;
            cr->shield_regen_cd = 4.5f;
            push_sound(g, TD_SND_BOSS_ROAR);
            set_event_banner(g, "MATRIARCH PHASE 3: JAMMING ROAR + SHIELDERS!", 2.8f, td_rgba(255, 128, 52, 255));
            trigger_tower_jam_pulse(g, bx, by, bz, 5.5f, 2.6f);
            spawn_creep(g, TD_CREEP_SHIELDER, cr->lane, 0.85f + (float)g->map_idx * 0.22f, (int)cr->wp_idx, bx + 0.6f, by - 0.45f, 1);
            spawn_creep(g, TD_CREEP_SHIELDER, cr->lane, 0.85f + (float)g->map_idx * 0.22f, (int)cr->wp_idx, bx - 0.6f, by + 0.45f, 1);
        }
    }

    if (cr->hp <= 0.0f) {
        /* Splitter Brood bursts into 3 fast Swarmers (only 2 if Cryo-chilled!) */
        if (cr->kind == TD_CREEP_SPLITTER) {
            uint32_t eid = cr->ent_id;
            float sx = g->world.px[eid], sy = g->world.py[eid], sz = g->world.pz[eid];
            uint8_t lane = cr->lane;
            int wp = (int)cr->wp_idx;
            float prog = cr->progress;
            int cnt = (cr->slow_timer > 0.0f) ? 2 : 3;
            float c_scale = 0.72f + (float)g->map_idx * 0.22f + (float)g->wave * 0.14f;
            award_gold_kill(g, creep_idx, owner_idx, tower_idx);
            spawn_fx(g, MK_MESH_RING, sx, sy, sz + 0.08f, 0.0f, 0.0f, 0.0f, 0.5f, 3.2f, 0.30f, td_rgba(145, 255, 65, 255));
            for (int k = 0; k < cnt; ++k) {
                float ang = (float)k * (6.2831853f / (float)cnt);
                int cid = spawn_creep(g, TD_CREEP_SWARMER, lane, c_scale, wp,
                                      sx + cosf(ang) * 0.48f, sy + sinf(ang) * 0.48f, 1);
                if (cid >= 0) {
                    g->creeps[cid].is_split_child = 1u;
                    g->creeps[cid].progress = prog;
                    g->creeps[cid].base_speed *= 1.15f;
                }
            }
            return;
        }
        award_gold_kill(g, creep_idx, owner_idx, tower_idx);
    }
}

/* ============================================================================
 * Direct Tactical Actions (Build, Upgrade, Sell, EMP, Call Wave Early)
 * ============================================================================ */

int td_try_build_tower(TdGame *g, int pidx, int tx, int ty, int kind) {
    TdPlayer *pl;
    const TdTowerDef *def;
    uint32_t idx;
    int slot = -1;
    TdTower *tw;

    if (!g || pidx < 0 || pidx >= (int)TD_MAX_PLAYERS) return 0;
    if (tx < 0 || ty < 0 || tx >= (int)TD_MAP_W || ty >= (int)TD_MAP_H) return 0;
    if (kind < 0 || kind >= TD_TOWER_COUNT) return 0;
    pl = &g->players[pidx];
    if (!pl->joined) return 0;
    idx = (uint32_t)ty * TD_MAP_W + (uint32_t)tx;
    if (g->cell_kind[idx] != TD_CELL_PAD || g->cell_tower[idx] >= 0) {
        push_sound(g, TD_SND_ERROR);
        return 0;
    }
    def = td_tower_def(kind);
    if (pl->gold < def->cost) {
        char msg[24];
        snprintf(msg, sizeof(msg), "NEED $%d", def->cost);
        spawn_popup(g, (float)tx + 0.5f, (float)ty + 0.5f, 1.6f, msg, td_rgba(255, 96, 96, 255));
        push_sound(g, TD_SND_ERROR);
        return 0;
    }
    for (int i = 0; i < (int)TD_MAX_TOWERS; ++i) {
        if (!g->towers[i].active) { slot = i; break; }
    }
    if (slot < 0) {
        push_sound(g, TD_SND_ERROR);
        return 0;
    }

    pl->gold -= def->cost;
    pl->towers_built++;
    tw = &g->towers[slot];
    memset(tw, 0, sizeof(*tw));
    tw->active        = 1u;
    tw->kind          = (uint8_t)kind;
    tw->level         = 1u;
    tw->owner_idx     = (uint8_t)pidx;
    tw->tx            = tx;
    tw->ty            = ty;
    tw->wx            = (float)tx + 0.5f;
    tw->wy            = (float)ty + 0.5f;
    tw->wz            = g->world.tile_height[idx];
    tw->fire_cd       = 0.15f;
    tw->invested_gold = def->cost;
    g->cell_tower[idx] = (int16_t)slot;

    mk_anim_trigger(&g->world, (uint32_t)pidx, MK_ANIM_HEAL_USE, 0.36f);
    push_sound(g, TD_SND_BUILD);
    spawn_fx(g, MK_MESH_RING, tw->wx, tw->wy, tw->wz + 0.06f, 0.0f, 0.0f, 0.0f, 0.5f, 2.5f, 0.32f, def->accent_abgr);
    spawn_popup(g, tw->wx, tw->wy, tw->wz + 1.55f, def->short_name, def->accent_abgr);
    return 1;
}

int td_try_upgrade_tower(TdGame *g, int pidx, int tower_idx) {
    TdPlayer *pl;
    TdTower *tw;
    int cost;
    char msg[24];

    if (!g || pidx < 0 || pidx >= (int)TD_MAX_PLAYERS) return 0;
    if (tower_idx < 0 || tower_idx >= (int)TD_MAX_TOWERS) return 0;
    pl = &g->players[pidx];
    tw = &g->towers[tower_idx];
    if (!pl->joined || !tw->active) return 0;
    if (tw->level >= 3u) {
        spawn_popup(g, tw->wx, tw->wy, tw->wz + 1.65f, "MAX MK3!", td_rgba(255, 224, 96, 255));
        push_sound(g, TD_SND_ERROR);
        return 0;
    }
    cost = td_tower_upgrade_cost(tw);
    if (pl->gold < cost) {
        snprintf(msg, sizeof(msg), "UPG $%d", cost);
        spawn_popup(g, tw->wx, tw->wy, tw->wz + 1.65f, msg, td_rgba(255, 96, 96, 255));
        push_sound(g, TD_SND_ERROR);
        return 0;
    }

    pl->gold -= cost;
    tw->level++;
    tw->invested_gold += cost;
    mk_anim_trigger(&g->world, (uint32_t)pidx, MK_ANIM_HEAL_USE, 0.38f);
    push_sound(g, TD_SND_UPGRADE);
    spawn_fx(g, MK_MESH_RING, tw->wx, tw->wy, tw->wz + 0.08f, 0.0f, 0.0f, 0.0f, 0.6f, 3.0f, 0.38f, td_rgba(255, 228, 92, 255));
    snprintf(msg, sizeof(msg), "MK%u!", (unsigned)tw->level);
    spawn_popup(g, tw->wx, tw->wy, tw->wz + 1.85f, msg, td_rgba(255, 232, 95, 255));
    return 1;
}

int td_try_sell_tower(TdGame *g, int pidx, int tower_idx) {
    TdPlayer *pl;
    TdTower *tw;
    int refund;
    char msg[24];
    uint32_t idx;

    if (!g || pidx < 0 || pidx >= (int)TD_MAX_PLAYERS) return 0;
    if (tower_idx < 0 || tower_idx >= (int)TD_MAX_TOWERS) return 0;
    pl = &g->players[pidx];
    tw = &g->towers[tower_idx];
    if (!pl->joined || !tw->active) return 0;

    refund = td_tower_sell_value(tw);
    pl->gold += refund;
    idx = (uint32_t)tw->ty * TD_MAP_W + (uint32_t)tw->tx;
    if (idx < TD_MAP_TILES) g->cell_tower[idx] = -1;
    spawn_fx(g, MK_MESH_RING, tw->wx, tw->wy, tw->wz + 0.06f, 0.0f, 0.0f, 0.0f, 1.4f, 0.3f, 0.25f, td_rgba(255, 210, 82, 255));
    snprintf(msg, sizeof(msg), "SOLD +$%d", refund);
    spawn_popup(g, tw->wx, tw->wy, tw->wz + 1.55f, msg, td_rgba(255, 225, 95, 255));
    tw->active = 0u;
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        if (g->players[p].selected_tower_idx == tower_idx) g->players[p].selected_tower_idx = -1;
        if (g->players[p].hover_tower_idx == tower_idx) g->players[p].hover_tower_idx = -1;
    }
    push_sound(g, TD_SND_SELL);
    return 1;
}

int td_trigger_emp(TdGame *g, int pidx) {
    TdPlayer *pl;
    MK_World *w;
    float hx, hy, hz;
    const float rad = 5.6f;

    if (!g || pidx < 0 || pidx >= (int)TD_MAX_PLAYERS) return 0;
    pl = &g->players[pidx];
    if (!pl->joined || pl->emp_cd > 0.0f) {
        push_sound(g, TD_SND_ERROR);
        return 0;
    }
    w = &g->world;
    hx = w->px[pidx]; hy = w->py[pidx]; hz = w->pz[pidx];
    pl->emp_cd = 13.0f;
    g->cam_shake = fmaxf(g->cam_shake, 0.34f);
    mk_anim_trigger(w, (uint32_t)pidx, MK_ANIM_THROW, 0.45f);
    push_sound(g, TD_SND_EMP);
    spawn_fx(g, MK_MESH_RING, hx, hy, hz + 0.08f, 0.0f, 0.0f, 0.0f, 0.8f, rad * 2.0f, 0.44f, td_rgba(95, 228, 255, 255));
    spawn_fx(g, MK_MESH_RING, hx, hy, hz + 0.14f, 0.0f, 0.0f, 0.0f, 0.4f, rad * 1.4f, 0.30f, td_rgba(220, 250, 255, 255));
    spawn_popup(g, hx, hy, hz + 1.95f, "EMP BLAST!", td_rgba(110, 240, 255, 255));

    for (int i = 0; i < (int)TD_MAX_CREEPS; ++i) {
        TdCreep *cr = &g->creeps[i];
        float dx, dy;
        if (!cr->active) continue;
        dx = w->px[cr->ent_id] - hx;
        dy = w->py[cr->ent_id] - hy;
        if (dx * dx + dy * dy <= rad * rad) {
            cr->stun_timer = fmaxf(cr->stun_timer, cr->kind == TD_CREEP_BOSS ? 1.0f : 2.2f);
            cr->slow_timer = fmaxf(cr->slow_timer, 3.6f);
            cr->slow_factor = 0.50f;
            if (cr->kind == TD_CREEP_CLOAKED) cr->revealed_timer = fmaxf(cr->revealed_timer, 5.5f);
            damage_creep(g, i, 32.0f + (float)g->map_idx * 10.0f, 1, pidx, -1);
        }
    }
    /* Friendly EMP also reboots jammed towers in range! */
    for (int t = 0; t < (int)TD_MAX_TOWERS; ++t) {
        TdTower *tw = &g->towers[t];
        float dx, dy;
        if (!tw->active || tw->jammed_timer <= 0.0f) continue;
        dx = tw->wx - hx;
        dy = tw->wy - hy;
        if (dx * dx + dy * dy <= rad * rad) {
            tw->jammed_timer = 0.0f;
            spawn_popup(g, tw->wx, tw->wy, tw->wz + 1.85f, "REBOOTED!", td_rgba(110, 248, 255, 255));
        }
    }
    return 1;
}

int td_call_next_wave_early(TdGame *g, int pidx) {
    int bonus;
    char msg[32];
    if (!g || g->phase != TD_PHASE_PLAYING || g->wave_active) return 0;
    bonus = td_early_wave_bonus(g);
    g->wave_prep_timer = 0.0f;
    g->wave_active = 1;
    build_wave_queue(g);
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        if (!g->players[p].joined) continue;
        g->players[p].gold += bonus;
        g->players[p].total_gold += bonus;
    }
    if (pidx >= 0 && pidx < (int)TD_MAX_PLAYERS) {
        snprintf(msg, sizeof(msg), "EARLY WAVE +$%d!", bonus);
        spawn_popup(g, g->world.px[pidx], g->world.py[pidx], g->world.pz[pidx] + 2.0f,
                    msg, td_rgba(255, 232, 92, 255));
    }
    g->wave_banner_timer = 2.4f;
    push_sound(g, TD_SND_WAVE_START);
    return 1;
}

/* ============================================================================
 * Game Initialization, Map Loading & Co-Op Drop-In
 * ============================================================================ */

static void init_player_state(TdPlayer *p, int joined, int start_gold) {
    p->joined = (uint8_t)(joined ? 1u : 0u);
    p->gold = start_gold;
    p->total_gold = start_gold;
    p->kills = 0;
    p->towers_built = 0;
    p->selected_tower = TD_TOWER_GATLING;
    p->hover_tx = -1; p->hover_ty = -1;
    p->hover_valid = 0;
    p->hover_tower_idx = -1;
    p->selected_pad_tx = -1; p->selected_pad_ty = -1;
    p->selected_tower_idx = -1;
    p->overclock_tower = -1;
    p->aim_yaw = 3.14159265f;
    p->fire_cd = 0.0f;
    p->recoil_timer = 0.0f;
    p->emp_cd = 0.0f;
    p->has_move_goal = 0u;
}

static int is_hero_walkable(const MK_World *w, float x, float y) {
    int tx = (int)floorf(x), ty = (int)floorf(y);
    uint8_t t;
    if (tx <= 0 || ty <= 0 || tx >= (int)TD_MAP_W - 1 || ty >= (int)TD_MAP_H - 1) return 0;
    t = mk_get_tile(w, tx, ty);
    return ((t & MK_TILE_WALKABLE) && !(t & (MK_TILE_HIGH_COVER | MK_TILE_LOW_COVER))) ? 1 : 0;
}

static void find_hero_spawn(const TdGame *g, int pidx, float *ox, float *oy) {
    static const float OFF[4][2] = {
        { -2.6f,  1.2f }, { -2.6f, -1.2f }, { -4.4f,  1.8f }, { -4.4f, -1.8f }
    };
    float cx = clampf(g->core_x + OFF[pidx & 3][0], 3.0f, (float)TD_MAP_W - 3.0f);
    float cy = clampf(g->core_y + OFF[pidx & 3][1], 3.0f, (float)TD_MAP_H - 3.0f);
    if (is_hero_walkable(&g->world, cx, cy)) { *ox = cx; *oy = cy; return; }
    for (int r = 1; r <= 8; ++r) {
        for (int dy = -r; dy <= r; ++dy) {
            for (int dx = -r; dx <= r; ++dx) {
                float cand_x = clampf(g->core_x + (float)dx, 2.5f, (float)TD_MAP_W - 2.5f);
                float cand_y = clampf(g->core_y + (float)dy, 2.5f, (float)TD_MAP_H - 2.5f);
                if (is_hero_walkable(&g->world, cand_x, cand_y)) {
                    *ox = cand_x; *oy = cand_y;
                    return;
                }
            }
        }
    }
    *ox = (float)TD_MAP_W * 0.5f;
    *oy = (float)TD_MAP_H * 0.5f;
}

void td_game_load_map(TdGame *g, int map_idx, int reset_gold) {
    MK_World *w = &g->world;
    const TdMapInfo *mi;
    int joined;
    int start_gold;
    static const uint16_t HERO_MESHES[TD_MAX_PLAYERS] = {
        MK_MESH_RANGER, MK_MESH_MEDIC, MK_MESH_TRADER, MK_MESH_CIVILIAN
    };

    if (!g) return;
    if (map_idx < 0) map_idx = 0;
    if (map_idx >= (int)TD_MAP_COUNT) map_idx = (int)TD_MAP_COUNT - 1;
    g->map_idx = map_idx;
    mi = td_map_info(map_idx);

    mk_world_reset(w);
    memset(g->towers, 0, sizeof(g->towers));
    memset(g->creeps, 0, sizeof(g->creeps));
    memset(g->projs, 0, sizeof(g->projs));
    memset(g->beams, 0, sizeof(g->beams));
    memset(g->pools, 0, sizeof(g->pools));
    memset(g->fx, 0, sizeof(g->fx));
    memset(g->popups, 0, sizeof(g->popups));
    memset(g->props, 0, sizeof(g->props));
    memset(g->entity_tints, 0, sizeof(g->entity_tints));
    g->prop_count = 0;
    g->static_light_count = 0u;
    g->spawn_head = 0u;
    g->spawn_tail = 0u;
    g->creeps_alive = 0;
    g->boss_creep_idx = -1;
    g->wave = 0;
    g->wave_count = TD_WAVES_PER_MAP;
    g->wave_active = 0;
    g->wave_prep_timer = (map_idx == 0) ? 12.0f : 8.5f;
    g->wave_banner_timer = 0.0f;
    g->map_banner_timer = 3.6f;
    g->event_banner[0] = '\0';
    g->event_banner_timer = 0.0f;
    g->seen_creep_mask = 0u;
    g->core_max_hp = (map_idx == 0) ? 20 : 15;
    g->core_hp = g->core_max_hp;
    g->core_hit_flash = 0.0f;
    g->game_speed = 1.0f;

    build_map_geometry(g, map_idx);

    joined = td_joined_count(g);
    if (joined < 1) joined = 1;
    {
        /* Outpost funds a real opening choice (Gatling + Cryo); later maps stay tighter. */
        int team_budget = (mi->start_gold * (100 + 28 * (joined - 1))) / 100;
        start_gold = team_budget / joined;
        if (start_gold < 70) start_gold = 70;
    }

    /* Reserve entity slots 0..3 for the 4 Engineer heroes */
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        TdPlayer *pl = &g->players[p];
        float hx, hy, hz;
        uint32_t id;
        find_hero_spawn(g, p, &hx, &hy);
        hz = mk_sample_ground_z(w, hx, hy);
        id = mk_spawn_entity(w, hx, hy, hz, 0.0f, 0.0f, 0.0f, 0.40f, 100.0f, 60.0f,
                             MK_TEAM_SQUAD,
                             pl->joined ? (MK_ENT_HAS_VISION | MK_ENT_SELECTABLE) : 0u,
                             HERO_MESHES[p], 0u);
        pl->ent_id = id;
        if (reset_gold) {
            pl->gold = start_gold;
        } else {
            if (pl->gold < start_gold) pl->gold = start_gold;
        }
        pl->hover_tx = -1; pl->hover_ty = -1;
        pl->hover_valid = 0; pl->hover_tower_idx = -1;
        pl->selected_pad_tx = -1; pl->selected_pad_ty = -1;
        pl->selected_tower_idx = -1;
        pl->overclock_tower = -1;
        pl->emp_cd = 0.0f;
        pl->fire_cd = 0.0f;
        pl->has_move_goal = 0u;
        if (!pl->joined) {
            w->flags[id] &= (uint8_t)~(MK_ENT_ALIVE | MK_ENT_ACTIVE);
        }
        mk_anim_snap_pose(w, id);
        mk_anim_set_scale(w, id, 1.0f);
        mk_anim_set_stance(w, id, MK_STANCE_CALM);
        g->entity_tints[id] = pl->tint_abgr ? pl->tint_abgr : DEFAULT_PLAYER_TINTS[p];
    }

    /* Full-arena tactical camera framing all 38x24 tiles comfortably */
    w->cam.target[0] = (float)TD_MAP_W * 0.5f;
    w->cam.target[1] = (float)TD_MAP_H * 0.5f - 0.35f;
    w->cam.target[2] = 0.25f;
    w->cam.yaw       = -1.5707963f;
    w->cam.pitch     = 0.90f;
    w->cam.distance  = 29.2f;
    mk_cam_update(&w->cam);

    mk_reveal_circle(w, (float)TD_MAP_W * 0.5f, (float)TD_MAP_H * 0.5f, 60.0f);
    mk_step_fused_soa(w, 0.0f);
    mk_reveal_circle(w, (float)TD_MAP_W * 0.5f, (float)TD_MAP_H * 0.5f, 60.0f);
    td_game_build_overlays(g);
}

int td_game_init(TdGame *g, float aspect, uint32_t seed) {
    MK_Config cfg;
    if (!g) return 0;
    memset(g, 0, sizeof(*g));
    g->rng = seed ? seed : 0xBA5710Au;
    g->game_speed = 1.0f;
    g->boss_creep_idx = -1;

    memset(&cfg, 0, sizeof(cfg));
    cfg.max_entities  = TD_MAX_ENTITIES;
    cfg.max_instances = TD_MAX_ENTITIES;
    cfg.map_w         = TD_MAP_W;
    cfg.map_h         = TD_MAP_H;
    cfg.cell_size     = 4.0f;
    cfg.grid_w        = (TD_MAP_W + 3u) / 4u;
    cfg.grid_h        = (TD_MAP_H + 3u) / 4u;
    cfg.mode          = MK_MODE_TACTICAL; /* game.c drives exact waypoint paths + full MK_World.anim! */

    g->arena_bytes = mk_required_bytes(&cfg, 0);
    g->arena = (uint8_t *)calloc(1u, g->arena_bytes);
    if (!g->arena) return 0;
    if (!mk_world_init(&g->world, &cfg, g->arena, g->arena_bytes, 0)) {
        free(g->arena);
        g->arena = NULL;
        return 0;
    }
    mk_cam_init_default(&g->world.cam, (float)TD_MAP_W * 0.5f, (float)TD_MAP_H * 0.5f, 0.25f,
                        aspect > 0.1f ? aspect : (16.0f / 9.0f));
    ab_roster_init(&g->roster);
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        init_player_state(&g->players[p], p == 0, 145);
        td_player_apply_roster(&g->players[p], &g->roster.entries[p], p);
    }
    g->roster.selected_count = 1;
    g->roster.selected[0] = 0;
    g->phase = TD_PHASE_TITLE;
    td_game_load_map(g, 0, 1);
    return 1;
}

void td_game_destroy(TdGame *g) {
    if (!g) return;
    free(g->arena);
    g->arena = NULL;
    g->arena_bytes = 0u;
}

void td_game_start_selected_campaign(TdGame *g, int start_map) {
    int count;
    int used[AB_ROSTER_SIZE] = {0, 0, 0, 0};
    int next_free = 0;
    if (!g) return;
    count = g->roster.selected_count;
    if (count < 1) count = 1;
    if (count > (int)TD_MAX_PLAYERS) count = (int)TD_MAX_PLAYERS;
    g->coop_mode = (count > 1) ? 1 : 0;
    g->endless_mode = 0;
    g->total_kills = 0;
    for (int p = 0; p < count; ++p) used[g->roster.selected[p]] = 1;
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        init_player_state(&g->players[p], p < count, 145);
        if (p < count) {
            int ridx = g->roster.selected[p];
            td_player_apply_roster(&g->players[p], &g->roster.entries[ridx], ridx);
        } else {
            while (next_free < AB_ROSTER_SIZE && used[next_free]) ++next_free;
            if (next_free < AB_ROSTER_SIZE) {
                td_player_apply_roster(&g->players[p], &g->roster.entries[next_free], next_free);
                used[next_free] = 1;
            }
        }
    }
    g->phase = TD_PHASE_PLAYING;
    td_game_load_map(g, start_map, 1);
}

void td_game_start_campaign(TdGame *g, int num_players, int start_map) {
    if (!g) return;
    memset(g->roster_in, 0, sizeof(g->roster_in));
    if (num_players < 1) num_players = 1;
    if (num_players > (int)TD_MAX_PLAYERS) num_players = (int)TD_MAX_PLAYERS;
    g->roster.selected_count = num_players;
    for (int p = 0; p < num_players; ++p) g->roster.selected[p] = p;
    td_game_start_selected_campaign(g, start_map);
}

static int roster_already_joined(const TdGame *g, int ridx) {
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        if (g->players[p].joined && g->players[p].roster_idx == ridx) return 1;
    }
    return 0;
}

static void drop_in_player(TdGame *g, int ridx) {
    int pidx = -1;
    TdPlayer *pl;
    float hx, hy;
    char msg[24];
    if (!g || ridx < 0 || ridx >= AB_ROSTER_SIZE || roster_already_joined(g, ridx)) return;
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        if (!g->players[p].joined) { pidx = p; break; }
    }
    if (pidx < 0) return;
    pl = &g->players[pidx];
    g->coop_mode = 1;
    if (!ab_roster_is_selected(&g->roster, ridx) && g->roster.selected_count < AB_ROSTER_SIZE) {
        g->roster.selected[g->roster.selected_count++] = ridx;
    }
    init_player_state(pl, 1, 75 + g->wave * 10);
    td_player_apply_roster(pl, &g->roster.entries[ridx], ridx);
    find_hero_spawn(g, pidx, &hx, &hy);
    g->world.px[pidx] = hx;
    g->world.py[pidx] = hy;
    g->world.pz[pidx] = mk_sample_ground_z(&g->world, hx, hy);
    g->world.flags[pidx] = MK_ENT_ACTIVE | MK_ENT_ALIVE | MK_ENT_HAS_VISION | MK_ENT_SELECTABLE;
    mk_anim_snap_pose(&g->world, (uint32_t)pidx);
    mk_anim_set_scale(&g->world, (uint32_t)pidx, 1.0f);
    g->entity_tints[pidx] = pl->tint_abgr;
    snprintf(msg, sizeof(msg), "%s JOINED!", pl->initial);
    spawn_popup(g, hx, hy, g->world.pz[pidx] + 1.8f, msg, pl->ring_abgr);
    push_sound(g, TD_SND_BUILD);
}

/* ============================================================================
 * Simulation Subsystems (Players, Towers, Creeps, Projectiles, Pools, Lights)
 * ============================================================================ */

static void update_player_hover(TdGame *g, int pidx) {
    TdPlayer *pl = &g->players[pidx];
    MK_World *w = &g->world;
    float hx = w->px[pidx], hy = w->py[pidx];
    float fx = cosf(pl->aim_yaw), fy = sinf(pl->aim_yaw);
    float best_score = 1e9f;
    int best_tx = -1, best_ty = -1;
    int cx = clampi((int)floorf(hx), 1, (int)TD_MAP_W - 2);
    int cy = clampi((int)floorf(hy), 1, (int)TD_MAP_H - 2);

    /* Find closest valid pad (empty or built tower) within 2.55 tiles of hero */
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -2; dx <= 2; ++dx) {
            int tx = cx + dx, ty = cy + dy;
            uint32_t idx;
            float px, py, d2, dot, score;
            if (tx <= 0 || ty <= 0 || tx >= (int)TD_MAP_W - 1 || ty >= (int)TD_MAP_H - 1) continue;
            idx = (uint32_t)ty * TD_MAP_W + (uint32_t)tx;
            if (g->cell_kind[idx] != TD_CELL_PAD) continue;
            px = (float)tx + 0.5f - hx;
            py = (float)ty + 0.5f - hy;
            d2 = px * px + py * py;
            if (d2 > 2.65f * 2.65f) continue;
            dot = (d2 > 1e-4f) ? ((px * fx + py * fy) / sqrtf(d2)) : 1.0f;
            score = d2 - dot * 0.45f;
            if (score < best_score) {
                best_score = score;
                best_tx = tx; best_ty = ty;
            }
        }
    }

    if (best_tx >= 0) {
        uint32_t idx = (uint32_t)best_ty * TD_MAP_W + (uint32_t)best_tx;
        pl->hover_tx = best_tx;
        pl->hover_ty = best_ty;
        pl->hover_valid = 1;
        pl->hover_tower_idx = g->cell_tower[idx];
    } else if (pl->selected_tower_idx >= 0 && g->towers[pl->selected_tower_idx].active) {
        TdTower *tw = &g->towers[pl->selected_tower_idx];
        pl->hover_tx = tw->tx;
        pl->hover_ty = tw->ty;
        pl->hover_valid = 1;
        pl->hover_tower_idx = pl->selected_tower_idx;
    } else {
        pl->hover_tx = -1; pl->hover_ty = -1;
        pl->hover_valid = 0;
        pl->hover_tower_idx = -1;
    }
}

static void step_players(TdGame *g, const TdPlayerInput in[TD_MAX_PLAYERS], float dt, float sim_dt) {
    MK_World *w = &g->world;

    for (int i = 0; i < (int)TD_MAX_TOWERS; ++i) {
        if (g->towers[i].active && g->towers[i].overclock_t > 0.0f) {
            g->towers[i].overclock_t = fmaxf(0.0f, g->towers[i].overclock_t - sim_dt);
        }
    }

    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        TdPlayer *pl = &g->players[p];
        const TdPlayerInput *pi = &in[p];
        float mx = pi->move_x, my = pi->move_y;
        float mlen = sqrtf(mx * mx + my * my);
        int moving = 0;

        if (!pl->joined) continue;
        if (pl->emp_cd > 0.0f) pl->emp_cd = fmaxf(0.0f, pl->emp_cd - sim_dt);
        if (pl->fire_cd > 0.0f) pl->fire_cd = fmaxf(0.0f, pl->fire_cd - sim_dt);
        if (pl->recoil_timer > 0.0f) pl->recoil_timer = fmaxf(0.0f, pl->recoil_timer - dt);

        if (pi->speed_pressed) {
            g->game_speed = (g->game_speed > 1.5f) ? 1.0f : 2.0f;
            push_sound(g, TD_SND_UI_TICK);
            set_event_banner(g, g->game_speed > 1.5f ? "SPEED: 2X TURBO" : "SPEED: 1X NORMAL",
                             1.4f, td_rgba(120, 235, 255, 255));
        }
        if (pi->wave_pressed && !g->wave_active) {
            td_call_next_wave_early(g, p);
        }
        if (pi->direct_tower_sel >= 1 && pi->direct_tower_sel <= TD_TOWER_COUNT) {
            pl->selected_tower = pi->direct_tower_sel - 1;
            push_sound(g, TD_SND_UI_TICK);
        }
        if (pi->tower_next_pressed) {
            pl->selected_tower = (pl->selected_tower + 1) % TD_TOWER_COUNT;
            push_sound(g, TD_SND_UI_TICK);
        }
        if (pi->tower_prev_pressed) {
            pl->selected_tower = (pl->selected_tower + TD_TOWER_COUNT - 1) % TD_TOWER_COUNT;
            push_sound(g, TD_SND_UI_TICK);
        }

        /* Direct touch/mouse tap on 3D map */
        if (pi->pointer_tap || pi->pointer_alt) {
            int tx = clampi((int)floorf(pi->pointer_wx), 1, (int)TD_MAP_W - 2);
            int ty = clampi((int)floorf(pi->pointer_wy), 1, (int)TD_MAP_H - 2);
            uint32_t idx = (uint32_t)ty * TD_MAP_W + (uint32_t)tx;
            /* Check exact tile or immediate neighbor pad (generous fat-finger tap forgiveness on phone!) */
            if (g->cell_kind[idx] != TD_CELL_PAD) {
                float best_d2 = 0.85f * 0.85f;
                for (int oy = -1; oy <= 1; ++oy) {
                    for (int ox = -1; ox <= 1; ++ox) {
                        int nx = tx + ox, ny = ty + oy;
                        uint32_t nidx;
                        float dx, dy, d2;
                        if (nx <= 0 || ny <= 0 || nx >= (int)TD_MAP_W - 1 || ny >= (int)TD_MAP_H - 1) continue;
                        nidx = (uint32_t)ny * TD_MAP_W + (uint32_t)nx;
                        if (g->cell_kind[nidx] != TD_CELL_PAD) continue;
                        dx = ((float)nx + 0.5f) - pi->pointer_wx;
                        dy = ((float)ny + 0.5f) - pi->pointer_wy;
                        d2 = dx * dx + dy * dy;
                        if (d2 < best_d2) { best_d2 = d2; tx = nx; ty = ny; idx = nidx; }
                    }
                }
            }
            if (g->cell_kind[idx] == TD_CELL_PAD) {
                int tw_idx = g->cell_tower[idx];
                pl->move_goal_x = (float)tx + 0.5f;
                pl->move_goal_y = (float)ty + 0.5f;
                pl->has_move_goal = 1u;
                if (pi->pointer_alt && tw_idx >= 0) {
                    td_try_sell_tower(g, p, tw_idx);
                } else if (tw_idx >= 0) {
                    if (pl->selected_tower_idx == tw_idx) {
                        td_try_upgrade_tower(g, p, tw_idx);
                    } else {
                        pl->selected_tower_idx = tw_idx;
                        push_sound(g, TD_SND_UI_TICK);
                    }
                } else {
                    pl->selected_tower_idx = -1;
                    if (td_try_build_tower(g, p, tx, ty, pl->selected_tower)) {
                        pl->selected_tower_idx = g->cell_tower[idx];
                    }
                }
            } else {
                pl->selected_tower_idx = -1;
                if (is_hero_walkable(w, pi->pointer_wx, pi->pointer_wy)) {
                    pl->move_goal_x = clampf(pi->pointer_wx, 1.5f, (float)TD_MAP_W - 1.5f);
                    pl->move_goal_y = clampf(pi->pointer_wy, 1.5f, (float)TD_MAP_H - 1.5f);
                    pl->has_move_goal = 1u;
                }
            }
        }

        /* Stick / WASD or Touch Walk-To movement */
        if (mlen > 0.12f) {
            if (mlen > 1.0f) { mx /= mlen; my /= mlen; }
            pl->has_move_goal = 0u;
            pl->selected_tower_idx = -1;
            {
                float spd = 8.4f;
                float nx = clampf(w->px[p] + mx * spd * dt, 1.4f, (float)TD_MAP_W - 1.4f);
                float ny = clampf(w->py[p] + my * spd * dt, 1.4f, (float)TD_MAP_H - 1.4f);
                if (is_hero_walkable(w, nx, w->py[p])) w->px[p] = nx;
                if (is_hero_walkable(w, w->px[p], ny)) w->py[p] = ny;
                pl->aim_yaw = atan2f(my, mx);
                moving = 1;
            }
        } else if (pl->has_move_goal) {
            float dx = pl->move_goal_x - w->px[p];
            float dy = pl->move_goal_y - w->py[p];
            float d = sqrtf(dx * dx + dy * dy);
            if (d <= 0.25f) {
                pl->has_move_goal = 0u;
            } else {
                float step = fminf(d, 8.6f * dt);
                float nx = w->px[p] + (dx / d) * step;
                float ny = w->py[p] + (dy / d) * step;
                int moved = 0;
                if (is_hero_walkable(w, nx, w->py[p])) { w->px[p] = nx; moved = 1; }
                if (is_hero_walkable(w, w->px[p], ny)) { w->py[p] = ny; moved = 1; }
                if (!moved) pl->has_move_goal = 0u;
                pl->aim_yaw = atan2f(dy, dx);
                moving = moved;
            }
        }
        w->pz[p] = mk_sample_ground_z(w, w->px[p], w->py[p]);
        w->yaw[p] = pl->aim_yaw;
        update_player_hover(g, p);

        /* Engineer Overclock Aura: standing beside a friendly tower boosts RoF +31% */
        pl->overclock_tower = -1;
        {
            float best_d2 = 2.65f * 2.65f;
            for (int t = 0; t < (int)TD_MAX_TOWERS; ++t) {
                float dx, dy, d2;
                if (!g->towers[t].active) continue;
                dx = g->towers[t].wx - w->px[p];
                dy = g->towers[t].wy - w->py[p];
                d2 = dx * dx + dy * dy;
                if (d2 < best_d2) { best_d2 = d2; pl->overclock_tower = t; }
            }
            if (pl->overclock_tower >= 0) {
                TdTower *otw = &g->towers[pl->overclock_tower];
                otw->overclock_t = 0.25f;
                if (otw->jammed_timer > 0.0f) {
                    otw->jammed_timer = 0.0f;
                    spawn_popup(g, otw->wx, otw->wy, otw->wz + 1.9f,
                                "REBOOTED!", td_rgba(120, 248, 255, 255));
                }
            }
        }

        /* Build / Upgrade / Sell / EMP / Early Wave controller actions */
        if (pi->build_pressed) {
            if (pl->hover_tower_idx >= 0) {
                td_try_upgrade_tower(g, p, pl->hover_tower_idx);
            } else if (pl->hover_valid) {
                td_try_build_tower(g, p, pl->hover_tx, pl->hover_ty, pl->selected_tower);
            } else {
                push_sound(g, TD_SND_ERROR);
            }
        }
        if (pi->sell_pressed) {
            int tgt_tw = (pl->selected_tower_idx >= 0) ? pl->selected_tower_idx : pl->hover_tower_idx;
            if (tgt_tw >= 0) td_try_sell_tower(g, p, tgt_tw);
            else push_sound(g, TD_SND_ERROR);
        }
        if (pi->ability_pressed) {
            if (!g->wave_active) td_call_next_wave_early(g, p);
            else td_trigger_emp(g, p);
        }

        /* Hero Stealth Scanner Aura: heroes reveal Cloaked Infiltrators within 5.5 tiles! */
        for (int c = 0; c < (int)TD_MAX_CREEPS; ++c) {
            TdCreep *cr = &g->creeps[c];
            float dx, dy;
            if (!cr->active || cr->kind != TD_CREEP_CLOAKED) continue;
            dx = w->px[cr->ent_id] - w->px[p];
            dy = w->py[cr->ent_id] - w->py[p];
            if (dx * dx + dy * dy <= 5.5f * 5.5f) {
                if (cr->revealed_timer <= 0.0f) {
                    spawn_popup(g, w->px[cr->ent_id], w->py[cr->ent_id], w->pz[cr->ent_id] + 1.4f,
                                "REVEALED!", td_rgba(92, 238, 255, 255));
                }
                cr->revealed_timer = fmaxf(cr->revealed_timer, 1.4f);
            }
        }

        /* Hero auto-carbine: tactical physical support fire (pops Energy Shields & finishes leaks) */
        {
            int tgt = -1;
            float best_prog = -1.0f;
            for (int c = 0; c < (int)TD_MAX_CREEPS; ++c) {
                TdCreep *cr = &g->creeps[c];
                float dx, dy;
                if (!cr->active) continue;
                dx = w->px[cr->ent_id] - w->px[p];
                dy = w->py[cr->ent_id] - w->py[p];
                if (dx * dx + dy * dy <= 5.4f * 5.4f && cr->progress > best_prog) {
                    best_prog = cr->progress;
                    tgt = c;
                }
            }
            if (tgt >= 0) {
                float dx = w->px[g->creeps[tgt].ent_id] - w->px[p];
                float dy = w->py[g->creeps[tgt].ent_id] - w->py[p];
                float aim = atan2f(dy, dx);
                mk_anim_set_aim(w, (uint32_t)p, aim);
                if (!moving) w->yaw[p] = aim;
                if (pl->fire_cd <= 0.0f && g->wave_active) {
                    pl->fire_cd = 0.50f;
                    pl->recoil_timer = 0.14f;
                    mk_anim_trigger(w, (uint32_t)p, MK_ANIM_FIRE_SNAP, 0.20f);
                    spawn_beam(g, w->px[p] + cosf(aim) * 0.45f, w->py[p] + sinf(aim) * 0.45f, w->pz[p] + 0.92f,
                               w->px[g->creeps[tgt].ent_id], w->py[g->creeps[tgt].ent_id],
                               w->pz[g->creeps[tgt].ent_id] + 0.55f, 0.09f, 0.10f, pl->ring_abgr);
                    damage_creep(g, tgt, 9.5f + (float)g->map_idx * 1.8f, 0, p, -1);
                    push_sound(g, TD_SND_HERO_SHOT);
                }
            } else {
                mk_anim_set_aim(w, (uint32_t)p, pl->aim_yaw);
            }
            mk_anim_set_stance(w, (uint32_t)p, moving ? MK_STANCE_CALM : (tgt >= 0 ? MK_STANCE_AIM : MK_STANCE_COMBAT));
        }
    }
}

static void spawn_tower_proj(TdGame *g, int tower_idx, int target_creep,
                             float x, float y, float z, float spd, float dmg, float splash, uint32_t col) {
    TdProj *slot = NULL;
    TdTower *tw = &g->towers[tower_idx];
    for (uint32_t i = 0u; i < TD_MAX_PROJ; ++i) {
        if (!g->projs[i].active) { slot = &g->projs[i]; break; }
    }
    if (!slot) slot = &g->projs[0];
    slot->active        = 1u;
    slot->tower_kind    = tw->kind;
    slot->owner_idx     = tw->owner_idx;
    slot->tower_level   = tw->level;
    slot->tower_idx     = tower_idx;
    slot->target_creep  = target_creep;
    slot->x = x; slot->y = y; slot->z = z;
    slot->tx = g->world.px[g->creeps[target_creep].ent_id];
    slot->ty = g->world.py[g->creeps[target_creep].ent_id];
    slot->tz = g->world.pz[g->creeps[target_creep].ent_id] + 0.45f;
    {
        float dx = slot->tx - x, dy = slot->ty - y;
        float d = sqrtf(dx * dx + dy * dy);
        if (d < 0.01f) d = 0.01f;
        slot->vx = (dx / d) * spd;
        slot->vy = (dy / d) * spd;
        slot->vz = (tw->kind == TD_TOWER_CANNON) ? 4.2f : 0.0f;
    }
    slot->damage        = dmg;
    slot->splash_radius = splash;
    slot->life          = 2.6f;
    slot->abgr          = col;
}

static void step_towers(TdGame *g, float sim_dt) {
    MK_World *w = &g->world;

    for (int t = 0; t < (int)TD_MAX_TOWERS; ++t) {
        TdTower *tw = &g->towers[t];
        const TdTowerDef *def;
        float rng, dmg, interval;
        int best_c = -1;
        float best_score = -1.0f;

        if (!tw->active) continue;
        if (tw->jammed_timer > 0.0f) {
            tw->jammed_timer = fmaxf(0.0f, tw->jammed_timer - sim_dt);
            tw->recoil = fmaxf(0.0f, tw->recoil - sim_dt * 6.0f);
            continue;
        }
        tw->pulse_phase += sim_dt * (tw->overclock_t > 0.0f ? 6.5f : 3.2f);
        if (tw->recoil > 0.0f) tw->recoil = fmaxf(0.0f, tw->recoil - sim_dt * 6.0f);
        if (tw->fire_cd > 0.0f) tw->fire_cd -= sim_dt;

        def = td_tower_def((int)tw->kind);
        rng = td_tower_range(tw);
        dmg = td_tower_damage(tw);
        interval = td_tower_fire_interval(tw);

        /* Target selection: Sniper targets Boss/Disruptor/Healer; Cryo locks Blinkers & reveals Cloaked! */
        for (int c = 0; c < (int)TD_MAX_CREEPS; ++c) {
            TdCreep *cr = &g->creeps[c];
            float dx, dy, d2, sc;
            int can_see;
            if (!cr->active) continue;
            can_see = td_creep_is_targetable(cr, (int)tw->level) ||
                      tw->kind == TD_TOWER_CRYO || tw->kind == TD_TOWER_FLAMER;
            if (!can_see) continue;
            dx = w->px[cr->ent_id] - tw->wx;
            dy = w->py[cr->ent_id] - tw->wy;
            d2 = dx * dx + dy * dy;
            if (d2 > rng * rng) continue;
            if (tw->kind == TD_TOWER_SNIPER) {
                sc = (cr->hp + cr->shield) * 0.01f + cr->progress +
                     (cr->kind == TD_CREEP_BOSS ? 65.0f : 0.0f) +
                     (cr->kind == TD_CREEP_DISRUPTOR ? 55.0f : 0.0f) +
                     (cr->kind == TD_CREEP_HEALER ? 50.0f : 0.0f);
            } else if (tw->kind == TD_TOWER_CRYO) {
                sc = cr->progress + (cr->slow_timer < 0.4f ? 18.0f : 0.0f) +
                     (cr->kind == TD_CREEP_BLINKER ? 14.0f : 0.0f) +
                     (cr->kind == TD_CREEP_CLOAKED && cr->revealed_timer <= 0.0f ? 22.0f : 0.0f);
            } else {
                sc = cr->progress;
            }
            if (sc > best_score) { best_score = sc; best_c = c; }
        }
        if (best_c < 0) continue;

        {
            uint32_t ceid = g->creeps[best_c].ent_id;
            float dx = w->px[ceid] - tw->wx;
            float dy = w->py[ceid] - tw->wy;
            tw->yaw = atan2f(dy, dx);
        }

        if (tw->fire_cd > 0.0f) continue;
        tw->fire_cd = interval;
        tw->recoil  = 1.0f;

        if (tw->kind == TD_TOWER_TESLA) {
            /* Instant Chain Lightning jumping across 3..5 creeps (armor-piercing, resists shields!) */
            int max_hops = 2 + (int)tw->level;
            int hit_list[6];
            int hit_cnt = 0;
            float lx = tw->wx, ly = tw->wy, lz = tw->wz + 1.35f;
            int cur = best_c;
            float hop_dmg = dmg;

            push_sound(g, TD_SND_TESLA);
            for (int hop = 0; hop < max_hops && cur >= 0; ++hop) {
                TdCreep *cr = &g->creeps[cur];
                float cx = w->px[cr->ent_id], cy = w->py[cr->ent_id], cz = w->pz[cr->ent_id] + 0.55f;
                hit_list[hit_cnt++] = cur;
                spawn_beam(g, lx, ly, lz, cx, cy, cz, 0.16f, 0.14f, def->accent_abgr);
                if (tw->level >= 3u) cr->stun_timer = fmaxf(cr->stun_timer, 0.25f);
                damage_creep(g, cur, hop_dmg, 1, (int)tw->owner_idx, t);
                lx = cx; ly = cy; lz = cz;
                hop_dmg *= 0.80f;

                /* Find nearest unhit visible creep within 3.6 tiles for next chain jump */
                cur = -1;
                float best_d2 = 3.6f * 3.6f;
                for (int nc = 0; nc < (int)TD_MAX_CREEPS; ++nc) {
                    int used = 0;
                    float ndx, ndy, nd2;
                    if (!g->creeps[nc].active || !td_creep_is_targetable(&g->creeps[nc], (int)tw->level)) continue;
                    for (int h = 0; h < hit_cnt; ++h) if (hit_list[h] == nc) { used = 1; break; }
                    if (used) continue;
                    ndx = w->px[g->creeps[nc].ent_id] - lx;
                    ndy = w->py[g->creeps[nc].ent_id] - ly;
                    nd2 = ndx * ndx + ndy * ndy;
                    if (nd2 < best_d2) { best_d2 = nd2; cur = nc; }
                }
            }
        } else if (tw->kind == TD_TOWER_SNIPER) {
            /* Instant Railgun Beam with huge armor-piercing burst! */
            TdCreep *cr = &g->creeps[best_c];
            float cx = w->px[cr->ent_id], cy = w->py[cr->ent_id], cz = w->pz[cr->ent_id] + 0.60f;
            float mx = tw->wx + cosf(tw->yaw) * 0.75f;
            float my = tw->wy + sinf(tw->yaw) * 0.75f;
            push_sound(g, TD_SND_SNIPER);
            spawn_beam(g, mx, my, tw->wz + 1.08f, cx, cy, cz, 0.22f, 0.16f, def->accent_abgr);
            spawn_fx(g, MK_MESH_SPHERE, cx, cy, cz, 0.0f, 0.0f, 0.4f, 0.55f, 0.08f, 0.18f, def->accent_abgr);
            damage_creep(g, best_c, dmg, 1, (int)tw->owner_idx, t);
        } else if (tw->kind == TD_TOWER_CRYO) {
            /* Cryo Frost Pulse: chills & locks Phase Blinkers, reveals Cloaked; Brute/Boss resist 50% slow */
            TdCreep *cr = &g->creeps[best_c];
            float cx = w->px[cr->ent_id], cy = w->py[cr->ent_id], cz = w->pz[cr->ent_id];
            float rad = def->splash_radius + (float)(tw->level - 1u) * 0.45f;
            float slow_f = (tw->level == 1u) ? 0.55f : (tw->level == 2u ? 0.46f : 0.36f);
            float slow_d = 2.6f + (float)(tw->level - 1u) * 0.7f;
            push_sound(g, TD_SND_CRYO);
            spawn_beam(g, tw->wx, tw->wy, tw->wz + 1.15f, cx, cy, cz + 0.5f, 0.16f, 0.14f, def->accent_abgr);
            spawn_fx(g, MK_MESH_RING, cx, cy, cz + 0.06f, 0.0f, 0.0f, 0.0f, 0.5f, rad * 2.0f, 0.34f, def->tint_abgr);
            for (int c = 0; c < (int)TD_MAX_CREEPS; ++c) {
                float dx, dy;
                if (!g->creeps[c].active) continue;
                dx = w->px[g->creeps[c].ent_id] - cx;
                dy = w->py[g->creeps[c].ent_id] - cy;
                if (dx * dx + dy * dy <= rad * rad) {
                    float eff_slow = slow_f;
                    if (g->creeps[c].kind == TD_CREEP_BRUTE || g->creeps[c].kind == TD_CREEP_BOSS) {
                        eff_slow = 1.0f - (1.0f - slow_f) * 0.50f;
                    }
                    if (g->creeps[c].kind == TD_CREEP_CLOAKED) {
                        g->creeps[c].revealed_timer = fmaxf(g->creeps[c].revealed_timer, 4.5f);
                    }
                    g->creeps[c].slow_timer = fmaxf(g->creeps[c].slow_timer, slow_d);
                    if (g->creeps[c].slow_factor <= 0.01f || eff_slow < g->creeps[c].slow_factor) {
                        g->creeps[c].slow_factor = eff_slow;
                    }
                    damage_creep(g, c, dmg, 1, (int)tw->owner_idx, t);
                }
            }
        } else {
            /* Projectile towers: Gatling, Cannon, Flamer */
            float mx = tw->wx + cosf(tw->yaw) * 0.62f;
            float my = tw->wy + sinf(tw->yaw) * 0.62f;
            float splash = def->splash_radius > 0.0f ? (def->splash_radius + (float)(tw->level - 1u) * 0.35f) : 0.0f;
            spawn_tower_proj(g, t, best_c, mx, my, tw->wz + 0.96f, def->proj_speed, dmg, splash, def->accent_abgr);
            spawn_fx(g, MK_MESH_SPHERE, mx, my, tw->wz + 0.98f, 0.0f, 0.0f, 0.2f, 0.34f, 0.05f, 0.08f, def->accent_abgr);
            push_sound(g, tw->kind == TD_TOWER_CANNON ? TD_SND_CANNON
                        : (tw->kind == TD_TOWER_FLAMER ? TD_SND_FLAMER : TD_SND_GATLING));
        }
    }
}

static void step_projectiles_and_pools(TdGame *g, float sim_dt) {
    MK_World *w = &g->world;

    for (uint32_t i = 0u; i < TD_MAX_PROJ; ++i) {
        TdProj *pr = &g->projs[i];
        float dx, dy, d, step;
        if (!pr->active) continue;
        pr->life -= sim_dt;
        if (pr->life <= 0.0f) { pr->active = 0u; continue; }

        if (pr->target_creep >= 0 && pr->target_creep < (int)TD_MAX_CREEPS &&
            g->creeps[pr->target_creep].active) {
            uint32_t ceid = g->creeps[pr->target_creep].ent_id;
            pr->tx = w->px[ceid];
            pr->ty = w->py[ceid];
            pr->tz = w->pz[ceid] + 0.45f;
        }
        dx = pr->tx - pr->x; dy = pr->ty - pr->y;
        d = sqrtf(dx * dx + dy * dy);
        step = sqrtf(pr->vx * pr->vx + pr->vy * pr->vy) * sim_dt;
        if (d <= step + 0.36f) {
            /* Impact! */
            float ix = pr->tx, iy = pr->ty, iz = mk_sample_ground_z(w, ix, iy);
            if (pr->tower_kind == TD_TOWER_CANNON) {
                g->cam_shake = fmaxf(g->cam_shake, 0.16f);
                push_sound(g, TD_SND_EXPLODE);
                spawn_fx(g, MK_MESH_SPHERE, ix, iy, iz + 0.45f, 0.0f, 0.0f, 0.6f, 0.6f, pr->splash_radius * 0.72f, 0.24f, td_rgba(255, 165, 55, 255));
                spawn_fx(g, MK_MESH_RING,   ix, iy, iz + 0.06f, 0.0f, 0.0f, 0.0f, 0.6f, pr->splash_radius * 2.0f, 0.30f, td_rgba(255, 118, 42, 255));
                for (int c = 0; c < (int)TD_MAX_CREEPS; ++c) {
                    float cdx, cdy, cd;
                    if (!g->creeps[c].active) continue;
                    cdx = w->px[g->creeps[c].ent_id] - ix;
                    cdy = w->py[g->creeps[c].ent_id] - iy;
                    cd = sqrtf(cdx * cdx + cdy * cdy);
                    if (cd <= pr->splash_radius) {
                        float fall = 1.0f - clampf(cd / (pr->splash_radius + 0.4f), 0.0f, 0.45f);
                        damage_creep(g, c, pr->damage * fall, 0, (int)pr->owner_idx, pr->tower_idx);
                    }
                }
            } else if (pr->tower_kind == TD_TOWER_FLAMER) {
                spawn_fx(g, MK_MESH_SPHERE, ix, iy, iz + 0.35f, 0.0f, 0.0f, 0.8f, 0.55f, 0.95f, 0.22f, td_rgba(255, 112, 32, 255));
                for (int c = 0; c < (int)TD_MAX_CREEPS; ++c) {
                    float cdx, cdy;
                    if (!g->creeps[c].active) continue;
                    cdx = w->px[g->creeps[c].ent_id] - ix;
                    cdy = w->py[g->creeps[c].ent_id] - iy;
                    if (cdx * cdx + cdy * cdy <= pr->splash_radius * pr->splash_radius) {
                        if (g->creeps[c].kind == TD_CREEP_CLOAKED) {
                            g->creeps[c].revealed_timer = fmaxf(g->creeps[c].revealed_timer, 4.5f);
                        }
                        g->creeps[c].burn_timer = fmaxf(g->creeps[c].burn_timer, 3.0f);
                        g->creeps[c].burn_dps = fmaxf(g->creeps[c].burn_dps, 9.5f * (float)pr->tower_level);
                        g->creeps[c].burn_owner = pr->owner_idx;
                        damage_creep(g, c, pr->damage, 1, (int)pr->owner_idx, pr->tower_idx);
                    }
                }
                if (pr->tower_level >= 2u && rng_f01(g) < 0.45f) {
                    spawn_pool(g, 1, (int)pr->owner_idx, ix, iy, 1.45f, 2.6f, 12.0f * (float)pr->tower_level);
                }
            } else {
                /* Gatling direct hit */
                spawn_fx(g, MK_MESH_SPHERE, ix, iy, iz + 0.5f, 0.0f, 0.0f, 0.3f, 0.24f, 0.04f, 0.12f, pr->abgr);
                if (pr->target_creep >= 0 && pr->target_creep < (int)TD_MAX_CREEPS && g->creeps[pr->target_creep].active) {
                    damage_creep(g, pr->target_creep, pr->damage, 0, (int)pr->owner_idx, pr->tower_idx);
                }
            }
            pr->active = 0u;
        } else {
            float spd = sqrtf(pr->vx * pr->vx + pr->vy * pr->vy);
            pr->vx = (dx / d) * spd;
            pr->vy = (dy / d) * spd;
            pr->x += pr->vx * sim_dt;
            pr->y += pr->vy * sim_dt;
            if (pr->tower_kind == TD_TOWER_CANNON) {
                pr->vz -= 12.0f * sim_dt;
                pr->z = fmaxf(0.35f, pr->z + pr->vz * sim_dt);
            } else {
                pr->z += (pr->tz - pr->z) * clampf(sim_dt * 10.0f, 0.0f, 1.0f);
            }
        }
    }

    /* Burning napalm ground pools (ignite & reveal Cloaked units!) */
    for (uint32_t i = 0u; i < TD_MAX_POOLS; ++i) {
        TdPool *pl = &g->pools[i];
        if (!pl->active) continue;
        pl->timer -= sim_dt;
        pl->tick_cd -= sim_dt;
        if (pl->tick_cd <= 0.0f) {
            pl->tick_cd = 0.30f;
            for (int c = 0; c < (int)TD_MAX_CREEPS; ++c) {
                float dx, dy;
                if (!g->creeps[c].active) continue;
                dx = w->px[g->creeps[c].ent_id] - pl->x;
                dy = w->py[g->creeps[c].ent_id] - pl->y;
                if (dx * dx + dy * dy <= pl->radius * pl->radius) {
                    if (g->creeps[c].kind == TD_CREEP_CLOAKED) {
                        g->creeps[c].revealed_timer = fmaxf(g->creeps[c].revealed_timer, 3.0f);
                    }
                    g->creeps[c].burn_timer = fmaxf(g->creeps[c].burn_timer, 1.4f);
                    damage_creep(g, c, pl->dps * 0.30f, 1, (int)pl->owner_idx, -1);
                }
            }
        }
        if (pl->timer <= 0.0f) pl->active = 0u;
    }
}

static void step_creeps_and_waves(TdGame *g, float sim_dt) {
    MK_World *w = &g->world;
    int alive = 0;

    if (g->core_hit_flash > 0.0f) g->core_hit_flash = fmaxf(0.0f, g->core_hit_flash - sim_dt);

    /* Wave director: prep countdown -> active spawning -> wave clear -> next wave / map clear */
    if (!g->wave_active) {
        if (td_tutorial_waiting_for_build(g)) {
            /* Never punish a new player for reading or finding the build pads. */
            g->wave_prep_timer = 12.0f;
        } else {
            g->wave_prep_timer -= sim_dt;
        }
        if (g->wave_prep_timer <= 0.0f) {
            g->wave_prep_timer = 0.0f;
            g->wave_active = 1;
            g->wave_banner_timer = 2.4f;
            build_wave_queue(g);
            push_sound(g, TD_SND_WAVE_START);
        }
    } else if (g->spawn_head < g->spawn_tail) {
        g->spawn_timer -= sim_dt;
        if (g->spawn_timer <= 0.0f) {
            const TdSpawnItem *it = &g->spawn_q[g->spawn_head++];
            spawn_creep(g, it->kind, it->lane, it->hp_scale, 1, 0.0f, 0.0f, 0);
            g->spawn_timer = it->delay;
        }
    }

    for (int i = 0; i < (int)TD_MAX_CREEPS; ++i) {
        TdCreep *cr = &g->creeps[i];
        uint32_t eid;
        const TdLane *ln;
        float spd, tx, ty, dx, dy, d;

        if (!cr->active) continue;
        eid = cr->ent_id;
        ln = &g->lanes[cr->lane];

        /* Burn DoT */
        if (cr->burn_timer > 0.0f) {
            cr->burn_timer -= sim_dt;
            damage_creep(g, i, cr->burn_dps * sim_dt, 1, (int)cr->burn_owner, -1);
            if (!cr->active) continue;
        }

        /* Revealed timer & Energy Shield regeneration (after 3.2s out of shield fire) */
        if (cr->revealed_timer > 0.0f) cr->revealed_timer = fmaxf(0.0f, cr->revealed_timer - sim_dt);
        if (cr->max_shield > 0.0f && cr->shield < cr->max_shield) {
            if (cr->shield_regen_cd > 0.0f) {
                cr->shield_regen_cd = fmaxf(0.0f, cr->shield_regen_cd - sim_dt);
            } else {
                cr->shield = fminf(cr->max_shield, cr->shield + cr->max_shield * 0.12f * sim_dt);
            }
        }

        /* Special creep abilities: Healer pulse, Disruptor jammer pulse, Blinker cooldown */
        if (cr->kind == TD_CREEP_HEALER && cr->stun_timer <= 0.0f) {
            cr->ability_cd -= sim_dt;
            if (cr->ability_cd <= 0.0f) {
                cr->ability_cd = 2.6f;
                spawn_fx(g, MK_MESH_RING, w->px[eid], w->py[eid], w->pz[eid] + 0.08f,
                         0.0f, 0.0f, 0.0f, 0.5f, 6.8f, 0.36f, td_rgba(92, 255, 205, 255));
                for (int j = 0; j < (int)TD_MAX_CREEPS; ++j) {
                    float hdx, hdy;
                    if (!g->creeps[j].active) continue;
                    hdx = w->px[g->creeps[j].ent_id] - w->px[eid];
                    hdy = w->py[g->creeps[j].ent_id] - w->py[eid];
                    if (hdx * hdx + hdy * hdy <= 3.6f * 3.6f) {
                        g->creeps[j].hp = fminf(g->creeps[j].max_hp, g->creeps[j].hp + g->creeps[j].max_hp * 0.16f);
                        w->hp[g->creeps[j].ent_id] = g->creeps[j].hp;
                    }
                }
            }
        } else if (cr->kind == TD_CREEP_DISRUPTOR && cr->stun_timer <= 0.0f) {
            cr->ability_cd -= sim_dt;
            if (cr->ability_cd <= 0.0f) {
                cr->ability_cd = 5.0f;
                trigger_tower_jam_pulse(g, w->px[eid], w->py[eid], w->pz[eid], 4.0f, 2.6f);
            }
        } else if (cr->kind == TD_CREEP_BLINKER && cr->ability_cd > 0.0f) {
            cr->ability_cd = fmaxf(0.0f, cr->ability_cd - sim_dt);
        }

        /* Status timers & visual tint */
        if (cr->slow_timer > 0.0f) cr->slow_timer = fmaxf(0.0f, cr->slow_timer - sim_dt);
        if (cr->stun_timer > 0.0f) cr->stun_timer = fmaxf(0.0f, cr->stun_timer - sim_dt);
        if (cr->flash_timer > 0.0f) {
            cr->flash_timer -= sim_dt;
            g->entity_tints[eid] = td_rgba(255, 255, 224, 255);
        } else if (cr->stun_timer > 0.0f) {
            g->entity_tints[eid] = td_rgba(120, 232, 255, 255);
        } else if (cr->burn_timer > 0.0f) {
            g->entity_tints[eid] = td_rgba(255, 138, 48, 255);
        } else if (cr->slow_timer > 0.0f) {
            g->entity_tints[eid] = td_rgba(116, 222, 255, 255);
        } else if (cr->kind == TD_CREEP_CLOAKED) {
            g->entity_tints[eid] = (cr->revealed_timer > 0.0f)
                                   ? td_rgba(92, 238, 255, 255)
                                   : td_rgba(24, 42, 54, 255);
        } else {
            g->entity_tints[eid] = cr->base_tint;
        }

        /* Move along exact lane waypoints */
        spd = cr->base_speed;
        if (cr->slow_timer > 0.0f) spd *= (cr->slow_factor > 0.15f ? cr->slow_factor : 0.50f);
        if (cr->stun_timer > 0.0f) spd = 0.0f;

        tx = ln->wx[cr->wp_idx] - 0.5f;
        ty = ln->wy[cr->wp_idx] - 0.5f;
        dx = tx - w->px[eid];
        dy = ty - w->py[eid];
        d = sqrtf(dx * dx + dy * dy);
        if (spd > 0.0f) {
            float step = spd * sim_dt;
            if (d <= step + 0.08f) {
                w->px[eid] = tx;
                w->py[eid] = ty;
                cr->progress += d;
                if ((int)cr->wp_idx + 1 < ln->count) {
                    cr->wp_idx++;
                } else {
                    /* Reached Reactor Core! */
                    char msg[24];
                    g->core_hp -= cr->core_dmg;
                    if (g->core_hp < 0) g->core_hp = 0;
                    g->core_hit_flash = 0.45f;
                    g->cam_shake = fmaxf(g->cam_shake, 0.36f);
                    push_sound(g, TD_SND_CORE_HIT);
                    spawn_fx(g, MK_MESH_RING, g->core_x, g->core_y, g->core_z + 0.12f,
                             0.0f, 0.0f, 0.0f, 0.8f, 4.8f, 0.38f, td_rgba(255, 65, 65, 255));
                    snprintf(msg, sizeof(msg), "-%d CORE!", cr->core_dmg);
                    spawn_popup(g, g->core_x, g->core_y, g->core_z + 2.2f, msg, td_rgba(255, 78, 78, 255));
                    cr->active = 0u;
                    w->flags[eid] &= (uint8_t)~(MK_ENT_ALIVE | MK_ENT_ACTIVE);
                    if (g->boss_creep_idx == i) g->boss_creep_idx = -1;
                    if (g->core_hp <= 0) {
                        g->phase = TD_PHASE_GAME_OVER;
                        g->end_cursor = 0;
                        return;
                    }
                    continue;
                }
            } else {
                w->px[eid] += (dx / d) * step;
                w->py[eid] += (dy / d) * step;
                cr->progress += step;
                w->yaw[eid] = atan2f(dy, dx);
            }
        }
        w->pz[eid] = mk_sample_ground_z(w, w->px[eid], w->py[eid]);
        alive++;
    }

    g->creeps_alive = alive;

    /* Wave completion: tight co-op split bonus + 5% Savings Interest (capped at $25)! */
    if (g->wave_active && g->spawn_head >= g->spawn_tail && alive == 0) {
        int joined = td_joined_count(g);
        int wave_pool = 30 + g->wave * 10;
        int base_bonus = wave_pool / joined;
        if (base_bonus < 12) base_bonus = 12;
        g->wave_active = 0;
        for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
            int interest, gain;
            char msg[32];
            if (!g->players[p].joined) continue;
            interest = (g->players[p].gold * 5) / 100;
            if (interest > 25) interest = 25;
            gain = base_bonus + interest;
            g->players[p].gold += gain;
            g->players[p].total_gold += gain;
            if (interest > 0) snprintf(msg, sizeof(msg), "+$%d (+$%d INT)", base_bonus, interest);
            else snprintf(msg, sizeof(msg), "+$%d CLEAR", base_bonus);
            spawn_popup(g, w->px[p], w->py[p], w->pz[p] + 2.0f, msg, td_rgba(120, 255, 170, 255));
        }
        if (!g->endless_mode && g->wave + 1 >= g->wave_count) {
            push_sound(g, TD_SND_MAP_CLEAR);
            if (g->map_idx + 1 >= (int)TD_MAP_COUNT) {
                g->phase = TD_PHASE_VICTORY;
                g->end_cursor = 0;
            } else {
                g->phase = TD_PHASE_MAP_CLEAR;
                g->phase_timer = 3.2f;
            }
        } else {
            char banner[80];
            g->wave++;
            g->wave_prep_timer = (g->map_idx == 0) ? 10.0f : 8.5f;
            push_sound(g, TD_SND_WAVE_CLEAR);
            snprintf(banner, sizeof(banner), "CLEARED! %s",
                     td_wave_preview_text(g, g->wave));
            set_event_banner(g, banner, 3.6f, td_rgba(115, 255, 165, 255));
        }
    }
}

static void step_fx_beams_popups(TdGame *g, float dt) {
    for (uint32_t i = 0u; i < TD_MAX_FX; ++i) {
        TdFx *f = &g->fx[i];
        if (!f->active) continue;
        f->age += dt;
        if (f->age >= f->life) { f->active = 0u; continue; }
        f->x += f->vx * dt;
        f->y += f->vy * dt;
        f->z += f->vz * dt;
        f->vz -= 9.8f * dt;
        if (f->z < 0.04f) f->z = 0.04f;
    }
    for (uint32_t i = 0u; i < TD_MAX_BEAMS; ++i) {
        TdBeam *b = &g->beams[i];
        if (!b->active) continue;
        b->age += dt;
        if (b->age >= b->life) b->active = 0u;
    }
    for (uint32_t i = 0u; i < TD_MAX_POPUPS; ++i) {
        TdPopup *pp = &g->popups[i];
        if (!pp->active) continue;
        pp->age += dt;
        pp->wz += dt * 0.95f;
        if (pp->age >= pp->life) pp->active = 0u;
    }
}

static void step_dynamic_lights(TdGame *g) {
    MK_World *w = &g->world;
    w->static_light_count = 0u;
    w->light_count = 0u;

    for (uint32_t i = 0u; i < g->static_light_count && w->light_count < MK_MAX_LIGHTS; ++i) {
        const MK_Light *sl = &g->static_lights[i];
        mk_push_dynamic_light(w, sl->wx, sl->wy, sl->wz, sl->radius, sl->r, sl->g, sl->b, sl->intensity);
    }
    /* Glowing Core light */
    if (w->light_count < MK_MAX_LIGHTS) {
        if (g->core_hit_flash > 0.0f) {
            mk_push_dynamic_light(w, g->core_x, g->core_y, g->core_z + 1.8f, 11.0f, 1.0f, 0.25f, 0.20f, 5.2f);
        } else {
            float p = 3.8f + 0.6f * sinf(g->sim_time * 3.5f);
            mk_push_dynamic_light(w, g->core_x, g->core_y, g->core_z + 1.8f, 10.5f, 0.35f, 0.88f, 1.0f, p);
        }
    }
    /* Firing towers emit crisp tactical muzzle/arc glows */
    for (int t = 0; t < (int)TD_MAX_TOWERS && w->light_count < MK_MAX_LIGHTS; ++t) {
        const TdTower *tw = &g->towers[t];
        if (!tw->active || tw->recoil <= 0.15f) continue;
        {
            uint32_t c = td_tower_def((int)tw->kind)->accent_abgr;
            float r = (float)(c & 0xFFu) / 255.0f;
            float gg = (float)((c >> 8) & 0xFFu) / 255.0f;
            float b = (float)((c >> 16) & 0xFFu) / 255.0f;
            mk_push_dynamic_light(w, tw->wx, tw->wy, tw->wz + 1.3f, 6.2f, r, gg, b, 3.2f * tw->recoil);
        }
    }
    /* Hero lights */
    for (int p = 0; p < (int)TD_MAX_PLAYERS && w->light_count < MK_MAX_LIGHTS; ++p) {
        if (!g->players[p].joined) continue;
        mk_push_dynamic_light(w, w->px[p], w->py[p], w->pz[p] + 1.5f, 6.0f,
                              (float)g->players[p].color_r / 255.0f,
                              (float)g->players[p].color_g / 255.0f,
                              (float)g->players[p].color_b / 255.0f, 2.2f);
    }
}

/* ============================================================================
 * 3D Overlay Builder (Towers, Range Previews, Core Crystal, Portals, Beams, FX)
 * ============================================================================ */

static void push_ov(TdGame *g, float wx, float wy, float wz, float scale, float yaw, uint16_t mesh_id, uint32_t abgr) {
    MK_Instance *m;
    if (g->overlay_count >= MK_MAX_OVERLAY) return;
    m = &g->overlay_buf[g->overlay_count++];
    m->wx = wx; m->wy = wy; m->wz = wz;
    m->scale = scale;
    m->yaw_u16 = pack_yaw_u16(yaw);
    m->mesh_id = mesh_id;
    m->flags_team = 0u;
    m->height_q8 = 256u;
    m->rgba_tint = abgr;
    m->entity_id = 0u;
}

static void push_tower_3d(TdGame *g, const TdTower *tw) {
    const TdTowerDef *def = td_tower_def((int)tw->kind);
    float x = tw->wx, y = tw->wy, z = tw->wz;
    float yaw = tw->yaw;
    float fx = cosf(yaw), fy = sinf(yaw);
    float rx = -fy, ry = fx;
    float kick = 0.14f * tw->recoil;
    float lvl_sc = 0.90f + (float)(tw->level - 1u) * 0.10f;
    uint32_t owner_col = g->players[tw->owner_idx].ring_abgr;

    /* Owner ground ring + overclock boost ring + jammed hazard ring */
    push_ov(g, x, y, z + 0.02f, 0.92f, 0.0f, MK_MESH_RING, owner_col);
    if (tw->jammed_timer > 0.0f) {
        float pulse = 1.22f + 0.18f * sinf(g->sim_time * 16.0f);
        push_ov(g, x, y, z + 0.06f, pulse, 0.0f, MK_MESH_RING, td_rgba(255, 118, 36, 255));
    } else if (tw->overclock_t > 0.0f) {
        float pulse = 1.24f + 0.14f * sinf(g->sim_time * 12.0f);
        push_ov(g, x, y, z + 0.04f, pulse, 0.0f, MK_MESH_RING, td_rgba(120, 248, 255, 255));
    }

    /* Core turret base + distinct per-type weapon crown (dimmed hazard tint while jammed) */
    push_ov(g, x, y, z, lvl_sc, yaw, MK_MESH_TURRET,
            tw->jammed_timer > 0.0f ? td_rgba(125, 68, 36, 255) : def->tint_abgr);

    if (tw->kind == TD_TOWER_GATLING) {
        float s = 0.13f;
        push_ov(g, x + fx * (0.45f - kick) + rx * s, y + fy * (0.45f - kick) + ry * s, z + 0.10f, 0.34f, yaw, MK_MESH_PROJECTILE, def->accent_abgr);
        push_ov(g, x + fx * (0.45f - kick) - rx * s, y + fy * (0.45f - kick) - ry * s, z + 0.10f, 0.34f, yaw, MK_MESH_PROJECTILE, def->accent_abgr);
    } else if (tw->kind == TD_TOWER_CANNON) {
        push_ov(g, x - fx * kick, y - fy * kick, z + 0.72f, 0.42f * lvl_sc, yaw, MK_MESH_BOX, td_rgba(84, 92, 108, 255));
        push_ov(g, x + fx * (0.44f - kick), y + fy * (0.44f - kick), z + 0.30f, 0.44f, yaw, MK_MESH_PROJECTILE, def->accent_abgr);
    } else if (tw->kind == TD_TOWER_CRYO) {
        float bob = 0.08f * sinf(tw->pulse_phase);
        push_ov(g, x, y, z + 1.15f + bob, 0.36f * lvl_sc, tw->pulse_phase, MK_MESH_SPHERE, def->accent_abgr);
        push_ov(g, x, y, z + 0.92f, 0.85f * lvl_sc, tw->pulse_phase, MK_MESH_RING, def->tint_abgr);
    } else if (tw->kind == TD_TOWER_TESLA) {
        float bob = 0.06f * sinf(tw->pulse_phase * 1.5f);
        push_ov(g, x, y, z + 1.38f + bob, 0.34f * lvl_sc, tw->pulse_phase, MK_MESH_SPHERE, def->accent_abgr);
        push_ov(g, x, y, z + 1.05f, 0.68f * lvl_sc, -tw->pulse_phase, MK_MESH_RING, def->tint_abgr);
    } else if (tw->kind == TD_TOWER_SNIPER) {
        push_ov(g, x + fx * (0.64f - kick), y + fy * (0.64f - kick), z + 0.24f, 0.56f, yaw, MK_MESH_PROJECTILE, def->accent_abgr);
        push_ov(g, x, y, z + 1.08f, 0.24f, yaw, MK_MESH_SPHERE, def->accent_abgr);
    } else { /* FLAMER */
        push_ov(g, x - fx * 0.20f, y - fy * 0.20f, z + 0.68f, 0.36f, yaw, MK_MESH_FUEL_BARREL, td_rgba(220, 82, 34, 255));
        push_ov(g, x + fx * (0.48f - kick), y + fy * (0.48f - kick), z + 0.84f, 0.26f, yaw, MK_MESH_SPHERE, def->accent_abgr);
    }

    /* Upgrade level visual pips: MK2 cyan collar, MK3 spinning golden crown! */
    if (tw->level >= 2u) {
        push_ov(g, x, y, z + 0.62f, 0.78f, 0.0f, MK_MESH_RING, td_rgba(128, 240, 255, 255));
    }
    if (tw->level >= 3u) {
        push_ov(g, x, y, z + 1.54f, 0.56f, g->sim_time * 3.0f, MK_MESH_RING, td_rgba(255, 224, 78, 255));
    }
}

void td_game_build_overlays(TdGame *g) {
    MK_World *w = &g->world;
    int joined_cnt = td_joined_count(g);
    g->overlay_count = 0u;

    /* 1. Reactor Core landmark + Alien Breach Portals */
    {
        float p = 1.85f + 0.20f * sinf(g->sim_time * 4.2f);
        uint32_t ccol = g->core_hit_flash > 0.0f ? td_rgba(255, 72, 72, 255) : td_rgba(82, 224, 255, 255);
        push_ov(g, g->core_x, g->core_y, g->core_z + 0.04f, p, 0.0f, MK_MESH_RING, ccol);
        push_ov(g, g->core_x, g->core_y, g->core_z, 1.05f, g->sim_time * 0.4f, MK_MESH_CONSOLE, td_rgba(72, 138, 196, 255));
        push_ov(g, g->core_x, g->core_y, g->core_z + 1.38f + 0.14f * sinf(g->sim_time * 3.2f),
                0.56f, g->sim_time * 1.4f, MK_MESH_SPHERE, ccol);
    }
    for (int l = 0; l < g->lane_count; ++l) {
        if (g->lanes[l].count < 2) continue;
        float sx = g->lanes[l].wx[0] - 0.5f;
        float sy = g->lanes[l].wy[0] - 0.5f;
        float sz = mk_sample_ground_z(w, sx, sy);
        float p = 1.95f + 0.22f * sinf(g->sim_time * 5.0f + (float)l);
        push_ov(g, sx, sy, sz + 0.04f, p, 0.0f, MK_MESH_RING, td_rgba(245, 78, 225, 255));
        push_ov(g, sx, sy, sz + 0.55f, 0.46f, g->sim_time * 2.2f, MK_MESH_SPHERE, td_rgba(225, 62, 210, 255));
    }

    /* 2. Static scenic 3D props */
    for (int i = 0; i < g->prop_count; ++i) {
        const TdProp *pr = &g->props[i];
        if (!pr->active) continue;
        push_ov(g, pr->x, pr->y, pr->z, pr->scale, pr->yaw, pr->mesh_id, pr->abgr);
    }

    /* 3. Subtle build-pad corner markers (helps players read open pads immediately) */
    for (uint32_t y = 2u; y < TD_MAP_H - 2u; ++y) {
        for (uint32_t x = 2u; x < TD_MAP_W - 2u; ++x) {
            uint32_t idx = y * TD_MAP_W + x;
            if (g->cell_kind[idx] == TD_CELL_PAD && g->cell_tower[idx] < 0) {
                push_ov(g, (float)x + 0.5f, (float)y + 0.5f, w->tile_height[idx] + 0.02f,
                        0.68f, 0.0f, MK_MESH_RING, td_rgba(128, 178, 198, 255));
            }
        }
    }

    /* 4. Built Defense Towers */
    for (int t = 0; t < (int)TD_MAX_TOWERS; ++t) {
        if (g->towers[t].active) push_tower_3d(g, &g->towers[t]);
    }

    /* 5. Player hero rings, hovered build-pad selector & tower range preview ring */
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        const TdPlayer *pl = &g->players[p];
        if (!pl->joined) continue;
        push_ov(g, w->px[p], w->py[p], w->pz[p] + 0.02f, 1.06f, 0.0f, MK_MESH_RING, pl->ring_abgr);
        if (g->phase == TD_PHASE_PLAYING && pl->hover_valid) {
            float px = (float)pl->hover_tx + 0.5f;
            float py = (float)pl->hover_ty + 0.5f;
            float pz = w->tile_height[(uint32_t)pl->hover_ty * TD_MAP_W + (uint32_t)pl->hover_tx];
            float rng = (pl->hover_tower_idx >= 0)
                        ? td_tower_range(&g->towers[pl->hover_tower_idx])
                        : td_tower_def(pl->selected_tower)->range;
            float pulse = 1.08f + 0.10f * sinf(g->sim_time * 8.0f + (float)p);
            push_ov(g, px, py, pz + 0.05f, pulse, 0.0f, MK_MESH_RING, pl->ring_abgr);
            /* Crisp glowing range perimeter (compact dot count in 3-4P to leave overlay headroom) */
            {
                uint32_t rcol = pl->hover_tower_idx >= 0
                                ? td_rgba(255, 224, 92, 255)
                                : td_tower_def(pl->selected_tower)->accent_abgr;
                const int dots = (joined_cnt >= 3) ? 14 : 20;
                for (int k = 0; k < dots; ++k) {
                    float a = (float)k * (6.2831853f / (float)dots) + g->sim_time * 0.45f;
                    float rx = px + cosf(a) * rng;
                    float ry = py + sinf(a) * rng;
                    if (rx < 1.0f || ry < 1.0f || rx > (float)TD_MAP_W - 1.0f || ry > (float)TD_MAP_H - 1.0f) continue;
                    push_ov(g, rx, ry, mk_sample_ground_z(w, rx, ry) + 0.14f, 0.15f, 0.0f, MK_MESH_SPHERE, rcol);
                }
            }
        }
    }

    /* 6. Distinct tactical auras for Boss, Shielders, Disruptors, Splitters, Blinkers, Cloaked, Healers */
    for (int i = 0; i < (int)TD_MAX_CREEPS; ++i) {
        const TdCreep *cr = &g->creeps[i];
        uint32_t eid;
        float cx, cy, cz;
        if (!cr->active) continue;
        eid = cr->ent_id;
        cx = w->px[eid]; cy = w->py[eid]; cz = w->pz[eid];
        if (cr->kind == TD_CREEP_BOSS) {
            push_ov(g, cx, cy, cz + 0.03f, 2.35f + 0.18f * sinf(g->sim_time * 5.0f),
                    0.0f, MK_MESH_RING, td_rgba(245, 72, 238, 255));
            if (cr->shield > 0.0f) {
                push_ov(g, cx, cy, cz + 0.85f, 2.15f, g->sim_time * 2.0f,
                        MK_MESH_RING, td_rgba(72, 238, 255, 255));
            }
        } else if (cr->shield > 0.0f) {
            push_ov(g, cx, cy, cz + 0.55f, 1.15f + 0.06f * sinf(g->sim_time * 7.0f + (float)i),
                    0.0f, MK_MESH_RING, td_rgba(72, 238, 255, 255));
        } else if (cr->kind == TD_CREEP_DISRUPTOR) {
            push_ov(g, cx, cy, cz + 0.05f, 1.25f + 0.12f * sinf(g->sim_time * 9.0f + (float)i),
                    0.0f, MK_MESH_RING, td_rgba(255, 128, 32, 255));
        } else if (cr->kind == TD_CREEP_SPLITTER) {
            push_ov(g, cx, cy, cz + 0.04f, 1.05f, 0.0f, MK_MESH_RING, td_rgba(148, 245, 78, 255));
        } else if (cr->kind == TD_CREEP_BLINKER) {
            push_ov(g, cx, cy, cz + 0.04f, 0.96f + 0.08f * sinf(g->sim_time * 10.0f),
                    0.0f, MK_MESH_RING, td_rgba(192, 112, 255, 255));
        } else if (cr->kind == TD_CREEP_CLOAKED && cr->revealed_timer > 0.0f) {
            push_ov(g, cx, cy, cz + 0.05f, 1.05f, 0.0f, MK_MESH_RING, td_rgba(92, 238, 255, 255));
        } else if (cr->kind == TD_CREEP_HEALER) {
            push_ov(g, cx, cy, cz + 0.04f, 1.08f, 0.0f, MK_MESH_RING, td_rgba(88, 248, 198, 255));
        }
    }

    /* 7. Ground napalm pools */
    for (uint32_t i = 0u; i < TD_MAX_POOLS; ++i) {
        const TdPool *pl = &g->pools[i];
        if (!pl->active) continue;
        push_ov(g, pl->x, pl->y, pl->z + 0.025f, pl->radius * 1.9f, 0.0f, MK_MESH_RING, td_rgba(255, 138, 36, 255));
        push_ov(g, pl->x, pl->y, pl->z + 0.012f, pl->radius * 1.65f, 0.0f, MK_MESH_DISC, td_rgba(148, 42, 12, 255));
    }

    /* 8. In-flight projectiles & glowing laser/tesla beams */
    for (uint32_t i = 0u; i < TD_MAX_PROJ; ++i) {
        const TdProj *pr = &g->projs[i];
        if (!pr->active) continue;
        push_ov(g, pr->x, pr->y, pr->z, pr->tower_kind == TD_TOWER_CANNON ? 0.34f : 0.24f,
                atan2f(pr->vy, pr->vx), MK_MESH_SPHERE, pr->abgr);
    }
    for (uint32_t i = 0u; i < TD_MAX_BEAMS; ++i) {
        const TdBeam *b = &g->beams[i];
        int segs = 5;
        if (!b->active) continue;
        for (int k = 0; k <= segs; ++k) {
            float t = (float)k / (float)segs;
            float jx = (k > 0 && k < segs) ? sinf((float)k * 3.7f + g->sim_time * 40.0f) * 0.14f : 0.0f;
            float jy = (k > 0 && k < segs) ? cosf((float)k * 2.9f + g->sim_time * 35.0f) * 0.14f : 0.0f;
            push_ov(g, b->x0 + (b->x1 - b->x0) * t + jx,
                       b->y0 + (b->y1 - b->y0) * t + jy,
                       b->z0 + (b->z1 - b->z0) * t,
                       b->width * (1.0f - 0.35f * (b->age / b->life)), 0.0f, MK_MESH_SPHERE, b->abgr);
        }
    }

    /* 9. Short-lived VFX sparks & rings */
    for (uint32_t i = 0u; i < TD_MAX_FX; ++i) {
        const TdFx *f = &g->fx[i];
        float t, sc;
        if (!f->active) continue;
        t = f->age / f->life;
        sc = f->scale0 + (f->scale1 - f->scale0) * t;
        push_ov(g, f->x, f->y, f->z, sc, f->yaw, f->mesh_id, f->abgr);
    }
}

/* ============================================================================
 * Main Simulation Tick
 * ============================================================================ */

void td_game_step(TdGame *g, const TdPlayerInput in[TD_MAX_PLAYERS], float dt) {
    MK_World *w;
    TdPlayerInput zero_in[TD_MAX_PLAYERS];
    float sim_dt;

    if (!g) return;
    if (!in) {
        memset(zero_in, 0, sizeof(zero_in));
        in = zero_in;
    }
    if (dt < 0.0f) dt = 0.0f;
    if (dt > 0.033f) dt = 0.033f;
    g->sim_time += dt;
    w = &g->world;

    /* ---- TITLE ---- */
    if (g->phase == TD_PHASE_TITLE) {
        w->cam.yaw = -1.5707963f + sinf(g->sim_time * 0.22f) * 0.20f;
        w->cam.target[0] = (float)TD_MAP_W * 0.5f + sinf(g->sim_time * 0.30f) * 1.4f;
        w->cam.target[1] = (float)TD_MAP_H * 0.5f;
        w->cam.distance = 27.5f;
        w->cam.pitch = 0.84f;
        mk_cam_update(&w->cam);
        mk_step_fused_soa(w, dt);
        mk_reveal_circle(w, (float)TD_MAP_W * 0.5f, (float)TD_MAP_H * 0.5f, 60.0f);
        step_dynamic_lights(g);
        td_game_build_overlays(g);

        {
            int any_start = 0, any_cancel = 0;
            for (int r = 0; r < AB_ROSTER_SIZE; ++r) {
                const TdPlayerInput *ri = &g->roster_in[r];
                AbRosterEntry *e = &g->roster.entries[r];
                int activity = ri->confirm_pressed || ri->cancel_pressed || ri->start_pressed ||
                               ri->up_pressed || ri->down_pressed || ri->left_pressed || ri->right_pressed ||
                               ri->tower_next_pressed || ri->tower_prev_pressed;
                if (!activity) continue;
                if (e->pad_connected && ab_roster_claim_pad(&g->roster, r, g->controllers)) {
                    g->roster_dirty = 1;
                }
                if (ri->confirm_pressed) {
                    if (ab_roster_toggle(&g->roster, r)) push_sound(g, TD_SND_BUILD);
                    else push_sound(g, TD_SND_ERROR);
                }
                if (ri->left_pressed || ri->right_pressed) {
                    if (ab_roster_cycle_name(&g->roster, r, ri->right_pressed ? 1 : -1)) {
                        g->roster_dirty = 1;
                        push_sound(g, TD_SND_UI_TICK);
                    }
                }
                if (ri->up_pressed || ri->down_pressed) {
                    if (ab_roster_cycle_color(&g->roster, r, ri->up_pressed ? 1 : -1)) {
                        g->roster_dirty = 1;
                        push_sound(g, TD_SND_UI_TICK);
                    }
                }
                if (ri->tower_next_pressed || ri->tower_prev_pressed) {
                    int d = ri->tower_next_pressed ? 1 : -1;
                    g->title_map_idx = (g->title_map_idx + d + (int)TD_MAP_COUNT) % (int)TD_MAP_COUNT;
                    td_game_load_map(g, g->title_map_idx, 1);
                    push_sound(g, TD_SND_UI_TICK);
                }
                if (ri->start_pressed) any_start = 1;
                if (ri->cancel_pressed) any_cancel = 1;
            }
            if (any_start) {
                if (g->roster.selected_count > 0) {
                    td_game_start_selected_campaign(g, g->title_map_idx);
                    push_sound(g, TD_SND_WAVE_START);
                } else {
                    push_sound(g, TD_SND_ERROR);
                }
            }
            if (any_cancel) g->exit_requested = 1;
        }
        return;
    }

    /* ---- PAUSED (Unified anti-phantom-press state machine) ---- */
    if (g->phase == TD_PHASE_PAUSED) {
        int any_u = 0, any_d = 0, any_c = 0, any_ok = 0, any_start = 0;
        int act = -1;
        MkPauseResult res;
#ifdef __ANDROID__
        const int nitems = 5;
        const uint32_t dmask = (1u << 1) | (1u << 2) | (1u << 3) | (1u << 4);
#else
        const int nitems = 4;
        const uint32_t dmask = (1u << 1) | (1u << 2) | (1u << 3);
#endif
        for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
            if (p != 0 && !g->players[p].joined) continue;
            if (in[p].up_pressed) any_u = 1;
            if (in[p].down_pressed) any_d = 1;
            if (in[p].cancel_pressed) any_c = 1;
            if (in[p].confirm_pressed) any_ok = 1;
            if (in[p].start_pressed) any_start = 1;
        }
        res = mk_pause_step(&g->pause, dt, nitems, dmask,
                            any_u, any_d, any_ok, any_c, any_start, &act);
        g->pause_cursor = g->pause.cursor;
        if (res == MK_PAUSE_MOVED || res == MK_PAUSE_DISARMED) {
            push_sound(g, TD_SND_UI_TICK);
        } else if (res == MK_PAUSE_ARMED) {
            push_sound(g, TD_SND_BUILD);
        } else if (res == MK_PAUSE_RESUME) {
            g->phase = g->prev_phase;
            push_sound(g, TD_SND_UI_TICK);
        } else if (res == MK_PAUSE_TRIGGER) {
            if (act == 0) {
                g->phase = g->prev_phase;
                push_sound(g, TD_SND_UI_TICK);
            } else if (act == 1) {
                g->phase = TD_PHASE_PLAYING;
                td_game_load_map(g, g->map_idx, 1);
                push_sound(g, TD_SND_WAVE_START);
            } else if (act == 2) {
#ifdef __ANDROID__
                td_game_start_campaign(g, 1, 0);
#else
                if (g->roster.selected_count > 0) td_game_start_selected_campaign(g, 0);
                else td_game_start_campaign(g, td_joined_count(g), 0);
#endif
                push_sound(g, TD_SND_WAVE_START);
            } else if (act == 3) {
                g->phase = TD_PHASE_PLAYING;
                td_game_load_map(g, (g->map_idx + 1) % (int)TD_MAP_COUNT, 1);
                push_sound(g, TD_SND_WAVE_START);
            } else {
                g->exit_requested = 1;
            }
        }
        return;
    }

    /* ---- MAP CLEAR BANNER ---- */
    if (g->phase == TD_PHASE_MAP_CLEAR) {
        int any_ok = 0;
        g->phase_timer -= dt;
        step_fx_beams_popups(g, dt);
        td_game_build_overlays(g);
        for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
            if (in[p].confirm_pressed || in[p].start_pressed || in[p].build_pressed) any_ok = 1;
        }
        if (g->phase_timer <= 0.0f || any_ok) {
            g->phase = TD_PHASE_PLAYING;
            td_game_load_map(g, g->map_idx + 1, 1);
            push_sound(g, TD_SND_WAVE_START);
        }
        return;
    }

    /* ---- GAME OVER / VICTORY ---- */
    if (g->phase == TD_PHASE_GAME_OVER || g->phase == TD_PHASE_VICTORY) {
        int any_u = 0, any_d = 0, any_ok = 0;
#ifdef __ANDROID__
        const int eitems = 3;
#else
        const int eitems = 2;
#endif
        step_fx_beams_popups(g, dt);
        td_game_build_overlays(g);
        for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
            if (in[p].up_pressed) any_u = 1;
            if (in[p].down_pressed) any_d = 1;
            if (in[p].confirm_pressed || in[p].start_pressed || in[p].build_pressed) any_ok = 1;
        }
        if (any_u) { g->end_cursor = (g->end_cursor + eitems - 1) % eitems; push_sound(g, TD_SND_UI_TICK); }
        else if (any_d) { g->end_cursor = (g->end_cursor + 1) % eitems; push_sound(g, TD_SND_UI_TICK); }
        else if (any_ok) {
            if (g->end_cursor == 0) {
                if (g->phase == TD_PHASE_VICTORY) {
                    g->endless_mode = 1;
                    g->phase = TD_PHASE_PLAYING;
                    g->wave++;
                    g->wave_prep_timer = 5.0f;
                } else {
                    g->phase = TD_PHASE_PLAYING;
                    td_game_load_map(g, g->map_idx, 1);
                }
            } else if (g->end_cursor == 1) {
#ifdef __ANDROID__
                td_game_start_campaign(g, 1, 0);
#else
                g->phase = TD_PHASE_TITLE;
                td_game_load_map(g, 0, 1);
#endif
            } else {
                g->exit_requested = 1;
            }
            push_sound(g, TD_SND_BUILD);
        }
        return;
    }

    /* ---- PLAYING ---- */
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        if (g->players[p].joined && in[p].start_pressed) {
            g->prev_phase = g->phase;
            g->phase = TD_PHASE_PAUSED;
            mk_pause_open(&g->pause);
            g->pause_cursor = 0;
            push_sound(g, TD_SND_UI_TICK);
            return;
        }
    }
    /* Mid-game drop-in for extra couch co-op controllers! */
    for (int r = 0; r < AB_ROSTER_SIZE; ++r) {
        const TdPlayerInput *ri = &g->roster_in[r];
        if (!roster_already_joined(g, r) &&
            (ri->start_pressed || ri->confirm_pressed || ri->build_pressed ||
             fabsf(ri->move_x) > 0.55f || fabsf(ri->move_y) > 0.55f)) {
            drop_in_player(g, r);
        }
    }

    if (g->map_banner_timer > 0.0f) g->map_banner_timer = fmaxf(0.0f, g->map_banner_timer - dt);
    if (g->wave_banner_timer > 0.0f) g->wave_banner_timer = fmaxf(0.0f, g->wave_banner_timer - dt);
    if (g->event_banner_timer > 0.0f) g->event_banner_timer = fmaxf(0.0f, g->event_banner_timer - dt);

    sim_dt = dt * g->game_speed;
    step_players(g, in, dt, sim_dt);
    step_towers(g, sim_dt);
    step_projectiles_and_pools(g, sim_dt);
    step_creeps_and_waves(g, sim_dt);
    step_fx_beams_popups(g, sim_dt);

    /* Gentle camera shake on cannon / EMP / core hits */
    if (g->cam_shake > 0.005f) {
        g->shake_ox = rng_range(g, -g->cam_shake, g->cam_shake);
        g->shake_oy = rng_range(g, -g->cam_shake, g->cam_shake);
        g->cam_shake *= powf(0.015f, dt);
    } else {
        g->cam_shake = 0.0f; g->shake_ox = 0.0f; g->shake_oy = 0.0f;
    }
    w->cam.target[0] = (float)TD_MAP_W * 0.5f + g->shake_ox;
    w->cam.target[1] = (float)TD_MAP_H * 0.5f - 0.35f + g->shake_oy;
    w->cam.target[2] = 0.25f;
    w->cam.yaw       = -1.5707963f;
    w->cam.pitch     = 0.90f;
    w->cam.distance  = 29.2f;
    mk_cam_update(&w->cam);

    /* Monokernel SoA animation + frustum cull + instance emit */
    mk_step_fused_soa(w, sim_dt);
    mk_reveal_circle(w, (float)TD_MAP_W * 0.5f, (float)TD_MAP_H * 0.5f, 60.0f);

    step_dynamic_lights(g);
    td_game_build_overlays(g);
}

/* ============================================================================
 * Headless Verification & Showcase Demo Scenes (All 6 Maps + Title)
 * ============================================================================ */

void td_game_setup_demo_scene(TdGame *g, int scene_kind) {
    static const int demo_sel[TD_MAX_PLAYERS] = { 0, 2, 3, 4 };
    int map = (scene_kind <= 1) ? 0 : (scene_kind - 1);
    if (map >= (int)TD_MAP_COUNT) map = (int)TD_MAP_COUNT - 1;

    td_game_start_campaign(g, scene_kind == 1 ? 4 : 2, map);
    if (scene_kind == 0) {
        g->phase = TD_PHASE_TITLE;
        td_game_step(g, NULL, 0.016f);
        return;
    }

    /* Give showcase gold and build a balanced mix of all 6 tower types on open pads */
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        if (g->players[p].joined) {
            g->players[p].gold = 2500;
            g->players[p].selected_tower = demo_sel[p];
        }
    }
    {
        int built = 0;
        for (int ty = 3; ty < (int)TD_MAP_H - 3 && built < 10; ++ty) {
            for (int tx = 5; tx < (int)TD_MAP_W - 5 && built < 10; ++tx) {
                uint32_t idx = (uint32_t)ty * TD_MAP_W + (uint32_t)tx;
                if (g->cell_kind[idx] == TD_CELL_PAD && g->cell_tower[idx] < 0 && ((tx + ty * 3) % 5 == 0)) {
                    int owner = built % td_joined_count(g);
                    int kind = built % TD_TOWER_COUNT;
                    if (td_try_build_tower(g, owner, tx, ty, kind)) {
                        int twi = g->cell_tower[idx];
                        if (built % 3 == 1) td_try_upgrade_tower(g, owner, twi);
                        if (built % 5 == 0) {
                            td_try_upgrade_tower(g, owner, twi);
                            td_try_upgrade_tower(g, owner, twi);
                        }
                        built++;
                    }
                }
            }
        }
    }
    /* Set realistic mid-match per-player gold so HUD affordability badges look authentic */
    for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
        if (g->players[p].joined) g->players[p].gold = 95 + p * 35;
    }

    /* Launch an action wave showcasing new archetypes (Shielder, Splitter, Disruptor, Boss) */
    g->wave = (scene_kind == 6) ? (TD_WAVES_PER_MAP - 1) : (scene_kind == 1 ? 4 : 5);
    td_call_next_wave_early(g, 0);
    g->map_banner_timer = 0.0f;
    g->wave_banner_timer = 0.0f;
    {
        int frames = (scene_kind == 6) ? 520 : 340;
        for (int f = 0; f < frames; ++f) {
            td_game_step(g, NULL, 1.0f / 60.0f);
        }
    }
}

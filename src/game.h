#ifndef BASTION_GAME_H
#define BASTION_GAME_H

#include "monokernel.h"
#include "mk_pause.h"
#include "renderer_gles3.h"
#include "roster.h"

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- World & pool sizing ---- */
#define TD_MAP_W          38u
#define TD_MAP_H          24u
#define TD_MAP_TILES      (TD_MAP_W * TD_MAP_H)
#define TD_MAX_ENTITIES   256u
#define TD_MAX_PLAYERS    4u
#define TD_MAX_TOWERS     72u
#define TD_MAX_CREEPS     112u
#define TD_MAX_PROJ       128u
#define TD_MAX_BEAMS      48u
#define TD_MAX_POOLS      32u
#define TD_MAX_FX         192u
#define TD_MAX_POPUPS     64u
#define TD_MAX_PROPS      48u
#define TD_MAX_LANES      2u
#define TD_MAX_WAYPOINTS  24u
#define TD_MAX_SND_Q      32u
#define TD_MAX_STATIC_L   20u
#define TD_MAP_COUNT      6u
#define TD_WAVES_PER_MAP  8

/* ---- Tile tactical roles ---- */
typedef enum TdCellKind {
    TD_CELL_DECOR = 0,
    TD_CELL_PATH  = 1,
    TD_CELL_PAD   = 2,
    TD_CELL_SPAWN = 3,
    TD_CELL_CORE  = 4
} TdCellKind;

/* ---- Game phases ---- */
typedef enum TdPhase {
    TD_PHASE_TITLE     = 0,
    TD_PHASE_PLAYING   = 1,
    TD_PHASE_MAP_CLEAR = 2,
    TD_PHASE_PAUSED    = 3,
    TD_PHASE_GAME_OVER = 4,
    TD_PHASE_VICTORY   = 5
} TdPhase;

/* ---- 6 Distinct Tower Archetypes (each upgrades MK1 -> MK2 -> MK3) ---- */
typedef enum TdTowerKind {
    TD_TOWER_GATLING = 0, /* Rapid twin-barrel kinetic autocannon (shreds shields & swarms) */
    TD_TOWER_CANNON  = 1, /* Heavy mortar artillery with explosive splash */
    TD_TOWER_CRYO    = 2, /* Cryo-nitrogen frost projector (slows, reveals stealth, stops blinks) */
    TD_TOWER_TESLA   = 3, /* High-voltage chain lightning spire (anti-armor, MK3 stun) */
    TD_TOWER_SNIPER  = 4, /* Long-range railgun (anti-armor, snipes healers/disruptors/bosses) */
    TD_TOWER_FLAMER  = 5, /* Incendiary plasma jet (burn DoT, reveals stealth, +25% armor melt) */
    TD_TOWER_COUNT   = 6
} TdTowerKind;

/* ---- 12 Distinct Tactical Enemy Creep Archetypes ---- */
typedef enum TdCreepKind {
    TD_CREEP_SWARMER   = 0,  /* Fast numerous alien bugs */
    TD_CREEP_RUNNER    = 1,  /* Ultra-fast neon-yellow sprinters */
    TD_CREEP_STALKER   = 2,  /* Agile mid-HP violet hunters */
    TD_CREEP_ARMORED   = 3,  /* Steel-plated troopers (55% physical resist; weak to Energy/Burn) */
    TD_CREEP_SHIELDER  = 4,  /* Regenerating Cyan Energy Shield (55% energy resist; shred with Phys) */
    TD_CREEP_BLINKER   = 5,  /* Phase-blinks forward when hit (Cryo slow or EMP locks out blink) */
    TD_CREEP_SPLITTER  = 6,  /* Toxic brood carrier: splits into 3 Swarmers on death (2 if chilled) */
    TD_CREEP_CLOAKED   = 7,  /* Stealthed infiltrator: hidden until Hero/Cryo/Flamer/EMP/MK3 reveals */
    TD_CREEP_DISRUPTOR = 8,  /* Sapper: pulses EMP jammer disabling towers (Overclock clears jam) */
    TD_CREEP_HEALER    = 9,  /* Bio-medic pod that pulses area heals (+16% HP) */
    TD_CREEP_BRUTE     = 10, /* Heavy siege juggernaut (50% slow resist, 4 Core damage) */
    TD_CREEP_BOSS      = 11, /* Hive Matriarch boss (multi-phase summons + jam roar, 8 Core dmg) */
    TD_CREEP_COUNT     = 12
} TdCreepKind;

/* ---- Procedural SFX IDs ---- */
typedef enum TdSoundId {
    TD_SND_NONE       = 0,
    TD_SND_GATLING    = 1,
    TD_SND_CANNON     = 2,
    TD_SND_CRYO       = 3,
    TD_SND_TESLA      = 4,
    TD_SND_SNIPER     = 5,
    TD_SND_FLAMER     = 6,
    TD_SND_HERO_SHOT  = 7,
    TD_SND_EXPLODE    = 8,
    TD_SND_BUILD      = 9,
    TD_SND_UPGRADE    = 10,
    TD_SND_SELL       = 11,
    TD_SND_ERROR      = 12,
    TD_SND_UI_TICK    = 13,
    TD_SND_CREEP_DIE  = 14,
    TD_SND_CORE_HIT   = 15,
    TD_SND_WAVE_START = 16,
    TD_SND_WAVE_CLEAR = 17,
    TD_SND_MAP_CLEAR  = 18,
    TD_SND_BOSS_ROAR  = 19,
    TD_SND_EMP        = 20
} TdSoundId;

/* ---- Tower catalog descriptor ---- */
typedef struct TdTowerDef {
    const char *name;
    const char *short_name;
    const char *role_tag;
    int         cost;
    float       range;
    float       damage;
    float       fire_interval;
    float       proj_speed;
    float       splash_radius;
    uint32_t    tint_abgr;
    uint32_t    accent_abgr;
} TdTowerDef;

/* ---- Map catalog descriptor ---- */
typedef struct TdMapInfo {
    const char *name;
    const char *subtitle;
    const char *tactic_tag;
    uint32_t    floor_abgr;
    uint32_t    floor_alt_abgr;
    uint32_t    path_abgr;
    uint32_t    path_alt_abgr;
    uint32_t    pad_abgr;
    uint32_t    wall_abgr;
    uint32_t    liquid_abgr;
    int         start_gold;
} TdMapInfo;

/* ---- Per-frame player input ---- */
typedef struct TdPlayerInput {
    float move_x, move_y;      /* -1..+1 left stick / WASD */
    int   build_pressed;       /* A: build on open pad / upgrade friendly tower */
    int   sell_pressed;        /* B: sell tower (65% refund) */
    int   tower_next_pressed;  /* RB / X: next tower type */
    int   tower_prev_pressed;  /* LB: previous tower type */
    int   ability_pressed;     /* Y: EMP pulse in combat, or Call Wave Early during prep */
    int   speed_pressed;       /* LT / RT / F: toggle 1x <-> 2x game speed */
    int   wave_pressed;        /* Explicit Call Wave Early edge (touch / keyboard) */
    int   confirm_pressed;     /* A / Enter edge (menus) */
    int   cancel_pressed;      /* B / Esc edge (menus) */
    int   start_pressed;       /* Start edge (pause / launch) */
    int   up_pressed;          /* Menu nav */
    int   down_pressed;
    int   left_pressed;
    int   right_pressed;
    int   direct_tower_sel;    /* 1..6 explicit tower pick (0 = none) */
    int   pointer_tap;         /* 1 = direct world click/tap at pointer_wx/wy */
    int   pointer_alt;         /* 1 = right-click quick-sell at pointer_wx/wy */
    float pointer_wx, pointer_wy;
} TdPlayerInput;

/* ---- Co-op Engineer Hero / Builder Player ---- */
typedef struct TdPlayer {
    uint8_t  joined;
    uint32_t ent_id;           /* 0..3 in MK_World */
    int      gold;
    int      total_gold;
    int      kills;
    int      towers_built;
    int      selected_tower;   /* 0..TD_TOWER_COUNT-1 */
    int      hover_tx, hover_ty;
    int      hover_valid;      /* 1 = open pad or friendly tower under cursor */
    int      hover_tower_idx;  /* >=0 if hovering an existing tower */
    int      selected_pad_tx, selected_pad_ty; /* persistent touch/click selection */
    int      selected_tower_idx;               /* >=0 if a tower is explicitly selected */
    int      overclock_tower;  /* >=0 if hero is standing beside & boosting a tower */
    float    aim_yaw;
    float    fire_cd;
    float    recoil_timer;
    float    emp_cd;
    float    move_goal_x, move_goal_y;
    uint8_t  has_move_goal;    /* touch/click walk-to destination */
    int      roster_idx;
    int      pad_slot;
    char     name[AB_NAME_LEN];
    char     initial[AB_INITIAL_LEN];
    uint8_t  color_r, color_g, color_b;
    uint32_t tint_abgr;
    uint32_t ring_abgr;
} TdPlayer;

/* ---- Built Defense Tower ---- */
typedef struct TdTower {
    uint8_t  active;
    uint8_t  kind;             /* TdTowerKind */
    uint8_t  level;            /* 1..3 */
    uint8_t  owner_idx;        /* 0..3 */
    int      tx, ty;
    float    wx, wy, wz;
    float    yaw;
    float    fire_cd;
    float    recoil;
    float    pulse_phase;
    float    overclock_t;      /* >0 when boosted +31% RoF by nearby Engineer hero */
    float    jammed_timer;     /* >0 when jammed by Disruptor Sapper / Boss Roar */
    int      invested_gold;
    int      kills;
} TdTower;

/* ---- Active Wave Creep ---- */
typedef struct TdCreep {
    uint8_t  active;
    uint8_t  kind;             /* TdCreepKind */
    uint8_t  lane;             /* 0..TD_MAX_LANES-1 */
    uint8_t  wp_idx;           /* next waypoint index */
    uint8_t  boss_phase;       /* 0 -> 1 at 66% HP -> 2 at 33% HP */
    uint8_t  is_split_child;   /* 1 if spawned by Splitter Brood (reduced bounty) */
    uint32_t ent_id;           /* MK_World entity id */
    float    hp, max_hp;
    float    shield, max_shield;
    float    shield_regen_cd;
    float    base_speed;
    float    progress;         /* monotonic distance marched along lane */
    float    slow_timer;
    float    slow_factor;      /* e.g. 0.48 = 52% speed */
    float    stun_timer;
    float    burn_timer;
    float    burn_dps;
    uint8_t  burn_owner;
    float    ability_cd;       /* Healer pulse / Disruptor jam / Blinker phase cd */
    float    revealed_timer;   /* >0 when Cloaked Infiltrator is detected */
    float    flash_timer;
    float    scale;
    int      bounty;
    int      core_dmg;
    uint32_t base_tint;
} TdCreep;

/* ---- In-flight Tower / Hero Projectile ---- */
typedef struct TdProj {
    uint8_t  active;
    uint8_t  tower_kind;       /* TdTowerKind or 255 = hero pulse shot */
    uint8_t  owner_idx;
    uint8_t  tower_level;
    int      tower_idx;        /* >=0 if fired by tower */
    int      target_creep;     /* homing/tracked creep index */
    float    x, y, z;
    float    vx, vy, vz;
    float    tx, ty, tz;       /* last known target position */
    float    damage;
    float    splash_radius;
    float    life;
    uint32_t abgr;
} TdProj;

/* ---- Short-lived Beam / Chain-Lightning / Laser Tracer ---- */
typedef struct TdBeam {
    uint8_t  active;
    float    x0, y0, z0;
    float    x1, y1, z1;
    float    age, life;
    float    width;
    uint32_t abgr;
} TdBeam;

/* ---- Lingering Napalm / Frost Pool ---- */
typedef struct TdPool {
    uint8_t  active;
    uint8_t  is_fire;          /* 1 = burning napalm, 0 = cryo frost zone */
    uint8_t  owner_idx;
    float    x, y, z;
    float    radius;
    float    timer, tick_cd;
    float    dps;
} TdPool;

/* ---- Short-lived 3D Overlay VFX Particle / Ring ---- */
typedef struct TdFx {
    uint8_t  active;
    uint16_t mesh_id;
    float    x, y, z;
    float    vx, vy, vz;
    float    scale0, scale1;
    float    yaw;
    float    age, life;
    uint32_t abgr;
} TdFx;

/* ---- Floating World Text Popup ---- */
typedef struct TdPopup {
    uint8_t  active;
    float    wx, wy, wz;
    float    age, life;
    uint32_t abgr;
    char     text[32];
} TdPopup;

/* ---- Static Scenic 3D Prop ---- */
typedef struct TdProp {
    uint8_t  active;
    uint16_t mesh_id;
    float    x, y, z;
    float    scale;
    float    yaw;
    uint32_t abgr;
} TdProp;

/* ---- Waypoint Lane ---- */
typedef struct TdLane {
    int   count;
    float wx[TD_MAX_WAYPOINTS];
    float wy[TD_MAX_WAYPOINTS];
} TdLane;

/* ---- Wave Spawn Queue Entry ---- */
typedef struct TdSpawnItem {
    uint8_t kind;
    uint8_t lane;
    float   delay;
    float   hp_scale;
} TdSpawnItem;

#define TD_MAX_SPAWN_Q 160u

/* ---- Master Game State ---- */
typedef struct TdGame {
    MK_World         world;
    uint8_t         *arena;
    size_t           arena_bytes;

    TdPhase          phase;
    TdPhase          prev_phase;
    int              map_idx;
    int              title_map_idx;    /* selected starting map on title screen */
    int              endless_mode;
    int              wave;             /* 0-based current wave */
    int              wave_count;       /* TD_WAVES_PER_MAP */
    int              wave_active;      /* 1 = spawning/fighting, 0 = prep breather */
    float            wave_prep_timer;
    float            wave_banner_timer;
    float            map_banner_timer;
    float            phase_timer;
    float            sim_time;
    float            game_speed;       /* 1.0f or 2.0f */

    int              core_hp;
    int              core_max_hp;
    float            core_x, core_y, core_z;
    float            core_hit_flash;

    int              creeps_alive;
    int              boss_creep_idx;
    int              total_kills;
    uint32_t         seen_creep_mask; /* First-spawn counter tutorials on Outpost Alpha */
    int              coop_mode;
    int              pause_cursor;
    MkPauseMenu      pause;
    int              end_cursor;
    int              exit_requested;
    uint32_t         pause_entered_ms;
    float            exit_hold_progress;

    float            cam_shake;
    float            shake_ox, shake_oy;
    uint32_t         rng;

    uint8_t          cell_kind[TD_MAP_TILES];
    int16_t          cell_tower[TD_MAP_TILES]; /* -1 or tower index */
    uint32_t         tile_colors[TD_MAP_TILES];
    int              tile_colors_dirty;
    uint32_t         entity_tints[TD_MAX_ENTITIES];

    TdLane           lanes[TD_MAX_LANES];
    int              lane_count;

    TdPlayer         players[TD_MAX_PLAYERS];
    AbRoster         roster;
    AbControllerInfo controllers[AB_ROSTER_SIZE];
    TdPlayerInput    roster_in[AB_ROSTER_SIZE];
    int              roster_dirty;
    int              pads_connected[TD_MAX_PLAYERS];

    TdTower          towers[TD_MAX_TOWERS];
    TdCreep          creeps[TD_MAX_CREEPS];
    TdProj           projs[TD_MAX_PROJ];
    TdBeam           beams[TD_MAX_BEAMS];
    TdPool           pools[TD_MAX_POOLS];
    TdFx             fx[TD_MAX_FX];
    TdPopup          popups[TD_MAX_POPUPS];
    TdProp           props[TD_MAX_PROPS];
    int              prop_count;

    TdSpawnItem      spawn_q[TD_MAX_SPAWN_Q];
    uint32_t         spawn_head;
    uint32_t         spawn_tail;
    float            spawn_timer;

    MK_Light         static_lights[TD_MAX_STATIC_L];
    uint32_t         static_light_count;

    MK_Instance      overlay_buf[MK_MAX_OVERLAY];
    uint32_t         overlay_count;

    int              snd_q[TD_MAX_SND_Q];
    uint32_t         snd_head, snd_tail;

    char             event_banner[80];
    float            event_banner_timer;
    uint32_t         event_banner_col;
} TdGame;

/* ---- Public API ---- */
int               td_game_init(TdGame *g, float aspect, uint32_t seed);
void              td_game_destroy(TdGame *g);
void              td_game_start_campaign(TdGame *g, int num_players, int start_map);
void              td_game_start_selected_campaign(TdGame *g, int start_map);
void              td_game_load_map(TdGame *g, int map_idx, int reset_gold);
void              td_game_step(TdGame *g, const TdPlayerInput in[TD_MAX_PLAYERS], float dt);
void              td_game_build_overlays(TdGame *g);
void              td_game_sync_controllers(TdGame *g, const AbControllerInfo pads[AB_ROSTER_SIZE]);
void              td_game_setup_demo_scene(TdGame *g, int scene_kind);

int               td_game_pop_sound(TdGame *g);
const TdTowerDef *td_tower_def(int kind);
const TdMapInfo  *td_map_info(int map_idx);
const char       *td_wave_preview_text(const TdGame *g, int wave_idx);
const char       *td_wave_counter_text(const TdGame *g, int wave_idx);
const char       *td_creep_counter_text(int kind);
int               td_tutorial_waiting_for_build(const TdGame *g);
int               td_early_wave_bonus(const TdGame *g);
int               td_creep_is_targetable(const TdCreep *cr, int tower_level);
int               td_tower_upgrade_cost(const TdTower *t);
int               td_tower_sell_value(const TdTower *t);
float             td_tower_range(const TdTower *t);
float             td_tower_damage(const TdTower *t);
float             td_tower_fire_interval(const TdTower *t);
int               td_joined_count(const TdGame *g);

/* Direct player tactical actions (used by both controller/touch input and unit tests) */
int               td_try_build_tower(TdGame *g, int pidx, int tx, int ty, int kind);
int               td_try_upgrade_tower(TdGame *g, int pidx, int tower_idx);
int               td_try_sell_tower(TdGame *g, int pidx, int tower_idx);
int               td_trigger_emp(TdGame *g, int pidx);
int               td_call_next_wave_early(TdGame *g, int pidx);

void              td_player_apply_roster(TdPlayer *p, const AbRosterEntry *e, int roster_idx);
void              td_merge_input(TdPlayerInput *dst, const TdPlayerInput *src);
void              td_merge_phone_pads(TdPlayerInput in[TD_MAX_PLAYERS],
                                      const TdPlayerInput pad_in[AB_ROSTER_SIZE]);

#ifdef __cplusplus
}
#endif

#endif /* BASTION_GAME_H */

#ifndef BASTION_INPUT_UTIL_H
#define BASTION_INPUT_UTIL_H

#include "game.h"

#include <stdint.h>

#define TD_MENU_REPEAT_DELAY_MS     320u
#define TD_MENU_REPEAT_INTERVAL_MS  105u

enum {
    TD_PEND_CONFIRM    = 1u << 0,
    TD_PEND_CANCEL     = 1u << 1,
    TD_PEND_START      = 1u << 2,
    TD_PEND_UP         = 1u << 3,
    TD_PEND_DOWN       = 1u << 4,
    TD_PEND_LEFT       = 1u << 5,
    TD_PEND_RIGHT      = 1u << 6,
    TD_PEND_BUILD      = 1u << 7,
    TD_PEND_SELL       = 1u << 8,
    TD_PEND_TOWER_NEXT = 1u << 9,
    TD_PEND_TOWER_PREV = 1u << 10,
    TD_PEND_ABILITY    = 1u << 11,
    TD_PEND_SPEED      = 1u << 12
};

static inline void td_consume_pending_input(uint32_t pending, TdPlayerInput *out) {
    if (pending & TD_PEND_CONFIRM)    out->confirm_pressed = 1;
    if (pending & TD_PEND_CANCEL)     out->cancel_pressed = 1;
    if (pending & TD_PEND_START)      out->start_pressed = 1;
    if (pending & TD_PEND_UP)         out->up_pressed = 1;
    if (pending & TD_PEND_DOWN)       out->down_pressed = 1;
    if (pending & TD_PEND_LEFT)       out->left_pressed = 1;
    if (pending & TD_PEND_RIGHT)      out->right_pressed = 1;
    if (pending & TD_PEND_BUILD)      out->build_pressed = 1;
    if (pending & TD_PEND_SELL)       out->sell_pressed = 1;
    if (pending & TD_PEND_TOWER_NEXT) out->tower_next_pressed = 1;
    if (pending & TD_PEND_TOWER_PREV) out->tower_prev_pressed = 1;
    if (pending & TD_PEND_ABILITY)    out->ability_pressed = 1;
    if (pending & TD_PEND_SPEED)      out->speed_pressed = 1;
}

typedef struct TdMenuRepeatState {
    int      direction;
    uint32_t since_ms;
    uint32_t last_ms;
    int      initialized;
} TdMenuRepeatState;

static inline int td_menu_repeat_emit(TdMenuRepeatState *state, int direction,
                                      uint32_t now_ms) {
    if (!state->initialized) {
        state->initialized = 1;
        state->direction = direction;
        state->since_ms = now_ms;
        state->last_ms = now_ms;
        return direction >= 0;
    }
    if (direction != state->direction) {
        state->direction = direction;
        state->since_ms = now_ms;
        state->last_ms = now_ms;
        return direction >= 0;
    }
    if (direction < 0) return 0;
    if (now_ms - state->since_ms >= TD_MENU_REPEAT_DELAY_MS &&
        now_ms - state->last_ms >= TD_MENU_REPEAT_INTERVAL_MS) {
        state->last_ms = now_ms;
        return 1;
    }
    return 0;
}

static inline void td_clear_input_edges(TdPlayerInput in[TD_MAX_PLAYERS]) {
    for (int i = 0; i < (int)TD_MAX_PLAYERS; ++i) {
        in[i].build_pressed = 0;
        in[i].sell_pressed = 0;
        in[i].tower_next_pressed = 0;
        in[i].tower_prev_pressed = 0;
        in[i].ability_pressed = 0;
        in[i].speed_pressed = 0;
        in[i].wave_pressed = 0;
        in[i].confirm_pressed = 0;
        in[i].cancel_pressed = 0;
        in[i].start_pressed = 0;
        in[i].up_pressed = 0;
        in[i].down_pressed = 0;
        in[i].left_pressed = 0;
        in[i].right_pressed = 0;
        in[i].direct_tower_sel = 0;
        in[i].pointer_tap = 0;
        in[i].pointer_alt = 0;
    }
}

#endif /* BASTION_INPUT_UTIL_H */

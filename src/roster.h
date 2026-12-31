#ifndef ASTRAL_ROSTER_H
#define ASTRAL_ROSTER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AB_ROSTER_SIZE   4
#define AB_NAME_LEN      12
#define AB_INITIAL_LEN   3
#define AB_SERIAL_LEN    32
#define AB_PAD_NAME_LEN  40

/* A controller profile belongs to a physical controller (stable USB serial).
 * Name and colour are editable per controller; internal player slots are not
 * part of the UI. */
typedef struct AbControllerInfo {
    int      connected;
    int      slot;
    char     serial[AB_SERIAL_LEN];
    char     name[AB_PAD_NAME_LEN];
    uint32_t last_input_ms;
} AbControllerInfo;

typedef struct AbRosterEntry {
    char     name[AB_NAME_LEN];
    char     initial[AB_INITIAL_LEN];
    char     serial[AB_SERIAL_LEN];
    int      slot;                 /* fallback physical slot when unbound */
    uint8_t  r, g, b;              /* personal colour */
    int      pad_slot;             /* resolved runtime slot, -1 when absent */
    int      pad_connected;
} AbRosterEntry;

typedef struct AbRoster {
    AbRosterEntry entries[AB_ROSTER_SIZE];
    int           selected[AB_ROSTER_SIZE]; /* joined profile indices; order is internal only */
    int           selected_count;
    int           cursor;                 /* legacy demos only; not used by the title UI */
} AbRoster;

void ab_roster_init(AbRoster *r);
int  ab_roster_load_file(AbRoster *r, const char *path);
int  ab_roster_load_default(AbRoster *r);
int  ab_roster_save_file(const AbRoster *r, const char *path);
int  ab_roster_save_default(const AbRoster *r);
void ab_roster_resolve(AbRoster *r, const AbControllerInfo pads[AB_ROSTER_SIZE]);
int  ab_roster_cycle_pad(AbRoster *r, int dir,
                         const AbControllerInfo pads[AB_ROSTER_SIZE]);
int  ab_roster_claim_pad(AbRoster *r, int entry_idx,
                         const AbControllerInfo pads[AB_ROSTER_SIZE]);
int  ab_roster_cycle_name(AbRoster *r, int entry_idx, int dir);
int  ab_roster_cycle_color(AbRoster *r, int entry_idx, int dir);
const char *ab_roster_color_name(const AbRosterEntry *e);
int  ab_roster_toggle(AbRoster *r, int entry_idx);
int  ab_roster_is_selected(const AbRoster *r, int entry_idx);
int  ab_roster_selected_order(const AbRoster *r, int entry_idx); /* 1..4, or 0 */
int  ab_roster_connected_count(const AbRoster *r);

#ifdef __cplusplus
}
#endif

#endif /* ASTRAL_ROSTER_H */

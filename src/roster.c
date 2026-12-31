#include "roster.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void copy_text(char *dst, size_t cap, const char *src) {
    size_t n;
    if (!dst || cap == 0u) return;
    if (!src) src = "";
    n = strlen(src);
    if (n >= cap) n = cap - 1u;
    if (n) memcpy(dst, src, n);
    dst[n] = '\0';
}

static void set_default_entry(AbRosterEntry *e, const char *name, const char *initial,
                              const char *serial, int slot,
                              uint8_t r, uint8_t g, uint8_t b) {
    memset(e, 0, sizeof(*e));
    copy_text(e->name, sizeof(e->name), name);
    copy_text(e->initial, sizeof(e->initial), initial);
    copy_text(e->serial, sizeof(e->serial), serial);
    e->slot = slot;
    e->r = r; e->g = g; e->b = b;
    e->pad_slot = -1;
}

void ab_roster_init(AbRoster *r) {
    if (!r) return;
    memset(r, 0, sizeof(*r));
    /* Same people, colours and current serials as the GameBox Pac-Man roster. */
    set_default_entry(&r->entries[0], "Markus", "M", "B2557407C6", 0, 255, 230, 0);
    set_default_entry(&r->entries[1], "Oliver", "O", "CCA67200C7", 1, 0, 240, 255);
    set_default_entry(&r->entries[2], "Patrik", "P", "CFE57200C7", 2, 90, 255, 110);
    set_default_entry(&r->entries[3], "Laura", "L", "9BE57008C6", 3, 255, 110, 210);
    r->cursor = 0;
}

static const char *find_key(const char *begin, const char *end, const char *key) {
    char needle[64];
    const char *p;
    if (!begin || !end || !key) return NULL;
    snprintf(needle, sizeof(needle), "\"%s\"", key);
    p = begin;
    while (p && p < end) {
        const char *hit = strstr(p, needle);
        if (!hit || hit >= end) return NULL;
        return hit;
    }
    return NULL;
}

static int json_string(const char *begin, const char *end, const char *key,
                       char *out, size_t cap) {
    const char *p = find_key(begin, end, key);
    const char *q;
    size_t n = 0u;
    if (!p) return 0;
    p = strchr(p, ':');
    if (!p || p >= end) return 0;
    do { ++p; } while (p < end && isspace((unsigned char)*p));
    if (p >= end || *p != '"') return 0;
    q = ++p;
    while (q < end && *q != '"') {
        if (*q == '\\' && q + 1 < end) ++q;
        if (n + 1u < cap) out[n++] = *q;
        ++q;
    }
    if (cap) out[n] = '\0';
    return q < end;
}

static int json_int(const char *begin, const char *end, const char *key, int *out) {
    const char *p = find_key(begin, end, key);
    char *next = NULL;
    long v;
    if (!p) return 0;
    p = strchr(p, ':');
    if (!p || p >= end) return 0;
    ++p;
    v = strtol(p, &next, 10);
    if (next == p || next > end) return 0;
    *out = (int)v;
    return 1;
}

static int json_color(const char *begin, const char *end, uint8_t rgb[3]) {
    const char *p = find_key(begin, end, "color");
    int values[3];
    if (!p) return 0;
    p = strchr(p, '[');
    if (!p || p >= end) return 0;
    ++p;
    for (int i = 0; i < 3; ++i) {
        char *next = NULL;
        long v;
        while (p < end && (isspace((unsigned char)*p) || *p == ',')) ++p;
        v = strtol(p, &next, 10);
        if (next == p || next > end) return 0;
        if (v < 0) v = 0;
        if (v > 255) v = 255;
        values[i] = (int)v;
        p = next;
    }
    rgb[0] = (uint8_t)values[0]; rgb[1] = (uint8_t)values[1]; rgb[2] = (uint8_t)values[2];
    return 1;
}

int ab_roster_load_file(AbRoster *r, const char *path) {
    FILE *fp;
    char *buf;
    long bytes;
    const char *p, *end;
    int loaded = 0;
    AbRoster tmp;
    if (!r || !path) return 0;
    fp = fopen(path, "rb");
    if (!fp) return 0;
    if (fseek(fp, 0, SEEK_END) != 0) { fclose(fp); return 0; }
    bytes = ftell(fp);
    if (bytes <= 0 || bytes > 65536L || fseek(fp, 0, SEEK_SET) != 0) { fclose(fp); return 0; }
    buf = (char *)malloc((size_t)bytes + 1u);
    if (!buf) { fclose(fp); return 0; }
    if (fread(buf, 1u, (size_t)bytes, fp) != (size_t)bytes) {
        free(buf); fclose(fp); return 0;
    }
    fclose(fp);
    buf[bytes] = '\0';
    tmp = *r;
    p = strstr(buf, "\"controllers\"");
    if (!p) p = strstr(buf, "\"players\"");
    if (p) p = strchr(p, '[');
    if (!p) p = buf;
    end = buf + bytes;
    /* Parse the first four flat player objects; unknown fields are ignored. */
    for (int i = 0; i < AB_ROSTER_SIZE; ++i) {
        const char *obj = strchr(p, '{');
        const char *close;
        AbRosterEntry *e;
        char text[64];
        int iv;
        uint8_t rgb[3];
        if (!obj || obj >= end) break;
        close = strchr(obj, '}');
        if (!close || close >= end) break;
        e = &tmp.entries[i];
        if (json_string(obj, close, "name", text, sizeof(text)) && text[0]) {
            copy_text(e->name, sizeof(e->name), text);
        }
        if (json_string(obj, close, "initial", text, sizeof(text)) && text[0]) {
            copy_text(e->initial, sizeof(e->initial), text);
            e->initial[AB_INITIAL_LEN - 1] = '\0';
            for (char *c = e->initial; *c; ++c) *c = (char)toupper((unsigned char)*c);
        }
        if (json_string(obj, close, "serial", text, sizeof(text))) {
            copy_text(e->serial, sizeof(e->serial), text);
        }
        if (json_int(obj, close, "slot", &iv) && iv >= 0 && iv < AB_ROSTER_SIZE) e->slot = iv;
        if (json_color(obj, close, rgb)) { e->r = rgb[0]; e->g = rgb[1]; e->b = rgb[2]; }
        e->pad_slot = -1;
        e->pad_connected = 0;
        loaded++;
        p = close + 1;
    }
    free(buf);
    if (loaded > 0) *r = tmp;
    return loaded;
}

static int user_config_path(char *out, size_t cap, const char *filename) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) home = ".";
    return snprintf(out, cap, "%s/.config/%s", home, filename) > 0;
}

int ab_roster_load_default(AbRoster *r) {
    char path[512];
    const char *env = getenv("ASTRAL_BREACH_ROSTER");
    if (!r) return 0;
    if (env && env[0] && ab_roster_load_file(r, env) > 0) return 1;
    /* One shared controller-profile file for Pac-Man and Astral Breach. */
    if (user_config_path(path, sizeof(path), "gamebox-controllers.json") &&
        ab_roster_load_file(r, path) > 0) return 1;
    /* Migrate the most recent Pac-Man setup first, then older Astral data. */
    if (user_config_path(path, sizeof(path), "gamebox-pacman-players.json") &&
        ab_roster_load_file(r, path) > 0) return 1;
    if (user_config_path(path, sizeof(path), "gamebox-astral-breach-players.json") &&
        ab_roster_load_file(r, path) > 0) return 1;
    if (ab_roster_load_file(r, "controllers.json") > 0) return 1;
    if (ab_roster_load_file(r, "/opt/gamebox/games/astral_breach/controllers.json") > 0) return 1;
    if (ab_roster_load_file(r, "/opt/gamebox/games/pacman/controllers.json") > 0) return 1;
    if (ab_roster_load_file(r, "players.json") > 0) return 1;
    if (ab_roster_load_file(r, "/opt/gamebox/games/astral_breach/players.json") > 0) return 1;
    if (ab_roster_load_file(r, "/opt/gamebox/games/pacman/players.json") > 0) return 1;
    return 0;
}

int ab_roster_save_file(const AbRoster *r, const char *path) {
    FILE *fp;
    char tmp[512];
    if (!r || !path || !path[0]) return 0;
    if (snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp)) return 0;
    fp = fopen(tmp, "wb");
    if (!fp) return 0;
    fprintf(fp, "{\n  \"controllers\": [\n");
    for (int i = 0; i < AB_ROSTER_SIZE; ++i) {
        const AbRosterEntry *e = &r->entries[i];
        fprintf(fp,
                "    {\"name\": \"%s\", \"initial\": \"%s\", \"color\": [%u, %u, %u], "
                "\"serial\": \"%s\", \"slot\": %d}%s\n",
                e->name, e->initial, (unsigned)e->r, (unsigned)e->g, (unsigned)e->b,
                e->serial, e->slot, (i + 1 == AB_ROSTER_SIZE) ? "" : ",");
    }
    fprintf(fp, "  ]\n}\n");
    if (fclose(fp) != 0) { remove(tmp); return 0; }
    if (rename(tmp, path) != 0) { remove(tmp); return 0; }
    return 1;
}

int ab_roster_save_default(const AbRoster *r) {
    char path[512];
    char dir[512];
    char *slash;
    if (!r || !user_config_path(path, sizeof(path), "gamebox-controllers.json")) return 0;
    copy_text(dir, sizeof(dir), path);
    slash = strrchr(dir, '/');
    if (slash) {
        *slash = '\0';
        mkdir(dir, 0755);
    }
    return ab_roster_save_file(r, path);
}

void ab_roster_resolve(AbRoster *r, const AbControllerInfo pads[AB_ROSTER_SIZE]) {
    int used[AB_ROSTER_SIZE] = {0, 0, 0, 0};
    if (!r || !pads) return;
    for (int i = 0; i < AB_ROSTER_SIZE; ++i) {
        r->entries[i].pad_slot = -1;
        r->entries[i].pad_connected = 0;
    }

    /* Exact serial matches only; one controller can never borrow another's
     * offline profile. */
    for (int i = 0; i < AB_ROSTER_SIZE; ++i) {
        AbRosterEntry *e = &r->entries[i];
        if (!e->serial[0]) continue;
        for (int p = 0; p < AB_ROSTER_SIZE; ++p) {
            if (!pads[p].connected || used[p] || !pads[p].serial[0]) continue;
            if (strcmp(e->serial, pads[p].serial) == 0) {
                e->pad_slot = p;
                e->pad_connected = 1;
                used[p] = 1;
                break;
            }
        }
    }

    /* Unknown pads may use only a genuinely unassigned (empty-serial) profile. */
    for (int p = 0; p < AB_ROSTER_SIZE; ++p) {
        int best = -1;
        if (!pads[p].connected || used[p]) continue;
        for (int i = 0; i < AB_ROSTER_SIZE; ++i) {
            if (r->entries[i].pad_connected || r->entries[i].serial[0]) continue;
            if (best < 0 || r->entries[i].slot == p) { best = i; break; }
        }
        if (best >= 0) {
            r->entries[best].pad_slot = p;
            r->entries[best].pad_connected = 1;
            used[p] = 1;
        }
    }
}

int ab_roster_claim_pad(AbRoster *r, int entry_idx,
                        const AbControllerInfo pads[AB_ROSTER_SIZE]) {
    AbRosterEntry *e;
    int p, changed = 0;
    if (!r || !pads || entry_idx < 0 || entry_idx >= AB_ROSTER_SIZE) return 0;
    e = &r->entries[entry_idx];
    if (!e->pad_connected) return 0;
    p = e->pad_slot;
    if (p < 0 || p >= AB_ROSTER_SIZE || !pads[p].connected) return 0;

    /* Refuse to steal a different, already-owned serial. */
    if (pads[p].serial[0] && e->serial[0] && strcmp(e->serial, pads[p].serial) != 0)
        return 0;
    if (pads[p].serial[0] && !e->serial[0]) {
        copy_text(e->serial, sizeof(e->serial), pads[p].serial);
        changed = 1;
    }
    /* Slot updates are limited to the same controller or an empty profile. */
    if ((!pads[p].serial[0] && !e->serial[0]) ||
        (pads[p].serial[0] && strcmp(e->serial, pads[p].serial) == 0)) {
        if (e->slot != p) { e->slot = p; changed = 1; }
    }
    if (changed) ab_roster_resolve(r, pads);
    return changed;
}

static const char *const PROFILE_NAMES[AB_ROSTER_SIZE] = {
    "Markus", "Oliver", "Patrik", "Laura"
};
static const char *const PROFILE_INITIALS[AB_ROSTER_SIZE] = { "M", "O", "P", "L" };
static const uint8_t PROFILE_COLORS[8][3] = {
    {255, 230, 0}, {0, 240, 255}, {90, 255, 110}, {255, 110, 210},
    {255, 150, 45}, {185, 120, 255}, {255, 85, 85}, {240, 240, 245}
};
static const char *const PROFILE_COLOR_NAMES[8] = {
    "Yellow", "Cyan", "Lime", "Pink", "Orange", "Purple", "Red", "White"
};

const char *ab_roster_color_name(const AbRosterEntry *e) {
    if (!e) return "Custom";
    for (int i = 0; i < 8; ++i) {
        if (e->r == PROFILE_COLORS[i][0] && e->g == PROFILE_COLORS[i][1] &&
            e->b == PROFILE_COLORS[i][2]) return PROFILE_COLOR_NAMES[i];
    }
    return "Custom";
}

int ab_roster_cycle_name(AbRoster *r, int entry_idx, int dir) {
    AbRosterEntry *e;
    int current = 0, candidate, step;
    if (!r || entry_idx < 0 || entry_idx >= AB_ROSTER_SIZE) return 0;
    e = &r->entries[entry_idx];
    for (int i = 0; i < AB_ROSTER_SIZE; ++i) {
        if (strcmp(e->name, PROFILE_NAMES[i]) == 0) { current = i; break; }
    }
    step = dir < 0 ? -1 : 1;
    candidate = (current + step + AB_ROSTER_SIZE) % AB_ROSTER_SIZE;
    /* Only this controller's profile changes.  Duplicate names are allowed. */
    copy_text(e->name, sizeof(e->name), PROFILE_NAMES[candidate]);
    copy_text(e->initial, sizeof(e->initial), PROFILE_INITIALS[candidate]);
    return 1;
}

int ab_roster_cycle_color(AbRoster *r, int entry_idx, int dir) {
    AbRosterEntry *e;
    int current = 0, candidate, step;
    if (!r || entry_idx < 0 || entry_idx >= AB_ROSTER_SIZE) return 0;
    e = &r->entries[entry_idx];
    for (int i = 0; i < 8; ++i) {
        if (e->r == PROFILE_COLORS[i][0] && e->g == PROFILE_COLORS[i][1] &&
            e->b == PROFILE_COLORS[i][2]) { current = i; break; }
    }
    step = dir < 0 ? -1 : 1;
    candidate = (current + step + 8) % 8;
    /* Only this controller's profile changes.  Duplicate colors are allowed. */
    e->r = PROFILE_COLORS[candidate][0];
    e->g = PROFILE_COLORS[candidate][1];
    e->b = PROFILE_COLORS[candidate][2];
    return 1;
}

int ab_roster_cycle_pad(AbRoster *r, int dir, const AbControllerInfo pads[AB_ROSTER_SIZE]) {
    int connected[AB_ROSTER_SIZE];
    int count = 0, current = -1, next;
    AbRosterEntry *target;
    char old_serial[AB_SERIAL_LEN];
    int old_slot;
    if (!r || !pads || r->cursor < 0 || r->cursor >= AB_ROSTER_SIZE) return 0;
    for (int p = 0; p < AB_ROSTER_SIZE; ++p) {
        if (pads[p].connected) connected[count++] = p;
    }
    if (count == 0) return 0;
    target = &r->entries[r->cursor];
    for (int i = 0; i < count; ++i) if (connected[i] == target->pad_slot) current = i;
    if (current < 0) next = connected[0];
    else {
        int step = dir < 0 ? -1 : 1;
        next = connected[(current + step + count) % count];
    }
    copy_text(old_serial, sizeof(old_serial), target->serial);
    old_slot = target->slot;
    /* Swap with the person currently using the chosen physical pad. */
    for (int i = 0; i < AB_ROSTER_SIZE; ++i) {
        if (i != r->cursor && r->entries[i].pad_slot == next) {
            copy_text(r->entries[i].serial, sizeof(r->entries[i].serial), old_serial);
            r->entries[i].slot = old_slot;
            break;
        }
    }
    copy_text(target->serial, sizeof(target->serial), pads[next].serial);
    target->slot = next;
    ab_roster_resolve(r, pads);
    return 1;
}

int ab_roster_toggle(AbRoster *r, int entry_idx) {
    int at;
    if (!r || entry_idx < 0 || entry_idx >= AB_ROSTER_SIZE) return 0;
    at = ab_roster_selected_order(r, entry_idx);
    if (at > 0) {
        int idx = at - 1;
        for (int i = idx; i + 1 < r->selected_count; ++i) r->selected[i] = r->selected[i + 1];
        r->selected_count--;
        return 1;
    }
    if (r->selected_count >= AB_ROSTER_SIZE) return 0;
    r->selected[r->selected_count++] = entry_idx;
    return 1;
}

int ab_roster_is_selected(const AbRoster *r, int entry_idx) {
    return ab_roster_selected_order(r, entry_idx) > 0;
}

int ab_roster_selected_order(const AbRoster *r, int entry_idx) {
    if (!r) return 0;
    for (int i = 0; i < r->selected_count; ++i) {
        if (r->selected[i] == entry_idx) return i + 1;
    }
    return 0;
}

int ab_roster_connected_count(const AbRoster *r) {
    int n = 0;
    if (!r) return 0;
    for (int i = 0; i < AB_ROSTER_SIZE; ++i) if (r->entries[i].pad_connected) ++n;
    return n;
}


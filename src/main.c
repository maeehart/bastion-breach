#define _XOPEN_SOURCE 700

#include "audio.h"
#include "game.h"
#include "hud_gl.h"
#include "input_util.h"
#include "monokernel.h"
#include "renderer_gles3.h"

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e3 + (double)ts.tv_nsec * 1e-6;
}

typedef struct PadSlot {
    SDL_GameController *gc;
    SDL_JoystickID      jid;
    AbControllerInfo    info;
    TdMenuRepeatState   menu_repeat;
    int                 prev_a, prev_b, prev_x, prev_y;
    int                 prev_lb, prev_rb, prev_lt, prev_rt, prev_start;
    float               event_lx, event_ly;
    int                 event_menu_dir, event_menu_initialized;
    int                 event_lt, event_rt;
    int                 prev_guide, prev_back;
    uint32_t            guide_since_ms, combo_since_ms;
} PadSlot;

static PadSlot  g_pads[TD_MAX_PLAYERS];
static uint32_t g_pending_buttons[TD_MAX_PLAYERS];

static void close_pad(int slot) {
    if (g_pads[slot].gc) SDL_GameControllerClose(g_pads[slot].gc);
    memset(&g_pads[slot], 0, sizeof(g_pads[slot]));
    g_pads[slot].jid = -1;
    g_pads[slot].info.slot = slot;
    g_pending_buttons[slot] = 0;
}

static void serial_from_sysfs(int dev_idx, char *out, size_t cap) {
    const char *path = SDL_JoystickPathForIndex(dev_idx);
    const char *base;
    char current[4096], resolved[4096], serial_path[8192];
    if (!out || cap == 0u) return;
    out[0] = '\0';
    if (!path || !path[0]) return;
    base = strrchr(path, '/');
    base = base ? base + 1 : path;
    snprintf(current, sizeof(current), "/sys/class/input/%s/device", base);
    if (!realpath(current, resolved)) snprintf(resolved, sizeof(resolved), "%s", current);
    for (int depth = 0; depth < 8; ++depth) {
        FILE *fp;
        char *slash;
        snprintf(serial_path, sizeof(serial_path), "%s/serial", resolved);
        fp = fopen(serial_path, "rb");
        if (fp) {
            size_t n = fread(out, 1u, cap - 1u, fp);
            fclose(fp);
            while (n > 0u && (out[n - 1u] == '\n' || out[n - 1u] == '\r' ||
                              out[n - 1u] == ' ' || out[n - 1u] == '\t')) --n;
            out[n] = '\0';
            if (out[0]) return;
        }
        slash = strrchr(resolved, '/');
        if (!slash || slash == resolved) break;
        *slash = '\0';
    }
}

static void open_pad_index(int dev_idx) {
    SDL_GameController *gc;
    SDL_Joystick *joy;
    SDL_JoystickID jid;
    const char *serial;
    char sysfs_serial[AB_SERIAL_LEN];
    int target = -1;

    if (!SDL_IsGameController(dev_idx)) return;
    gc = SDL_GameControllerOpen(dev_idx);
    if (!gc) return;
    joy = SDL_GameControllerGetJoystick(gc);
    jid = SDL_JoystickInstanceID(joy);
    for (int s = 0; s < (int)TD_MAX_PLAYERS; ++s) {
        if (g_pads[s].gc && g_pads[s].jid == jid) {
            SDL_GameControllerClose(gc);
            return;
        }
    }
    serial = SDL_GameControllerGetSerial(gc);
    sysfs_serial[0] = '\0';
    if (!serial || !serial[0]) {
        serial_from_sysfs(dev_idx, sysfs_serial, sizeof(sysfs_serial));
        if (sysfs_serial[0]) serial = sysfs_serial;
    }
    for (int s = 0; s < (int)TD_MAX_PLAYERS; ++s) {
        if (!g_pads[s].gc) { target = s; break; }
    }
    if (target < 0) { SDL_GameControllerClose(gc); return; }
    g_pads[target].gc  = gc;
    g_pads[target].jid = jid;
    g_pads[target].info.connected = 1;
    g_pads[target].info.slot = target;
    snprintf(g_pads[target].info.serial, sizeof(g_pads[target].info.serial), "%s", serial ? serial : "");
    snprintf(g_pads[target].info.name, sizeof(g_pads[target].info.name), "%s",
             SDL_GameControllerName(gc) ? SDL_GameControllerName(gc) : "unknown");
}

static void remove_pad_jid(SDL_JoystickID jid) {
    for (int s = 0; s < (int)TD_MAX_PLAYERS; ++s) {
        if (g_pads[s].gc && g_pads[s].jid == jid) close_pad(s);
    }
}

static int pad_slot_for_jid(SDL_JoystickID jid) {
    for (int s = 0; s < (int)TD_MAX_PLAYERS; ++s) {
        if (g_pads[s].gc && g_pads[s].jid == jid) return s;
    }
    return -1;
}

static float apply_deadzone(float x, float y, float dz, float *ox, float *oy) {
    float mag = sqrtf(x * x + y * y);
    if (mag < dz) { *ox = 0.0f; *oy = 0.0f; return 0.0f; }
    float scaled = (mag - dz) / (1.0f - dz);
    if (scaled > 1.0f) scaled = 1.0f;
    *ox = (x / mag) * scaled;
    *oy = (y / mag) * scaled;
    return scaled;
}

static void latch_controller_button(int slot, Uint8 button) {
    uint32_t bits = 0u;
    if (slot < 0) return;
    switch (button) {
        case SDL_CONTROLLER_BUTTON_A:             bits = TD_PEND_CONFIRM | TD_PEND_BUILD; break;
        case SDL_CONTROLLER_BUTTON_B:             bits = TD_PEND_CANCEL | TD_PEND_SELL; break;
        case SDL_CONTROLLER_BUTTON_X:             bits = TD_PEND_TOWER_NEXT; break;
        case SDL_CONTROLLER_BUTTON_Y:             bits = TD_PEND_ABILITY; break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:  bits = TD_PEND_TOWER_PREV; break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: bits = TD_PEND_TOWER_NEXT; break;
        case SDL_CONTROLLER_BUTTON_START:
        case SDL_CONTROLLER_BUTTON_BACK:
        case SDL_CONTROLLER_BUTTON_GUIDE:         bits = TD_PEND_START; break;
        case SDL_CONTROLLER_BUTTON_DPAD_UP:       bits = TD_PEND_UP; break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:     bits = TD_PEND_DOWN; break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:     bits = TD_PEND_LEFT; break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:    bits = TD_PEND_RIGHT; break;
        default: return;
    }
    g_pending_buttons[slot] |= bits;
}

static void latch_controller_axis(int slot, Uint8 axis, Sint16 value) {
    PadSlot *ps;
    uint32_t bit = 0u;
    if (slot < 0) return;
    ps = &g_pads[slot];
    if (axis == SDL_CONTROLLER_AXIS_LEFTX || axis == SDL_CONTROLLER_AXIS_LEFTY) {
        int dir = -1;
        float v = (float)value / 32767.0f;
        if (axis == SDL_CONTROLLER_AXIS_LEFTX) ps->event_lx = v;
        else ps->event_ly = -v;
        if (ps->event_ly > 0.55f) dir = 0;
        else if (ps->event_ly < -0.55f) dir = 1;
        else if (ps->event_lx < -0.55f) dir = 2;
        else if (ps->event_lx > 0.55f) dir = 3;
        if (!ps->event_menu_initialized || dir != ps->event_menu_dir) {
            if (dir == 0) bit = TD_PEND_UP;
            else if (dir == 1) bit = TD_PEND_DOWN;
            else if (dir == 2) bit = TD_PEND_LEFT;
            else if (dir == 3) bit = TD_PEND_RIGHT;
            ps->event_menu_dir = dir;
            ps->event_menu_initialized = 1;
        }
    } else if (axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT) {
        int down = value > 10000;
        if (down && !ps->event_lt) bit = TD_PEND_SPEED;
        ps->event_lt = down;
    } else if (axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
        int down = value > 10000;
        if (down && !ps->event_rt) bit = TD_PEND_SPEED;
        ps->event_rt = down;
    }
    if (bit) g_pending_buttons[slot] |= bit;
}

static void poll_pad(int slot, TdPhase phase, TdPlayerInput *out) {
    PadSlot *ps = &g_pads[slot];
    SDL_GameController *gc = ps->gc;
    float lx, ly, ox, oy;
    int du, dd, dl, dr, a, b, x, y, lb, rb, lt, rt, st, bk, guide;
    if (!gc) return;

    lx = (float)SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f;
    ly = -(float)SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_LEFTY) / 32767.0f;
    du = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_UP);
    dd = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_DOWN);
    dl = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
    dr = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
    a  = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_A);
    b  = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_B);
    x  = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_X);
    y  = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_Y);
    lb = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
    rb = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
    lt = SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 10000;
    rt = SDL_GameControllerGetAxis(gc, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 10000;
    st = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_START);
    bk = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_BACK);
    guide = SDL_GameControllerGetButton(gc, SDL_CONTROLLER_BUTTON_GUIDE);

    apply_deadzone(lx, ly, 0.20f, &ox, &oy);
    if (dl) ox = -1.0f;
    if (dr) ox =  1.0f;
    if (du) oy =  1.0f;
    if (dd) oy = -1.0f;
    if (fabsf(ox) > fabsf(out->move_x)) out->move_x = ox;
    if (fabsf(oy) > fabsf(out->move_y)) out->move_y = oy;

    if (a && !ps->prev_a)   { out->confirm_pressed = 1; out->build_pressed = 1; }
    if (b && !ps->prev_b)   { out->cancel_pressed = 1;  out->sell_pressed = 1; }
    if (x && !ps->prev_x)   out->tower_next_pressed = 1;
    if (y && !ps->prev_y)   out->ability_pressed = 1;
    if (lb && !ps->prev_lb) out->tower_prev_pressed = 1;
    if (rb && !ps->prev_rb) out->tower_next_pressed = 1;
    if ((lt && !ps->prev_lt) || (rt && !ps->prev_rt)) out->speed_pressed = 1;
    if (st && !bk && !ps->prev_start) out->start_pressed = 1;

    {
        int nav_u = du || (ly >  0.55f);
        int nav_d = dd || (ly < -0.55f);
        int nav_l = dl || (lx < -0.55f);
        int nav_r = dr || (lx >  0.55f);
        int dir = nav_u ? 0 : (nav_d ? 1 : (nav_l ? 2 : (nav_r ? 3 : -1)));
        if (td_menu_repeat_emit(&ps->menu_repeat, dir, (uint32_t)now_ms())) {
            if (dir == 0) out->up_pressed = 1;
            else if (dir == 1) out->down_pressed = 1;
            else if (dir == 2) out->left_pressed = 1;
            else if (dir == 3) out->right_pressed = 1;
        }
    }

    {
        uint32_t tick_ms = (uint32_t)now_ms();
        if (guide) { if (!ps->guide_since_ms) ps->guide_since_ms = tick_ms; }
        else ps->guide_since_ms = 0;
        if (st && bk) { if (!ps->combo_since_ms) ps->combo_since_ms = tick_ms; }
        else ps->combo_since_ms = 0;
        /* Pressing Guide or Back during gameplay opens Pause, but while already PAUSED
         * do NOT toggle unpause so holding Guide or Back+Start 2s to exit works smoothly! */
        if (phase != TD_PHASE_PAUSED) {
            if (guide && !ps->prev_guide) out->start_pressed = 1;
            if (bk && !ps->prev_back) out->start_pressed = 1;
        }
        ps->prev_guide = guide;
        ps->prev_back = bk;
    }

    ps->prev_a = a; ps->prev_b = b; ps->prev_x = x; ps->prev_y = y;
    ps->prev_lb = lb; ps->prev_rb = rb; ps->prev_lt = lt; ps->prev_rt = rt; ps->prev_start = st;

    {
        uint32_t pending = g_pending_buttons[slot];
        g_pending_buttons[slot] = 0;
        td_consume_pending_input(pending, out);
    }
}

static void collect_controller_info(AbControllerInfo out[AB_ROSTER_SIZE]) {
    memset(out, 0, sizeof(AbControllerInfo) * AB_ROSTER_SIZE);
    for (int s = 0; s < AB_ROSTER_SIZE; ++s) {
        out[s] = g_pads[s].info;
        out[s].slot = s;
        out[s].connected = g_pads[s].gc ? 1 : 0;
    }
}

static float exit_hold_progress(const TdGame *g) {
    double now = now_ms();
    float best = 0.0f;
    for (int s = 0; s < AB_ROSTER_SIZE; ++s) {
        const PadSlot *ps = &g_pads[s];
        uint32_t srcs[2] = { ps->guide_since_ms, ps->combo_since_ms };
        if (!ps->gc) continue;
        for (int i = 0; i < 2; ++i) {
            if (!srcs[i]) continue;
            uint32_t eff = g->pause_entered_ms > srcs[i] ? g->pause_entered_ms : srcs[i];
            float p = (float)(now - (double)eff) / 2000.0f;
            if (p > best) best = p;
        }
    }
    return best < 0.0f ? 0.0f : (best > 1.0f ? 1.0f : best);
}

static void poll_keyboard(TdPhase phase, TdPlayerInput in[TD_MAX_PLAYERS], int prev_k[20], int *exit_combo) {
    const Uint8 *ks = SDL_GetKeyboardState(NULL);
    int k_ent, k_esc, k_spc, k_q, k_e, k_x, k_f, k_u, k_d, k_l, k_r;
    if (ks[SDL_SCANCODE_F10]) *exit_combo = 1;
    if (ks[SDL_SCANCODE_A]) in[0].move_x -= 1.0f;
    if (ks[SDL_SCANCODE_D]) in[0].move_x += 1.0f;
    if (ks[SDL_SCANCODE_W]) in[0].move_y += 1.0f;
    if (ks[SDL_SCANCODE_S]) in[0].move_y -= 1.0f;

    k_ent = ks[SDL_SCANCODE_RETURN];
    k_esc = ks[SDL_SCANCODE_ESCAPE];
    k_spc = ks[SDL_SCANCODE_SPACE];
    k_q   = ks[SDL_SCANCODE_Q];
    k_e   = ks[SDL_SCANCODE_E];
    k_x   = ks[SDL_SCANCODE_X] || ks[SDL_SCANCODE_BACKSPACE];
    k_f   = ks[SDL_SCANCODE_F];
    k_u   = ks[SDL_SCANCODE_UP];
    k_d   = ks[SDL_SCANCODE_DOWN];
    k_l   = ks[SDL_SCANCODE_LEFT];
    k_r   = ks[SDL_SCANCODE_RIGHT];

    if (k_ent && !prev_k[0]) {
        in[0].confirm_pressed = 1;
        in[0].build_pressed = 1;
        if (phase == TD_PHASE_TITLE) in[0].start_pressed = 1;
    }
    if (k_esc && !prev_k[1]) {
        if (phase == TD_PHASE_PLAYING) in[0].start_pressed = 1;
        else in[0].cancel_pressed = 1;
    }
    if (k_spc && !prev_k[2]) { in[0].ability_pressed = 1; in[0].build_pressed = 1; }
    if (k_q   && !prev_k[3]) in[0].tower_prev_pressed = 1;
    if (k_e   && !prev_k[4]) in[0].tower_next_pressed = 1;
    if (k_x   && !prev_k[5]) in[0].sell_pressed = 1;
    if (k_f   && !prev_k[6]) in[0].speed_pressed = 1;
    if (k_u   && !prev_k[7]) in[0].up_pressed = 1;
    if (k_d   && !prev_k[8]) in[0].down_pressed = 1;
    if (k_l   && !prev_k[9]) in[0].left_pressed = 1;
    if (k_r   && !prev_k[10]) in[0].right_pressed = 1;

    for (int d = 0; d < TD_TOWER_COUNT; ++d) {
        int down = ks[SDL_SCANCODE_1 + d];
        if (down && !prev_k[11 + d]) in[0].direct_tower_sel = d + 1;
        prev_k[11 + d] = down;
    }

    prev_k[0] = k_ent; prev_k[1] = k_esc; prev_k[2] = k_spc; prev_k[3] = k_q;
    prev_k[4] = k_e;   prev_k[5] = k_x;   prev_k[6] = k_f;   prev_k[7] = k_u;
    prev_k[8] = k_d;   prev_k[9] = k_l;   prev_k[10] = k_r;
}

static uint32_t td_render_flags(MK_GpuProfile prof) {
    uint32_t fl = MK_RF_SHADOWS | MK_RF_SHADOWS_INST | MK_RF_NO_COVER_MARKERS;
    if (prof == MK_PROFILE_MALI_G57) fl |= MK_RF_SHADOW_THIRD_RATE;
    else if (prof == MK_PROFILE_INTEL_UHD) fl |= MK_RF_SHADOW_HALF_RATE;
    return fl;
}

static MK_GpuProfile td_parse_profile(const char *s) {
    if (!s) return MK_PROFILE_AUTO;
    if (strcmp(s, "generic") == 0)   return MK_PROFILE_GENERIC_FWD;
    if (strcmp(s, "mali_g57") == 0)  return MK_PROFILE_MALI_G57;
    if (strcmp(s, "amd_igpu") == 0)  return MK_PROFILE_AMD_IGPU;
    if (strcmp(s, "intel_uhd") == 0) return MK_PROFILE_INTEL_UHD;
    return MK_PROFILE_AUTO;
}

static int run_headless(const char *shot_dir, int bench, MK_GpuProfile req_profile, int vw, int vh) {
    EGLDisplay dpy;
    EGLConfig cfg;
    EGLContext ctx;
    EGLSurface surf = EGL_NO_SURFACE;
    EGLint num_cfg = 0;
    int use_fbo = 0;
    GLuint fbo = 0, color_rb = 0, depth_rb = 0;
    static const EGLint surfaceless_cfg[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24, EGL_NONE
    };
    static const EGLint pbuf_cfg[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24, EGL_NONE
    };
    EGLint pbuf_attr[5] = { EGL_WIDTH, vw, EGL_HEIGHT, vh, EGL_NONE };
    static const EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    TdGame g;
    MK_Renderer *ren;
    MK_RenderCaps caps;
    MK_RenderStats rs;
    TdHudGL *hud;
    char path[512];

    dpy = eglGetPlatformDisplay(0x31DD, EGL_DEFAULT_DISPLAY, NULL);
    if (dpy != EGL_NO_DISPLAY && eglInitialize(dpy, NULL, NULL)) {
        use_fbo = 1;
    } else {
        dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (dpy == EGL_NO_DISPLAY || !eglInitialize(dpy, NULL, NULL)) {
            fprintf(stderr, "EGL init failed\n");
            return 1;
        }
    }
    eglBindAPI(EGL_OPENGL_ES_API);
    if (!eglChooseConfig(dpy, use_fbo ? surfaceless_cfg : pbuf_cfg, &cfg, 1, &num_cfg) || num_cfg < 1) {
        cfg = (EGLConfig)0;
    }
    if (!use_fbo) surf = eglCreatePbufferSurface(dpy, cfg, pbuf_attr);
    ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (ctx == EGL_NO_CONTEXT || !eglMakeCurrent(dpy, surf, surf, ctx)) {
        fprintf(stderr, "EGL context failed\n");
        return 1;
    }
    if (use_fbo) {
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glGenRenderbuffers(1, &color_rb);
        glBindRenderbuffer(GL_RENDERBUFFER, color_rb);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, vw, vh);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color_rb);
        glGenRenderbuffers(1, &depth_rb);
        glBindRenderbuffer(GL_RENDERBUFFER, depth_rb);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, vw, vh);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth_rb);
    }

    if (!td_game_init(&g, (float)vw / (float)vh, 0xBA5710Au)) return 1;
    ren = mk_renderer_create(TD_MAX_ENTITIES + MK_MAX_OVERLAY, TD_MAP_W, TD_MAP_H, &caps);
    if (ren && req_profile != MK_PROFILE_AUTO && mk_renderer_set_profile(ren, req_profile)) {
        caps.profile = mk_renderer_get_profile(ren);
    }
    hud = td_hud_create();
    if (!ren || !hud) return 1;
    mk_renderer_set_flags(ren, td_render_flags(caps.profile));
    printf("BASTION BREACH Headless GLES3: %s | %s | profile=%d\n",
           caps.renderer_str, caps.version_str, (int)caps.profile);

    if (bench) {
        const int warmup = 10, frames = 80;
        double t0, ms;
        td_game_setup_demo_scene(&g, 1);
        for (int i = 0; i < warmup; ++i) {
            td_game_step(&g, NULL, 1.0f / 60.0f);
            td_game_sync_renderer(&g, ren);
            mk_renderer_render(ren, &g.world, vw, vh, &rs);
            td_hud_render(hud, &g, vw, vh);
            glFinish();
        }
        t0 = now_ms();
        for (int i = 0; i < frames; ++i) {
            td_game_step(&g, NULL, 1.0f / 60.0f);
            td_game_sync_renderer(&g, ren);
            mk_renderer_render(ren, &g.world, vw, vh, &rs);
            td_hud_render(hud, &g, vw, vh);
            glFinish();
        }
        ms = (now_ms() - t0) / (double)frames;
        printf("TD_BENCH %dx%d | lights=%u inst=%u ov=%u draws=%u | %.3f ms/frame (%.1f fps) | err=0x%x\n",
               vw, vh, rs.lights_used, rs.instances_drawn, g.overlay_count, rs.draw_calls,
               ms, 1000.0 / ms, (unsigned)glGetError());
    } else if (shot_dir) {
        static const char *NAMES[7] = { "title", "map1_outpost", "map2_canal", "map3_cryo", "map4_magma", "map5_lab", "map6_hive_boss" };
        for (int s = 0; s < 7; ++s) {
            td_game_setup_demo_scene(&g, s);
            td_game_sync_renderer(&g, ren);
            mk_renderer_render(ren, &g.world, vw, vh, &rs);
            td_hud_render(hud, &g, vw, vh);
            snprintf(path, sizeof(path), "%s/bastion_%s.ppm", shot_dir, NAMES[s]);
            mk_renderer_read_ppm(vw, vh, path);
            printf("[shot %-14s] lights=%u inst=%u ov=%u draws=%u tris=%u err=0x%x\n",
                   NAMES[s], rs.lights_used, rs.instances_drawn, g.overlay_count,
                   rs.draw_calls, rs.terrain_tris, (unsigned)glGetError());
        }
    }

    td_hud_destroy(hud);
    mk_renderer_destroy(ren);
    td_game_destroy(&g);
    if (use_fbo) {
        glDeleteRenderbuffers(1, &depth_rb);
        glDeleteRenderbuffers(1, &color_rb);
        glDeleteFramebuffers(1, &fbo);
    }
    eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(dpy, ctx);
    if (surf != EGL_NO_SURFACE) eglDestroySurface(dpy, surf);
    eglTerminate(dpy);
    return 0;
}

static void handle_pointer_tap(TdGame *g, int vw, int vh, float sx, float sy,
                               int is_alt, TdPlayerInput *out_in) {
    if (td_hud_hit_test(g, vw, vh, sx, sy, out_in)) return;
    if (g->phase == TD_PHASE_PLAYING) {
        int pad_tx, pad_y;
        float ndc_x;
        if (td_hud_pick_pad(g, vw, vh, sx, sy, &pad_tx, &pad_y)) {
            if (is_alt) out_in->pointer_alt = 1;
            else out_in->pointer_tap = 1;
            out_in->pointer_wx = (float)pad_tx + 0.5f;
            out_in->pointer_wy = (float)pad_y + 0.5f;
            return;
        }
        ndc_x = (2.0f * sx) / (float)vw - 1.0f;
        float ndc_y = 1.0f - (2.0f * sy) / (float)vh;
        float hit[3];
        /* Pick at elevated pad height (0.44) first, fall back to ground z=0 */
        if (mk_cam_pick_ground(&g->world.cam, ndc_x, ndc_y, 0.35f, hit) ||
            mk_cam_pick_ground(&g->world.cam, ndc_x, ndc_y, 0.0f, hit)) {
            if (is_alt) out_in->pointer_alt = 1;
            else out_in->pointer_tap = 1;
            out_in->pointer_wx = hit[0];
            out_in->pointer_wy = hit[1];
        }
    }
}

int main(int argc, char **argv) {
    int headless = 0, bench = 0, windowed = 0;
    MK_GpuProfile req_profile = MK_PROFILE_AUTO;
    int vw = 1920, vh = 1080;
    const char *shot_dir = NULL;
    SDL_Window *win;
    SDL_GLContext glctx;
    MK_Renderer *ren;
    MK_RenderCaps caps;
    TdHudGL *hud;
    TdGame g;
    int running = 1;
    int prev_k[20] = {0};
    double prev_t, acc = 0.0;
    const double fixed_dt = 1.0 / 60.0;
    TdPlayerInput queued_ptr;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--headless") == 0) headless = 1;
        else if (strcmp(argv[i], "--bench") == 0) { headless = 1; bench = 1; }
        else if (strcmp(argv[i], "--windowed") == 0) { windowed = 1; vw = 1280; vh = 720; }
        else if (strcmp(argv[i], "--profile") == 0 && i + 1 < argc) req_profile = td_parse_profile(argv[++i]);
        else if (strcmp(argv[i], "--shots") == 0 && i + 1 < argc) { headless = 1; shot_dir = argv[++i]; }
        else if (strcmp(argv[i], "--size") == 0 && i + 1 < argc) {
            int wa = 0, ha = 0;
            if (sscanf(argv[++i], "%dx%d", &wa, &ha) == 2 && wa > 64 && ha > 64) { vw = wa; vh = ha; }
        }
    }
    if (headless) return run_headless(shot_dir, bench, req_profile, vw, vh);

    for (int s = 0; s < (int)TD_MAX_PLAYERS; ++s) g_pads[s].jid = -1;
    SDL_SetHint(SDL_HINT_VIDEO_X11_FORCE_EGL, "1");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
#ifdef __ANDROID__
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
#ifdef __ANDROID__
    SDL_GameControllerAddMapping("default,Phone Gamepad,a:b0,b:b1,back:b8,dpdown:h0.4,dpleft:h0.8,dpright:h0.2,dpup:h0.1,leftshoulder:b4,leftstick:b6,lefttrigger:a2,leftx:a0,lefty:a1,rightshoulder:b5,rightstick:b7,righttrigger:a5,rightx:a3,righty:a4,start:b10,x:b2,y:b3,");
#endif
    td_audio_init();

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    win = SDL_CreateWindow("BASTION BREACH",
                           SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                           vw, vh,
                           SDL_WINDOW_OPENGL | (windowed ? SDL_WINDOW_RESIZABLE : SDL_WINDOW_FULLSCREEN_DESKTOP));
    if (!win) { td_audio_shutdown(); SDL_Quit(); return 1; }
    glctx = SDL_GL_CreateContext(win);
    if (!glctx) { SDL_DestroyWindow(win); td_audio_shutdown(); SDL_Quit(); return 1; }
    SDL_GL_SetSwapInterval(1);
    SDL_GL_GetDrawableSize(win, &vw, &vh);
#ifndef __ANDROID__
    SDL_ShowCursor(windowed ? SDL_ENABLE : SDL_DISABLE);
#endif

    for (int i = 0; i < SDL_NumJoysticks(); ++i) open_pad_index(i);
    if (!td_game_init(&g, (float)vw / (float)vh, (uint32_t)time(NULL))) return 1;
    ab_roster_load_default(&g.roster);
    for (int p = 0; p < AB_ROSTER_SIZE; ++p) {
        td_player_apply_roster(&g.players[p], &g.roster.entries[p], p);
    }

    ren = mk_renderer_create(TD_MAX_ENTITIES + MK_MAX_OVERLAY, TD_MAP_W, TD_MAP_H, &caps);
    if (ren && req_profile != MK_PROFILE_AUTO && mk_renderer_set_profile(ren, req_profile)) {
        caps.profile = mk_renderer_get_profile(ren);
    }
    hud = td_hud_create();
    if (!ren || !hud) return 1;
    mk_renderer_set_flags(ren, td_render_flags(caps.profile));
    printf("BASTION BREACH Ready: %s | %s | %dx%d | profile=%d\n",
           caps.renderer_str, caps.version_str, vw, vh, (int)caps.profile);

#ifdef __ANDROID__
    /* Phone launches directly into Map 1 solo gameplay (touch + any controller) */
    td_game_start_campaign(&g, 1, 0);
#endif

    TdPhase last_phase = g.phase;
    prev_t = now_ms();
    memset(&queued_ptr, 0, sizeof(queued_ptr));

    while (running && !g.exit_requested) {
        SDL_Event ev;
        TdPlayerInput in[TD_MAX_PLAYERS];
        TdPlayerInput pad_in[AB_ROSTER_SIZE];
        AbControllerInfo infos[AB_ROSTER_SIZE];
        int exit_combo = 0;
        double now, frame_dt;

        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = 0;
            else if (ev.type == SDL_KEYDOWN && ev.key.keysym.sym == SDLK_AC_BACK) {
                if (g.phase == TD_PHASE_GAME_OVER || g.phase == TD_PHASE_VICTORY) g.exit_requested = 1;
                else if (g.phase == TD_PHASE_PAUSED) queued_ptr.cancel_pressed = 1;
                else queued_ptr.start_pressed = 1;
            }
            else if (ev.type == SDL_CONTROLLERDEVICEADDED) open_pad_index(ev.cdevice.which);
            else if (ev.type == SDL_CONTROLLERDEVICEREMOVED) remove_pad_jid(ev.cdevice.which);
            else if (ev.type == SDL_CONTROLLERBUTTONDOWN) latch_controller_button(pad_slot_for_jid(ev.cbutton.which), ev.cbutton.button);
            else if (ev.type == SDL_CONTROLLERAXISMOTION) latch_controller_axis(pad_slot_for_jid(ev.caxis.which), ev.caxis.axis, ev.caxis.value);
            else if (ev.type == SDL_FINGERDOWN) {
                handle_pointer_tap(&g, vw, vh, ev.tfinger.x * (float)vw, ev.tfinger.y * (float)vh, 0, &queued_ptr);
            } else if (ev.type == SDL_MOUSEBUTTONDOWN) {
                int alt = (ev.button.button == SDL_BUTTON_RIGHT) ? 1 : 0;
                handle_pointer_tap(&g, vw, vh, (float)ev.button.x, (float)ev.button.y, alt, &queued_ptr);
            } else if (ev.type == SDL_WINDOWEVENT && ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                SDL_GL_GetDrawableSize(win, &vw, &vh);
                if (vh > 0) { g.world.cam.aspect = (float)vw / (float)vh; mk_cam_update(&g.world.cam); }
            }
        }

        memset(in, 0, sizeof(in));
        memset(pad_in, 0, sizeof(pad_in));
        memset(g.roster_in, 0, sizeof(g.roster_in));
        for (int s = 0; s < (int)TD_MAX_PLAYERS; ++s) {
            g.pads_connected[s] = (g_pads[s].gc != NULL);
            poll_pad(s, g.phase, &pad_in[s]);
        }
        collect_controller_info(infos);
        td_game_sync_controllers(&g, infos);

#ifdef __ANDROID__
        td_merge_phone_pads(in, pad_in);
#else
        for (int r = 0; r < AB_ROSTER_SIZE; ++r) {
            int slot = g.roster.entries[r].pad_slot;
            if (slot >= 0 && slot < AB_ROSTER_SIZE) g.roster_in[r] = pad_in[slot];
        }
        if (g.phase != TD_PHASE_TITLE) {
            for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
                int slot = g.players[p].pad_slot;
                if (g.players[p].joined && slot >= 0 && slot < AB_ROSTER_SIZE) in[p] = pad_in[slot];
            }
        }
#endif
        poll_keyboard(g.phase, in, prev_k, &exit_combo);
        td_merge_input(&in[0], &queued_ptr);
        memset(&queued_ptr, 0, sizeof(queued_ptr));
#ifndef __ANDROID__
        if (g.phase == TD_PHASE_TITLE) td_merge_input(&g.roster_in[0], &in[0]);
#endif
        if (exit_combo) { running = 0; break; }

        now = now_ms();
        frame_dt = (now - prev_t) * 0.001;
        prev_t = now;
        if (frame_dt > 0.05) frame_dt = 0.05;
        acc += frame_dt;

        {
            int stepped = 0;
            while (acc >= fixed_dt) {
                td_game_step(&g, in, (float)fixed_dt);
                td_clear_input_edges(in);
                td_clear_input_edges(g.roster_in);
                acc -= fixed_dt;
                stepped = 1;
            }
            if (!stepped) {
                td_game_step(&g, in, 0.0f);
                memset(in, 0, sizeof(in));
                memset(g.roster_in, 0, sizeof(g.roster_in));
            }
        }
#ifdef __ANDROID__
        if (g.phase == TD_PHASE_TITLE && !g.exit_requested) {
            td_game_start_campaign(&g, 1, 0);
            last_phase = g.phase;
        }
#endif
        if (g.phase != last_phase) {
            if (g.phase == TD_PHASE_PAUSED) g.pause_entered_ms = (uint32_t)now_ms();
            last_phase = g.phase;
        }
        g.exit_hold_progress = (g.phase == TD_PHASE_PAUSED) ? exit_hold_progress(&g) : 0.0f;
        if (g.exit_hold_progress >= 1.0f) { running = 0; break; }

        if (g.roster_dirty) {
            ab_roster_save_default(&g.roster);
            g.roster_dirty = 0;
        }

        td_audio_set_ambient(g.phase == TD_PHASE_PLAYING);
        {
            int s;
            while ((s = td_game_pop_sound(&g)) != TD_SND_NONE) td_audio_play(s);
        }

        td_game_sync_renderer(&g, ren);
        mk_renderer_render(ren, &g.world, vw, vh, NULL);
        td_hud_render(hud, &g, vw, vh);
        SDL_GL_SwapWindow(win);
    }

    for (int s = 0; s < (int)TD_MAX_PLAYERS; ++s) close_pad(s);
    td_hud_destroy(hud);
    mk_renderer_destroy(ren);
    td_game_destroy(&g);
    td_audio_shutdown();
    SDL_GL_DeleteContext(glctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}

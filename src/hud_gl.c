#include "hud_gl.h"

#include <GLES3/gl3.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void td_game_sync_renderer(TdGame *g, MK_Renderer *r) {
    if (!g || !r) return;
    if (g->tile_colors_dirty) {
        mk_renderer_set_tile_colors(r, g->tile_colors, TD_MAP_TILES);
        g->tile_colors_dirty = 0;
    }
    mk_renderer_set_entity_tints(r, g->entity_tints, g->world.entity_count);
    mk_renderer_set_overlay(r, g->overlay_buf, g->overlay_count);
}

#define HUD_MAX_VERTS 32768u
#define ATLAS_W       128
#define ATLAS_H       64

static inline uint32_t rgba(uint32_t r, uint32_t g, uint32_t b, uint32_t a) {
    return (a << 24) | (b << 16) | (g << 8) | r;
}

typedef struct HudVert {
    float x, y;
    float u, v;
    uint32_t col;
} HudVert;

struct TdHudGL {
    GLuint   prog;
    GLuint   vao;
    GLuint   vbo;
    GLuint   atlas_tex;
    GLint    uRes;
    GLint    uTex;
    HudVert *verts;
    uint32_t vcount;
};

static const uint8_t FONT_5X7[64][7] = {
    {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, /* 32 ' ' */
    {0x04,0x04,0x04,0x04,0x04,0x00,0x04}, /* 33 '!' */
    {0x0A,0x0A,0x0A,0x00,0x00,0x00,0x00}, /* 34 '"' */
    {0x0A,0x0A,0x1F,0x0A,0x1F,0x0A,0x0A}, /* 35 '#' */
    {0x04,0x0F,0x14,0x0E,0x05,0x1E,0x04}, /* 36 '$' */
    {0x18,0x19,0x02,0x04,0x08,0x13,0x03}, /* 37 '%' */
    {0x0C,0x12,0x14,0x08,0x15,0x12,0x0D}, /* 38 '&' */
    {0x04,0x04,0x08,0x00,0x00,0x00,0x00}, /* 39 ''' */
    {0x02,0x04,0x08,0x08,0x08,0x04,0x02}, /* 40 '(' */
    {0x08,0x04,0x02,0x02,0x02,0x04,0x08}, /* 41 ')' */
    {0x00,0x04,0x15,0x0E,0x15,0x04,0x00}, /* 42 '*' */
    {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}, /* 43 '+' */
    {0x00,0x00,0x00,0x00,0x04,0x04,0x08}, /* 44 ',' */
    {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}, /* 45 '-' */
    {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}, /* 46 '.' */
    {0x01,0x01,0x02,0x04,0x08,0x10,0x10}, /* 47 '/' */
    {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, /* 48 '0' */
    {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, /* 49 '1' */
    {0x0E,0x11,0x01,0x06,0x08,0x10,0x1F}, /* 50 '2' */
    {0x1F,0x02,0x04,0x06,0x01,0x11,0x0E}, /* 51 '3' */
    {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, /* 52 '4' */
    {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, /* 53 '5' */
    {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, /* 54 '6' */
    {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, /* 55 '7' */
    {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, /* 56 '8' */
    {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, /* 57 '9' */
    {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}, /* 58 ':' */
    {0x00,0x0C,0x0C,0x00,0x0C,0x04,0x08}, /* 59 ';' */
    {0x02,0x04,0x08,0x10,0x08,0x04,0x02}, /* 60 '<' */
    {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}, /* 61 '=' */
    {0x08,0x04,0x02,0x01,0x02,0x04,0x08}, /* 62 '>' */
    {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, /* 63 '?' */
    {0x0E,0x11,0x17,0x15,0x17,0x10,0x0E}, /* 64 '@' */
    {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, /* 65 'A' */
    {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, /* 66 'B' */
    {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, /* 67 'C' */
    {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}, /* 68 'D' */
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, /* 69 'E' */
    {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, /* 70 'F' */
    {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, /* 71 'G' */
    {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, /* 72 'H' */
    {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, /* 73 'I' */
    {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}, /* 74 'J' */
    {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, /* 75 'K' */
    {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, /* 76 'L' */
    {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, /* 77 'M' */
    {0x11,0x19,0x15,0x13,0x11,0x11,0x11}, /* 78 'N' */
    {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, /* 79 'O' */
    {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, /* 80 'P' */
    {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, /* 81 'Q' */
    {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, /* 82 'R' */
    {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, /* 83 'S' */
    {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, /* 84 'T' */
    {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, /* 85 'U' */
    {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, /* 86 'V' */
    {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, /* 87 'W' */
    {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, /* 88 'X' */
    {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, /* 89 'Y' */
    {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, /* 90 'Z' */
    {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}, /* 91 '[' */
    {0x10,0x10,0x08,0x04,0x02,0x01,0x01}, /* 92 '\' */
    {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}, /* 93 ']' */
    {0x04,0x0A,0x11,0x00,0x00,0x00,0x00}, /* 94 '^' */
    {0x00,0x00,0x00,0x00,0x00,0x00,0x1F}  /* 95 '_' */
};

static const char *HUD_VS =
    "#version 300 es\n"
    "layout(location=0) in vec2 aPos;\n"
    "layout(location=1) in vec2 aUV;\n"
    "layout(location=2) in vec4 aCol;\n"
    "uniform vec2 uRes;\n"
    "out vec2 vUV;\n"
    "out vec4 vCol;\n"
    "void main() {\n"
    "    vec2 ndc = (aPos / uRes) * 2.0 - 1.0;\n"
    "    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);\n"
    "    vUV = aUV;\n"
    "    vCol = aCol;\n"
    "}\n";

static const char *HUD_FS =
    "#version 300 es\n"
    "precision mediump float;\n"
    "in vec2 vUV;\n"
    "in vec4 vCol;\n"
    "uniform sampler2D uTex;\n"
    "out vec4 outColor;\n"
    "void main() {\n"
    "    float a = texture(uTex, vUV).r;\n"
    "    outColor = vec4(vCol.rgb, vCol.a * a);\n"
    "}\n";

static GLuint compile_s(GLenum type, const char *src) {
    GLuint s = glCreateShader(type);
    GLint ok = 0;
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        fprintf(stderr, "TD HUD shader error: %s\n", log);
        glDeleteShader(s);
        return 0;
    }
    return s;
}

TdHudGL *td_hud_create(void) {
    TdHudGL *h = (TdHudGL *)calloc(1u, sizeof(TdHudGL));
    uint8_t atlas[ATLAS_W * ATLAS_H];
    GLuint vs, fs;
    GLint ok = 0;
    if (!h) return NULL;
    h->verts = (HudVert *)malloc((size_t)HUD_MAX_VERTS * sizeof(HudVert));
    if (!h->verts) { free(h); return NULL; }

    vs = compile_s(GL_VERTEX_SHADER, HUD_VS);
    fs = compile_s(GL_FRAGMENT_SHADER, HUD_FS);
    if (!vs || !fs) { td_hud_destroy(h); return NULL; }
    h->prog = glCreateProgram();
    glAttachShader(h->prog, vs);
    glAttachShader(h->prog, fs);
    glLinkProgram(h->prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    glGetProgramiv(h->prog, GL_LINK_STATUS, &ok);
    if (!ok) { td_hud_destroy(h); return NULL; }
    h->uRes = glGetUniformLocation(h->prog, "uRes");
    h->uTex = glGetUniformLocation(h->prog, "uTex");

    memset(atlas, 0, sizeof(atlas));
    for (int y = 0; y < 8; ++y)
        for (int x = 0; x < 8; ++x) atlas[y * ATLAS_W + x] = 255u;
    for (int g = 1; g < 64; ++g) {
        int gx = (g % 16) * 8, gy = (g / 16) * 8;
        for (int r = 0; r < 7; ++r) {
            uint8_t bits = FONT_5X7[g][r];
            for (int c = 0; c < 5; ++c) {
                if (bits & (1u << (4 - c))) atlas[(gy + r) * ATLAS_W + (gx + c)] = 255u;
            }
        }
    }

    glGenTextures(1, &h->atlas_tex);
    glBindTexture(GL_TEXTURE_2D, h->atlas_tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, ATLAS_W, ATLAS_H, 0, GL_RED, GL_UNSIGNED_BYTE, atlas);

    glGenVertexArrays(1, &h->vao);
    glGenBuffers(1, &h->vbo);
    glBindVertexArray(h->vao);
    glBindBuffer(GL_ARRAY_BUFFER, h->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)((size_t)HUD_MAX_VERTS * sizeof(HudVert)), NULL, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(HudVert), (const void *)offsetof(HudVert, x));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(HudVert), (const void *)offsetof(HudVert, u));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(HudVert), (const void *)offsetof(HudVert, col));
    glBindVertexArray(0);
    return h;
}

void td_hud_destroy(TdHudGL *h) {
    if (!h) return;
    if (h->prog) glDeleteProgram(h->prog);
    if (h->vao)  glDeleteVertexArrays(1, &h->vao);
    if (h->vbo)  glDeleteBuffers(1, &h->vbo);
    if (h->atlas_tex) glDeleteTextures(1, &h->atlas_tex);
    free(h->verts);
    free(h);
}

static void push_quad(TdHudGL *h, float x0, float y0, float x1, float y1,
                      float u0, float v0, float u1, float v1, uint32_t col) {
    HudVert *v;
    if (h->vcount + 6u > HUD_MAX_VERTS) return;
    v = &h->verts[h->vcount];
    v[0] = (HudVert){ x0, y0, u0, v0, col };
    v[1] = (HudVert){ x1, y0, u1, v0, col };
    v[2] = (HudVert){ x1, y1, u1, v1, col };
    v[3] = (HudVert){ x0, y0, u0, v0, col };
    v[4] = (HudVert){ x1, y1, u1, v1, col };
    v[5] = (HudVert){ x0, y1, u0, v1, col };
    h->vcount += 6u;
}

static void rect_fill(TdHudGL *h, float x, float y, float w, float hh, uint32_t col) {
    push_quad(h, x, y, x + w, y + hh, 2.0f / ATLAS_W, 2.0f / ATLAS_H, 4.0f / ATLAS_W, 4.0f / ATLAS_H, col);
}

static void rect_outline(TdHudGL *h, float x, float y, float w, float hh, float t, uint32_t col) {
    rect_fill(h, x, y, w, t, col);
    rect_fill(h, x, y + hh - t, w, t, col);
    rect_fill(h, x, y, t, hh, col);
    rect_fill(h, x + w - t, y, t, hh, col);
}

static void draw_bar(TdHudGL *h, float x, float y, float w, float hh, float frac, uint32_t fg, uint32_t bg) {
    if (frac < 0.0f) frac = 0.0f;
    if (frac > 1.0f) frac = 1.0f;
    rect_fill(h, x, y, w, hh, bg);
    if (frac > 0.005f) rect_fill(h, x, y, w * frac, hh, fg);
    rect_outline(h, x, y, w, hh, 1.5f, rgba(220, 235, 250, 95));
}

static float text_width(const char *s, float scale) {
    return (float)strlen(s) * 6.0f * scale;
}

static void draw_text_raw(TdHudGL *h, float x, float y, float scale, uint32_t col, const char *s) {
    float cx = x;
    for (; *s; ++s) {
        int ch = (int)(unsigned char)*s;
        if (ch >= 'a' && ch <= 'z') ch -= 32;
        if (ch < 32 || ch > 95) ch = 32;
        if (ch != 32) {
            int g = ch - 32;
            float u0 = (float)((g % 16) * 8) / (float)ATLAS_W;
            float v0 = (float)((g / 16) * 8) / (float)ATLAS_H;
            float u1 = u0 + 5.0f / (float)ATLAS_W;
            float v1 = v0 + 7.0f / (float)ATLAS_H;
            push_quad(h, cx, y, cx + 5.0f * scale, y + 7.0f * scale, u0, v0, u1, v1, col);
        }
        cx += 6.0f * scale;
    }
}

static void draw_text(TdHudGL *h, float x, float y, float scale, uint32_t col, const char *s) {
    float sh = scale >= 3.0f ? 2.0f : 1.0f;
    draw_text_raw(h, x + sh, y + sh, scale, rgba(0, 0, 0, 210), s);
    draw_text_raw(h, x, y, scale, col, s);
}

static void draw_text_c(TdHudGL *h, float cx, float y, float scale, uint32_t col, const char *s) {
    draw_text(h, cx - text_width(s, scale) * 0.5f, y, scale, col, s);
}

static int project_world(const MK_Camera3D *cam, int vw, int vh, float wx, float wy, float wz, float *sx, float *sy) {
    const float *m = cam->view_proj;
    float cx = m[0] * wx + m[4] * wy + m[8]  * wz + m[12];
    float cy = m[1] * wx + m[5] * wy + m[9]  * wz + m[13];
    float cw = m[3] * wx + m[7] * wy + m[11] * wz + m[15];
    if (cw <= 0.1f) return 0;
    *sx = ((cx / cw) * 0.5f + 0.5f) * (float)vw;
    *sy = (0.5f - (cy / cw) * 0.5f) * (float)vh;
    return 1;
}

/* Shared interactive touch/mouse dock layout (used by BOTH renderer and hit_test!) */
typedef struct TdUiRect { float x, y, w, h; } TdUiRect;

static int in_rect(TdUiRect r, float sx, float sy) {
    return (sx >= r.x && sx <= r.x + r.w && sy >= r.y && sy <= r.y + r.h) ? 1 : 0;
}

static void compute_dock_layout(int vw, int vh,
                                TdUiRect tower_btns[TD_TOWER_COUNT],
                                TdUiRect *btn_wave, TdUiRect *btn_speed,
                                TdUiRect *btn_emp, TdUiRect *btn_pause,
                                TdUiRect *btn_upg, TdUiRect *btn_sell) {
    float sc = (float)vh / 540.0f;
    float bw = 78.0f * sc, bh = 42.0f * sc, gap = 6.0f * sc;
    float total_w = (float)TD_TOWER_COUNT * bw + (float)(TD_TOWER_COUNT - 1) * gap;
    float x0 = ((float)vw - total_w) * 0.5f;
    float y0 = (float)vh - bh - 10.0f * sc;

    for (int i = 0; i < TD_TOWER_COUNT; ++i) {
        tower_btns[i] = (TdUiRect){ x0 + (float)i * (bw + gap), y0, bw, bh };
    }
    /* Top-right tactile action pills */
    {
        float pw = 64.0f * sc, ph = 32.0f * sc, pg = 6.0f * sc;
        float rx = (float)vw - 12.0f * sc;
        float ry = 10.0f * sc;
        *btn_pause = (TdUiRect){ rx - pw, ry, pw, ph }; rx -= pw + pg;
        *btn_speed = (TdUiRect){ rx - pw, ry, pw, ph }; rx -= pw + pg;
        *btn_emp   = (TdUiRect){ rx - pw, ry, pw, ph }; rx -= pw + pg;
        *btn_wave  = (TdUiRect){ rx - 82.0f * sc, ry, 82.0f * sc, ph };
    }
    /* Bottom-right contextual selected-tower Upgrade / Sell buttons */
    {
        float aw = 96.0f * sc, ah = 36.0f * sc;
        float rx = (float)vw - aw - 12.0f * sc;
        *btn_sell = (TdUiRect){ rx, (float)vh - ah - 10.0f * sc, aw, ah };
        *btn_upg  = (TdUiRect){ rx, (float)vh - ah * 2.0f - 16.0f * sc, aw, ah };
    }
}

int td_hud_pick_pad(const TdGame *g, int vw, int vh, float sx, float sy, int *out_tx, int *out_ty) {
    float sc, radius2, best_d2;
    int best_tx = -1, best_ty = -1;
    if (!g || !out_tx || !out_ty || vw <= 0 || vh <= 0) return 0;
    sc = (float)vh / 540.0f;
    radius2 = 38.0f * sc * 38.0f * sc;
    best_d2 = radius2;
    for (int ty = 1; ty < (int)TD_MAP_H - 1; ++ty) {
        for (int tx = 1; tx < (int)TD_MAP_W - 1; ++tx) {
            uint32_t idx = (uint32_t)ty * TD_MAP_W + (uint32_t)tx;
            float px, py, dx, dy, d2;
            if (g->cell_kind[idx] != TD_CELL_PAD) continue;
            if (!project_world(&g->world.cam, vw, vh, (float)tx + 0.5f, (float)ty + 0.5f,
                               g->world.tile_height[idx] + 0.20f, &px, &py)) continue;
            dx = sx - px; dy = sy - py;
            d2 = dx * dx + dy * dy;
            if (d2 <= best_d2) {
                best_d2 = d2;
                best_tx = tx; best_ty = ty;
            }
        }
    }
    if (best_tx < 0) return 0;
    *out_tx = best_tx; *out_ty = best_ty;
    return 1;
}

int td_hud_hit_test(TdGame *g, int vw, int vh, float sx, float sy, TdPlayerInput *out_in) {
    TdUiRect tbtns[TD_TOWER_COUNT], b_wave, b_spd, b_emp, b_pause, b_upg, b_sell;
    if (!g || !out_in || vw <= 0 || vh <= 0) return 0;

    if (g->phase == TD_PHASE_PAUSED) {
#ifdef __ANDROID__
        MkPauseLayout L = mk_pause_compute_layout(vw, vh, 5, 0);
#else
        MkPauseLayout L = mk_pause_compute_layout(vw, vh, 4, 1);
#endif
        int hit = mk_pause_hit_button(&L, sx, sy);
        if (hit >= 0) {
            mk_pause_queue_tap(&g->pause, hit);
            return 1;
        }
        mk_pause_queue_disarm(&g->pause);
        return 1;
    }
    if (g->phase == TD_PHASE_GAME_OVER || g->phase == TD_PHASE_VICTORY) {
        float sc = (float)vh / 540.0f;
#ifdef __ANDROID__
        const int eitems = 3;
        float y0 = (float)vh * 0.45f, step = 54.0f * sc;
#else
        const int eitems = 2;
        float y0 = (float)vh * 0.48f, step = 58.0f * sc;
#endif
        for (int i = 0; i < eitems; ++i) {
            float bw = 310.0f * sc, bh = 44.0f * sc;
            TdUiRect r = { ((float)vw - bw) * 0.5f, y0 + (float)i * step, bw, bh };
            if (in_rect(r, sx, sy)) {
                g->end_cursor = i;
                out_in->confirm_pressed = 1;
                return 1;
            }
        }
        return 0;
    }
    if (g->phase != TD_PHASE_PLAYING) return 0;

    compute_dock_layout(vw, vh, tbtns, &b_wave, &b_spd, &b_emp, &b_pause, &b_upg, &b_sell);
    for (int i = 0; i < TD_TOWER_COUNT; ++i) {
        if (in_rect(tbtns[i], sx, sy)) {
            out_in->direct_tower_sel = i + 1;
            return 1;
        }
    }
    if (in_rect(b_pause, sx, sy)) { out_in->start_pressed = 1; return 1; }
    if (in_rect(b_spd, sx, sy))   { out_in->speed_pressed = 1; return 1; }
    if (in_rect(b_emp, sx, sy))   { out_in->ability_pressed = 1; return 1; }
    if (in_rect(b_wave, sx, sy))  { out_in->wave_pressed = 1; return 1; }
    if (g->players[0].selected_tower_idx >= 0 && g->towers[g->players[0].selected_tower_idx].active) {
        if (in_rect(b_upg, sx, sy))  { td_try_upgrade_tower(g, 0, g->players[0].selected_tower_idx); return 1; }
        if (in_rect(b_sell, sx, sy)) { td_try_sell_tower(g, 0, g->players[0].selected_tower_idx); return 1; }
    }
    return 0;
}

static void draw_player_card(TdHudGL *h, const TdGame *g, int pidx, float x, float y, float w, float hh, float sc) {
    const TdPlayer *p = &g->players[pidx];
    uint32_t acc = rgba(p->color_r, p->color_g, p->color_b, 255);
    const TdTowerDef *td = td_tower_def(p->selected_tower);
    char buf[96];

    rect_fill(h, x, y, w, hh, rgba(10, 14, 24, 224));
    rect_outline(h, x, y, w, hh, 2.0f, p->joined ? acc : rgba(100, 115, 138, 160));
    rect_fill(h, x, y, 4.0f * sc, hh, p->joined ? acc : rgba(85, 95, 115, 160));

    if (!p->joined) {
        draw_text(h, x + 10.0f * sc, y + 8.0f * sc, sc * 1.15f, rgba(170, 186, 208, 255), "OPEN BUILDER");
        draw_text(h, x + 10.0f * sc, y + 26.0f * sc, sc * 0.80f, rgba(140, 160, 186, 255), "PRESS A / START TO JOIN");
        return;
    }

    snprintf(buf, sizeof(buf), "%s  $%d", p->name, p->gold);
    draw_text(h, x + 10.0f * sc, y + 5.0f * sc, sc * 1.15f, acc, buf);

    snprintf(buf, sizeof(buf), "K:%d", p->kills);
    draw_text(h, x + w - 8.0f * sc - text_width(buf, sc * 1.0f), y + 6.0f * sc, sc * 1.0f, rgba(220, 236, 250, 255), buf);

    snprintf(buf, sizeof(buf), "< [%s $%d] > %s", td->short_name, td->cost, td->role_tag);
    draw_text(h, x + 10.0f * sc, y + 20.0f * sc, sc * 0.94f,
              p->gold >= td->cost ? td->accent_abgr : rgba(245, 115, 115, 255), buf);

    if (p->hover_tower_idx >= 0 && g->towers[p->hover_tower_idx].active) {
        const TdTower *tw = &g->towers[p->hover_tower_idx];
        uint32_t row_col = rgba(255, 230, 110, 255);
        if (tw->level < 3u) {
            int uc = td_tower_upgrade_cost(tw);
            snprintf(buf, sizeof(buf), "A:UPG $%d  B:+$%d", uc, td_tower_sell_value(tw));
            row_col = (p->gold >= uc) ? rgba(130, 255, 165, 255) : rgba(245, 150, 115, 255);
        } else {
            snprintf(buf, sizeof(buf), "MAX MK3  B:+$%d", td_tower_sell_value(tw));
        }
        draw_text(h, x + 10.0f * sc, y + 34.0f * sc, sc * 0.94f, row_col, buf);
    } else if (p->overclock_tower >= 0) {
        draw_text(h, x + 10.0f * sc, y + 34.0f * sc, sc * 0.94f, rgba(115, 248, 255, 255), "ANTI-JAM +31%!");
    } else if (!g->wave_active) {
        snprintf(buf, sizeof(buf), "Y: WAVE +$%d", td_early_wave_bonus(g));
        draw_text(h, x + 10.0f * sc, y + 34.0f * sc, sc * 0.94f, rgba(115, 255, 155, 255), buf);
    } else if (p->emp_cd <= 0.0f) {
        draw_text(h, x + 10.0f * sc, y + 34.0f * sc, sc * 0.94f, rgba(115, 238, 255, 255), "Y: EMP READY");
    } else {
        snprintf(buf, sizeof(buf), "EMP CD: %.0fS", ceilf(p->emp_cd));
        draw_text(h, x + 10.0f * sc, y + 34.0f * sc, sc * 0.94f, rgba(155, 175, 200, 230), buf);
    }
}

static void draw_unified_pause_overlay(TdHudGL *h, const MkPauseMenu *pm,
                                       const char *const *labels,
                                       const char *const *confirm_labels,
                                       const MkPauseTone *tones,
                                       int nitems, int show_exit_footer,
                                       float exit_hold_progress,
                                       int vw, int vh) {
    MkPauseLayout L = mk_pause_compute_layout(vw, vh, nitems, show_exit_footer);
    float sc = L.sc;
    float cx = (float)vw * 0.5f;
    int any_armed = (pm && pm->confirm_idx >= 0) ? 1 : 0;
    float pulse = pm ? (0.5f + 0.5f * sinf(pm->pulse_time * 9.0f)) : 0.5f;
    uint32_t frame_col = any_armed ? rgba(255, 198, 74, 255) : rgba(118, 228, 255, 248);

    /* Heavy scrim quiets busy 3D action behind the modal card */
    rect_fill(h, 0.0f, 0.0f, (float)vw, (float)vh, rgba(4, 7, 14, 206));

    /* Centered high-contrast Pause Card with drop shadow & top bar */
    rect_fill(h, L.card_x + 6.0f * sc, L.card_y + 8.0f * sc, L.card_w, L.card_h, rgba(0, 0, 0, 160));
    rect_fill(h, L.card_x, L.card_y, L.card_w, L.card_h, rgba(13, 20, 34, 248));
    rect_fill(h, L.card_x, L.card_y, L.card_w, 4.0f * sc, frame_col);
    rect_outline(h, L.card_x, L.card_y, L.card_w, L.card_h, 3.0f, frame_col);

    draw_text_c(h, cx, L.title_y, sc * 2.35f,
                any_armed ? rgba(255, 210, 96, 255) : rgba(255, 232, 118, 255),
                any_armed ? "CONFIRM ACTION" : "PAUSED");

    if (any_armed) {
        const char *sub = show_exit_footer
            ? "PRESS A AGAIN TO CONFIRM  *  B OR MOVE TO CANCEL"
            : "TAP HIGHLIGHTED BUTTON AGAIN TO CONFIRM";
        draw_text_c(h, cx, L.sub_y, sc * 0.86f, rgba(255, 238, 128, 255), sub);
    } else {
        const char *sub = show_exit_footer
            ? "D-PAD / STICK + A TO SELECT  *  B / START: RESUME"
            : "TAP AN OPTION  *  BACK TO RESUME";
        draw_text_c(h, cx, L.sub_y, sc * 0.86f, rgba(210, 230, 250, 245), sub);
    }
    rect_fill(h, L.btn_x, L.rule_y, L.btn_w, 1.5f * sc, rgba(105, 190, 230, 120));

    for (int i = 0; i < nitems; ++i) {
        float bx = L.btn_x;
        float by = L.btn_y0 + (float)i * L.btn_step;
        float bw = L.btn_w;
        float bh = L.btn_h;
        int sel = (pm && pm->cursor == i) ? 1 : 0;
        int armed = mk_pause_is_armed(pm, i);
        MkPauseTone tone = tones[i];
        uint32_t bg, bd, bar_col, txt_col;
        char lbl_buf[80];
        float t_sc = sc * 1.18f;

        if (armed) {
            uint32_t r = 200u + (uint32_t)(42.0f * pulse);
            uint32_t gg = 40u + (uint32_t)(28.0f * pulse);
            bg = rgba(r, gg, 28u, 255u);
            bd = rgba(255u, 244u, 138u, 255u);
            bar_col = rgba(255u, 238u, 96u, 255u);
            txt_col = rgba(255u, 255u, 255u, 255u);
        } else if (tone == MK_PAUSE_TONE_SAFE) {
            bg = sel ? rgba(24, 152, 102, 255) : rgba(18, 74, 56, 246);
            bd = sel ? rgba(160, 255, 210, 255) : rgba(78, 196, 146, 235);
            bar_col = sel ? rgba(155, 255, 205, 255) : rgba(72, 205, 148, 235);
            txt_col = sel ? rgba(255, 255, 255, 255) : rgba(226, 250, 238, 255);
        } else if (tone == MK_PAUSE_TONE_WARN) {
            bg = sel ? rgba(198, 126, 18, 255) : rgba(94, 60, 16, 246);
            bd = sel ? rgba(255, 242, 140, 255) : rgba(228, 170, 62, 235);
            bar_col = sel ? rgba(255, 236, 102, 255) : rgba(235, 174, 54, 235);
            txt_col = sel ? rgba(255, 255, 255, 255) : rgba(255, 242, 210, 255);
        } else if (tone == MK_PAUSE_TONE_UTILITY) {
            bg = sel ? rgba(28, 126, 182, 255) : rgba(20, 62, 98, 246);
            bd = sel ? rgba(155, 242, 255, 255) : rgba(86, 182, 228, 235);
            bar_col = sel ? rgba(145, 240, 255, 255) : rgba(78, 186, 238, 235);
            txt_col = sel ? rgba(255, 255, 255, 255) : rgba(228, 246, 255, 255);
        } else {
            bg = sel ? rgba(202, 42, 54, 255) : rgba(126, 26, 36, 246);
            bd = sel ? rgba(255, 175, 178, 255) : rgba(234, 96, 102, 240);
            bar_col = sel ? rgba(255, 150, 154, 255) : rgba(236, 92, 98, 240);
            txt_col = rgba(255, 242, 242, 255);
        }

        if (sel || armed) {
            rect_outline(h, bx - 2.0f * sc, by - 2.0f * sc, bw + 4.0f * sc, bh + 4.0f * sc,
                         1.8f, armed ? rgba(255, 236, 110, 220) : rgba(255, 255, 255, 195));
        }
        rect_fill(h, bx, by, bw, bh, bg);
        rect_fill(h, bx, by, 7.0f * sc, bh, bar_col);
        rect_outline(h, bx, by, bw, bh, (armed ? 3.5f : (sel ? 3.0f : 2.0f)), bd);

        if (armed) {
            float frac = mk_pause_confirm_frac(pm);
            int ready = mk_pause_confirm_ready(pm);
            rect_fill(h, bx + 7.0f * sc, by + bh - 4.5f * sc,
                      (bw - 9.0f * sc) * frac, 3.5f * sc,
                      ready ? rgba(255, 240, 110, 255) : rgba(255, 170, 90, 220));
            snprintf(lbl_buf, sizeof(lbl_buf), "> %s <", confirm_labels[i]);
            t_sc = sc * 1.06f;
        } else if (sel) {
            snprintf(lbl_buf, sizeof(lbl_buf), ">  %s  <", labels[i]);
        } else {
            snprintf(lbl_buf, sizeof(lbl_buf), "%s", labels[i]);
        }
        draw_text_c(h, cx, by + (bh - 7.0f * t_sc) * 0.5f, t_sc, txt_col, lbl_buf);
    }

    rect_fill(h, L.btn_x, L.footer_rule_y, L.btn_w, 1.5f * sc, rgba(105, 190, 230, 110));
    if (show_exit_footer) {
        draw_text_c(h, cx, L.footer_text_y, sc * 0.88f, rgba(228, 240, 255, 250),
                    "HOLD GUIDE OR BACK+START (2S) TO EXIT");
        rect_fill(h, L.bar_x, L.bar_y, L.bar_w, L.bar_h, rgba(24, 34, 54, 255));
        if (exit_hold_progress > 0.0f) {
            float p = exit_hold_progress > 1.0f ? 1.0f : exit_hold_progress;
            rect_fill(h, L.bar_x, L.bar_y, L.bar_w * p, L.bar_h,
                      p >= 0.85f ? rgba(255, 84, 72, 255) : rgba(255, 226, 48, 255));
        }
        rect_outline(h, L.bar_x, L.bar_y, L.bar_w, L.bar_h, 1.8f, rgba(138, 174, 214, 225));
    } else {
        draw_text_c(h, cx, L.footer_text_y + 2.0f * sc, sc * 0.78f, rgba(190, 218, 245, 238),
                    "RESTART & QUIT REQUIRE TWO TAPS (ANTI-ACCIDENT)");
    }
}

static void hud_flush(TdHudGL *h, int vw, int vh) {
    if (!h || h->vcount == 0u) return;
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(h->prog);
    glUniform2f(h->uRes, (float)vw, (float)vh);
    glUniform1i(h->uTex, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, h->atlas_tex);
    glBindVertexArray(h->vao);
    glBindBuffer(GL_ARRAY_BUFFER, h->vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)((size_t)h->vcount * sizeof(HudVert)), h->verts);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)h->vcount);
    h->vcount = 0u;
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glEnable(GL_CULL_FACE);
}

void td_hud_render(TdHudGL *h, const TdGame *g, int vw, int vh) {
    float sc = (float)vh / 540.0f;
    char buf[160];

    if (!h || !g || !h->prog || vw <= 0 || vh <= 0) return;
    h->vcount = 0u;

    if (g->phase == TD_PHASE_TITLE) {
        static const uint8_t title_colors[8][3] = {
            {255, 230, 0}, {0, 240, 255}, {90, 255, 110}, {255, 110, 210},
            {255, 150, 45}, {185, 120, 255}, {255, 85, 85}, {240, 240, 245}
        };
        const TdMapInfo *mi = td_map_info(g->title_map_idx);
        const float row_x = (float)vw * 0.16f;
        const float row_w = (float)vw * 0.68f;
        const float row_h = 50.0f * sc;
        const float row_gap = 7.0f * sc;
        const float row_y0 = (float)vh * 0.24f;

        rect_fill(h, 0.0f, 0.0f, (float)vw, (float)vh, rgba(5, 8, 16, 150));
        draw_text_c(h, (float)vw * 0.5f, (float)vh * 0.048f, sc * 3.8f, rgba(95, 230, 255, 255), "BASTION BREACH");
        snprintf(buf, sizeof(buf), "CO-OP 3D TOWER DEFENSE  *  LB/RB MAP %d/6: %s", g->title_map_idx + 1, mi->name);
        draw_text_c(h, (float)vw * 0.5f, (float)vh * 0.155f, sc * 1.10f, rgba(255, 224, 105, 255), buf);

        for (int i = 0; i < AB_ROSTER_SIZE; ++i) {
            const AbRosterEntry *e = &g->roster.entries[i];
            const float by = row_y0 + (float)i * (row_h + row_gap);
            const int joined = ab_roster_is_selected(&g->roster, i);
            const int connected = e->pad_connected;
            const uint32_t col = rgba(e->r, e->g, e->b, 255);
            const float color_x = row_x + row_w * 0.47f;
            char tag[48];
            rect_fill(h, row_x, by, row_w, row_h,
                      joined ? rgba(24, 36, 56, 242) : (connected ? rgba(18, 24, 38, 230) : rgba(12, 16, 25, 215)));
            rect_outline(h, row_x, by, row_w, row_h, joined ? 3.0f : 1.5f,
                         joined ? col : (connected ? rgba(70, 100, 140, 210) : rgba(35, 48, 70, 180)));

            rect_fill(h, row_x + 12.0f * sc, by + 8.0f * sc, 48.0f * sc, row_h - 16.0f * sc,
                      joined ? col : rgba(32, 42, 62, 255));
            draw_text_c(h, row_x + 36.0f * sc, by + 16.0f * sc, sc * 1.05f,
                        joined ? rgba(12, 14, 22, 255) : rgba(150, 160, 175, 255), joined ? "IN" : "OUT");
            rect_fill(h, row_x + 70.0f * sc, by + 8.0f * sc, 36.0f * sc, row_h - 16.0f * sc,
                      connected || joined ? col : rgba(45, 52, 66, 255));
            draw_text_c(h, row_x + 88.0f * sc, by + 14.0f * sc, sc * 1.45f,
                        connected || joined ? rgba(12, 14, 22, 255) : rgba(150, 160, 175, 255), e->initial);
            draw_text(h, row_x + 120.0f * sc, by + 16.0f * sc, sc * 1.30f,
                      connected || joined ? col : rgba(120, 130, 150, 255), e->name);

            snprintf(tag, sizeof(tag), "%s", ab_roster_color_name(e));
            draw_text(h, color_x, by + 7.0f * sc, sc * 1.0f, connected ? col : rgba(135, 145, 165, 255), tag);
            for (int ci = 0; ci < 8; ++ci) {
                const float cx = color_x + (float)ci * 18.0f * sc;
                const float cy = by + 30.0f * sc;
                const int cur = (e->r == title_colors[ci][0] && e->g == title_colors[ci][1] && e->b == title_colors[ci][2]);
                rect_fill(h, cx, cy, 12.0f * sc, 12.0f * sc,
                          rgba(title_colors[ci][0], title_colors[ci][1], title_colors[ci][2], 255));
                if (cur) rect_outline(h, cx - 2.0f * sc, cy - 2.0f * sc, 16.0f * sc, 16.0f * sc, 1.5f, rgba(255, 255, 255, 255));
            }
            if (connected) snprintf(tag, sizeof(tag), "PAD %d", e->pad_slot + 1);
            else snprintf(tag, sizeof(tag), "OFFLINE");
            draw_text(h, row_x + row_w - 110.0f * sc, by + 18.0f * sc, sc * 1.0f,
                      connected ? rgba(60, 240, 120, 255) : rgba(125, 138, 158, 255), tag);
        }

        snprintf(buf, sizeof(buf), "%d IN GAME  -  PRESS START TO DEFEND BASTION", g->roster.selected_count);
        draw_text_c(h, (float)vw * 0.5f, (float)vh * 0.79f, sc * 1.15f, rgba(240, 248, 255, 255), buf);
        draw_text_c(h, (float)vw * 0.5f, (float)vh * 0.855f, sc * 1.0f, rgba(205, 224, 240, 240),
                    "A: JOIN   L/R: NAME   U/D: COLOR   LB/RB: MAP   START: PLAY");
        draw_text_c(h, (float)vw * 0.5f, (float)vh * 0.915f, sc * 1.0f, rgba(165, 200, 225, 235),
                    "IN GAME: LB/RB: TOWER  A: BUILD/UPG  B: SELL  Y: WAVE/EMP  LT/RT: 2X");
        hud_flush(h, vw, vh);
        return;
    }

    /* ---- LIVE COMBAT / PAUSE / CLEAR / END HUD ---- */
    {
        const TdMapInfo *mi = td_map_info(g->map_idx);
        int show_p34 = (g->players[2].joined || g->players[3].joined);

        /* Player HUD cards */
        draw_player_card(h, g, 0, 10.0f * sc, 8.0f * sc, 218.0f * sc, 50.0f * sc, sc);
#ifndef __ANDROID__
        draw_player_card(h, g, 1, (float)vw - 228.0f * sc, 8.0f * sc, 218.0f * sc, 50.0f * sc, sc);
        if (show_p34) {
            draw_player_card(h, g, 2, 10.0f * sc, (float)vh - 60.0f * sc, 218.0f * sc, 50.0f * sc, sc);
            draw_player_card(h, g, 3, (float)vw - 228.0f * sc, (float)vh - 60.0f * sc, 218.0f * sc, 50.0f * sc, sc);
        }
#else
        (void)show_p34;
#endif

        /* Top-center Core HP & Wave banner */
        {
            float pw = 420.0f * sc, bx = ((float)vw - pw) * 0.5f;
            float core_frac = (g->core_max_hp > 0) ? ((float)g->core_hp / (float)g->core_max_hp) : 0.0f;
            uint32_t core_col = (core_frac > 0.5f) ? rgba(82, 232, 255, 255)
                              : (core_frac > 0.25f ? rgba(255, 205, 65, 255) : rgba(255, 72, 72, 255));
            rect_fill(h, bx, 8.0f * sc, pw, 50.0f * sc, rgba(10, 15, 26, 226));
            rect_outline(h, bx, 8.0f * sc, pw, 50.0f * sc, 2.0f, core_col);
            snprintf(buf, sizeof(buf), "MAP %d/6 %s * W%d/%d %s",
                     g->map_idx + 1, mi->name, g->wave + 1, g->wave_count,
                     g->game_speed > 1.5f ? "2X" : "1X");
            draw_text_c(h, (float)vw * 0.5f, 13.0f * sc, sc * 1.0f, rgba(255, 228, 115, 255), buf);

            draw_bar(h, bx + 14.0f * sc, 27.0f * sc, pw - 28.0f * sc, 9.0f * sc, core_frac, core_col, rgba(24, 30, 46, 235));
            if (g->wave_active) {
                int left = g->creeps_alive + (int)(g->spawn_tail > g->spawn_head ? (g->spawn_tail - g->spawn_head) : 0u);
                snprintf(buf, sizeof(buf), "CORE %d/%d  *  HOSTILES: %d", g->core_hp, g->core_max_hp, left);
            } else if (td_tutorial_waiting_for_build(g)) {
                snprintf(buf, sizeof(buf), "CORE %d/%d  *  BUILD A TOWER TO START", g->core_hp, g->core_max_hp);
            } else {
                snprintf(buf, sizeof(buf), "CORE %d/%d  *  NEXT WAVE %.1fS", g->core_hp, g->core_max_hp,
                         g->wave_prep_timer > 0.0f ? g->wave_prep_timer : 0.0f);
            }
            draw_text_c(h, (float)vw * 0.5f, 40.0f * sc, sc * 1.0f,
                        g->wave_active ? rgba(255, 138, 138, 255) : rgba(125, 255, 168, 255), buf);
        }

        /* World-projected Hero badges (pass 1) */
        for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
            const TdPlayer *pl = &g->players[p];
            float sx, sy;
            float badge = 18.0f * sc;
            if (!pl->joined || !pl->initial[0]) continue;
            if (project_world(&g->world.cam, vw, vh, g->world.px[p], g->world.py[p], g->world.pz[p] + 1.85f, &sx, &sy)) {
                rect_fill(h, sx - badge * 0.5f, sy - badge * 0.5f, badge, badge, rgba(pl->color_r, pl->color_g, pl->color_b, 235));
                rect_outline(h, sx - badge * 0.5f, sy - badge * 0.5f, badge, badge, 1.5f, rgba(10, 14, 22, 245));
                draw_text_c(h, sx, sy - 6.0f * sc, sc * 1.0f, rgba(12, 14, 22, 255), pl->initial);
            }
        }
        /* Independent hovered pad build/upgrade pills (pass 2 — never occluded by teammate badges) */
        for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
            const TdPlayer *pl = &g->players[p];
            float sx, sy;
            uint32_t pcol = rgba(pl->color_r, pl->color_g, pl->color_b, 255);
            if (!pl->joined || !pl->initial[0]) continue;
            if (g->phase == TD_PHASE_PLAYING && pl->hover_valid) {
                float px = (float)pl->hover_tx + 0.5f;
                float py = (float)pl->hover_ty + 0.5f;
                float pz = g->world.tile_height[(uint32_t)pl->hover_ty * TD_MAP_W + (uint32_t)pl->hover_tx];
                if (project_world(&g->world.cam, vw, vh, px, py, pz + 0.06f, &sx, &sy)) {
                    int stack = 0;
                    int can_pay = 1;
                    float tscale = sc * 0.72f;
                    float tw_px, pill_w, pill_h, py_pos;
                    for (int op = 0; op < p; ++op) {
                        if (g->players[op].joined && g->players[op].hover_valid &&
                            g->players[op].hover_tx == pl->hover_tx && g->players[op].hover_ty == pl->hover_ty) {
                            stack++;
                        }
                    }
                    if (pl->hover_tower_idx >= 0 && g->towers[pl->hover_tower_idx].active) {
                        const TdTower *tw = &g->towers[pl->hover_tower_idx];
                        if (tw->level < 3u) {
                            int uc = td_tower_upgrade_cost(tw);
                            can_pay = (pl->gold >= uc);
                            snprintf(buf, sizeof(buf), "%s:UPG $%d", pl->initial, uc);
                        } else {
                            snprintf(buf, sizeof(buf), "%s:MAX MK3", pl->initial);
                        }
                    } else {
                        const TdTowerDef *td = td_tower_def(pl->selected_tower);
                        can_pay = (pl->gold >= td->cost);
                        snprintf(buf, sizeof(buf), "%s:%s $%d", pl->initial, td->short_name, td->cost);
                    }
                    tw_px = text_width(buf, tscale);
                    pill_w = tw_px + 10.0f * sc;
                    pill_h = 13.0f * sc;
                    py_pos = sy + 9.0f * sc + (float)stack * (pill_h + 2.0f * sc);
                    rect_fill(h, sx - pill_w * 0.5f, py_pos, pill_w, pill_h, rgba(8, 12, 22, 225));
                    rect_outline(h, sx - pill_w * 0.5f, py_pos, pill_w, pill_h, 1.5f, pcol);
                    draw_text_c(h, sx, py_pos + 3.0f * sc, tscale,
                                can_pay ? rgba(255, 244, 155, 255) : rgba(255, 115, 115, 255), buf);
                }
            }
        }

        /* World-projected Tower level tags (MK2/MK3) & JAMMED! warnings */
        for (int t = 0; t < (int)TD_MAX_TOWERS; ++t) {
            const TdTower *tw = &g->towers[t];
            float sx, sy;
            if (!tw->active) continue;
            if (tw->jammed_timer > 0.0f) {
                if (project_world(&g->world.cam, vw, vh, tw->wx, tw->wy, tw->wz + 2.05f, &sx, &sy)) {
                    draw_text_c(h, sx, sy, sc * 0.74f, rgba(255, 138, 42, 255), "JAMMED!");
                }
            }
            if (tw->level > 1u &&
                project_world(&g->world.cam, vw, vh, tw->wx, tw->wy, tw->wz + 1.75f, &sx, &sy)) {
                snprintf(buf, sizeof(buf), "MK%u", (unsigned)tw->level);
                draw_text_c(h, sx, sy, sc * 0.70f, tw->level >= 3u ? rgba(255, 228, 78, 255) : rgba(128, 240, 255, 255), buf);
            }
        }

        /* Boss Health & Energy Shield Bar */
        if (g->boss_creep_idx >= 0 && g->creeps[g->boss_creep_idx].active) {
            const TdCreep *bs = &g->creeps[g->boss_creep_idx];
            float bw = 400.0f * sc, bx = ((float)vw - bw) * 0.5f, by = 78.0f * sc;
            draw_text_c(h, (float)vw * 0.5f, by - 12.0f * sc, sc * 0.90f, rgba(245, 92, 255, 255),
                        bs->shield > 0.0f ? "HIVE MATRIARCH BOSS  [SHIELDED]" : "HIVE MATRIARCH BOSS");
            draw_bar(h, bx, by, bw, 11.0f * sc, bs->hp / bs->max_hp, rgba(240, 75, 248, 255), rgba(32, 12, 36, 235));
            if (bs->max_shield > 0.0f && bs->shield > 0.0f) {
                draw_bar(h, bx, by + 12.5f * sc, bw, 5.5f * sc, bs->shield / bs->max_shield,
                         rgba(72, 238, 255, 255), rgba(14, 30, 44, 230));
            }
        }

        /* Compact HP & Cyan Energy Shield bars above visible creeps */
        for (int i = 0; i < (int)TD_MAX_CREEPS; ++i) {
            const TdCreep *cr = &g->creeps[i];
            float sx, sy;
            int has_shield;
            if (!cr->active || cr->kind == TD_CREEP_BOSS) continue;
            if (cr->kind == TD_CREEP_CLOAKED && cr->revealed_timer <= 0.0f) continue;
            has_shield = (cr->max_shield > 0.0f && cr->shield > 0.0f);
            if (!has_shield && cr->hp >= cr->max_hp * 0.995f) continue;
            if (project_world(&g->world.cam, vw, vh, g->world.px[cr->ent_id], g->world.py[cr->ent_id],
                              cr->kind == TD_CREEP_BRUTE ? 2.1f : 1.25f, &sx, &sy)) {
                float bw = (cr->kind == TD_CREEP_BRUTE ? 42.0f : 28.0f) * sc;
                uint32_t fg = (cr->burn_timer > 0.0f) ? rgba(255, 142, 48, 245)
                            : ((cr->slow_timer > 0.0f) ? rgba(110, 232, 255, 245) : rgba(255, 82, 82, 240));
                if (has_shield) {
                    draw_bar(h, sx - bw * 0.5f, sy - 4.5f * sc, bw, 3.5f * sc,
                             cr->shield / cr->max_shield, rgba(72, 242, 255, 250), rgba(12, 28, 42, 215));
                }
                draw_bar(h, sx - bw * 0.5f, sy, bw, 4.0f * sc, cr->hp / cr->max_hp, fg, rgba(18, 12, 20, 210));
            }
        }

        /* Floating popups */
        for (uint32_t i = 0u; i < TD_MAX_POPUPS; ++i) {
            const TdPopup *pp = &g->popups[i];
            float sx, sy;
            if (!pp->active) continue;
            if (project_world(&g->world.cam, vw, vh, pp->wx, pp->wy, pp->wz, &sx, &sy)) {
                float a = 1.0f - (pp->age / pp->life);
                uint32_t col = (pp->abgr & 0x00FFFFFFu) | ((uint32_t)(a * 255.0f) << 24);
                draw_text_c(h, sx, sy, sc * 0.96f, col, pp->text);
            }
        }

        /* Map intro banner, Event banner, or Prep-phase Next-Wave Intel strip */
        if (g->map_banner_timer > 0.0f && g->phase == TD_PHASE_PLAYING) {
            float alpha = g->map_banner_timer < 0.8f ? (g->map_banner_timer / 0.8f) : 1.0f;
            uint32_t ua = (uint32_t)(alpha * 255.0f);
            float bw = 460.0f * sc, bh = 66.0f * sc;
            float bx = ((float)vw - bw) * 0.5f, by = (float)vh * 0.16f;
            rect_fill(h, bx, by, bw, bh, rgba(6, 10, 18, (uint32_t)(alpha * 208.0f)));
            rect_outline(h, bx, by, bw, bh, 2.0f, rgba(95, 224, 255, (uint32_t)(alpha * 195.0f)));
            snprintf(buf, sizeof(buf), "MAP %d: %s", g->map_idx + 1, mi->name);
            draw_text_c(h, (float)vw * 0.5f, by + 8.0f * sc, sc * 1.75f, (rgba(115, 238, 255, 0u) | (ua << 24)), buf);
            draw_text_c(h, (float)vw * 0.5f, by + 31.0f * sc, sc * 0.86f, (rgba(225, 238, 248, 0u) | (ua << 24)), mi->subtitle);
            draw_text_c(h, (float)vw * 0.5f, by + 48.0f * sc, sc * 0.84f, (rgba(255, 224, 102, 0u) | (ua << 24)), mi->tactic_tag);
        } else if (g->event_banner_timer > 0.0f && g->event_banner[0] && g->phase == TD_PHASE_PLAYING) {
            int boss_up = (g->boss_creep_idx >= 0 && g->creeps[g->boss_creep_idx].active);
            float alpha = g->event_banner_timer < 0.5f ? (g->event_banner_timer / 0.5f) : 1.0f;
            uint32_t ua = (uint32_t)(alpha * 255.0f);
            float bw = 620.0f * sc, bh = 30.0f * sc;
            float bx = ((float)vw - bw) * 0.5f;
            float by = boss_up ? (102.0f * sc) : (64.0f * sc);
            uint32_t col = (g->event_banner_col & 0x00FFFFFFu) | (ua << 24);
            rect_fill(h, bx, by, bw, bh, rgba(10, 12, 22, (uint32_t)(alpha * 215.0f)));
            rect_outline(h, bx, by, bw, bh, 2.0f, col);
            draw_text_c(h, (float)vw * 0.5f, by + 9.0f * sc, sc * 0.82f, col, g->event_banner);
        } else if (!g->wave_active && g->phase == TD_PHASE_PLAYING) {
            float bw = 620.0f * sc, bh = 44.0f * sc;
            float bx = ((float)vw - bw) * 0.5f, by = 64.0f * sc;
            snprintf(buf, sizeof(buf), "INTEL * %s", td_wave_preview_text(g, g->wave));
            rect_fill(h, bx, by, bw, bh, rgba(10, 18, 30, 226));
            rect_outline(h, bx, by, bw, bh, 1.5f, rgba(95, 220, 255, 200));
            draw_text_c(h, (float)vw * 0.5f, by + 6.0f * sc, sc * 0.78f, rgba(145, 240, 255, 255), buf);
            snprintf(buf, sizeof(buf), "%s", td_wave_counter_text(g, g->wave));
            draw_text_c(h, (float)vw * 0.5f, by + 25.0f * sc, sc * 0.78f, rgba(255, 224, 110, 255), buf);
        }

        /* Interactive Tower Dock (Multi-player independent badges in Co-op; Touch bar on Phone!) */
        {
            TdUiRect tbtns[TD_TOWER_COUNT], b_wave, b_spd, b_emp, b_pause, b_upg, b_sell;
            const TdPlayer *p0 = &g->players[0];
            int joined_cnt = td_joined_count(g);
            compute_dock_layout(vw, vh, tbtns, &b_wave, &b_spd, &b_emp, &b_pause, &b_upg, &b_sell);

            for (int i = 0; i < TD_TOWER_COUNT; ++i) {
                const TdTowerDef *d = td_tower_def(i);
                int sel_players[TD_MAX_PLAYERS];
                int sel_cnt = 0;
                TdUiRect r = tbtns[i];
                uint32_t bg, bd, cost_col;

                for (int p = 0; p < (int)TD_MAX_PLAYERS; ++p) {
                    if (g->players[p].joined && g->players[p].selected_tower == i) {
                        sel_players[sel_cnt++] = p;
                    }
                }

                if (joined_cnt <= 1) {
                    int sel = (p0->selected_tower == i);
                    int afford = (p0->gold >= d->cost);
                    bg = sel ? rgba(28, 52, 74, 240) : rgba(10, 15, 26, 220);
                    bd = sel ? d->accent_abgr : rgba(82, 102, 128, 185);
                    cost_col = afford ? rgba(255, 232, 95, 255) : rgba(235, 95, 95, 240);
                } else {
                    bg = (sel_cnt > 0) ? rgba(22, 38, 58, 238) : rgba(10, 15, 26, 220);
                    if (sel_cnt == 1) {
                        const TdPlayer *sp = &g->players[sel_players[0]];
                        bd = rgba(sp->color_r, sp->color_g, sp->color_b, 255);
                    } else if (sel_cnt > 1) {
                        bd = rgba(245, 250, 255, 245);
                    } else {
                        bd = rgba(82, 102, 128, 185);
                    }
                    /* Neutral gold price in co-op; each player sees personal affordability on their card & pad tooltip */
                    cost_col = rgba(255, 232, 110, 255);
                }

                rect_fill(h, r.x, r.y, r.w, r.h, bg);
                rect_outline(h, r.x, r.y, r.w, r.h, sel_cnt > 0 ? 2.5f : 1.5f, bd);
                rect_fill(h, r.x + 2.0f, r.y + 2.0f, r.w - 4.0f, 3.5f * sc, d->tint_abgr);
                snprintf(buf, sizeof(buf), "%d:%s", i + 1, d->short_name);
                draw_text_c(h, r.x + r.w * 0.5f, r.y + 9.0f * sc, sc * 1.0f,
                            sel_cnt > 0 ? rgba(255, 255, 255, 255) : d->accent_abgr, buf);
                snprintf(buf, sizeof(buf), "$%d", d->cost);
                draw_text_c(h, r.x + r.w * 0.5f, r.y + 24.0f * sc, sc * 1.0f, cost_col, buf);

                /* Per-player colored selection chips perched along top edge of each card in Co-op! */
                if (joined_cnt > 1 && sel_cnt > 0) {
                    float cw = 15.0f * sc, ch = 13.0f * sc, cgap = 2.5f * sc;
                    float row_w = (float)sel_cnt * cw + (float)(sel_cnt - 1) * cgap;
                    float cx0 = r.x + (r.w - row_w) * 0.5f;
                    float cy0 = r.y - ch * 0.65f;
                    for (int k = 0; k < sel_cnt; ++k) {
                        const TdPlayer *sp = &g->players[sel_players[k]];
                        float cx = cx0 + (float)k * (cw + cgap);
                        rect_fill(h, cx, cy0, cw, ch, rgba(sp->color_r, sp->color_g, sp->color_b, 245));
                        rect_outline(h, cx, cy0, cw, ch, 1.2f, rgba(8, 12, 20, 255));
                        draw_text_c(h, cx + cw * 0.5f, cy0 + 2.5f * sc, sc * 0.80f, rgba(10, 12, 18, 255), sp->initial);
                    }
                }
            }

#ifdef __ANDROID__
            /* Top-right phone touch pills: WAVE, EMP, 1X/2X, MENU */
            {
                rect_fill(h, b_wave.x, b_wave.y, b_wave.w, b_wave.h, g->wave_active ? rgba(22, 28, 40, 175) : rgba(22, 78, 46, 235));
                rect_outline(h, b_wave.x, b_wave.y, b_wave.w, b_wave.h, 2.0f, g->wave_active ? rgba(80, 96, 118, 180) : rgba(110, 255, 160, 255));
                if (g->wave_active) snprintf(buf, sizeof(buf), "IN WAVE");
                else snprintf(buf, sizeof(buf), "WAVE +$%d", td_early_wave_bonus(g));
                draw_text_c(h, b_wave.x + b_wave.w * 0.5f, b_wave.y + 10.0f * sc, sc * 0.82f,
                            g->wave_active ? rgba(130, 145, 165, 210) : rgba(255, 240, 120, 255), buf);

                rect_fill(h, b_emp.x, b_emp.y, b_emp.w, b_emp.h, p0->emp_cd <= 0.0f ? rgba(18, 62, 86, 235) : rgba(18, 24, 36, 195));
                rect_outline(h, b_emp.x, b_emp.y, b_emp.w, b_emp.h, 2.0f, p0->emp_cd <= 0.0f ? rgba(105, 238, 255, 255) : rgba(78, 92, 112, 180));
                if (p0->emp_cd <= 0.0f) snprintf(buf, sizeof(buf), "EMP");
                else snprintf(buf, sizeof(buf), "EMP %d", (int)ceilf(p0->emp_cd));
                draw_text_c(h, b_emp.x + b_emp.w * 0.5f, b_emp.y + 10.0f * sc, sc * 0.82f,
                            p0->emp_cd <= 0.0f ? rgba(125, 245, 255, 255) : rgba(140, 155, 175, 220), buf);

                rect_fill(h, b_spd.x, b_spd.y, b_spd.w, b_spd.h, g->game_speed > 1.5f ? rgba(78, 56, 16, 235) : rgba(16, 24, 38, 225));
                rect_outline(h, b_spd.x, b_spd.y, b_spd.w, b_spd.h, 2.0f, g->game_speed > 1.5f ? rgba(255, 215, 78, 255) : rgba(110, 145, 180, 210));
                draw_text_c(h, b_spd.x + b_spd.w * 0.5f, b_spd.y + 10.0f * sc, sc * 0.86f,
                            g->game_speed > 1.5f ? rgba(255, 232, 95, 255) : rgba(215, 232, 248, 255),
                            g->game_speed > 1.5f ? "2X SPD" : "1X SPD");

                rect_fill(h, b_pause.x, b_pause.y, b_pause.w, b_pause.h, rgba(28, 34, 52, 235));
                rect_outline(h, b_pause.x, b_pause.y, b_pause.w, b_pause.h, 2.0f, rgba(255, 215, 110, 235));
                draw_text_c(h, b_pause.x + b_pause.w * 0.5f, b_pause.y + 10.0f * sc, sc * 0.90f, rgba(255, 238, 175, 255), "MENU");
            }
#endif
            /* Contextual Upgrade / Sell action buttons when a tower is selected by touch/mouse */
            if (p0->selected_tower_idx >= 0 && g->towers[p0->selected_tower_idx].active) {
                const TdTower *tw = &g->towers[p0->selected_tower_idx];
                int ucost = td_tower_upgrade_cost(tw);
                int sgain = td_tower_sell_value(tw);
                rect_fill(h, b_upg.x, b_upg.y, b_upg.w, b_upg.h,
                          (tw->level < 3u && p0->gold >= ucost) ? rgba(24, 78, 46, 238) : rgba(26, 30, 42, 215));
                rect_outline(h, b_upg.x, b_upg.y, b_upg.w, b_upg.h, 2.0f,
                             tw->level < 3u ? rgba(115, 255, 165, 255) : rgba(255, 220, 90, 210));
                if (tw->level < 3u) snprintf(buf, sizeof(buf), "UPG $%d", ucost);
                else snprintf(buf, sizeof(buf), "MAX MK3");
                draw_text_c(h, b_upg.x + b_upg.w * 0.5f, b_upg.y + 11.0f * sc, sc * 0.84f, rgba(255, 242, 130, 255), buf);

                rect_fill(h, b_sell.x, b_sell.y, b_sell.w, b_sell.h, rgba(78, 24, 24, 236));
                rect_outline(h, b_sell.x, b_sell.y, b_sell.w, b_sell.h, 2.0f, rgba(255, 108, 108, 255));
                snprintf(buf, sizeof(buf), "SELL +$%d", sgain);
                draw_text_c(h, b_sell.x + b_sell.w * 0.5f, b_sell.y + 11.0f * sc, sc * 0.84f, rgba(255, 210, 120, 255), buf);
            }
        }

        /* Overlays for MAP CLEAR, PAUSED, GAME OVER, VICTORY */
        if (g->phase == TD_PHASE_MAP_CLEAR) {
            rect_fill(h, (float)vw * 0.22f, (float)vh * 0.34f, (float)vw * 0.56f, 112.0f * sc, rgba(8, 22, 20, 238));
            rect_outline(h, (float)vw * 0.22f, (float)vh * 0.34f, (float)vw * 0.56f, 112.0f * sc, 3.0f, rgba(95, 255, 155, 255));
            draw_text_c(h, (float)vw * 0.5f, (float)vh * 0.38f, sc * 2.3f, rgba(105, 255, 165, 255), "SECTOR SECURED!");
            snprintf(buf, sizeof(buf), "ADVANCING TO MAP %d/6: %s...", g->map_idx + 2, td_map_info(g->map_idx + 1)->name);
            draw_text_c(h, (float)vw * 0.5f, (float)vh * 0.49f, sc * 0.96f, rgba(255, 230, 110, 255), buf);
        } else if (g->phase == TD_PHASE_PAUSED) {
#ifdef __ANDROID__
            static const char *PITEMS[5] = {
                "RESUME", "RESTART MAP", "RESTART GAME", "NEXT MAP", "QUIT GAME"
            };
            static const char *PCONF[5] = {
                "RESUME", "TAP AGAIN: RESTART MAP", "TAP AGAIN: RESTART GAME",
                "TAP AGAIN: NEXT MAP", "TAP AGAIN: QUIT GAME"
            };
            static const MkPauseTone PTONES[5] = {
                MK_PAUSE_TONE_SAFE, MK_PAUSE_TONE_WARN, MK_PAUSE_TONE_WARN,
                MK_PAUSE_TONE_UTILITY, MK_PAUSE_TONE_DANGER
            };
            draw_unified_pause_overlay(h, &g->pause, PITEMS, PCONF, PTONES, 5, 0, 0.0f, vw, vh);
#else
            static const char *PITEMS[4] = {
                "RESUME", "RESTART MAP", "RESTART GAME", "NEXT MAP"
            };
            static const char *PCONF[4] = {
                "RESUME", "CONFIRM RESTART MAP? [A]", "CONFIRM RESTART GAME? [A]",
                "CONFIRM NEXT MAP? [A]"
            };
            static const MkPauseTone PTONES[4] = {
                MK_PAUSE_TONE_SAFE, MK_PAUSE_TONE_WARN, MK_PAUSE_TONE_WARN,
                MK_PAUSE_TONE_UTILITY
            };
            draw_unified_pause_overlay(h, &g->pause, PITEMS, PCONF, PTONES, 4, 1, g->exit_hold_progress, vw, vh);
#endif
        } else if (g->phase == TD_PHASE_GAME_OVER || g->phase == TD_PHASE_VICTORY) {
            int vic = (g->phase == TD_PHASE_VICTORY);
#ifdef __ANDROID__
            const int eitems = 3;
            float y0 = (float)vh * 0.45f, step = 54.0f * sc;
#else
            const int eitems = 2;
            float y0 = (float)vh * 0.48f, step = 58.0f * sc;
#endif
            rect_fill(h, 0.0f, 0.0f, (float)vw, (float)vh, rgba(6, 8, 16, 178));
            draw_text_c(h, (float)vw * 0.5f, (float)vh * 0.20f, sc * 2.8f,
                        vic ? rgba(105, 255, 165, 255) : rgba(255, 80, 80, 255),
                        vic ? "BASTION VICTORIOUS!" : "CORE BREACHED");
            snprintf(buf, sizeof(buf), "TOTAL HOSTILES ELIMINATED: %d   *   WAVE %d/%d",
                     g->total_kills, g->wave + 1, g->wave_count);
            draw_text_c(h, (float)vw * 0.5f, (float)vh * 0.35f, sc * 1.05f, rgba(255, 230, 118, 255), buf);
            for (int i = 0; i < eitems; ++i) {
#ifdef __ANDROID__
                const char *lbl = (i == 0) ? (vic ? "CONTINUE ENDLESS" : "RETRY MAP")
                                : (i == 1) ? "RESTART GAME" : "QUIT GAME";
                int is_quit = (i == 2);
#else
                const char *lbl = (i == 0) ? (vic ? "CONTINUE ENDLESS" : "RETRY MAP") : "TITLE / NEW RUN";
                int is_quit = 0;
#endif
                float bw = 310.0f * sc, bh = 44.0f * sc;
                float bx = ((float)vw - bw) * 0.5f, by = y0 + (float)i * step;
                int sel = (g->end_cursor == i);
                uint32_t bg = is_quit ? (sel ? rgba(150, 38, 46, 245) : rgba(92, 24, 30, 235))
                                      : (sel ? rgba(36, 95, 78, 240) : rgba(15, 22, 34, 225));
                uint32_t bd = is_quit ? rgba(255, 110, 115, 255)
                                      : (sel ? rgba(110, 255, 165, 255) : rgba(120, 145, 165, 180));
                rect_fill(h, bx, by, bw, bh, bg);
                rect_outline(h, bx, by, bw, bh, sel ? 2.5f : 1.5f, bd);
                draw_text_c(h, (float)vw * 0.5f, by + 13.0f * sc, sc * 1.20f, rgba(255, 255, 255, 255), lbl);
            }
        }
    }

    hud_flush(h, vw, vh);
}

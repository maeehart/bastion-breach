#include "audio.h"

#include <SDL2/SDL.h>
#include <math.h>
#include <string.h>

#define TD_AUDIO_RATE   44100
#define TD_AUDIO_VOICES 16

typedef struct TdVoice {
    int      active;
    int      snd_id;
    float    pos;
    float    dur;
    float    phase;
    float    phase2;
    float    freq0;
    float    freq1;
    float    amp;
    float    noise_mix;
    float    lp;
    uint32_t rng;
} TdVoice;

static SDL_AudioDeviceID g_dev = 0;
static TdVoice           g_voices[TD_AUDIO_VOICES];
static int               g_ambient_on = 0;
static float             g_amb_phase = 0.0f;
static uint32_t          g_seed = 0x9E3779B9u;

static float next_noise(uint32_t *st) {
    uint32_t x = *st ? *st : 0x6D2B79F5u;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *st = x;
    return ((float)(x & 0xFFFFu) / 32767.5f) - 1.0f;
}

static void audio_callback(void *userdata, Uint8 *stream, int len) {
    int16_t *out = (int16_t *)stream;
    int n = len / (int)sizeof(int16_t);
    const float inv_sr = 1.0f / (float)TD_AUDIO_RATE;
    (void)userdata;

    for (int i = 0; i < n; ++i) {
        float mix = 0.0f;
        if (g_ambient_on) {
            g_amb_phase += 56.0f * inv_sr * 6.2831853f;
            if (g_amb_phase > 628.31853f) g_amb_phase -= 628.31853f;
            mix += (sinf(g_amb_phase) * 0.6f + sinf(g_amb_phase * 1.498f) * 0.4f) * 0.022f;
        }
        for (int v = 0; v < TD_AUDIO_VOICES; ++v) {
            TdVoice *vc = &g_voices[v];
            float t, env, freq, s_tone, s_noise, smp;
            if (!vc->active) continue;
            t = vc->pos / vc->dur;
            if (t >= 1.0f) { vc->active = 0; continue; }
            env = 1.0f - t;
            if (t < 0.04f) env *= (t / 0.04f);
            env = env * env;
            freq = vc->freq0 + (vc->freq1 - vc->freq0) * t;
            vc->phase += freq * inv_sr * 6.2831853f;
            if (vc->phase > 62.831853f) vc->phase -= 62.831853f;
            if (vc->snd_id == TD_SND_BUILD || vc->snd_id == TD_SND_UPGRADE ||
                vc->snd_id == TD_SND_WAVE_CLEAR || vc->snd_id == TD_SND_MAP_CLEAR ||
                vc->snd_id == TD_SND_SELL) {
                float step = (vc->snd_id == TD_SND_MAP_CLEAR || vc->snd_id == TD_SND_UPGRADE)
                             ? (t < 0.33f ? 1.0f : (t < 0.66f ? 1.25f : 1.5f))
                             : (t < 0.45f ? 1.0f : 1.33f);
                vc->phase2 += (freq * step) * inv_sr * 6.2831853f;
                s_tone = sinf(vc->phase2);
            } else if (vc->snd_id == TD_SND_TESLA || vc->snd_id == TD_SND_BOSS_ROAR ||
                       vc->snd_id == TD_SND_SNIPER) {
                s_tone = sinf(vc->phase) * 0.60f + ((sinf(vc->phase * 2.0f) > 0.0f) ? 0.40f : -0.40f);
            } else {
                s_tone = sinf(vc->phase);
            }
            s_noise = next_noise(&vc->rng);
            if (vc->snd_id == TD_SND_EXPLODE || vc->snd_id == TD_SND_CANNON || vc->snd_id == TD_SND_FLAMER) {
                vc->lp += (s_noise - vc->lp) * (vc->snd_id == TD_SND_EXPLODE ? 0.14f : 0.26f);
                s_noise = vc->lp;
            }
            smp = s_tone * (1.0f - vc->noise_mix) + s_noise * vc->noise_mix;
            mix += smp * env * vc->amp;
            vc->pos += inv_sr;
        }
        if (mix > 0.95f) mix = 0.95f;
        if (mix < -0.95f) mix = -0.95f;
        out[i] = (int16_t)(mix * 28000.0f);
    }
}

int td_audio_init(void) {
    SDL_AudioSpec want, have;
    if (g_dev) return 1;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return 0;
    memset(&want, 0, sizeof(want));
    want.freq     = TD_AUDIO_RATE;
    want.format   = AUDIO_S16SYS;
    want.channels = 1;
    want.samples  = 512;
    want.callback = audio_callback;
    g_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!g_dev) return 0;
    memset(g_voices, 0, sizeof(g_voices));
    SDL_PauseAudioDevice(g_dev, 0);
    return 1;
}

void td_audio_shutdown(void) {
    if (g_dev) {
        SDL_CloseAudioDevice(g_dev);
        g_dev = 0;
    }
}

void td_audio_set_ambient(int on) {
    if (!g_dev) return;
    SDL_LockAudioDevice(g_dev);
    g_ambient_on = on ? 1 : 0;
    SDL_UnlockAudioDevice(g_dev);
}

void td_audio_play(int snd_id) {
    TdVoice *vc = NULL;
    if (!g_dev || snd_id <= TD_SND_NONE) return;
    SDL_LockAudioDevice(g_dev);
    for (int i = 0; i < TD_AUDIO_VOICES; ++i) {
        if (!g_voices[i].active) { vc = &g_voices[i]; break; }
    }
    if (!vc) vc = &g_voices[0];
    memset(vc, 0, sizeof(*vc));
    vc->active = 1;
    vc->snd_id = snd_id;
    vc->rng    = (g_seed = g_seed * 1664525u + 1013904223u);

    switch (snd_id) {
        case TD_SND_GATLING:    vc->dur = 0.055f; vc->freq0 = 420.0f; vc->freq1 = 140.0f; vc->amp = 0.16f; vc->noise_mix = 0.55f; break;
        case TD_SND_CANNON:     vc->dur = 0.24f;  vc->freq0 = 180.0f; vc->freq1 =  46.0f; vc->amp = 0.36f; vc->noise_mix = 0.72f; break;
        case TD_SND_CRYO:       vc->dur = 0.20f;  vc->freq0 = 920.0f; vc->freq1 =1320.0f; vc->amp = 0.18f; vc->noise_mix = 0.25f; break;
        case TD_SND_TESLA:      vc->dur = 0.16f;  vc->freq0 =1180.0f; vc->freq1 = 360.0f; vc->amp = 0.22f; vc->noise_mix = 0.20f; break;
        case TD_SND_SNIPER:     vc->dur = 0.22f;  vc->freq0 = 880.0f; vc->freq1 = 160.0f; vc->amp = 0.30f; vc->noise_mix = 0.30f; break;
        case TD_SND_FLAMER:     vc->dur = 0.12f;  vc->freq0 = 145.0f; vc->freq1 =  90.0f; vc->amp = 0.15f; vc->noise_mix = 0.88f; break;
        case TD_SND_HERO_SHOT:  vc->dur = 0.065f; vc->freq0 = 580.0f; vc->freq1 = 210.0f; vc->amp = 0.14f; vc->noise_mix = 0.35f; break;
        case TD_SND_EXPLODE:    vc->dur = 0.44f;  vc->freq0 = 135.0f; vc->freq1 =  30.0f; vc->amp = 0.44f; vc->noise_mix = 0.82f; break;
        case TD_SND_BUILD:      vc->dur = 0.18f;  vc->freq0 = 420.0f; vc->freq1 = 480.0f; vc->amp = 0.24f; vc->noise_mix = 0.08f; break;
        case TD_SND_UPGRADE:    vc->dur = 0.30f;  vc->freq0 = 520.0f; vc->freq1 = 560.0f; vc->amp = 0.26f; vc->noise_mix = 0.0f;  break;
        case TD_SND_SELL:       vc->dur = 0.16f;  vc->freq0 = 760.0f; vc->freq1 = 780.0f; vc->amp = 0.20f; vc->noise_mix = 0.0f;  break;
        case TD_SND_ERROR:      vc->dur = 0.13f;  vc->freq0 = 165.0f; vc->freq1 = 120.0f; vc->amp = 0.22f; vc->noise_mix = 0.12f; break;
        case TD_SND_UI_TICK:    vc->dur = 0.035f; vc->freq0 = 600.0f; vc->freq1 = 480.0f; vc->amp = 0.11f; vc->noise_mix = 0.0f;  break;
        case TD_SND_CREEP_DIE:  vc->dur = 0.16f;  vc->freq0 = 520.0f; vc->freq1 = 110.0f; vc->amp = 0.18f; vc->noise_mix = 0.42f; break;
        case TD_SND_CORE_HIT:   vc->dur = 0.42f;  vc->freq0 = 240.0f; vc->freq1 =  82.0f; vc->amp = 0.44f; vc->noise_mix = 0.25f; break;
        case TD_SND_WAVE_START: vc->dur = 0.38f;  vc->freq0 = 280.0f; vc->freq1 = 420.0f; vc->amp = 0.26f; vc->noise_mix = 0.12f; break;
        case TD_SND_WAVE_CLEAR: vc->dur = 0.42f;  vc->freq0 = 440.0f; vc->freq1 = 440.0f; vc->amp = 0.24f; vc->noise_mix = 0.0f;  break;
        case TD_SND_MAP_CLEAR:  vc->dur = 0.65f;  vc->freq0 = 440.0f; vc->freq1 = 440.0f; vc->amp = 0.30f; vc->noise_mix = 0.0f;  break;
        case TD_SND_BOSS_ROAR:  vc->dur = 0.62f;  vc->freq0 = 185.0f; vc->freq1 =  54.0f; vc->amp = 0.42f; vc->noise_mix = 0.38f; break;
        case TD_SND_EMP:        vc->dur = 0.48f;  vc->freq0 =1360.0f; vc->freq1 = 190.0f; vc->amp = 0.32f; vc->noise_mix = 0.20f; break;
        default: vc->active = 0; break;
    }
    SDL_UnlockAudioDevice(g_dev);
}

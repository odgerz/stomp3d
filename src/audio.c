#include "stomp3d.h"
#include <SDL2/SDL.h>
#include <math.h>
#include <string.h>

#define AUDIO_RATE   22050
#define MAX_VOICES   8

typedef struct {
    bool  active;
    int   kind;     /* 0=ppc,1=laser,2=ac,3=missile,4=step,5=lock,6=boom,7=hit,8=alarm */
    float phase;
    float time;
    float dur;
    float amp;
} Voice;

static SDL_AudioDeviceID g_dev = 0;
static Voice g_voices[MAX_VOICES];
static uint32_t g_noise = 0x13579BDFu;
static bool g_muted = false;

static float next_noise(void) {
    g_noise ^= g_noise << 13;
    g_noise ^= g_noise >> 17;
    g_noise ^= g_noise << 5;
    return ((float)(g_noise & 0xFFFFu) / 32767.5f) - 1.0f;
}

static void audio_callback(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    int16_t *out = (int16_t *)stream;
    int samples = len / (int)sizeof(int16_t);
    const float dt = 1.0f / (float)AUDIO_RATE;

    for (int i = 0; i < samples; i++) {
        float mix = 0.0f;
        for (int v = 0; v < MAX_VOICES; v++) {
            Voice *vc = &g_voices[v];
            if (!vc->active) continue;
            float t = vc->time / vc->dur;
            if (t >= 1.0f) { vc->active = false; continue; }
            float env = (1.0f - t) * (1.0f - t);
            float s = 0.0f;
            float freq = 220.0f;

            switch (vc->kind) {
                case 0: /* Plasma cannon electric descending zap */
                    freq = 640.0f - 480.0f * t;
                    vc->phase += freq * dt;
                    s = ((fmodf(vc->phase, 1.0f) < 0.5f) ? 0.6f : -0.6f) + next_noise() * 0.35f;
                    break;
                case 1: /* Laser pew */
                    freq = 1150.0f - 850.0f * t;
                    vc->phase += freq * dt;
                    s = sinf(vc->phase * 2.0f * PI_F);
                    break;
                case 2: /* AC/10 & Gauss thump */
                    freq = 160.0f - 110.0f * t;
                    vc->phase += freq * dt;
                    s = sinf(vc->phase * 2.0f * PI_F) * 0.7f + next_noise() * 0.45f;
                    break;
                case 3: /* LRM whoosh */
                    s = next_noise() * (0.4f + 0.6f * sinf(t * PI_F));
                    break;
                case 4: /* Heavy mech footstep */
                    freq = 72.0f - 40.0f * t;
                    vc->phase += freq * dt;
                    s = sinf(vc->phase * 2.0f * PI_F) * 0.85f + next_noise() * 0.15f;
                    break;
                case 5: /* LRM lock double-beep */
                    freq = (t < 0.45f) ? 1320.0f : 1760.0f;
                    vc->phase += freq * dt;
                    s = (fmodf(vc->phase, 1.0f) < 0.5f) ? 0.5f : -0.5f;
                    env = (t > 0.42f && t < 0.52f) ? 0.0f : 0.7f;
                    break;
                case 6: /* Explosion boom */
                    freq = 90.0f - 65.0f * t;
                    vc->phase += freq * dt;
                    s = sinf(vc->phase * 2.0f * PI_F) * 0.55f + next_noise() * 0.65f;
                    break;
                case 7: /* Armor hit clang */
                    freq = 320.0f - 180.0f * t;
                    vc->phase += freq * dt;
                    s = sinf(vc->phase * 2.0f * PI_F) * 0.5f + next_noise() * 0.4f;
                    break;
                default: /* Reactor shutdown alarm */
                    freq = ((int)(vc->time * 8.0f) & 1) ? 880.0f : 620.0f;
                    vc->phase += freq * dt;
                    s = (fmodf(vc->phase, 1.0f) < 0.5f) ? 0.55f : -0.55f;
                    env = 0.7f;
                    break;
            }
            mix += s * env * vc->amp;
            vc->time += dt;
        }
        mix = clampf(mix, -0.95f, 0.95f);
        out[i] = (int16_t)(mix * 28000.0f);
    }
}

void audio_init(bool muted) {
    g_muted = muted;
    memset(g_voices, 0, sizeof(g_voices));
    if (muted) return;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return;

    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof(want));
    want.freq     = AUDIO_RATE;
    want.format   = AUDIO_S16SYS;
    want.channels = 1;
    want.samples  = 512;
    want.callback = audio_callback;

    g_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (g_dev != 0) {
        SDL_PauseAudioDevice(g_dev, 0);
    }
}

void audio_shutdown(void) {
    if (g_dev != 0) {
        SDL_CloseAudioDevice(g_dev);
        g_dev = 0;
    }
}

static void trigger_voice(int kind, float dur, float amp) {
    for (int i = 0; i < MAX_VOICES; i++) {
        if (!g_voices[i].active) {
            g_voices[i].active = true;
            g_voices[i].kind   = kind;
            g_voices[i].phase  = 0.0f;
            g_voices[i].time   = 0.0f;
            g_voices[i].dur    = dur;
            g_voices[i].amp    = amp;
            return;
        }
    }
}

void audio_play_mask(uint32_t sfx_mask) {
    if (g_muted || g_dev == 0 || sfx_mask == 0) return;
    SDL_LockAudioDevice(g_dev);
    if (sfx_mask & SFX_PLASMA)     trigger_voice(0, 0.28f, 0.35f);
    if (sfx_mask & SFX_LASER)   trigger_voice(1, 0.16f, 0.28f);
    if (sfx_mask & SFX_AC)      trigger_voice(2, 0.22f, 0.38f);
    if (sfx_mask & SFX_MISSILE) trigger_voice(3, 0.26f, 0.26f);
    if (sfx_mask & SFX_STEP)    trigger_voice(4, 0.14f, 0.22f);
    if (sfx_mask & SFX_LOCK)    trigger_voice(5, 0.24f, 0.24f);
    if (sfx_mask & SFX_BOOM)    trigger_voice(6, 0.65f, 0.55f);
    if (sfx_mask & SFX_HIT)     trigger_voice(7, 0.18f, 0.32f);
    if (sfx_mask & SFX_ALARM)   trigger_voice(8, 0.60f, 0.30f);
    SDL_UnlockAudioDevice(g_dev);
}

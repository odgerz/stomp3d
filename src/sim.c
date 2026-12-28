#include "stomp3d.h"

static void mission_tick(GameState *gs, float dt);
static void menu_screens_input(GameState *gs, const InputState *in);
#define TITLE_ITEMS 7
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>

const char *ZONE_NAMES[ZONE_COUNT] = {
    "HD", "CT", "LT", "RT", "LA", "RA", "LL", "RL"
};

const WeaponSpec WEAPON_SPECS[WPN_COUNT] = {
    [WPN_PLASMA] = {
        WPN_PLASMA, "PLASMA CANNON", "PLASMA-C",
        18.0f, 16.0f, 2.4f, 190.0f, 270.0f, 175.0f, 0, 1, false, false,
        {0.35f, 0.88f, 1.00f}
    },
    [WPN_BEAM_M] = {
        WPN_BEAM_M, "MED BEAM", "BEAM-M",
        10.0f, 7.0f, 1.3f, 120.0f, 175.0f, 0.0f, 0, 1, true, false,
        {0.20f, 1.00f, 0.35f}
    },
    [WPN_BEAM_L] = {
        WPN_BEAM_L, "HVY BEAM", "BEAM-L",
        16.0f, 13.0f, 2.0f, 180.0f, 250.0f, 0.0f, 0, 1, true, false,
        {1.00f, 0.25f, 0.22f}
    },
    [WPN_AUTOCAN] = {
        WPN_AUTOCAN, "AUTOCAN-5", "AUTOCAN-5",
        15.0f, 6.0f, 1.8f, 155.0f, 225.0f, 160.0f, 24, 1, false, false,
        {1.00f, 0.82f, 0.28f}
    },
    [WPN_RAIL] = {
        WPN_RAIL, "RAIL-20", "RAIL-20",
        24.0f, 4.0f, 3.0f, 220.0f, 310.0f, 260.0f, 16, 1, false, false,
        {0.82f, 0.92f, 1.00f}
    },
    [WPN_SEEKER] = {
        WPN_SEEKER, "SEEKER-15", "SEEKER-15",
        4.2f, 10.0f, 3.2f, 220.0f, 300.0f, 92.0f, 180, 5, false, true,
        {1.00f, 0.62f, 0.18f}
    },
    [WPN_SALVO] = {
        WPN_SALVO, "SALVO-6", "SALVO-6",
        4.8f, 7.5f, 2.1f, 95.0f, 145.0f, 118.0f, 96, 3, false, false,
        {1.00f, 0.40f, 0.15f}
    }
};

const ChassisSpec CHASSIS_SPECS[CHASSIS_COUNT] = {
    [CHASSIS_KESTREL] = {
        CHASSIS_KESTREL, "KESTREL-35", 35,
        32.0f, 1.65f, DEG2RAD(95.0f), 26.0f, 11.5f, 7.2f, 0.82f,
        /* HD  CT  LT  RT  LA  RA  LL  RL */
        { 14, 34, 24, 24, 18, 18, 24, 24 },
        {  9, 22, 16, 16, 12, 12, 16, 16 },
        { WPN_BEAM_M, WPN_BEAM_M, WPN_SALVO, WPN_BEAM_L },
        { 0.34f, 0.38f, 0.44f }, { 0.88f, 0.56f, 0.16f }
    },
    [CHASSIS_ORBITAL] = {
        CHASSIS_ORBITAL, "ORBITAL-50", 50,
        26.0f, 1.35f, DEG2RAD(88.0f), 23.0f, 13.0f, 8.2f, 0.94f,
        { 16, 46, 32, 32, 24, 24, 32, 32 },
        { 10, 30, 22, 22, 16, 16, 22, 22 },
        { WPN_BEAM_L, WPN_BEAM_M, WPN_SALVO, WPN_AUTOCAN },
        { 0.30f, 0.36f, 0.32f }, { 0.28f, 0.78f, 0.46f }
    },
    [CHASSIS_ANVIL] = {
        CHASSIS_ANVIL, "ANVIL-75", 75,
        22.5f, 1.15f, DEG2RAD(85.0f), 19.5f, 15.0f, 9.2f, 1.06f,
        { 18, 62, 44, 44, 34, 34, 42, 42 },
        { 12, 42, 30, 30, 22, 22, 30, 30 },
        { WPN_PLASMA, WPN_BEAM_M, WPN_SEEKER, WPN_SALVO },
        { 0.34f, 0.37f, 0.41f }, { 0.78f, 0.24f, 0.20f }
    },
    [CHASSIS_MONOLITH] = {
        CHASSIS_MONOLITH, "MONOLITH-100", 100,
        17.5f, 0.92f, DEG2RAD(75.0f), 15.0f, 17.5f, 10.6f, 1.22f,
        { 22, 82, 58, 58, 46, 46, 56, 56 },
        { 14, 54, 38, 38, 30, 30, 38, 38 },
        { WPN_RAIL, WPN_PLASMA, WPN_AUTOCAN, WPN_SEEKER },
        { 0.38f, 0.36f, 0.32f }, { 0.85f, 0.62f, 0.20f }
    },
    [CHASSIS_MANTIS] = {
        CHASSIS_MANTIS, "MANTIS-60", 60,
        28.0f, 1.55f, DEG2RAD(95.0f), 29.0f, 14.5f, 8.6f, 0.98f,
        { 17, 52, 38, 38, 28, 28, 36, 36 },
        { 11, 34, 24, 24, 18, 18, 24, 24 },
        { WPN_BEAM_L, WPN_PLASMA, WPN_BEAM_M, WPN_SALVO },
        { 0.24f, 0.34f, 0.30f }, { 0.18f, 0.86f, 0.72f }
    },
    [CHASSIS_SIEGE] = {
        CHASSIS_SIEGE, "SIEGE-110", 110,
        15.5f, 0.84f, DEG2RAD(72.0f), 13.5f, 19.0f, 11.2f, 1.28f,
        { 24, 94, 68, 68, 54, 54, 64, 64 },
        { 16, 62, 44, 44, 34, 34, 44, 44 },
        { WPN_RAIL, WPN_RAIL, WPN_SEEKER, WPN_PLASMA },
        { 0.26f, 0.28f, 0.34f }, { 0.86f, 0.18f, 0.22f }
    },
    [CHASSIS_ONYX] = {
        CHASSIS_ONYX, "ONYX-35", 35,
        33.5f, 1.78f, DEG2RAD(105.0f), 28.5f, 14.5f, 7.6f, 0.88f,
        { 16, 44, 32, 32, 24, 24, 32, 32 },
        { 10, 28, 20, 20, 16, 16, 20, 20 },
        { WPN_PLASMA, WPN_BEAM_L, WPN_SEEKER, WPN_SALVO },
        { 0.08f, 0.08f, 0.10f }, { 0.16f, 0.17f, 0.20f }
    }
};

const BiomePalette BIOME_PALETTES[BIOME_COUNT] = {
    [BIOME_DUSK_SNOW] = {
        "DUSK TUNDRA",
        /* Deep MW2 violet-blue zenith -> muted plum mid -> warm amber sunset horizon */
        {0.10f, 0.11f, 0.26f}, {0.32f, 0.24f, 0.38f}, {0.86f, 0.56f, 0.34f},
        {0.77f, 0.80f, 0.86f}, {0.73f, 0.76f, 0.83f}, {0.48f, 0.50f, 0.60f},
        {0.52f, 0.58f, 0.68f}, {0.72f, 0.58f, 0.50f},
        {0.45f, 0.38f, -0.80f}, {1.00f, 0.84f, 0.68f}, {0.26f, 0.24f, 0.30f},
        true
    },
    [BIOME_MARTIAN] = {
        "MARTIAN RED",
        {0.08f, 0.04f, 0.12f}, {0.34f, 0.13f, 0.16f}, {0.78f, 0.36f, 0.20f},
        {0.52f, 0.23f, 0.15f}, {0.49f, 0.21f, 0.14f}, {0.32f, 0.14f, 0.11f},
        {0.68f, 0.30f, 0.18f}, {0.52f, 0.24f, 0.18f},
        {0.50f, 0.42f, -0.75f}, {1.00f, 0.76f, 0.55f}, {0.24f, 0.14f, 0.13f},
        true
    },
    [BIOME_CANYON] = {
        "CANYON AMBER",
        {0.14f, 0.20f, 0.34f}, {0.48f, 0.40f, 0.36f}, {0.88f, 0.66f, 0.38f},
        {0.64f, 0.46f, 0.28f}, {0.55f, 0.39f, 0.24f}, {0.40f, 0.28f, 0.18f},
        {0.76f, 0.58f, 0.32f}, {0.66f, 0.50f, 0.34f},
        {0.60f, 0.55f, -0.58f}, {1.00f, 0.90f, 0.70f}, {0.26f, 0.22f, 0.18f},
        false
    },
    [BIOME_DESERT] = {
        "DESERT",
        {0.16f, 0.30f, 0.52f}, {0.52f, 0.56f, 0.58f}, {0.92f, 0.80f, 0.56f},
        {0.76f, 0.62f, 0.38f}, {0.70f, 0.56f, 0.34f}, {0.52f, 0.40f, 0.24f},
        {0.84f, 0.70f, 0.44f}, {0.80f, 0.68f, 0.48f},
        {0.35f, 0.80f, -0.48f}, {1.00f, 0.94f, 0.80f}, {0.30f, 0.26f, 0.20f},
        false
    },
    [BIOME_ASH] = {
        "ASH",
        {0.16f, 0.15f, 0.16f}, {0.30f, 0.27f, 0.26f}, {0.52f, 0.42f, 0.36f},
        {0.26f, 0.24f, 0.23f}, {0.22f, 0.20f, 0.19f}, {0.18f, 0.16f, 0.16f},
        {0.40f, 0.34f, 0.30f}, {0.34f, 0.30f, 0.28f},
        {0.30f, 0.50f, -0.80f}, {0.80f, 0.72f, 0.66f}, {0.20f, 0.19f, 0.19f},
        false
    },
    [BIOME_CITY] = {
        "MIRRORED CITY",
        {0.04f, 0.05f, 0.12f}, {0.12f, 0.12f, 0.22f}, {0.36f, 0.26f, 0.30f},
        {0.24f, 0.25f, 0.28f}, {0.20f, 0.21f, 0.24f}, {0.16f, 0.16f, 0.20f},
        {0.30f, 0.46f, 0.56f}, {0.16f, 0.16f, 0.22f},
        {0.40f, 0.62f, -0.66f}, {0.92f, 0.86f, 0.80f}, {0.22f, 0.22f, 0.26f},
        true
    },
    [BIOME_NIGHT] = {
        "NIGHT OPS",
        {0.02f, 0.03f, 0.08f}, {0.05f, 0.08f, 0.16f}, {0.10f, 0.18f, 0.28f},
        {0.11f, 0.14f, 0.20f}, {0.08f, 0.11f, 0.16f}, {0.16f, 0.22f, 0.30f},
        {0.14f, 0.68f, 0.80f}, {0.07f, 0.11f, 0.18f},
        {-0.40f, 0.65f, -0.64f}, {0.62f, 0.78f, 0.95f}, {0.16f, 0.20f, 0.26f},
        true
    }
};

/* ---------- Math Helpers ---------- */

float clampf(float v, float lo, float hi) {
    if (!isfinite(v)) {
        if (isnan(v)) v = 0.0f;
        else return (v < 0.0f) ? lo : hi;
    }
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

float wrap_angle(float a) {
    if (!isfinite(a)) return 0.0f;
    const float two_pi = 2.0f * PI_F;
    a = fmodf(a + PI_F, two_pi);
    if (a < 0.0f) a += two_pi;
    return a - PI_F;
}

Vec3 vec3_add(Vec3 a, Vec3 b) { return (Vec3){a.x + b.x, a.y + b.y, a.z + b.z}; }
Vec3 vec3_sub(Vec3 a, Vec3 b) { return (Vec3){a.x - b.x, a.y - b.y, a.z - b.z}; }
Vec3 vec3_scale(Vec3 a, float s) { return (Vec3){a.x * s, a.y * s, a.z * s}; }
float vec3_dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

Vec3 vec3_cross(Vec3 a, Vec3 b) {
    return (Vec3){
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

float vec3_len(Vec3 a) { return sqrtf(a.x * a.x + a.y * a.y + a.z * a.z); }

Vec3 vec3_norm(Vec3 a) {
    float l = vec3_len(a);
    if (l < 1e-6f) return (Vec3){0.0f, 0.0f, -1.0f};
    return vec3_scale(a, 1.0f / l);
}

Mat4 mat4_identity(void) {
    Mat4 r;
    memset(&r, 0, sizeof(r));
    r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1.0f;
    return r;
}

Mat4 mat4_mul(Mat4 a, Mat4 b) {
    Mat4 r;
    for (int col = 0; col < 4; col++) {
        for (int row = 0; row < 4; row++) {
            float sum = 0.0f;
            for (int k = 0; k < 4; k++) {
                sum += a.m[k * 4 + row] * b.m[col * 4 + k];
            }
            r.m[col * 4 + row] = sum;
        }
    }
    return r;
}

Mat4 mat4_perspective(float fov_deg, float aspect, float znear, float zfar) {
    Mat4 r;
    memset(&r, 0, sizeof(r));
    float f = 1.0f / tanf(DEG2RAD(fov_deg) * 0.5f);
    r.m[0]  = f / (aspect > 0.01f ? aspect : 1.0f);
    r.m[5]  = f;
    r.m[10] = (zfar + znear) / (znear - zfar);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * zfar * znear) / (znear - zfar);
    return r;
}

Mat4 mat4_lookat(Vec3 eye, Vec3 center, Vec3 up) {
    Vec3 f = vec3_norm(vec3_sub(center, eye));
    Vec3 s = vec3_norm(vec3_cross(f, up));
    Vec3 u = vec3_cross(s, f);
    Mat4 r = mat4_identity();
    r.m[0] = s.x;  r.m[4] = s.y;  r.m[8]  = s.z;
    r.m[1] = u.x;  r.m[5] = u.y;  r.m[9]  = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -vec3_dot(s, eye);
    r.m[13] = -vec3_dot(u, eye);
    r.m[14] =  vec3_dot(f, eye);
    return r;
}

bool mat4_project(Vec3 world, Mat4 view, Mat4 proj, int vp_w, int vp_h, float *sx, float *sy, float *sz) {
    Mat4 vp = mat4_mul(proj, view);
    float x = vp.m[0]*world.x + vp.m[4]*world.y + vp.m[8]*world.z  + vp.m[12];
    float y = vp.m[1]*world.x + vp.m[5]*world.y + vp.m[9]*world.z  + vp.m[13];
    float z = vp.m[2]*world.x + vp.m[6]*world.y + vp.m[10]*world.z + vp.m[14];
    float w = vp.m[3]*world.x + vp.m[7]*world.y + vp.m[11]*world.z + vp.m[15];
    if (w <= 0.05f) return false;
    float ndc_x = x / w;
    float ndc_y = y / w;
    float ndc_z = z / w;
    if (sx) *sx = (ndc_x * 0.5f + 0.5f) * (float)vp_w;
    if (sy) *sy = (1.0f - (ndc_y * 0.5f + 0.5f)) * (float)vp_h; /* top-down HUD coords */
    if (sz) *sz = ndc_z;
    return (ndc_z >= -1.0f && ndc_z <= 1.0f);
}

/* ---------- Terrain Heightfield ---------- */

float sim_terrain_height(float x, float z, BiomeId biome) {
    if (biome == BIOME_CITY) return 0.0f;
    float r = sqrtf(x * x + z * z);
    float bowl = clampf((r - 55.0f) / 140.0f, 0.0f, 1.0f);
    float h = 0.0f;

    /* Rolling tactical hills + dramatic outer rim ridges */
    float n1 = sinf(x * 0.022f) * cosf(z * 0.020f);
    float n2 = sinf(x * 0.048f + z * 0.036f) * 0.45f;
    float n3 = cosf(x * 0.011f - z * 0.015f) * 1.15f;

    if (biome == BIOME_CANYON) {
        h = (n1 * 5.5f + n2 * 3.5f + n3 * 4.0f) * (0.28f + 0.95f * bowl);
        /* Stepped sandstone mesas near perimeter */
        if (h > 4.0f) h = 4.0f + floorf((h - 4.0f) * 0.45f) * 2.6f;
    } else if (biome == BIOME_MARTIAN) {
        h = (n1 * 4.8f + n2 * 2.4f + n3 * 4.5f) * (0.24f + 0.92f * bowl);
    } else if (biome == BIOME_NIGHT) {
        h = (n1 * 3.6f + n2 * 2.0f + n3 * 3.2f) * (0.22f + 0.80f * bowl);
    } else {
        /* DUSK TUNDRA: broad snowy flats with crisp angular ridges */
        h = (n1 * 4.2f + n2 * 2.2f + n3 * 3.8f) * (0.20f + 0.95f * bowl);
    }

    /* Outer boundary rim */
    if (r > 195.0f) {
        float rim = (r - 195.0f) * 0.28f;
        h += rim * (1.0f + 0.35f * sinf(atan2f(z, x) * 7.0f));
    }
    return h;
}

Vec3 sim_terrain_normal(float x, float z, BiomeId biome) {
    const float e = 1.5f;
    float hL = sim_terrain_height(x - e, z, biome);
    float hR = sim_terrain_height(x + e, z, biome);
    float hD = sim_terrain_height(x, z - e, biome);
    float hU = sim_terrain_height(x, z + e, biome);
    return vec3_norm((Vec3){hL - hR, 2.0f * e, hD - hU});
}

/* ---------- Deterministic PRNG for FX & AI ---------- */

static uint32_t g_rng = 0x5703D123u;

static float rng_float(void) {
    g_rng ^= g_rng << 13;
    g_rng ^= g_rng >> 17;
    g_rng ^= g_rng << 5;
    return (float)(g_rng & 0x00FFFFFFu) / 16777216.0f;
}

/* ---------- Mech Helpers ---------- */

static Vec3 mech_forward_xz(float yaw) {
    return (Vec3){sinf(yaw), 0.0f, -cosf(yaw)};
}

static Vec3 mech_aim_dir(const Mech *m) {
    float wy = m->leg_yaw + m->torso_yaw;
    float cp = cosf(m->pitch);
    return (Vec3){sinf(wy) * cp, sinf(m->pitch), -cosf(wy) * cp};
}

static void init_mech(Mech *m, int id, int team, bool is_player, bool is_remote,
                      const char *callsign, ChassisId cid, Vec3 pos, float yaw, BiomeId biome) {
    memset(m, 0, sizeof(*m));
    const ChassisSpec *cs = &CHASSIS_SPECS[cid];
    m->active    = true;
    m->alive     = true;
    m->id        = id;
    m->team      = team;
    m->is_player = is_player;
    m->is_remote = is_remote;
    snprintf(m->callsign, sizeof(m->callsign), "%s", callsign);
    m->chassis   = cid;
    m->pos       = pos;
    m->pos.y     = sim_terrain_height(pos.x, pos.z, biome);
    m->leg_yaw   = yaw;
    m->grounded  = true;
    m->jump_fuel = 1.0f;
    m->max_heat  = 100.0f;
    m->target_id = -1;
    m->ai_strafe_dir = (id % 2 == 0) ? 1.0f : -1.0f;

    for (int z = 0; z < ZONE_COUNT; z++) {
        m->armor[z]        = cs->armor[z];
        m->armor_max[z]    = cs->armor[z];
        m->internal[z]     = cs->internal[z];
        m->internal_max[z] = cs->internal[z];
    }
    for (int w = 0; w < MAX_WEAPONS; w++) {
        WeaponType wt = cs->weapons[w];
        m->weapons[w].type      = wt;
        m->weapons[w].cooldown  = 0.0f;
        m->weapons[w].ammo      = WEAPON_SPECS[wt].ammo_max;
        m->weapons[w].ammo_max  = WEAPON_SPECS[wt].ammo_max;
        m->weapons[w].destroyed = false;
    }
}

static void populate_props(GameState *gs) {
    gs->prop_count = 0;
    const float coords[][4] = {
        /* x, z, type, scale */
        { -78.0f, -95.0f, 0, 1.2f },
        {  88.0f, -82.0f, 1, 1.1f },
        { -95.0f,  68.0f, 2, 1.5f },
        { 102.0f,  74.0f, 0, 1.0f },
        {  12.0f,-145.0f, 1, 1.3f },
        { -18.0f, 138.0f, 3, 1.2f },
        {-142.0f, -16.0f, 2, 1.7f },
        { 148.0f,  12.0f, 2, 1.6f },
        { -52.0f, -44.0f, 3, 0.9f },
        {  58.0f,  48.0f, 1, 0.95f},
        {-128.0f,-118.0f, 2, 2.0f },
        { 130.0f,-125.0f, 2, 1.8f },
        {-124.0f, 128.0f, 2, 1.9f },
        { 126.0f, 124.0f, 2, 2.1f },
    };
    int n = (int)(sizeof(coords) / sizeof(coords[0]));
    for (int i = 0; i < n && gs->prop_count < MAX_PROPS; i++) {
        WorldProp *p = &gs->props[gs->prop_count++];
        p->pos.x = coords[i][0];
        p->pos.z = coords[i][1];
        p->pos.y = sim_terrain_height(p->pos.x, p->pos.z, gs->biome);
        p->type  = (int)coords[i][2];
        p->scale = coords[i][3];
        p->yaw   = (float)i * 0.72f;
    }
}

/* ---------- Wave Survival Unlockables (~/.config/stomp3d/unlocks.cfg) ---------- */

bool sim_chassis_unlocked(const GameState *gs, ChassisId cid) {
    if ((int)cid < 0 || cid >= CHASSIS_COUNT) return false;
    if (gs && gs->dev_mode) return true;
    uint32_t fl = gs ? gs->unlock_flags : 0u;
    switch (cid) {
        case CHASSIS_MANTIS: return (fl & UNLOCK_MANTIS) != 0;
        case CHASSIS_SIEGE:  return (fl & UNLOCK_SIEGE)  != 0;
        case CHASSIS_ONYX:   return (fl & UNLOCK_ONYX)   != 0;
        default:             return true;
    }
}

uint32_t sim_unlocks_for_wave(int wave_cleared) {
    uint32_t fl = 0u;
    if (wave_cleared >= 2) fl |= UNLOCK_STEALTH;
    if (wave_cleared >= 3) fl |= UNLOCK_MANTIS;
    if (wave_cleared >= 5) fl |= UNLOCK_SIEGE;
    if (wave_cleared >= 7) fl |= UNLOCK_ONYX;
    return fl;
}

static char g_profile_override[512];

void sim_set_profile_override(const char *path) {
    snprintf(g_profile_override, sizeof(g_profile_override), "%s", path ? path : "");
}

static bool get_unlock_path(char *out, size_t sz, bool create_dirs) {
    if (g_profile_override[0]) {
        int n = snprintf(out, sz, "%s", g_profile_override);
        return (n > 0 && (size_t)n < sz);
    }
    const char *home = getenv("HOME");
    if (!home || !*home) return false;
    if (create_dirs) {
        char d1[384], d2[448];
        snprintf(d1, sizeof(d1), "%s/.config", home);
        mkdir(d1, 0755);
        snprintf(d2, sizeof(d2), "%s/.config/stomp3d", home);
        mkdir(d2, 0755);
    }
    int n = snprintf(out, sz, "%s/.config/stomp3d/unlocks.cfg", home);
    return (n > 0 && (size_t)n < sz);
}

void sim_load_unlocks(GameState *gs) {
    if (!gs) return;
    char path[512];
    if (!get_unlock_path(path, sizeof(path), false)) return;
    FILE *f = fopen(path, "r");
    if (!f) return;
    char line[128];
    int best = 0;
    unsigned fl = 0;
    while (fgets(line, sizeof(line), f)) {
        int v = 0;
        unsigned u = 0;
        unsigned long long cm = 0;
        if (sscanf(line, "best_wave=%d", &v) == 1 && v > best) best = v;
        if (sscanf(line, "unlock_flags=%u", &u) == 1) fl |= (u & UNLOCK_ALL);
        if (sscanf(line, "credits=%d", &v) == 1 && v >= 0 && v <= 100000000) gs->credits = v;
        if (sscanf(line, "completed=%llx", &cm) == 1) gs->completed_mask |= (uint64_t)cm;
    }
    fclose(f);
    if (best > gs->best_wave_cleared) gs->best_wave_cleared = best;
    gs->unlock_flags |= (fl | sim_unlocks_for_wave(gs->best_wave_cleared));
}

void sim_save_unlocks(const GameState *gs) {
    sim_save_profile(gs);
}

void sim_save_profile(const GameState *gs) {
    if (!gs || gs->dev_mode) return; /* Strictly never write when --dev is active */
    char path[512];
    if (!get_unlock_path(path, sizeof(path), true)) return;
    /* O_NOFOLLOW: never write the profile through a symlink. */
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW, 0600);
    if (fd < 0) return;
    FILE *f = fdopen(fd, "w");
    if (!f) { close(fd); return; }
    fprintf(f, "best_wave=%d\n", gs->best_wave_cleared);
    fprintf(f, "unlock_flags=%u\n", (unsigned)(gs->unlock_flags & UNLOCK_ALL));
    fprintf(f, "credits=%d\n", gs->credits);
    fprintf(f, "completed=%llx\n", (unsigned long long)gs->completed_mask);
    fclose(f);
}

int sim_shop_cost(int item) {
    static const int costs[SHOP_ITEMS] = { 800, 1500, 3000, 4500 };
    return (item >= 0 && item < SHOP_ITEMS) ? costs[item] : 0;
}

uint32_t sim_shop_flag(int item) {
    static const uint32_t flags[SHOP_ITEMS] = { UNLOCK_STEALTH, UNLOCK_MANTIS, UNLOCK_SIEGE, UNLOCK_ONYX };
    return (item >= 0 && item < SHOP_ITEMS) ? flags[item] : 0u;
}

const char *sim_shop_name(int item) {
    static const char *names[SHOP_ITEMS] = { "STEALTH BLACK PAINT", "MANTIS-60", "SIEGE-110", "ONYX-35" };
    return (item >= 0 && item < SHOP_ITEMS) ? names[item] : "";
}

bool sim_buy_unlock(GameState *gs, int item) {
    if (!gs || item < 0 || item >= SHOP_ITEMS) return false;
    uint32_t fl = sim_shop_flag(item);
    if (gs->unlock_flags & fl) {
        snprintf(gs->hud_msg, sizeof(gs->hud_msg), "%s ALREADY UNLOCKED", sim_shop_name(item));
        gs->hud_msg_timer = 2.5f;
        return false;
    }
    int cost = sim_shop_cost(item);
    if (gs->credits < cost) {
        snprintf(gs->hud_msg, sizeof(gs->hud_msg), "NEED %d CR FOR %s", cost, sim_shop_name(item));
        gs->hud_msg_timer = 2.5f;
        return false;
    }
    gs->credits -= cost;
    gs->unlock_flags |= fl;
    snprintf(gs->hud_msg, sizeof(gs->hud_msg), "[ PURCHASED: %s ]", sim_shop_name(item));
    gs->hud_msg_timer = 3.0f;
    sim_save_profile(gs);
    return true;
}

void sim_apply_wave_clear_unlocks(GameState *gs, int wave_cleared, bool allow_save) {
    if (!gs || wave_cleared < 1) return;
    uint32_t prev = gs->unlock_flags;
    bool improved = false;
    if (wave_cleared > gs->best_wave_cleared) {
        gs->best_wave_cleared = wave_cleared;
        improved = true;
    }
    uint32_t earned = sim_unlocks_for_wave(wave_cleared);
    uint32_t newly  = earned & ~prev;
    gs->unlock_flags |= earned;

    if (newly & UNLOCK_ONYX) {
        snprintf(gs->hud_msg, sizeof(gs->hud_msg), "[ UNLOCKED: ONYX-35 STEALTH! ]");
        gs->hud_msg_timer = 4.5f;
    } else if (newly & UNLOCK_SIEGE) {
        snprintf(gs->hud_msg, sizeof(gs->hud_msg), "[ UNLOCKED: SIEGE-110 CHASSIS! ]");
        gs->hud_msg_timer = 4.5f;
    } else if (newly & UNLOCK_MANTIS) {
        snprintf(gs->hud_msg, sizeof(gs->hud_msg), "[ UNLOCKED: MANTIS-60 CHASSIS! ]");
        gs->hud_msg_timer = 4.5f;
    } else if (newly & UNLOCK_STEALTH) {
        snprintf(gs->hud_msg, sizeof(gs->hud_msg), "[ UNLOCKED: STEALTH BLACK PAINT! ]");
        gs->hud_msg_timer = 4.5f;
    }

    if (allow_save && !gs->dev_mode && (improved || newly != 0u)) {
        sim_save_unlocks(gs);
    }
}

static void spawn_wave(GameState *gs, int wave) {
    /* Keep player mech at index 0 */
    gs->mech_count = 1;
    int enemies = 1 + wave;
    if (enemies > 4) enemies = 4;
    for (int i = 0; i < enemies && gs->mech_count < MAX_MECHS; i++) {
        float ang = -0.55f + (float)i * 0.42f + (float)wave * 0.35f;
        float dist = 95.0f + (float)i * 22.0f;
        Vec3 pos = { sinf(ang) * dist, 0.0f, -cosf(ang) * dist };
        ChassisId cid = (ChassisId)((wave + i) % (wave >= 3 ? CHASSIS_COUNT : 4));
        char name[24];
        snprintf(name, sizeof(name), "ENEMY %d", i + 1);
        int idx = gs->mech_count++;
        init_mech(&gs->mechs[idx], idx, 1, false, false, name, cid, pos, ang + PI_F, gs->biome);
    }
    gs->mechs[0].target_id = (gs->mech_count > 1) ? 1 : -1;
}

void sim_init(GameState *gs, GameMode mode, BiomeId biome, ChassisId player_chassis) {
    memset(gs, 0, sizeof(*gs));
    gs->mode           = mode;
    gs->biome          = biome;
    gs->cam_mode       = CAM_COCKPIT;
    gs->player_chassis = player_chassis;
    gs->cam_view       = mat4_identity();
    gs->cam_proj       = mat4_perspective(62.0f, 16.0f / 9.0f, 0.6f, 650.0f);
    populate_props(gs);
    if (mode != MODE_TITLE) {
        sim_start_mode(gs, mode);
    }
}

void sim_start_mode(GameState *gs, GameMode mode) {
    gs->mode             = mode;
    gs->paused           = false;
    gs->game_over        = false;
    gs->victory          = false;
    gs->win_banner_timer = 0.0f;
    gs->sim_time         = 0.0f;
    gs->wave_num         = 1;
    gs->score            = 0;
    gs->kills            = 0;
    gs->shake_timer      = 0.0f;
    gs->hud_msg[0]       = '\0';
    gs->hud_msg_timer    = 0.0f;
    gs->sfx_mask         = 0;
    memset(gs->mechs, 0, sizeof(gs->mechs));
    memset(gs->projs, 0, sizeof(gs->projs));
    memset(gs->beams, 0, sizeof(gs->beams));
    memset(gs->debris, 0, sizeof(gs->debris));
    memset(&gs->remote_in, 0, sizeof(gs->remote_in));
    gs->has_remote_in = false;
    populate_props(gs);

    city_set_active(false);
    if (mode == MODE_TITLE || mode == MODE_MISSION_SELECT || mode == MODE_BRIEFING || mode == MODE_DEBRIEF) {
        gs->mech_count = 0;
        return;
    }
    if (mode == MODE_CTF) {
        gs->prop_count = 0;
        ctf_start(gs, gs->net_role != NET_NONE, gs->net_role == NET_JOIN);
        return;
    }

    bool p1_is_human = (mode != MODE_DEMO);
    init_mech(&gs->mechs[0], 0, 0, p1_is_human, false, "ALPHA-1",
              gs->player_chassis, (Vec3){0.0f, 0.0f, 55.0f}, 0.0f, gs->biome);
    if (gs->dev_mode && p1_is_human) {
        for (int z = 0; z < ZONE_COUNT; z++) {
            gs->mechs[0].armor[z]        *= 2.0f;
            gs->mechs[0].armor_max[z]    *= 2.0f;
            gs->mechs[0].internal[z]     *= 2.0f;
            gs->mechs[0].internal_max[z] *= 2.0f;
        }
    }
    gs->mech_count = 1;

    if (mode == MODE_DUEL || mode == MODE_DEMO) {
        init_mech(&gs->mechs[1], 1, 1, false, false, "SHADOW-1",
                  CHASSIS_ANVIL, (Vec3){10.0f, 0.0f, -55.0f}, PI_F, gs->biome);
        gs->mech_count = 2;
        gs->mechs[0].target_id = 1;
        gs->mechs[1].target_id = 0;
    } else if (mode == MODE_LAN_DUEL) {
        init_mech(&gs->mechs[1], 1, 1, false, true, "REMOTE-2",
                  CHASSIS_ANVIL, (Vec3){0.0f, 0.0f, -55.0f}, PI_F, gs->biome);
        gs->mech_count = 2;
        gs->mechs[0].target_id = 1;
        gs->mechs[1].target_id = 0;
    } else if (mode == MODE_WAVE) {
        spawn_wave(gs, 1);
    } else if (mode == MODE_SKIRMISH) {
        /* 2v3 Lance Skirmish */
        init_mech(&gs->mechs[1], 1, 0, false, false, "BRAVO-2",
                  CHASSIS_ORBITAL, (Vec3){-28.0f, 0.0f, 62.0f}, 0.0f, gs->biome);
        init_mech(&gs->mechs[2], 2, 1, false, false, "ENEMY 1",
                  CHASSIS_ANVIL, (Vec3){-14.0f, 0.0f, -68.0f}, PI_F, gs->biome);
        init_mech(&gs->mechs[3], 3, 1, false, false, "ENEMY 2",
                  CHASSIS_KESTREL, (Vec3){34.0f, 0.0f, -56.0f}, PI_F, gs->biome);
        init_mech(&gs->mechs[4], 4, 1, false, false, "ENEMY 3",
                  CHASSIS_MONOLITH, (Vec3){8.0f, 0.0f, -104.0f}, PI_F, gs->biome);
        gs->mech_count = 5;
        gs->mechs[0].target_id = 2;
    }
}

/* ---------- Damage & 8-Zone Paper Doll ---------- */

float sim_mech_armor_pct(const Mech *m) {
    float cur = 0.0f, mx = 0.0f;
    for (int z = 0; z < ZONE_COUNT; z++) {
        cur += m->armor[z];
        mx  += m->armor_max[z];
    }
    return mx > 0.0f ? (cur / mx) : 0.0f;
}

float sim_mech_internal_pct(const Mech *m) {
    float cur = 0.0f, mx = 0.0f;
    for (int z = 0; z < ZONE_COUNT; z++) {
        cur += m->internal[z];
        mx  += m->internal_max[z];
    }
    return mx > 0.0f ? (cur / mx) : 0.0f;
}

HitZone sim_compute_hit_zone(const Mech *target, Vec3 incoming_dir, float hit_y_norm) {
    if (hit_y_norm > 0.86f) return ZONE_HD;
    /* Transform incoming direction into target's torso local XZ */
    float wy = target->leg_yaw + target->torso_yaw;
    Vec3 fwd = mech_forward_xz(wy);
    Vec3 right = (Vec3){-fwd.z, 0.0f, fwd.x};
    /* Vector from target toward shooter = -incoming_dir */
    Vec3 to_shooter = vec3_norm((Vec3){-incoming_dir.x, 0.0f, -incoming_dir.z});
    float side = vec3_dot(to_shooter, right);

    if (hit_y_norm < 0.40f) {
        return (side < 0.0f) ? ZONE_LL : ZONE_RL;
    }
    if (side < -0.58f) return ZONE_LA;
    if (side >  0.58f) return ZONE_RA;
    if (side < -0.22f) return ZONE_LT;
    if (side >  0.22f) return ZONE_RT;
    return ZONE_CT;
}

static void spawn_debris_burst(GameState *gs, Vec3 center, const float col[3], int count) {
    int spawned = 0;
    for (int i = 0; i < MAX_DEBRIS && spawned < count; i++) {
        if (gs->debris[i].active) continue;
        Debris *d = &gs->debris[i];
        d->active   = true;
        d->pos      = vec3_add(center, (Vec3){(rng_float()-0.5f)*4.0f, rng_float()*5.0f, (rng_float()-0.5f)*4.0f});
        float ang   = rng_float() * 2.0f * PI_F;
        float spd   = 10.0f + rng_float() * 26.0f;
        d->vel      = (Vec3){cosf(ang)*spd, 10.0f + rng_float()*22.0f, sinf(ang)*spd};
        d->rot      = (Vec3){rng_float()*6.28f, rng_float()*6.28f, rng_float()*6.28f};
        d->rot_vel  = (Vec3){(rng_float()-0.5f)*8.0f, (rng_float()-0.5f)*8.0f, (rng_float()-0.5f)*8.0f};
        d->size     = 0.6f + rng_float() * 1.5f;
        float tint  = 0.7f + rng_float() * 0.4f;
        d->color[0] = clampf(col[0] * tint, 0.0f, 1.0f);
        d->color[1] = clampf(col[1] * tint, 0.0f, 1.0f);
        d->color[2] = clampf(col[2] * tint, 0.0f, 1.0f);
        d->max_life = 2.0f + rng_float() * 2.2f;
        d->life     = d->max_life;
        spawned++;
    }
}

static HitZone inward_transfer_zone(HitZone z) {
    switch (z) {
        case ZONE_LA: return ZONE_LT;
        case ZONE_RA: return ZONE_RT;
        case ZONE_LL: return ZONE_LT;
        case ZONE_RL: return ZONE_RT;
        case ZONE_LT: return ZONE_CT;
        case ZONE_RT: return ZONE_CT;
        default:      return ZONE_CT;
    }
}

void sim_apply_damage(GameState *gs, Mech *target, Mech *attacker, HitZone zone, float dmg) {
    if (!target || !target->alive || dmg <= 0.0f) return;
    if (target->is_player && gs->dev_mode && gs->dev_invuln) return;
    target->hit_flash = 0.22f;
    if (target->id == 0) {
        gs->shake_timer = 0.18f;
        gs->shake_mag   = clampf(dmg * 0.015f, 0.08f, 0.45f);
        gs->sfx_mask   |= SFX_HIT;
    }

    float rem = dmg;
    HitZone cur = zone;
    for (int hops = 0; hops < 3 && rem > 0.0f; hops++) {
        if (target->armor[cur] > 0.0f) {
            float absorb = (rem < target->armor[cur]) ? rem : target->armor[cur];
            target->armor[cur] -= absorb;
            rem -= absorb;
        }
        if (rem > 0.0f && target->internal[cur] > 0.0f) {
            float absorb = (rem < target->internal[cur]) ? rem : target->internal[cur];
            target->internal[cur] -= absorb;
            rem -= absorb;
        }
        /* Destroy weapons on blown side torso / arm (never revive a destroyed weapon) */
        if (target->internal[cur] <= 0.0f) {
            if (cur == ZONE_LA) target->weapons[0].destroyed = true;
            if (cur == ZONE_RA) target->weapons[1].destroyed = true;
            if (cur == ZONE_LT) {
                target->weapons[0].destroyed = true;
                target->weapons[2].destroyed = true;
            }
            if (cur == ZONE_RT) {
                target->weapons[1].destroyed = true;
                target->weapons[3].destroyed = true;
            }
        }
        if (cur == ZONE_CT || cur == ZONE_HD) break;
        if (rem > 0.0f) cur = inward_transfer_zone(cur);
    }

    if (target->internal[ZONE_CT] <= 0.0f || target->internal[ZONE_HD] <= 0.0f) {
        target->alive = false;
        if (gs->mode == MODE_CTF) ctf_on_mech_destroyed(gs, target->id);
        gs->sfx_mask |= SFX_BOOM;
        const ChassisSpec *cs = &CHASSIS_SPECS[target->chassis];
        spawn_debris_burst(gs, vec3_add(target->pos, (Vec3){0.0f, cs->height * 0.5f, 0.0f}), cs->primary_col, 28);
        const float fire_col[3] = {1.0f, 0.48f, 0.14f};
        spawn_debris_burst(gs, vec3_add(target->pos, (Vec3){0.0f, cs->height * 0.6f, 0.0f}), fire_col, 12);
        if (attacker && attacker->id == 0) {
            gs->kills++;
            gs->score += cs->tonnage * 15;
            attacker->kills++;
            snprintf(gs->hud_msg, sizeof(gs->hud_msg), "TARGET DESTROYED: %s", target->callsign);
            gs->hud_msg_timer = 2.8f;
        }
    }
}

/* ---------- Weapons & Projectiles ---------- */

static void add_beam(GameState *gs, Vec3 start, Vec3 end, const float col[3], float width) {
    for (int i = 0; i < MAX_BEAMS; i++) {
        if (!gs->beams[i].active) {
            gs->beams[i].active   = true;
            gs->beams[i].start    = start;
            gs->beams[i].end      = end;
            gs->beams[i].color[0] = col[0];
            gs->beams[i].color[1] = col[1];
            gs->beams[i].color[2] = col[2];
            gs->beams[i].max_life = 0.24f;
            gs->beams[i].life     = 0.24f;
            gs->beams[i].width    = width;
            return;
        }
    }
}

static void add_proj(GameState *gs, int owner_id, int team, WeaponType wt,
                     Vec3 pos, Vec3 vel, int target_id, float dmg, const float col[3]) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        if (!gs->projs[i].active) {
            Projectile *p = &gs->projs[i];
            p->active    = true;
            p->owner_id  = owner_id;
            p->team      = team;
            p->type      = wt;
            p->pos       = pos;
            p->prev_pos  = pos;
            p->vel       = vel;
            p->target_id = target_id;
            p->life      = 4.2f;
            p->damage    = dmg;
            p->color[0]  = col[0];
            p->color[1]  = col[1];
            p->color[2]  = col[2];
            return;
        }
    }
}

bool sim_fire_weapon(GameState *gs, Mech *m, int slot_idx) {
    if (!m || !m->alive || m->shutdown) return false;
    if (slot_idx < 0 || slot_idx >= MAX_WEAPONS) return false;
    WeaponSlot *ws = &m->weapons[slot_idx];
    if (ws->destroyed || ws->cooldown > 0.0f) return false;
    const WeaponSpec *spec = &WEAPON_SPECS[ws->type];
    bool inf_ammo = (m->is_player && gs->dev_mode);
    if (!inf_ammo && ws->ammo_max > 0 && ws->ammo <= 0) return false;

    ws->cooldown = spec->cooldown;
    if (!inf_ammo && ws->ammo_max > 0) {
        ws->ammo -= spec->salvo;
        if (ws->ammo < 0) ws->ammo = 0;
    }
    m->heat += spec->heat;
    if (m->heat > 125.0f) m->heat = 125.0f;

    /* Muzzle world position */
    const ChassisSpec *cs = &CHASSIS_SPECS[m->chassis];
    float wy = m->leg_yaw + m->torso_yaw;
    Vec3 fwd = mech_aim_dir(m);
    Vec3 right = (Vec3){cosf(wy), 0.0f, sinf(wy)};
    float side_off = (slot_idx % 2 == 0) ? -2.2f * cs->scale : 2.2f * cs->scale;
    float y_off    = (slot_idx >= 2) ? cs->height * 0.96f : cs->height * 0.72f;
    Vec3 muzzle = vec3_add(m->pos, (Vec3){
        right.x * side_off + fwd.x * 2.4f,
        y_off,
        right.z * side_off + fwd.z * 2.4f
    });

    if (m->id == 0) {
        if (spec->type == WPN_PLASMA) gs->sfx_mask |= SFX_PLASMA;
        else if (spec->is_beam)       gs->sfx_mask |= SFX_LASER;
        else if (spec->type == WPN_SEEKER || spec->type == WPN_SALVO) gs->sfx_mask |= SFX_MISSILE;
        else                          gs->sfx_mask |= SFX_AC;
    }

    if (spec->is_beam) {
        /* Instant hitscan ray against enemy mechs */
        float best_t = spec->range_max;
        int hit_id = -1;
        float hit_y_norm = 0.55f;
        for (int i = 0; i < gs->mech_count; i++) {
            Mech *t = &gs->mechs[i];
            if (!t->active || !t->alive || t->team == m->team) continue;
            const ChassisSpec *tcs = &CHASSIS_SPECS[t->chassis];
            Vec3 center = vec3_add(t->pos, (Vec3){0.0f, tcs->height * 0.55f, 0.0f});
            Vec3 oc = vec3_sub(center, muzzle);
            float proj = vec3_dot(oc, fwd);
            if (proj < 0.0f || proj > best_t) continue;
            Vec3 closest = vec3_add(muzzle, vec3_scale(fwd, proj));
            Vec3 diff = vec3_sub(closest, center);
            float rad = 3.2f * tcs->scale;
            if (fabsf(diff.x) < rad && fabsf(diff.z) < rad && fabsf(diff.y) < tcs->height * 0.58f) {
                best_t = proj;
                hit_id = i;
                hit_y_norm = clampf((closest.y - t->pos.y) / tcs->height, 0.0f, 1.0f);
            }
        }
        if (city_active()) {
            Vec3 far_end = vec3_add(muzzle, vec3_scale(fwd, best_t));
            float tb = 0.0f;
            if (city_segment_hit(muzzle, far_end, &tb)) {
                best_t *= tb;
                hit_id = -1;
            }
        }
        Vec3 end = vec3_add(muzzle, vec3_scale(fwd, best_t));
        add_beam(gs, muzzle, end, spec->color, (spec->type == WPN_BEAM_L) ? 4.0f : 2.6f);
        if (hit_id >= 0) {
            HitZone hz = sim_compute_hit_zone(&gs->mechs[hit_id], fwd, hit_y_norm);
            sim_apply_damage(gs, &gs->mechs[hit_id], m, hz, spec->damage);
        }
    } else {
        int salvo = spec->salvo > 0 ? spec->salvo : 1;
        int lock_tid = (spec->is_homing && m->seeker_locked) ? m->target_id : -1;
        for (int s = 0; s < salvo; s++) {
            Vec3 dir = fwd;
            if (salvo > 1) {
                dir.x += (rng_float() - 0.5f) * 0.09f;
                dir.y += (spec->is_homing ? 0.16f : 0.02f) + (rng_float() - 0.5f) * 0.06f;
                dir.z += (rng_float() - 0.5f) * 0.09f;
                dir = vec3_norm(dir);
            }
            Vec3 vel = vec3_scale(dir, spec->speed);
            Vec3 spawn = vec3_add(muzzle, (Vec3){0.0f, (float)s * 0.25f, 0.0f});
            add_proj(gs, m->id, m->team, spec->type, spawn, vel, lock_tid, spec->damage, spec->color);
        }
    }
    return true;
}

void sim_cycle_target(GameState *gs, Mech *m) {
    if (!m) return;
    int start = (m->target_id >= 0) ? (m->target_id + 1) % gs->mech_count : 0;
    for (int k = 0; k < gs->mech_count; k++) {
        int idx = (start + k) % gs->mech_count;
        if (gs->mechs[idx].active && gs->mechs[idx].alive && gs->mechs[idx].team != m->team) {
            m->target_id  = idx;
            m->seeker_lock   = 0.0f;
            m->seeker_locked = false;
            return;
        }
    }
    m->target_id = -1;
    m->seeker_lock  = 0.0f;
    m->seeker_locked = false;
}

/* ---------- AI Controller ---------- */

static bool terrain_blocks_los(const GameState *gs, Vec3 a, Vec3 b) {
    for (int k = 1; k <= 3; k++) {
        float t = (float)k * 0.25f;
        float x = a.x + (b.x - a.x) * t;
        float y = a.y + (b.y - a.y) * t;
        float z = a.z + (b.z - a.z) * t;
        if (sim_terrain_height(x, z, gs->biome) > y + 0.8f) return true;
    }
    return false;
}

static void compute_ai_input(const GameState *gs, Mech *m, InputState *ai, float dt) {
    memset(ai, 0, sizeof(*ai));
    ai->camera_set = -1;
    if (m->ai_strafe_dir == 0.0f) m->ai_strafe_dir = 1.0f;

    /* Always re-acquire nearest living opposing mech */
    int best = -1;
    float best_d = 1e9f;
    for (int i = 0; i < gs->mech_count; i++) {
        const Mech *o = &gs->mechs[i];
        if (!o->active || !o->alive || o->team == m->team) continue;
        float d = vec3_len(vec3_sub(o->pos, m->pos));
        if (d < best_d) { best_d = d; best = i; }
    }
    m->target_id = best;
    if (best < 0) return;

    const Mech *tgt = &gs->mechs[best];
    Vec3 to = vec3_sub(tgt->pos, m->pos);
    float dist = sqrtf(to.x * to.x + to.z * to.z);
    float desired_yaw = atan2f(to.x, -to.z);

    Vec3 eye_a = vec3_add(m->pos, (Vec3){0.0f, CHASSIS_SPECS[m->chassis].height * 0.85f, 0.0f});
    Vec3 eye_b = vec3_add(tgt->pos, (Vec3){0.0f, CHASSIS_SPECS[tgt->chassis].height * 0.55f, 0.0f});
    bool blocked = terrain_blocks_los(gs, eye_a, eye_b);

    /* Aggressively close distance if far or blocked by a ridge; strafe orbit at ~65m */
    float orbit_yaw = desired_yaw;
    if (blocked) {
        orbit_yaw = wrap_angle(desired_yaw + m->ai_strafe_dir * 0.35f);
        if (m->jump_fuel > 0.25f && m->heat < 72.0f && dist > 30.0f) {
            ai->jump = true;
        }
    } else if (dist < 58.0f) {
        orbit_yaw = wrap_angle(desired_yaw + m->ai_strafe_dir * 1.25f);
    } else if (dist < 95.0f) {
        orbit_yaw = wrap_angle(desired_yaw + m->ai_strafe_dir * 0.55f);
    }

    float leg_err = wrap_angle(orbit_yaw - m->leg_yaw);
    if (leg_err >  0.07f) ai->turn =  1.0f;
    if (leg_err < -0.07f) ai->turn = -1.0f;

    float aim_err = wrap_angle(desired_yaw - (m->leg_yaw + m->torso_yaw));
    ai->torso_yaw_delta = clampf(aim_err * 2.6f, -2.2f, 2.2f) * dt;

    float dy = eye_b.y - eye_a.y;
    float desired_pitch = clampf(atan2f(dy, dist > 1.0f ? dist : 1.0f), -0.45f, 0.45f);
    ai->pitch_delta = clampf((desired_pitch - m->pitch) * 3.2f, -1.8f, 1.8f) * dt;

    float want_thr = (blocked || dist > 90.0f) ? 1.0f : ((dist > 55.0f) ? 0.80f : 0.48f);
    if (m->throttle < want_thr - 0.05f) ai->throttle_delta =  1.0f;
    if (m->throttle > want_thr + 0.05f) ai->throttle_delta = -1.0f;

    if (!blocked && fabsf(aim_err) < 0.24f && m->heat < 82.0f && !m->shutdown) {
        for (int w = 0; w < MAX_WEAPONS; w++) {
            const WeaponSlot *ws = &m->weapons[w];
            const WeaponSpec *sp = &WEAPON_SPECS[ws->type];
            bool has_ammo = (ws->ammo_max == 0 || ws->ammo > 0);
            if (!ws->destroyed && has_ammo && ws->cooldown <= 0.0f && dist <= sp->range_max * 0.94f) {
                ai->fire_group[w] = true;
                break; /* Stagger shots so AI manages heat realistically */
            }
        }
    }
}

/* ---------- Step Single Mech ---------- */

static void step_mech(GameState *gs, Mech *m, const InputState *in, float dt) {
    if (!m->active || !m->alive) return;
    const ChassisSpec *cs = &CHASSIS_SPECS[m->chassis];

    if (m->hit_flash > 0.0f) m->hit_flash = clampf(m->hit_flash - dt, 0.0f, 1.0f);

    /* Cooldowns */
    for (int w = 0; w < MAX_WEAPONS; w++) {
        if (m->weapons[w].cooldown > 0.0f) {
            m->weapons[w].cooldown -= dt;
            if (m->weapons[w].cooldown < 0.0f) m->weapons[w].cooldown = 0.0f;
        }
    }

    if (in->override_toggle) {
        m->override_heat = !m->override_heat;
        if (m->id == 0) {
            snprintf(gs->hud_msg, sizeof(gs->hud_msg),
                     m->override_heat ? "THERMAL OVERRIDE ENGAGED" : "THERMAL OVERRIDE OFF");
            gs->hud_msg_timer = 1.8f;
        }
    }

    if (in->target_cycle) {
        sim_cycle_target(gs, m);
    }

    /* Heat & Shutdown */
    m->prev_heat = m->heat;
    float sink = cs->heat_sink;
    if (gs->biome == BIOME_DUSK_SNOW) sink *= 1.15f;
    if (m->is_player && gs->dev_mode) sink *= 3.5f;
    if (m->jump_active) m->heat += 7.5f * dt;
    m->heat = clampf(m->heat - sink * dt, 0.0f, (m->is_player && gs->dev_mode) ? 75.0f : 125.0f);

    if (m->heat >= m->max_heat) {
        if (!m->override_heat) {
            if (!m->shutdown) {
                m->shutdown = true;
                m->shutdown_timer = 3.2f;
                if (m->id == 0) gs->sfx_mask |= SFX_ALARM;
            }
        } else {
            /* Override heat bleeds slight CT internal */
            m->internal[ZONE_CT] -= 2.2f * dt;
            if (m->internal[ZONE_CT] <= 0.0f) {
                sim_apply_damage(gs, m, NULL, ZONE_CT, 1.0f);
                return;
            }
        }
    }

    if (m->shutdown) {
        m->shutdown_timer -= dt;
        m->throttle *= (1.0f - clampf(dt * 3.0f, 0.0f, 1.0f));
        if (m->shutdown_timer <= 0.0f && m->heat < 72.0f) {
            m->shutdown = false;
        }
    }

    /* Controls (blocked if shutdown; on NET_JOIN remote host mech is driven by state sync) */
    bool accept_controls = !m->shutdown && (!m->is_remote || gs->net_role != NET_JOIN);
    if (accept_controls) {
        m->throttle = clampf(m->throttle + in->throttle_delta * 0.90f * dt, -0.5f, 1.0f);
        m->leg_yaw  = wrap_angle(m->leg_yaw + in->turn * cs->turn_rate * dt);

        if (in->center_torso) {
            m->torso_yaw *= (1.0f - clampf(dt * 8.0f, 0.0f, 1.0f));
            m->pitch     *= (1.0f - clampf(dt * 8.0f, 0.0f, 1.0f));
        } else {
            m->torso_yaw = clampf(m->torso_yaw + in->torso_yaw_delta, -cs->torso_twist_max, cs->torso_twist_max);
            m->pitch     = clampf(m->pitch + in->pitch_delta, -0.55f, 0.55f);
        }

        /* Jump Jets */
        if (in->jump && m->jump_fuel > 0.06f) {
            m->jump_active = true;
            m->grounded    = false;
            m->vel.y      += cs->jump_thrust * dt;
            if (m->vel.y > 18.0f) m->vel.y = 18.0f;
            m->jump_fuel   = clampf(m->jump_fuel - 0.34f * dt, 0.0f, 1.0f);
        } else {
            m->jump_active = false;
            if (m->grounded) {
                m->jump_fuel = clampf(m->jump_fuel + 0.22f * dt, 0.0f, 1.0f);
            }
        }

        /* Firing */
        if (in->fire_alpha) {
            for (int w = 0; w < MAX_WEAPONS; w++) sim_fire_weapon(gs, m, w);
        } else {
            for (int w = 0; w < MAX_WEAPONS; w++) {
                if (in->fire_group[w]) {
                    m->selected_group = w;
                    sim_fire_weapon(gs, m, w);
                }
            }
        }
    }

    /* Movement & Physics */
    float leg_mult = 1.0f;
    if (m->internal[ZONE_LL] <= 0.0f || m->internal[ZONE_RL] <= 0.0f) leg_mult = 0.55f;
    float target_spd = m->throttle * cs->max_speed * leg_mult;
    m->speed += (target_spd - m->speed) * clampf(dt * 4.5f, 0.0f, 1.0f);

    Vec3 fwd = mech_forward_xz(m->leg_yaw);
    m->vel.x = fwd.x * m->speed;
    m->vel.z = fwd.z * m->speed;
    m->vel.y -= 15.5f * dt; /* gravity */

    m->pos = vec3_add(m->pos, vec3_scale(m->vel, dt));

    /* Mirrored-city building collision with wall sliding */
    if (city_active()) {
        city_resolve_mech(&m->pos, 3.4f * cs->scale, m->pos.y);
    }

    /* Arena clamp */
    float r = sqrtf(m->pos.x * m->pos.x + m->pos.z * m->pos.z);
    if (r > ARENA_RADIUS) {
        m->pos.x *= ARENA_RADIUS / r;
        m->pos.z *= ARENA_RADIUS / r;
    }

    float ground_y = sim_terrain_height(m->pos.x, m->pos.z, gs->biome);
    if (m->pos.y <= ground_y) {
        m->pos.y    = ground_y;
        m->vel.y    = 0.0f;
        m->grounded = true;
    } else {
        m->grounded = false;
    }

    /* Stride & footstep SFX */
    if (m->grounded && fabsf(m->speed) > 1.5f) {
        m->stride_phase += fabsf(m->speed) * 0.24f * dt;
        if (m->id == 0 && floorf(m->stride_phase / PI_F) > floorf(m->last_step_phase / PI_F)) {
            gs->sfx_mask |= SFX_STEP;
        }
        m->last_step_phase = m->stride_phase;
    }

    /* Smooth dH/dT */
    float inst_rate = (dt > 1e-4f) ? (m->heat - m->prev_heat) / dt : 0.0f;
    m->heat_rate += (inst_rate - m->heat_rate) * clampf(dt * 5.0f, 0.0f, 1.0f);

    /* Ensure valid target & update Seeker Lock */
    if (m->target_id >= 0) {
        if (m->target_id >= gs->mech_count || !gs->mechs[m->target_id].active || !gs->mechs[m->target_id].alive) {
            sim_cycle_target(gs, m);
        }
    }
    if (m->target_id >= 0) {
        const Mech *tgt = &gs->mechs[m->target_id];
        Vec3 to = vec3_sub(vec3_add(tgt->pos, (Vec3){0.0f, CHASSIS_SPECS[tgt->chassis].height * 0.5f, 0.0f}),
                           vec3_add(m->pos, (Vec3){0.0f, cs->height * 0.85f, 0.0f}));
        float dist = vec3_len(to);
        float dot  = vec3_dot(mech_aim_dir(m), vec3_norm(to));
        bool was_locked = m->seeker_locked;
        if (dot > 0.94f && dist < 300.0f && !m->shutdown) {
            m->seeker_lock = clampf(m->seeker_lock + dt * 0.85f, 0.0f, 1.0f);
            m->seeker_locked = (m->seeker_lock >= 1.0f);
            if (m->id == 0 && m->seeker_locked && !was_locked) {
                gs->sfx_mask |= SFX_LOCK;
            }
        } else {
            m->seeker_lock   = clampf(m->seeker_lock - dt * 0.70f, 0.0f, 1.0f);
            m->seeker_locked = (m->seeker_lock >= 1.0f);
        }
    } else {
        m->seeker_lock   = 0.0f;
        m->seeker_locked = false;
    }
}

/* ---------- Full Simulation Step ---------- */

void sim_step(GameState *gs, const InputState *in, float dt) {
    if (dt <= 0.0f || dt > 0.1f) dt = 0.016f;
    gs->sfx_mask = 0;

    if (in->wireframe_toggle) gs->wireframe = !gs->wireframe;
    if (in->biome_cycle) {
        gs->biome = (BiomeId)((gs->biome + 1) % BIOME_COUNT);
        populate_props(gs);
    }
    if (in->camera_set >= 0 && in->camera_set < CAM_COUNT) {
        gs->cam_mode = (CameraMode)in->camera_set;
    } else if (in->camera_cycle) {
        gs->cam_mode = (CameraMode)((gs->cam_mode + 1) % CAM_COUNT);
    }

    if (gs->mode == MODE_TITLE) {
        gs->sim_time += dt;
        if (gs->hud_msg_timer > 0.0f) gs->hud_msg_timer = clampf(gs->hud_msg_timer - dt, 0.0f, 5.0f);
        if (in->menu_up)   gs->title_cursor = (gs->title_cursor + TITLE_ITEMS - 1) % TITLE_ITEMS;
        if (in->menu_down) gs->title_cursor = (gs->title_cursor + 1) % TITLE_ITEMS;
        if (in->menu_left) {
            for (int tries = 0; tries < CHASSIS_COUNT; tries++) {
                gs->player_chassis = (ChassisId)((gs->player_chassis + CHASSIS_COUNT - 1) % CHASSIS_COUNT);
                if (sim_chassis_unlocked(gs, gs->player_chassis)) break;
            }
        }
        if (in->menu_right) {
            for (int tries = 0; tries < CHASSIS_COUNT; tries++) {
                gs->player_chassis = (ChassisId)((gs->player_chassis + 1) % CHASSIS_COUNT);
                if (sim_chassis_unlocked(gs, gs->player_chassis)) break;
            }
        }
        if (in->paint_toggle && ((gs->unlock_flags & UNLOCK_STEALTH) || gs->dev_mode)) {
            gs->stealth_paint = !gs->stealth_paint;
            snprintf(gs->hud_msg, sizeof(gs->hud_msg),
                     gs->stealth_paint ? "PAINT: STEALTH BLACK" : "PAINT: STANDARD");
            gs->hud_msg_timer = 2.0f;
        }
        bool launch = false;
        if (in->menu_digit >= 1 && in->menu_digit <= TITLE_ITEMS) {
            gs->title_cursor = in->menu_digit - 1;
            launch = true;
        } else if (in->menu_confirm) {
            launch = true;
        }
        if (launch) {
            const GameMode map[TITLE_ITEMS] = { MODE_DUEL, MODE_WAVE, MODE_SKIRMISH, MODE_LAN_DUEL,
                                                MODE_MISSION_SELECT, MODE_CTF, MODE_DEMO };
            GameMode chosen = map[gs->title_cursor % TITLE_ITEMS];
            if (chosen == MODE_MISSION_SELECT && g_campaign.count <= 0) mission_load(&g_campaign, NULL);
            if (chosen == MODE_LAN_DUEL && gs->net_role == NET_NONE) {
                snprintf(gs->hud_msg, sizeof(gs->hud_msg), "LAUNCH WITH --host PORT OR --join HOST:PORT");
                gs->hud_msg_timer = 4.0f;
            } else {
                sim_start_mode(gs, chosen);
            }
        }
        return;
    }

    if (gs->mode == MODE_MISSION_SELECT || gs->mode == MODE_BRIEFING || gs->mode == MODE_DEBRIEF) {
        gs->sim_time += dt;
        if (gs->hud_msg_timer > 0.0f) gs->hud_msg_timer = clampf(gs->hud_msg_timer - dt, 0.0f, 5.0f);
        menu_screens_input(gs, in);
        return;
    }

    if (in->pause_toggle && !gs->game_over) {
        gs->paused = !gs->paused;
    }
    if (gs->paused) return;

    /* Hidden --dev hotkeys */
    if (gs->dev_mode) {
        if (in->dev_invuln_toggle) {
            gs->dev_invuln = !gs->dev_invuln;
            snprintf(gs->hud_msg, sizeof(gs->hud_msg),
                     gs->dev_invuln ? "[DEV] INVULNERABLE: ON" : "[DEV] INVULNERABLE: OFF");
            gs->hud_msg_timer = 2.0f;
        }
        if (in->dev_wave_clear && !gs->game_over) {
            for (int i = 0; i < gs->mech_count; i++) {
                if (gs->mechs[i].active && gs->mechs[i].alive && gs->mechs[i].team != 0) {
                    sim_apply_damage(gs, &gs->mechs[i], &gs->mechs[0], ZONE_CT, 9999.0f);
                }
            }
        }
    }

    gs->sim_time += dt;
    if (gs->shake_timer > 0.0f) gs->shake_timer = clampf(gs->shake_timer - dt, 0.0f, 1.0f);
    if (gs->hud_msg_timer > 0.0f) gs->hud_msg_timer = clampf(gs->hud_msg_timer - dt, 0.0f, 5.0f);

    if (gs->game_over) {
        gs->win_banner_timer += dt;
        if (gs->win_banner_timer > 1.0f && (in->menu_confirm || in->menu_back)) {
            if (gs->mode == MODE_MISSION) {
                gs->mode = MODE_DEBRIEF;
                gs->paused = false;
            } else {
                sim_start_mode(gs, MODE_TITLE);
            }
        }
    }

    /* Step Mechs */
    for (int i = 0; i < gs->mech_count; i++) {
        Mech *m = &gs->mechs[i];
        if (!m->active || !m->alive) continue;
        if (m->is_player) {
            step_mech(gs, m, in, dt);
        } else if (m->is_remote) {
            if (gs->has_remote_in) {
                step_mech(gs, m, &gs->remote_in, dt);
                /* Clear single-tick fire flags so bursts don't repeat forever */
                for (int w = 0; w < MAX_WEAPONS; w++) gs->remote_in.fire_group[w] = false;
                gs->remote_in.fire_alpha = false;
            } else {
                InputState empty;
                memset(&empty, 0, sizeof(empty));
                step_mech(gs, m, &empty, dt);
            }
        } else {
            m->ai_timer += dt;
            if (m->ai_timer > 3.5f) {
                m->ai_timer = 0.0f;
                m->ai_strafe_dir = -m->ai_strafe_dir;
            }
            InputState ai;
            if (!ctf_ai_input(gs, m, &ai, dt)) compute_ai_input(gs, m, &ai, dt);
            step_mech(gs, m, &ai, dt);
        }
    }

    /* Step Projectiles */
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        Projectile *p = &gs->projs[i];
        if (!p->active) continue;
        p->prev_pos = p->pos;
        p->life -= dt;
        if (p->life <= 0.0f) { p->active = false; continue; }

        /* Homing Seeker guidance */
        if (p->type == WPN_SEEKER && p->target_id >= 0 && p->target_id < gs->mech_count) {
            const Mech *t = &gs->mechs[p->target_id];
            if (t->active && t->alive) {
                Vec3 aim = vec3_add(t->pos, (Vec3){0.0f, CHASSIS_SPECS[t->chassis].height * 0.55f, 0.0f});
                Vec3 desired = vec3_scale(vec3_norm(vec3_sub(aim, p->pos)), WEAPON_SPECS[WPN_SEEKER].speed);
                p->vel = vec3_add(p->vel, vec3_scale(vec3_sub(desired, p->vel), clampf(dt * 4.2f, 0.0f, 1.0f)));
            }
        }

        p->pos = vec3_add(p->pos, vec3_scale(p->vel, dt));

        /* Building occlusion: swept segment so fast shots cannot tunnel */
        if (city_active()) {
            float tb = 0.0f;
            if (city_segment_hit(p->prev_pos, p->pos, &tb)) {
                Vec3 hitp = vec3_add(p->prev_pos, vec3_scale(vec3_sub(p->pos, p->prev_pos), tb));
                spawn_debris_burst(gs, hitp, p->color, 4);
                p->active = false;
                continue;
            }
        }

        /* Terrain impact */
        float gy = sim_terrain_height(p->pos.x, p->pos.z, gs->biome);
        if (p->pos.y <= gy) {
            p->active = false;
            spawn_debris_burst(gs, p->pos, p->color, 3);
            continue;
        }

        /* Mech collision */
        for (int m_idx = 0; m_idx < gs->mech_count; m_idx++) {
            Mech *t = &gs->mechs[m_idx];
            if (!t->active || !t->alive || t->team == p->team) continue;
            const ChassisSpec *tcs = &CHASSIS_SPECS[t->chassis];
            float rad = 3.2f * tcs->scale;
            if (fabsf(p->pos.x - t->pos.x) < rad &&
                fabsf(p->pos.z - t->pos.z) < rad &&
                p->pos.y >= t->pos.y && p->pos.y <= t->pos.y + tcs->height * 1.1f) {
                float y_norm = clampf((p->pos.y - t->pos.y) / tcs->height, 0.0f, 1.0f);
                HitZone hz = sim_compute_hit_zone(t, vec3_norm(p->vel), y_norm);
                Mech *atk = (p->owner_id >= 0 && p->owner_id < gs->mech_count) ? &gs->mechs[p->owner_id] : NULL;
                sim_apply_damage(gs, t, atk, hz, p->damage);
                spawn_debris_burst(gs, p->pos, p->color, 4);
                p->active = false;
                break;
            }
        }
    }

    /* Step Beams */
    for (int i = 0; i < MAX_BEAMS; i++) {
        if (!gs->beams[i].active) continue;
        gs->beams[i].life -= dt;
        if (gs->beams[i].life <= 0.0f) gs->beams[i].active = false;
    }

    /* Step Debris */
    for (int i = 0; i < MAX_DEBRIS; i++) {
        Debris *d = &gs->debris[i];
        if (!d->active) continue;
        d->life -= dt;
        if (d->life <= 0.0f) { d->active = false; continue; }
        d->vel.y -= 18.0f * dt;
        d->pos = vec3_add(d->pos, vec3_scale(d->vel, dt));
        d->rot = vec3_add(d->rot, vec3_scale(d->rot_vel, dt));
        float gy = sim_terrain_height(d->pos.x, d->pos.z, gs->biome);
        if (d->pos.y < gy + 0.3f) {
            d->pos.y = gy + 0.3f;
            d->vel.y = -d->vel.y * 0.35f;
            d->vel.x *= 0.7f;
            d->vel.z *= 0.7f;
        }
    }

    /* Endless Demo Mode wave respawn & auto-recovery */
    if (gs->mode == MODE_DEMO) {
        if (!gs->mechs[0].alive) {
            sim_start_mode(gs, MODE_DEMO);
            return;
        }
        int demo_enemies = 0;
        for (int i = 0; i < gs->mech_count; i++) {
            if (gs->mechs[i].active && gs->mechs[i].alive && gs->mechs[i].team != 0) demo_enemies++;
        }
        if (demo_enemies == 0) {
            gs->wave_num++;
            /* Refresh demo hero mech slightly & clear any stale cooldown/heat/target state */
            Mech *hero = &gs->mechs[0];
            hero->shutdown       = false;
            hero->shutdown_timer = 0.0f;
            hero->heat          *= 0.4f;
            hero->seeker_lock    = 0.0f;
            hero->seeker_locked  = false;
            for (int z = 0; z < ZONE_COUNT; z++) {
                hero->armor[z] = clampf(hero->armor[z] + hero->armor_max[z] * 0.35f, 0.0f, hero->armor_max[z]);
            }
            for (int w = 0; w < MAX_WEAPONS; w++) {
                hero->weapons[w].cooldown = 0.0f;
                if (hero->weapons[w].ammo_max > 0) hero->weapons[w].ammo = hero->weapons[w].ammo_max;
            }
            /* Spawn fresh opponent(s) at engaging range (~95m) */
            gs->mech_count = 1;
            int cnt = (gs->wave_num % 2 == 0) ? 2 : 1;
            for (int i = 0; i < cnt && gs->mech_count < MAX_MECHS; i++) {
                float ang = (float)gs->wave_num * 0.9f + (float)i * 0.85f;
                float dist = 90.0f + (float)i * 18.0f;
                Vec3 pos = {
                    clampf(hero->pos.x + sinf(ang) * dist, -ARENA_RADIUS * 0.75f, ARENA_RADIUS * 0.75f),
                    0.0f,
                    clampf(hero->pos.z - cosf(ang) * dist, -ARENA_RADIUS * 0.75f, ARENA_RADIUS * 0.75f)
                };
                ChassisId cid = (ChassisId)((gs->wave_num + i) % CHASSIS_COUNT);
                char name[24];
                snprintf(name, sizeof(name), "SHADOW-%d", gs->wave_num + i);
                int idx = gs->mech_count++;
                init_mech(&gs->mechs[idx], idx, 1, false, false, name, cid, pos, ang + PI_F, gs->biome);
                gs->mechs[idx].target_id = 0;
            }
            hero->target_id = (gs->mech_count > 1) ? 1 : -1;
            snprintf(gs->hud_msg, sizeof(gs->hud_msg), "DEMO WAVE %d ENGAGING", gs->wave_num);
            gs->hud_msg_timer = 2.5f;
        }
    }

    /* Mirrored-city CTF flag / respawn / capture rules */
    if (gs->mode == MODE_CTF) {
        ctf_tick(gs, dt);
    }

    /* Mission Mode objectives */
    if (!gs->game_over && gs->mode == MODE_MISSION) {
        mission_tick(gs, dt);
    }

    /* Check Victory / Defeat / Next Wave */
    if (!gs->game_over && gs->mode != MODE_DEMO && gs->mode != MODE_CTF && gs->mode != MODE_MISSION) {
        if (!gs->mechs[0].alive) {
            gs->game_over = true;
            gs->victory   = false;
            snprintf(gs->hud_msg, sizeof(gs->hud_msg), "MECH DESTROYED - MISSION FAILED");
            gs->hud_msg_timer = 5.0f;
        } else {
            int enemies_alive = 0;
            for (int i = 0; i < gs->mech_count; i++) {
                if (gs->mechs[i].active && gs->mechs[i].alive && gs->mechs[i].team != 0) enemies_alive++;
            }
            if (enemies_alive == 0) {
                if (gs->mode == MODE_WAVE) {
                    int cleared = gs->wave_num;
                    uint32_t before_ul = gs->unlock_flags;
                    sim_apply_wave_clear_unlocks(gs, cleared, true);
                    gs->wave_num++;
                    spawn_wave(gs, gs->wave_num);
                    if (gs->unlock_flags == before_ul) {
                        snprintf(gs->hud_msg, sizeof(gs->hud_msg), "WAVE %d INBOUND!", gs->wave_num);
                        gs->hud_msg_timer = 3.0f;
                    }
                } else {
                    gs->game_over = true;
                    gs->victory   = true;
                    snprintf(gs->hud_msg, sizeof(gs->hud_msg), "ALL HOSTILES ELIMINATED - VICTORY!");
                    gs->hud_msg_timer = 5.0f;
                }
            }
        }
    }
}

/* ---------- Deterministic Dramatic Combat Screenshot Scene ---------- */

void sim_setup_screenshot_cockpit(GameState *gs) {
    sim_init(gs, MODE_SKIRMISH, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
    gs->mechs[0].pos       = (Vec3){ 0.0f, sim_terrain_height(0.0f, 38.0f, gs->biome), 38.0f };
    gs->mechs[0].leg_yaw   = 0.08f;
    gs->mechs[0].torso_yaw = -0.06f;
    gs->mechs[0].pitch     = 0.02f;
    gs->mechs[0].throttle  = 0.85f;
    gs->mechs[0].speed     = 19.2f;
    gs->mechs[0].heat      = 46.0f;
    gs->mechs[0].heat_rate = 8.4f;
    gs->mechs[0].jump_fuel = 0.82f;
    /* Show realistic battle wear on player paper doll */
    gs->mechs[0].armor[ZONE_RT] *= 0.62f;
    gs->mechs[0].armor[ZONE_LA] *= 0.44f;
    gs->mechs[0].armor[ZONE_CT] *= 0.78f;

    /* Primary locked target right ahead */
    gs->mechs[2].pos       = (Vec3){ 4.0f, sim_terrain_height(4.0f, -14.0f, gs->biome), -14.0f };
    gs->mechs[2].leg_yaw   = PI_F + 0.35f;
    gs->mechs[2].torso_yaw = -0.25f;
    gs->mechs[2].armor[ZONE_CT] *= 0.55f;
    gs->mechs[2].armor[ZONE_LT] *= 0.25f;
    gs->mechs[2].armor[ZONE_RA] *= 0.40f;

    /* Second hostile flanking right */
    gs->mechs[3].pos       = (Vec3){ 34.0f, sim_terrain_height(34.0f, -42.0f, gs->biome), -42.0f };
    gs->mechs[3].leg_yaw   = PI_F - 0.55f;

    /* Third assault hostile left ridge */
    gs->mechs[4].pos       = (Vec3){ -28.0f, sim_terrain_height(-28.0f, -54.0f, gs->biome), -54.0f };
    gs->mechs[4].leg_yaw   = PI_F + 0.40f;

    gs->mechs[0].target_id  = 2;
    gs->mechs[0].seeker_lock   = 1.0f;
    gs->mechs[0].seeker_locked = true;
    gs->mechs[0].weapons[0].cooldown = 0.9f;
    gs->mechs[0].weapons[2].ammo     = 145;
    gs->mechs[0].weapons[3].ammo     = 78;

    /* Active glowing green beam + cyan plasma bolt + arcing orange seeker missiles */
    Vec3 p1_muzzle_l = { -2.8f, gs->mechs[0].pos.y + 6.5f, 34.0f };
    Vec3 tgt_chest   = {  4.2f, gs->mechs[2].pos.y + 6.2f, -14.0f };
    add_beam(gs, p1_muzzle_l, tgt_chest, WEAPON_SPECS[WPN_BEAM_M].color, 3.5f);

    Vec3 e_muzzle    = { 32.0f, gs->mechs[3].pos.y + 5.4f, -40.0f };
    Vec3 e_miss      = { 14.0f, gs->mechs[0].pos.y + 8.0f,  10.0f };
    add_beam(gs, e_muzzle, e_miss, WEAPON_SPECS[WPN_BEAM_L].color, 3.0f);

    add_proj(gs, 0, 0, WPN_PLASMA,
             (Vec3){ 5.5f, gs->mechs[0].pos.y + 6.4f, -2.0f },
             (Vec3){ 1.5f, -0.5f, -120.0f }, 2, 18.0f, WEAPON_SPECS[WPN_PLASMA].color);

    for (int k = 0; k < 4; k++) {
        add_proj(gs, 0, 0, WPN_SEEKER,
                 (Vec3){ -5.5f + (float)k * 2.2f, gs->mechs[0].pos.y + 10.5f + (float)k * 0.9f, 16.0f - (float)k * 5.0f },
                 (Vec3){ 6.0f, 4.0f, -65.0f }, 2, 4.2f, WEAPON_SPECS[WPN_SEEKER].color);
    }
    gs->sim_time = 14.5f;
}

void sim_setup_screenshot_onyx(GameState *gs) {
    sim_init(gs, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ONYX);
    gs->dev_mode          = true;
    gs->unlock_flags      = UNLOCK_ALL;
    gs->best_wave_cleared = 7;
    gs->stealth_paint     = true;
    gs->sim_time          = 1.05f;
}

/* ---------- v1.1 Mission Mode runtime ---------- */



static int mission_max_wave(const Mission *m) {
    int w = 1;
    for (int i = 0; i < m->enemy_lines; i++) if (m->enemies[i].wave > w) w = m->enemies[i].wave;
    return w;
}

static void mission_spawn_wave(GameState *gs, const Mission *m, int wave) {
    int spawned = 0;
    int slot = 0;
    for (int i = 0; i < m->enemy_lines; i++) {
        if (m->enemies[i].wave != wave) continue;
        for (int k = 0; k < m->enemies[i].count && gs->mech_count < MAX_MECHS; k++) {
            float ang = -0.6f + (float)slot * 0.38f + (float)wave * 0.3f;
            float dist = 100.0f + (float)(slot % 3) * 24.0f;
            Vec3 pos = { sinf(ang) * dist, 0.0f, -cosf(ang) * dist };
            char name[24];
            int idx = gs->mech_count++;
            snprintf(name, sizeof(name), "HOSTILE %d", idx);
            init_mech(&gs->mechs[idx], idx, 1, false, false, name, m->enemies[i].chassis, pos, ang + PI_F, gs->biome);
            slot++;
            spawned++;
        }
    }
    if (spawned == 0 && gs->mech_count < MAX_MECHS) {
        int idx = gs->mech_count++;
        init_mech(&gs->mechs[idx], idx, 1, false, false, "HOSTILE 1", CHASSIS_ORBITAL,
                  (Vec3){ 10.0f, 0.0f, -100.0f }, PI_F, gs->biome);
    }
    gs->mechs[0].target_id = (gs->mech_count > 1) ? 1 : -1;
}

void mission_begin(GameState *gs, int index) {
    if (g_campaign.count <= 0) mission_load(&g_campaign, NULL);
    if (index < 0) index = 0;
    if (index >= g_campaign.count) index = g_campaign.count - 1;
    gs->mission_index = index;
    gs->mission_cursor = index;
    gs->mode = MODE_BRIEFING;
    gs->paused = false;
    gs->game_over = false;
    gs->victory = false;
    gs->credits_earned = 0;
    gs->mission_rewarded = false;
    gs->mech_count = 0;
}

void mission_drop(GameState *gs) {
    const Mission *m = &g_campaign.missions[gs->mission_index];
    int idx = gs->mission_index;
    int cur = gs->mission_cursor;
    int earned = gs->credits_earned;
    bool rewarded = gs->mission_rewarded;
    gs->biome = m->sky;
    sim_start_mode(gs, MODE_MISSION);
    gs->mission_index = idx;
    gs->mission_cursor = cur;
    gs->credits_earned = earned;
    gs->mission_rewarded = rewarded;
    gs->mission_wave = 1;
    gs->wave_num = 1;
    gs->mission_timer = m->time_limit;
    /* Boss first: escorts may fill every remaining slot, but the boss always
     * gets one, so a crowded custom BOSS mission cannot auto-win on tick 1. */
    if (m->objective == OBJ_BOSS && gs->mech_count < MAX_MECHS) {
        int bi = gs->mech_count++;
        init_mech(&gs->mechs[bi], bi, 1, false, false, "BOSS", m->boss,
                  (Vec3){ 0.0f, 0.0f, -150.0f }, PI_F, gs->biome);
        /* Boss is hardened */
        for (int z = 0; z < ZONE_COUNT; z++) {
            gs->mechs[bi].armor[z] *= 1.35f;
            gs->mechs[bi].armor_max[z] *= 1.35f;
        }
    }
    mission_spawn_wave(gs, m, 1);
}

static int mission_enemies_alive(const GameState *gs) {
    int n = 0;
    for (int i = 1; i < gs->mech_count; i++) {
        if (gs->mechs[i].active && gs->mechs[i].alive && gs->mechs[i].team != 0) n++;
    }
    return n;
}

static void mission_finish(GameState *gs, bool victory) {
    const Mission *m = &g_campaign.missions[gs->mission_index];
    gs->game_over = true;
    gs->victory = victory;
    gs->win_banner_timer = 0.0f;
    if (victory && !gs->mission_rewarded) {
        gs->mission_rewarded = true;
        gs->credits_earned = m->credits;
        gs->credits += m->credits;
        if (m->id >= 1 && m->id < 64) gs->completed_mask |= (uint64_t)1 << (m->id - 1);
        sim_save_profile(gs);
    }
    snprintf(gs->hud_msg, sizeof(gs->hud_msg), victory ? "MISSION ACCOMPLISHED - ENTER FOR DEBRIEF" : "MISSION FAILED - ENTER FOR DEBRIEF");
    gs->hud_msg_timer = 6.0f;
}

static void mission_tick(GameState *gs, float dt) {
    const Mission *m = &g_campaign.missions[gs->mission_index];
    if (!gs->mechs[0].alive) {
        mission_finish(gs, false);
        return;
    }
    int alive = mission_enemies_alive(gs);
    if (m->objective == OBJ_SURVIVE) {
        gs->mission_timer -= dt;
        if (gs->mission_timer <= 0.0f) {
            gs->mission_timer = 0.0f;
            mission_finish(gs, true);
            return;
        }
        if (alive == 0) {
            /* Reinforcements keep coming until the clock runs out */
            int keep = gs->mech_count;
            (void)keep;
            gs->mech_count = 1;
            gs->mission_wave++;
            mission_spawn_wave(gs, m, 1 + ((gs->mission_wave - 1) % mission_max_wave(m)));
        }
        return;
    }
    if (m->objective == OBJ_BOSS) {
        bool boss_alive = false;
        for (int i = 1; i < gs->mech_count; i++) {
            if (gs->mechs[i].active && gs->mechs[i].alive && strcmp(gs->mechs[i].callsign, "BOSS") == 0) boss_alive = true;
        }
        if (!boss_alive) mission_finish(gs, true);
        return;
    }
    if (alive == 0) {
        if (gs->mission_wave < mission_max_wave(m)) {
            gs->mission_wave++;
            gs->wave_num = gs->mission_wave;
            gs->mech_count = 1;
            mission_spawn_wave(gs, m, gs->mission_wave);
            snprintf(gs->hud_msg, sizeof(gs->hud_msg), "WAVE %d INBOUND!", gs->mission_wave);
            gs->hud_msg_timer = 3.0f;
        } else {
            mission_finish(gs, true);
        }
    }
}

static void menu_screens_input(GameState *gs, const InputState *in) {
    if (gs->mode == MODE_MISSION_SELECT) {
        int n = g_campaign.count;
        if (n > 0) {
            if (in->menu_up)   gs->mission_cursor = (gs->mission_cursor + n - 1) % n;
            if (in->menu_down) gs->mission_cursor = (gs->mission_cursor + 1) % n;
        }
        if (in->menu_left)  gs->shop_cursor = (gs->shop_cursor + SHOP_ITEMS - 1) % SHOP_ITEMS;
        if (in->menu_right) gs->shop_cursor = (gs->shop_cursor + 1) % SHOP_ITEMS;
        if (in->buy_request) sim_buy_unlock(gs, gs->shop_cursor);
        if (in->menu_confirm && n > 0) mission_begin(gs, gs->mission_cursor);
        if (in->menu_back) sim_start_mode(gs, MODE_TITLE);
        return;
    }
    if (gs->mode == MODE_BRIEFING) {
        if (in->menu_confirm) mission_drop(gs);
        if (in->menu_back) gs->mode = MODE_MISSION_SELECT;
        return;
    }
    if (gs->mode == MODE_DEBRIEF) {
        if (in->menu_confirm) {
            if (gs->victory && gs->mission_index + 1 < g_campaign.count) {
                mission_begin(gs, gs->mission_index + 1);
            } else if (!gs->victory) {
                mission_begin(gs, gs->mission_index);
            } else {
                gs->mode = MODE_MISSION_SELECT;
            }
        }
        if (in->menu_back) gs->mode = MODE_MISSION_SELECT;
        return;
    }
}

/* ---------- CTF spawn helpers (used by city.c) ---------- */

void sim_ctf_spawn_mech(GameState *gs, int idx, int team, bool is_player, bool is_remote,
                        const char *callsign, ChassisId cid, Vec3 pos, float yaw) {
    init_mech(&gs->mechs[idx], idx, team, is_player, is_remote, callsign, cid, pos, yaw, BIOME_CITY);
    if (gs->dev_mode && is_player) {
        for (int z = 0; z < ZONE_COUNT; z++) {
            gs->mechs[idx].armor[z]        *= 2.0f;
            gs->mechs[idx].armor_max[z]    *= 2.0f;
            gs->mechs[idx].internal[z]     *= 2.0f;
            gs->mechs[idx].internal_max[z] *= 2.0f;
        }
    }
}

void sim_ctf_reset_mech(GameState *gs, int idx, Vec3 pos, float yaw) {
    Mech *m = &gs->mechs[idx];
    bool is_player = m->is_player;
    bool is_remote = m->is_remote;
    int team = m->team;
    char name[24];
    snprintf(name, sizeof(name), "%s", m->callsign);
    ChassisId cid = m->chassis;
    int kills = m->kills;
    sim_ctf_spawn_mech(gs, idx, team, is_player, is_remote, name, cid, pos, yaw);
    m->kills = kills;
}

void sim_setup_screenshot_ctf(GameState *gs) {
    /* Stand in a street looking toward the blue flag beacon, buildings on both sides */
    Mech *p = &gs->mechs[0];
    p->pos = (Vec3){ -62.0f, 0.0f, -48.0f };
    p->leg_yaw = atan2f(-110.0f - p->pos.x, -(-110.0f - p->pos.z));
    p->torso_yaw = 0.0f;
    p->pitch = 0.04f;
    gs->mechs[1].pos = (Vec3){ -70.0f, 0.0f, -96.0f };
    gs->mechs[3].pos = (Vec3){ -128.0f, 0.0f, -80.0f };
    gs->mechs[2].pos = (Vec3){ -84.0f, 0.0f, -90.0f };
    gs->ctf_score[0] = 1;
    gs->ctf_score[1] = 0;
    gs->sim_time = 3.0f;
    gs->cam_mode = CAM_COCKPIT;
}

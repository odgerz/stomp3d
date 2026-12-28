#include "stomp3d.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

Building g_buildings[MAX_BUILDINGS];
int      g_building_count = 0;
Vec3     g_base_pos[2] = { { -110.0f, 0.0f, -110.0f }, { 110.0f, 0.0f, 110.0f } };

static bool g_city_on = false;

void city_set_active(bool on) { g_city_on = on; }
bool city_active(void) { return g_city_on; }

/* Half layout; each entry is mirrored through the origin (180-degree rotation),
 * so Blue base (north-west) and Red base (south-east) see identical cover. */
static const Building HALF_LAYOUT[] = {
    /* x, z, hw, hd, h, kind */
    { -172.0f, -172.0f, 20.0f, 20.0f, 46.0f, 0 }, /* tall corner tower */
    {  172.0f, -172.0f, 18.0f, 18.0f, 40.0f, 0 }, /* tall corner tower */
    { -176.0f,  -40.0f, 14.0f, 44.0f, 20.0f, 2 }, /* west flank alley wall */
    { -120.0f,  -20.0f, 16.0f, 16.0f, 16.0f, 1 }, /* mid-lane cover */
    {  -40.0f, -120.0f, 16.0f, 16.0f, 16.0f, 1 }, /* mid-lane cover */
    {  -60.0f,   18.0f, 22.0f, 12.0f, 14.0f, 1 }, /* central plaza edge */
    {   70.0f,  -60.0f, 14.0f, 26.0f, 24.0f, 2 }, /* east mid block */
};
#define HALF_COUNT ((int)(sizeof(HALF_LAYOUT) / sizeof(HALF_LAYOUT[0])))

void city_build_layout(void) {
    g_building_count = 0;
    for (int i = 0; i < HALF_COUNT && g_building_count + 2 <= MAX_BUILDINGS; i++) {
        Building b = HALF_LAYOUT[i];
        g_buildings[g_building_count++] = b;
        Building t = b;
        t.x = -b.x;
        t.z = -b.z;
        g_buildings[g_building_count++] = t;
    }
}

bool city_layout_symmetric(void) {
    if (g_building_count <= 0 || (g_building_count % 2) != 0) return false;
    for (int i = 0; i < g_building_count; i++) {
        const Building *b = &g_buildings[i];
        bool found = false;
        for (int j = 0; j < g_building_count; j++) {
            const Building *t = &g_buildings[j];
            if (fabsf(t->x + b->x) < 1e-3f && fabsf(t->z + b->z) < 1e-3f &&
                fabsf(t->hw - b->hw) < 1e-3f && fabsf(t->hd - b->hd) < 1e-3f &&
                fabsf(t->h - b->h) < 1e-3f) {
                found = true;
                break;
            }
        }
        if (!found) return false;
        /* Bases mirrored too */
    }
    if (fabsf(g_base_pos[0].x + g_base_pos[1].x) > 1e-3f ||
        fabsf(g_base_pos[0].z + g_base_pos[1].z) > 1e-3f) return false;
    return true;
}

bool city_point_in_building(float x, float z, float margin) {
    if (!g_city_on) return false;
    for (int i = 0; i < g_building_count; i++) {
        const Building *b = &g_buildings[i];
        if (fabsf(x - b->x) < b->hw + margin && fabsf(z - b->z) < b->hd + margin) return true;
    }
    return false;
}

/* Circle (mech footprint) vs AABB, push out along the axis of least penetration.
 * Sliding falls out naturally: only the blocked axis is corrected. */
void city_resolve_mech(Vec3 *pos, float radius, float feet_y) {
    if (!g_city_on || !pos) return;
    for (int iter = 0; iter < 3; iter++) {
        bool moved = false;
        for (int i = 0; i < g_building_count; i++) {
            const Building *b = &g_buildings[i];
            if (feet_y >= b->h - 0.5f) continue; /* jumped over a low block */
            float dx = pos->x - b->x;
            float dz = pos->z - b->z;
            float px = b->hw + radius - fabsf(dx);
            float pz = b->hd + radius - fabsf(dz);
            if (px <= 0.0f || pz <= 0.0f) continue;
            if (px < pz) {
                pos->x += (dx >= 0.0f) ? px : -px;
            } else {
                pos->z += (dz >= 0.0f) ? pz : -pz;
            }
            moved = true;
        }
        if (!moved) break;
    }
}

/* Slab segment vs building AABBs (building spans y in [ground, h]).
 * Returns true and earliest t in [0,1] if the segment enters a building. */
bool city_segment_hit(Vec3 a, Vec3 b, float *t_hit) {
    if (!g_city_on) return false;
    float best = 2.0f;
    Vec3 d = vec3_sub(b, a);
    for (int i = 0; i < g_building_count; i++) {
        const Building *bd = &g_buildings[i];
        float base = sim_terrain_height(bd->x, bd->z, BIOME_CITY);
        float mn[3] = { bd->x - bd->hw, base - 2.0f, bd->z - bd->hd };
        float mx[3] = { bd->x + bd->hw, base + bd->h, bd->z + bd->hd };
        float o[3]  = { a.x, a.y, a.z };
        float dd[3] = { d.x, d.y, d.z };
        float t0 = 0.0f, t1 = 1.0f;
        bool miss = false;
        for (int k = 0; k < 3 && !miss; k++) {
            if (fabsf(dd[k]) < 1e-7f) {
                if (o[k] < mn[k] || o[k] > mx[k]) miss = true;
            } else {
                float ta = (mn[k] - o[k]) / dd[k];
                float tb = (mx[k] - o[k]) / dd[k];
                if (ta > tb) { float tmp = ta; ta = tb; tb = tmp; }
                if (ta > t0) t0 = ta;
                if (tb < t1) t1 = tb;
                if (t0 > t1) miss = true;
            }
        }
        if (!miss && t0 < best) best = t0;
    }
    if (best <= 1.0f) {
        if (t_hit) *t_hit = best;
        return true;
    }
    return false;
}

const char *ctf_flag_state_name(int st) {
    switch (st) {
        case FLAG_TAKEN:   return "TAKEN";
        case FLAG_DROPPED: return "DROP";
        default:           return "HOME";
    }
}

/* Provided by sim.c */
void sim_ctf_spawn_mech(GameState *gs, int idx, int team, bool is_player, bool is_remote,
                        const char *callsign, ChassisId cid, Vec3 pos, float yaw);
void sim_ctf_reset_mech(GameState *gs, int idx, Vec3 pos, float yaw);

static Vec3 base_spawn(int team, int slot) {
    Vec3 b = g_base_pos[team];
    float sgn = (team == 0) ? 1.0f : -1.0f;
    Vec3 p = b;
    p.x += sgn * (14.0f + (float)slot * 12.0f);
    p.z += sgn * (-10.0f + (float)slot * 9.0f);
    return p;
}

static float base_yaw(int team) {
    /* face toward the center / enemy base: blue looks toward +X/+Z */
    Vec3 b = g_base_pos[team];
    return atan2f(-b.x, b.z);
}

void ctf_start(GameState *gs, bool lan, bool joiner) {
    city_build_layout();
    city_set_active(true);
    gs->biome = BIOME_CITY;
    if (gs->ctf_caps_to_win <= 0) gs->ctf_caps_to_win = 3;
    gs->ctf_score[0] = gs->ctf_score[1] = 0;
    gs->ctf_winner = -1;
    for (int t = 0; t < 2; t++) {
        gs->ctf_flag_state[t] = FLAG_HOME;
        gs->ctf_carrier[t] = -1;
        gs->ctf_flag_pos[t] = g_base_pos[t];
        gs->ctf_drop_timer[t] = 0.0f;
    }
    for (int i = 0; i < MAX_MECHS; i++) gs->ctf_respawn[i] = 0.0f;

    int local_team = joiner ? 1 : 0;
    gs->ctf_local_team = local_team;

    /* Index layout is identical on host and joiner so snapshots line up:
     * 0 = blue human, 1 = red (human on LAN, AI otherwise), 2 = blue AI, 3 = red AI */
    sim_ctf_spawn_mech(gs, 0, 0, !joiner, joiner, "BLUE-1", gs->player_chassis,
                       base_spawn(0, 0), base_yaw(0));
    sim_ctf_spawn_mech(gs, 1, 1, joiner, lan && !joiner, lan ? "RED-1" : "RED-1",
                       CHASSIS_ANVIL, base_spawn(1, 0), base_yaw(1));
    sim_ctf_spawn_mech(gs, 2, 0, false, false, "BLUE-2", CHASSIS_ORBITAL,
                       base_spawn(0, 1), base_yaw(0));
    sim_ctf_spawn_mech(gs, 3, 1, false, false, "RED-2", CHASSIS_KESTREL,
                       base_spawn(1, 1), base_yaw(1));
    gs->mech_count = 4;
    if (joiner) {
        /* Local pilot must be mech 0 (camera + input). Swap slots 0 and 1,
         * keeping ids equal to slot index; snapshots undo the swap. */
        Mech tmp = gs->mechs[0];
        gs->mechs[0] = gs->mechs[1];
        gs->mechs[1] = tmp;
        gs->mechs[0].id = 0;
        gs->mechs[1].id = 1;
    }
    gs->mechs[0].target_id = 1;
}

static float dist_xz(Vec3 a, Vec3 b) {
    float dx = a.x - b.x, dz = a.z - b.z;
    return sqrtf(dx * dx + dz * dz);
}

static void flag_home(GameState *gs, int team) {
    gs->ctf_flag_state[team] = FLAG_HOME;
    gs->ctf_carrier[team] = -1;
    gs->ctf_flag_pos[team] = g_base_pos[team];
    gs->ctf_drop_timer[team] = 0.0f;
}

static void drop_carried_flags(GameState *gs, int mech_id) {
    for (int t = 0; t < 2; t++) {
        if (gs->ctf_flag_state[t] == FLAG_TAKEN && gs->ctf_carrier[t] == mech_id) {
            gs->ctf_flag_state[t] = FLAG_DROPPED;
            gs->ctf_carrier[t] = -1;
            gs->ctf_flag_pos[t] = gs->mechs[mech_id].pos;
            gs->ctf_flag_pos[t].y = sim_terrain_height(gs->mechs[mech_id].pos.x, gs->mechs[mech_id].pos.z, gs->biome);
            gs->ctf_drop_timer[t] = CTF_FLAG_RETURN_TIME;
        }
    }
}

void ctf_on_mech_destroyed(GameState *gs, int mech_id) {
    if (gs->mode != MODE_CTF || mech_id < 0 || mech_id >= gs->mech_count) return;
    drop_carried_flags(gs, mech_id);
    gs->ctf_respawn[mech_id] = CTF_RESPAWN_TIME;
}

static void ctf_msg(GameState *gs, const char *msg) {
    snprintf(gs->hud_msg, sizeof(gs->hud_msg), "%s", msg);
    gs->hud_msg_timer = 3.0f;
}

void ctf_tick(GameState *gs, float dt) {
    if (gs->mode != MODE_CTF) return;
    const float touch = 11.0f;

    /* Respawns */
    for (int i = 0; i < gs->mech_count; i++) {
        Mech *m = &gs->mechs[i];
        if (!m->active || m->alive) continue;
        gs->ctf_respawn[i] -= dt;
        if (gs->ctf_respawn[i] <= 0.0f) {
            int slot = (i >= 2) ? 1 : 0;
            sim_ctf_reset_mech(gs, i, base_spawn(m->team, slot), base_yaw(m->team));
            gs->ctf_respawn[i] = 0.0f;
        }
    }

    if (gs->ctf_winner >= 0) return;

    for (int i = 0; i < gs->mech_count; i++) {
        Mech *m = &gs->mechs[i];
        if (!m->active || !m->alive) continue;
        int me = m->team;
        int foe = 1 - me;

        /* Enemy flag: pickup if home or dropped */
        if (gs->ctf_flag_state[foe] != FLAG_TAKEN &&
            dist_xz(m->pos, (gs->ctf_flag_state[foe] == FLAG_HOME) ? g_base_pos[foe] : gs->ctf_flag_pos[foe]) < touch) {
            gs->ctf_flag_state[foe] = FLAG_TAKEN;
            gs->ctf_carrier[foe] = i;
            gs->ctf_drop_timer[foe] = 0.0f;
            if (i == 0) ctf_msg(gs, "ENEMY FLAG TAKEN - RETURN TO BASE");
            else if (me == gs->ctf_local_team) ctf_msg(gs, "TEAMMATE HAS THE ENEMY FLAG");
            else ctf_msg(gs, "YOUR FLAG HAS BEEN TAKEN");
        }

        /* Own flag dropped: touch to return */
        if (gs->ctf_flag_state[me] == FLAG_DROPPED && dist_xz(m->pos, gs->ctf_flag_pos[me]) < touch) {
            flag_home(gs, me);
            ctf_msg(gs, (me == gs->ctf_local_team) ? "YOUR FLAG RETURNED" : "ENEMY FLAG RETURNED");
        }

        /* Capture: carrying enemy flag and standing on own base while own flag is home */
        if (gs->ctf_flag_state[foe] == FLAG_TAKEN && gs->ctf_carrier[foe] == i &&
            gs->ctf_flag_state[me] == FLAG_HOME && dist_xz(m->pos, g_base_pos[me]) < touch + 3.0f) {
            flag_home(gs, foe);
            gs->ctf_score[me]++;
            char buf[64];
            snprintf(buf, sizeof(buf), "%s CAPTURE!  BLUE %d - %d RED", me == 0 ? "BLUE" : "RED",
                     gs->ctf_score[0], gs->ctf_score[1]);
            ctf_msg(gs, buf);
            if (gs->ctf_score[me] >= gs->ctf_caps_to_win) {
                gs->ctf_winner = me;
                gs->game_over = true;
                gs->victory = (me == gs->ctf_local_team);
                gs->win_banner_timer = 0.0f;
            }
        }
    }

    /* Carried flag follows carrier; carrier lost somehow -> drop */
    for (int t = 0; t < 2; t++) {
        if (gs->ctf_flag_state[t] == FLAG_TAKEN) {
            int c = gs->ctf_carrier[t];
            if (c < 0 || c >= gs->mech_count || !gs->mechs[c].alive) {
                if (c >= 0 && c < gs->mech_count) drop_carried_flags(gs, c);
                else flag_home(gs, t);
            } else {
                gs->ctf_flag_pos[t] = gs->mechs[c].pos;
            }
        } else if (gs->ctf_flag_state[t] == FLAG_DROPPED) {
            gs->ctf_drop_timer[t] -= dt;
            if (gs->ctf_drop_timer[t] <= 0.0f) {
                flag_home(gs, t);
                ctf_msg(gs, "DROPPED FLAG RETURNED");
            }
        }
    }
}

/* ---------- CTF AI ---------- */

static bool seg_blocked_flat(Vec3 a, Vec3 b) {
    Vec3 aa = a, bb = b;
    aa.y = 4.0f;
    bb.y = 4.0f;
    return city_segment_hit(aa, bb, NULL);
}

/* Pick a heading toward goal that is not blocked by a building. */
static float steer_yaw(const Mech *m, Vec3 goal) {
    Vec3 to = vec3_sub(goal, m->pos);
    float desired = atan2f(to.x, -to.z);
    float dist = sqrtf(to.x * to.x + to.z * to.z);
    float probe = dist < 26.0f ? dist : 26.0f;
    if (probe < 2.0f) return desired;
    static const float offs[] = { 0.0f, 0.45f, -0.45f, 0.9f, -0.9f, 1.35f, -1.35f, 1.8f, -1.8f, 2.4f, -2.4f };
    for (size_t k = 0; k < sizeof(offs) / sizeof(offs[0]); k++) {
        float yaw = desired + offs[k];
        Vec3 end = { m->pos.x + sinf(yaw) * probe, 4.0f, m->pos.z - cosf(yaw) * probe };
        Vec3 start = { m->pos.x, 4.0f, m->pos.z };
        /* also check a bit to each side so the hull clears corners */
        Vec3 side = { cosf(yaw) * 4.0f, 0.0f, sinf(yaw) * 4.0f };
        if (!seg_blocked_flat(start, end) &&
            !seg_blocked_flat(vec3_add(start, side), vec3_add(end, side)) &&
            !seg_blocked_flat(vec3_sub(start, side), vec3_sub(end, side))) {
            return wrap_angle(yaw);
        }
    }
    return wrap_angle(desired + 1.6f * (m->ai_strafe_dir >= 0.0f ? 1.0f : -1.0f));
}

bool ctf_ai_input(GameState *gs, Mech *m, InputState *ai, float dt) {
    if (gs->mode != MODE_CTF) return false;
    memset(ai, 0, sizeof(*ai));
    ai->camera_set = -1;
    int me = m->team;
    int foe = 1 - me;

    bool carrying = (gs->ctf_flag_state[foe] == FLAG_TAKEN && gs->ctf_carrier[foe] == m->id);
    int enemy_carrier = (gs->ctf_flag_state[me] == FLAG_TAKEN) ? gs->ctf_carrier[me] : -1;
    int team_carrier = (gs->ctf_flag_state[foe] == FLAG_TAKEN) ? gs->ctf_carrier[foe] : -1;

    Vec3 goal;
    if (carrying) {
        goal = (gs->ctf_flag_state[me] == FLAG_HOME) ? g_base_pos[me]
             : (gs->ctf_flag_state[me] == FLAG_DROPPED ? gs->ctf_flag_pos[me] : g_base_pos[me]);
    } else if (enemy_carrier >= 0 && enemy_carrier < gs->mech_count) {
        goal = gs->mechs[enemy_carrier].pos;          /* chase the thief */
    } else if (gs->ctf_flag_state[me] == FLAG_DROPPED) {
        goal = gs->ctf_flag_pos[me];                  /* recover own flag */
    } else if (team_carrier >= 0 && team_carrier != m->id && team_carrier < gs->mech_count) {
        /* escort: stay between teammate carrier and enemy base */
        const Mech *c = &gs->mechs[team_carrier];
        goal = vec3_add(c->pos, vec3_scale(vec3_norm(vec3_sub(g_base_pos[foe], c->pos)), 22.0f));
    } else {
        goal = (gs->ctf_flag_state[foe] == FLAG_DROPPED) ? gs->ctf_flag_pos[foe] : g_base_pos[foe];
    }

    /* Nearest living opponent for combat */
    int best = -1;
    float best_d = 1e9f;
    for (int i = 0; i < gs->mech_count; i++) {
        const Mech *o = &gs->mechs[i];
        if (!o->active || !o->alive || o->team == me) continue;
        float d = dist_xz(o->pos, m->pos);
        if (d < best_d) { best_d = d; best = i; }
    }
    m->target_id = best;

    float move_yaw = steer_yaw(m, goal);
    /* Combat strafe only when close and not carrying / chasing */
    if (!carrying && best >= 0 && best_d < 50.0f && enemy_carrier < 0) {
        Vec3 to = vec3_sub(gs->mechs[best].pos, m->pos);
        float dy = atan2f(to.x, -to.z);
        float cand = wrap_angle(dy + m->ai_strafe_dir * 1.1f);
        Vec3 end = { m->pos.x + sinf(cand) * 18.0f, 4.0f, m->pos.z - cosf(cand) * 18.0f };
        if (!seg_blocked_flat((Vec3){ m->pos.x, 4.0f, m->pos.z }, end)) move_yaw = cand;
    }

    float leg_err = wrap_angle(move_yaw - m->leg_yaw);
    if (leg_err >  0.06f) ai->turn =  1.0f;
    if (leg_err < -0.06f) ai->turn = -1.0f;
    float want_thr = (fabsf(leg_err) > 1.2f) ? 0.35f : 1.0f;
    if (m->throttle < want_thr - 0.05f) ai->throttle_delta =  1.0f;
    if (m->throttle > want_thr + 0.05f) ai->throttle_delta = -1.0f;

    if (best >= 0) {
        const Mech *tgt = &gs->mechs[best];
        Vec3 eye_a = vec3_add(m->pos, (Vec3){ 0.0f, CHASSIS_SPECS[m->chassis].height * 0.85f, 0.0f });
        Vec3 eye_b = vec3_add(tgt->pos, (Vec3){ 0.0f, CHASSIS_SPECS[tgt->chassis].height * 0.55f, 0.0f });
        Vec3 to = vec3_sub(tgt->pos, m->pos);
        float dist = sqrtf(to.x * to.x + to.z * to.z);
        float desired_yaw = atan2f(to.x, -to.z);
        float aim_err = wrap_angle(desired_yaw - (m->leg_yaw + m->torso_yaw));
        ai->torso_yaw_delta = clampf(aim_err * 2.6f, -2.2f, 2.2f) * dt;
        float dyy = eye_b.y - eye_a.y;
        float desired_pitch = clampf(atan2f(dyy, dist > 1.0f ? dist : 1.0f), -0.45f, 0.45f);
        ai->pitch_delta = clampf((desired_pitch - m->pitch) * 3.2f, -1.8f, 1.8f) * dt;
        bool blocked = city_segment_hit(eye_a, eye_b, NULL);
        if (!blocked && fabsf(aim_err) < 0.22f && m->heat < 82.0f && !m->shutdown) {
            for (int w = 0; w < MAX_WEAPONS; w++) {
                const WeaponSlot *ws = &m->weapons[w];
                const WeaponSpec *sp = &WEAPON_SPECS[ws->type];
                bool has_ammo = (ws->ammo_max == 0 || ws->ammo > 0);
                if (!ws->destroyed && has_ammo && ws->cooldown <= 0.0f && dist <= sp->range_max * 0.94f) {
                    ai->fire_group[w] = true;
                    break;
                }
            }
        }
    }
    return true;
}

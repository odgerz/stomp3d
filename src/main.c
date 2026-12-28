#include "stomp3d.h"
#include <GL/gl.h>
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- Screenshot PPM Writer (glReadPixels) ---------- */

static bool save_screenshot_ppm(const char *path, int w, int h) {
    size_t row_bytes = (size_t)w * 3;
    uint8_t *buf = (uint8_t *)malloc(row_bytes * (size_t)h);
    if (!buf) return false;
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, buf);

    FILE *f = fopen(path, "wb");
    if (!f) { free(buf); return false; }
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    /* OpenGL origin is bottom-left; flip rows to top-down PPM */
    for (int y = h - 1; y >= 0; y--) {
        fwrite(buf + (size_t)y * row_bytes, 1, row_bytes, f);
    }
    fclose(f);
    free(buf);
    return true;
}

static bool parse_positive_int(const char *s, int *out) {
    if (!s || !*s) return false;
    char *endp = NULL;
    long v = strtol(s, &endp, 10);
    if (!endp || *endp != '\0' || v <= 0 || v > 16384) return false;
    if (out) *out = (int)v;
    return true;
}

/* ---------- Comprehensive Headless --self-test Suite ---------- */

static int g_pass = 0, g_fail = 0;

static void check(bool cond, const char *name) {
    if (cond) {
        g_pass++;
    } else {
        g_fail++;
        fprintf(stderr, "FAIL: %s\n", name);
    }
}

static int run_self_test(void) {
    g_pass = 0;
    g_fail = 0;

    /* 1. Math, Non-Finite Guards & Matrix Projection */
    check(fabsf(clampf(5.0f, 0.0f, 3.0f) - 3.0f) < 1e-5f, "clampf upper");
    check(fabsf(clampf(-2.0f, 0.0f, 3.0f) - 0.0f) < 1e-5f, "clampf lower");
    check(isfinite(clampf(NAN, -1.0f, 1.0f)) && fabsf(clampf(NAN, -1.0f, 1.0f)) < 1e-5f, "clampf NaN -> 0");
    check(isfinite(clampf(NAN, 2.0f, 5.0f)) && fabsf(clampf(NAN, 2.0f, 5.0f) - 2.0f) < 1e-5f, "clampf NaN clamped to [lo,hi]");
    check(fabsf(wrap_angle(3.0f * PI_F) - PI_F) < 1e-4f || fabsf(wrap_angle(3.0f * PI_F) + PI_F) < 1e-4f, "wrap_angle 3pi");
    check(fabsf(wrap_angle(-2.5f * PI_F) + 0.5f * PI_F) < 1e-4f, "wrap_angle -2.5pi");
    check(isfinite(wrap_angle(INFINITY)) && wrap_angle(INFINITY) == 0.0f, "wrap_angle +Inf safe");
    check(isfinite(wrap_angle(-INFINITY)) && wrap_angle(-INFINITY) == 0.0f, "wrap_angle -Inf safe");
    check(isfinite(wrap_angle(NAN)) && wrap_angle(NAN) == 0.0f, "wrap_angle NaN safe");
    float wa_big = wrap_angle(1e20f);
    check(isfinite(wa_big) && wa_big >= -PI_F - 1e-3f && wa_big <= PI_F + 1e-3f, "wrap_angle 1e20 finite");

    Vec3 a = {1.0f, 2.0f, 3.0f}, b = {4.0f, 5.0f, 6.0f};
    check(fabsf(vec3_dot(a, b) - 32.0f) < 1e-5f, "vec3_dot");
    Vec3 cr = vec3_cross((Vec3){1,0,0}, (Vec3){0,1,0});
    check(fabsf(cr.z - 1.0f) < 1e-5f, "vec3_cross");
    check(fabsf(vec3_len(vec3_norm(a)) - 1.0f) < 1e-5f, "vec3_norm");
    Mat4 proj = mat4_perspective(60.0f, 16.0f/9.0f, 0.5f, 500.0f);
    Mat4 view = mat4_lookat((Vec3){0, 5, 20}, (Vec3){0, 5, 0}, (Vec3){0, 1, 0});
    float sx = 0, sy = 0, sz = 0;
    check(mat4_project((Vec3){0, 5, 0}, view, proj, 1280, 720, &sx, &sy, &sz), "mat4_project in front");
    check(fabsf(sx - 640.0f) < 2.0f && fabsf(sy - 360.0f) < 2.0f, "mat4_project center screen");
    check(!mat4_project((Vec3){0, 5, 40}, view, proj, 1280, 720, &sx, &sy, &sz), "mat4_project behind rejected");

    /* 2. Terrain Heightfield & Normals across all 4 Biomes */
    for (int bi = 0; bi < BIOME_COUNT; bi++) {
        float h0 = sim_terrain_height(0.0f, 0.0f, (BiomeId)bi);
        float h1 = sim_terrain_height(265.0f, 0.0f, (BiomeId)bi);
        Vec3  n0 = sim_terrain_normal(12.0f, -18.0f, (BiomeId)bi);
        check(isfinite(h0) && isfinite(h1), "terrain finite");
        check(h1 > h0, "terrain outer rim rises");
        check(n0.y > 0.5f && fabsf(vec3_len(n0) - 1.0f) < 1e-4f, "terrain normal unit upward");
    }

    /* 3. Chassis & Weapon Tables (7 original chassis, 7 original weapons) */
    for (int c = 0; c < CHASSIS_COUNT; c++) {
        check(CHASSIS_SPECS[c].tonnage >= 35 && CHASSIS_SPECS[c].tonnage <= 110, "chassis tonnage valid");
        check(CHASSIS_SPECS[c].armor[ZONE_CT] > 0.0f && CHASSIS_SPECS[c].internal[ZONE_CT] > 0.0f, "chassis CT armor/int");
    }
    for (int w = 0; w < WPN_COUNT; w++) {
        check(WEAPON_SPECS[w].damage > 0.0f && WEAPON_SPECS[w].range_max >= WEAPON_SPECS[w].range_opt, "weapon spec valid");
    }

    /* 4. 8-Zone Paper Doll, Hit Zone Geometry & Inward Damage Transfer */
    GameState gs;
    sim_init(&gs, MODE_DUEL, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
    check(gs.mech_count == 2, "duel spawns 2 mechs");
    check(fabsf(sim_mech_armor_pct(&gs.mechs[0]) - 1.0f) < 1e-4f, "initial armor 100%");
    check(fabsf(sim_mech_internal_pct(&gs.mechs[0]) - 1.0f) < 1e-4f, "initial internal 100%");

    Mech *tgt = &gs.mechs[1];
    tgt->leg_yaw = 0.0f; tgt->torso_yaw = 0.0f;
    check(sim_compute_hit_zone(tgt, (Vec3){0, 0, 1}, 0.92f) == ZONE_HD, "hit zone HD");
    check(sim_compute_hit_zone(tgt, (Vec3){0, 0, 1}, 0.60f) == ZONE_CT, "hit zone CT");
    check(sim_compute_hit_zone(tgt, (Vec3){1, 0, 0}, 0.60f) == ZONE_LA, "hit zone LA from left");
    check(sim_compute_hit_zone(tgt, (Vec3){-1, 0, 0}, 0.60f) == ZONE_RA, "hit zone RA from right");
    check(sim_compute_hit_zone(tgt, (Vec3){1, 0, 0}, 0.20f) == ZONE_LL, "hit zone LL");
    check(sim_compute_hit_zone(tgt, (Vec3){-1, 0, 0}, 0.20f) == ZONE_RL, "hit zone RL");

    /* Overkill LA -> transfers into LT, and blowing LT NEVER revives LA weapon! */
    float la_tot = tgt->armor[ZONE_LA] + tgt->internal[ZONE_LA];
    float lt_arm_before = tgt->armor[ZONE_LT];
    sim_apply_damage(&gs, tgt, &gs.mechs[0], ZONE_LA, la_tot + 15.0f);
    check(tgt->armor[ZONE_LA] == 0.0f && tgt->internal[ZONE_LA] == 0.0f, "LA destroyed");
    check(fabsf(tgt->armor[ZONE_LT] - (lt_arm_before - 15.0f)) < 1e-3f, "LA overflow transfers inward to LT");
    check(tgt->weapons[0].destroyed, "LA destruction destroys left arm weapon");
    check(tgt->alive, "LA destruction alone does not kill mech");

    float lt_rem = tgt->armor[ZONE_LT] + tgt->internal[ZONE_LT];
    sim_apply_damage(&gs, tgt, &gs.mechs[0], ZONE_LT, lt_rem + 2.0f);
    check(tgt->weapons[0].destroyed, "LT destruction never revives destroyed LA weapon");
    check(tgt->weapons[2].destroyed, "LT destruction destroys left torso weapon");

    /* Blowing CT kills mech and spawns debris */
    sim_apply_damage(&gs, tgt, &gs.mechs[0], ZONE_CT, 500.0f);
    check(!tgt->alive, "CT destruction kills mech");
    check(gs.kills == 1 && gs.score > 0, "kill increments kills & score");
    int active_deb = 0;
    for (int i = 0; i < MAX_DEBRIS; i++) if (gs.debris[i].active) active_deb++;
    check(active_deb >= 20, "kill spawns debris burst");

    /* 5. Weapons, Heat, Thermal Shutdown & Override */
    sim_init(&gs, MODE_DUEL, BIOME_MARTIAN, CHASSIS_ANVIL);
    Mech *p = &gs.mechs[0];
    check(sim_fire_weapon(&gs, p, 0), "fire PLASMA-C succeeds");
    check(p->heat > 10.0f, "firing increases heat");
    check(!sim_fire_weapon(&gs, p, 0), "cooldown blocks immediate refire");

    p->heat = 105.0f;
    InputState in;
    memset(&in, 0, sizeof(in)); in.camera_set = -1;
    sim_step(&gs, &in, 0.016f);
    check(p->shutdown, "heat >= 100 triggers reactor shutdown");
    check(!sim_fire_weapon(&gs, p, 1), "shutdown blocks weapon fire");

    p->shutdown = false;
    p->override_heat = true;
    p->heat = 108.0f;
    float ct_before = p->internal[ZONE_CT];
    sim_step(&gs, &in, 0.05f);
    check(!p->shutdown, "override prevents shutdown");
    check(p->internal[ZONE_CT] < ct_before, "override bleeds CT internal heat damage");

    /* 6. Jump Jets & Seeker Lock */
    sim_init(&gs, MODE_DUEL, BIOME_DUSK_SNOW, CHASSIS_KESTREL);
    p = &gs.mechs[0];
    float fuel0 = p->jump_fuel;
    memset(&in, 0, sizeof(in)); in.camera_set = -1; in.jump = true;
    for (int k = 0; k < 15; k++) sim_step(&gs, &in, 0.016f);
    check(p->jump_fuel < fuel0 && p->pos.y > sim_terrain_height(p->pos.x, p->pos.z, gs.biome), "jump jets lift mech & consume fuel");

    /* Seeker lock when aimed directly at target */
    sim_init(&gs, MODE_DUEL, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
    gs.mechs[0].pos = (Vec3){0, 0, 50};
    gs.mechs[1].pos = (Vec3){0, 0, -50};
    gs.mechs[0].leg_yaw = 0.0f; gs.mechs[0].torso_yaw = 0.0f; gs.mechs[0].pitch = 0.0f;
    memset(&in, 0, sizeof(in)); in.camera_set = -1;
    for (int k = 0; k < 90; k++) sim_step(&gs, &in, 0.016f);
    check(gs.mechs[0].seeker_locked, "aiming at enemy achieves Seeker lock");

    /* 7. Camera Mode Cycling (Cockpit -> HUD-Only -> Chase) */
    check(gs.cam_mode == CAM_COCKPIT, "default cam is CAM_COCKPIT");
    in.camera_cycle = true;
    sim_step(&gs, &in, 0.016f);
    check(gs.cam_mode == CAM_HUD_ONLY, "V cycles to CAM_HUD_ONLY");
    sim_step(&gs, &in, 0.016f);
    check(gs.cam_mode == CAM_CHASE, "V cycles to CAM_CHASE");
    in.camera_cycle = false; in.camera_set = CAM_COCKPIT;
    sim_step(&gs, &in, 0.016f);
    check(gs.cam_mode == CAM_COCKPIT, "F1 sets CAM_COCKPIT");

    /* 8. Hori Fighting Stick Mini Input Mapping */
    InputState fs;
    memset(&fs, 0, sizeof(fs));
    input_map_fightstick(SDL_HAT_UP | SDL_HAT_RIGHT, 0, 0, (1u<<0) | (1u<<4) | (1u<<5) | (1u<<6) | (1u<<7) | (1u<<9), &fs);
    check(fs.throttle_delta > 0.5f, "fightstick hat UP -> throttle+");
    check(fs.turn > 0.5f, "fightstick hat RIGHT -> turn+");
    check(fs.fire_group[0], "fightstick btn 0 -> group 1");
    check(fs.fire_alpha, "fightstick btn 4 -> alpha");
    check(fs.jump, "fightstick btn 5 -> jump");
    check(fs.target_cycle, "fightstick btn 6 -> target cycle");
    check(fs.override_toggle, "fightstick btn 7 -> thermal override");
    check(fs.pause_toggle, "fightstick btn 9 -> pause");

    memset(&fs, 0, sizeof(fs));
    input_map_fightstick(0, -24000, 24000, (1u<<1) | (1u<<2) | (1u<<3), &fs);
    check(fs.turn < -0.5f && fs.throttle_delta < -0.5f, "fightstick digital/analog axes work");
    check(fs.fire_group[1] && fs.fire_group[2] && fs.fire_group[3], "fightstick btns 1-3 -> groups 2-4");

    /* 9. Network Spec Validation, Packet Round-Trip & Non-Finite Rejection */
    char hbuf[128]; int port = 0; bool isu = false;
    check(net_parse_spec("7777", false, hbuf, sizeof(hbuf), &port, &isu) && port == 7777, "net_parse_spec port-only");
    check(net_parse_spec("127.0.0.1:9999", false, hbuf, sizeof(hbuf), &port, &isu) && port == 9999 && strcmp(hbuf, "127.0.0.1") == 0, "net_parse_spec host:port");
    check(net_parse_spec("/tmp/mecha.sock", true, hbuf, sizeof(hbuf), &port, &isu) && isu, "net_parse_spec unix sock");
    check(!net_parse_spec("abc", false, hbuf, sizeof(hbuf), &port, &isu), "net_parse_spec rejects abc");
    check(!net_parse_spec("127.0.0.1:99999", false, hbuf, sizeof(hbuf), &port, &isu), "net_parse_spec rejects port 99999");
    check(!net_parse_spec("127.0.0.1:-1", false, hbuf, sizeof(hbuf), &port, &isu), "net_parse_spec rejects negative port");
    check(!net_parse_spec("127.0.0.1:0", false, hbuf, sizeof(hbuf), &port, &isu), "net_parse_spec rejects port 0");

    char pkt[512];
    InputState in_tx, in_rx;
    memset(&in_tx, 0, sizeof(in_tx));
    in_tx.throttle_delta = 0.75f; in_tx.turn = -0.50f; in_tx.fire_group[0] = true; in_tx.jump = true;
    int len = net_encode_input(&in_tx, pkt, sizeof(pkt));
    check(len > 0 && net_decode_input(pkt, &in_rx), "net input encode/decode");
    check(fabsf(in_rx.throttle_delta - 0.75f) < 0.02f && in_rx.fire_group[0] && in_rx.jump, "net input fields preserved");
    check(!net_decode_input("I nan 0 0 0 0", &in_rx), "net_decode_input rejects NaN");
    check(!net_decode_input("I inf 0 0 0 0", &in_rx), "net_decode_input rejects Inf");

    GameState gs2;
    sim_init(&gs2, MODE_LAN_DUEL, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
    gs.mechs[0].pos = (Vec3){12.5f, 1.0f, -24.5f};
    len = net_encode_state(&gs, pkt, sizeof(pkt));
    check(len > 0 && net_decode_state(pkt, &gs2), "net state encode/decode");
    check(fabsf(gs2.mechs[1].pos.x - 12.5f) < 0.05f && fabsf(gs2.mechs[1].pos.z + 24.5f) < 0.05f, "net state pos round-trip");
    check(!net_decode_state("S 0 0 0 0 0 0 1 0 0 0 inf 0 0 1 0 0", &gs2), "net_decode_state rejects Inf");
    check(!net_decode_state("S nan 0 0 0 0 0 1 0 0 0 0 0 0 1 0 0", &gs2), "net_decode_state rejects NaN");

    /* Remote P2 jump input applies cleanly on host */
    sim_init(&gs2, MODE_LAN_DUEL, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
    gs2.net_role = NET_HOST;
    gs2.has_remote_in = true;
    memset(&gs2.remote_in, 0, sizeof(gs2.remote_in));
    gs2.remote_in.camera_set = -1;
    gs2.remote_in.jump = true;
    float p2_fuel0 = gs2.mechs[1].jump_fuel;
    memset(&in, 0, sizeof(in)); in.camera_set = -1;
    for (int k = 0; k < 15; k++) sim_step(&gs2, &in, 0.016f);
    check(gs2.mechs[1].jump_fuel < p2_fuel0 &&
          gs2.mechs[1].pos.y > sim_terrain_height(gs2.mechs[1].pos.x, gs2.mechs[1].pos.z, gs2.biome),
          "remote P2 jump input lifts mech & consumes fuel");

    /* 10. Wave Unlocks & Hidden --dev Mode (pure in-memory, zero $HOME writes) */
    GameState gsu;
    sim_init(&gsu, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
    check(sim_chassis_unlocked(&gsu, CHASSIS_ANVIL), "ANVIL-75 unlocked by default");
    check(!sim_chassis_unlocked(&gsu, CHASSIS_MANTIS), "MANTIS-60 locked initially");
    check(!sim_chassis_unlocked(&gsu, CHASSIS_SIEGE), "SIEGE-110 locked initially");
    check(!sim_chassis_unlocked(&gsu, CHASSIS_ONYX), "ONYX-35 locked initially");
    sim_apply_wave_clear_unlocks(&gsu, 2, false);
    check((gsu.unlock_flags & UNLOCK_STEALTH) != 0 && !sim_chassis_unlocked(&gsu, CHASSIS_MANTIS), "Wave 2 unlocks Stealth Black");
    sim_apply_wave_clear_unlocks(&gsu, 3, false);
    check(sim_chassis_unlocked(&gsu, CHASSIS_MANTIS) && !sim_chassis_unlocked(&gsu, CHASSIS_SIEGE), "Wave 3 unlocks MANTIS-60");
    sim_apply_wave_clear_unlocks(&gsu, 5, false);
    check(sim_chassis_unlocked(&gsu, CHASSIS_SIEGE) && !sim_chassis_unlocked(&gsu, CHASSIS_ONYX), "Wave 5 unlocks SIEGE-110");
    sim_apply_wave_clear_unlocks(&gsu, 7, false);
    check(sim_chassis_unlocked(&gsu, CHASSIS_ONYX), "Wave 7 unlocks ONYX-35");

    GameState gsd;
    sim_init(&gsd, MODE_DUEL, BIOME_DUSK_SNOW, CHASSIS_ONYX);
    gsd.dev_mode = true;
    gsd.unlock_flags = UNLOCK_ALL;
    gsd.dev_invuln = true;
    sim_start_mode(&gsd, MODE_DUEL);
    check(sim_chassis_unlocked(&gsd, CHASSIS_ONYX), "dev mode unlocks ONYX-35 immediately");
    int ammo_before = gsd.mechs[0].weapons[2].ammo;
    check(sim_fire_weapon(&gsd, &gsd.mechs[0], 2), "dev mode fires seeker");
    check(gsd.mechs[0].weapons[2].ammo == ammo_before, "dev mode grants infinite ammo");
    float arm_before = gsd.mechs[0].armor[ZONE_CT];
    sim_apply_damage(&gsd, &gsd.mechs[0], &gsd.mechs[1], ZONE_CT, 50.0f);
    check(gsd.mechs[0].armor[ZONE_CT] == arm_before, "dev mode invuln blocks damage");

    /* 11. Wave, Skirmish & Endless Demo Mode AI Engagement */
    sim_init(&gs, MODE_WAVE, BIOME_CANYON, CHASSIS_ORBITAL);
    check(gs.mech_count == 3, "wave 1 spawns player + 2 enemies");
    sim_init(&gs, MODE_SKIRMISH, BIOME_NIGHT, CHASSIS_MONOLITH);
    check(gs.mech_count == 5, "skirmish spawns 2v3 lance");

    sim_init(&gs, MODE_DEMO, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
    memset(&in, 0, sizeof(in)); in.camera_set = -1;
    /* Kill wave 1 enemy and verify wave 2 spawns and both AI mechs engage & fire! */
    sim_apply_damage(&gs, &gs.mechs[1], &gs.mechs[0], ZONE_CT, 999.0f);
    sim_step(&gs, &in, 0.016f);
    check(gs.wave_num == 2 && gs.mech_count >= 2 && gs.mechs[1].alive, "demo mode respawns wave 2 after kill");
    float d0 = vec3_len(vec3_sub(gs.mechs[1].pos, gs.mechs[0].pos));
    bool traded_fire = false;
    for (int k = 0; k < 240; k++) {
        sim_step(&gs, &in, 0.02f);
        if (gs.mechs[0].heat > 2.0f || gs.mechs[1].heat > 2.0f) traded_fire = true;
    }
    float d1 = vec3_len(vec3_sub(gs.mechs[1].pos, gs.mechs[0].pos));
    check(d1 < d0 || traded_fire, "demo wave 2 AI closes distance & engages without stalling");

    printf("stomp3d --self-test: %d/%d passed (%d failed)\n", g_pass, g_pass + g_fail, g_fail);
    return (g_fail == 0) ? 0 : 1;
}

static void print_help(void) {
    printf(
        "stomp3d %s - Native Linux Flat-Shaded OpenGL Mech Simulator\n"
        "Usage: stomp3d [OPTIONS]\n"
        "  --help                          Show this help\n"
        "  --version                       Print version\n"
        "  --self-test                     Run headless C unit tests\n"
        "  --demo                          Boot straight into Demo mode (ungrabbed mouse)\n"
        "  --mode <title|duel|wave|skirmish|demo>\n"
        "  --biome <snow|martian|canyon|night>\n"
        "  --chassis <kestrel|orbital|anvil|monolith|mantis|siege|onyx>\n"
        "  --cam <cockpit|hud|chase>       Initial camera mode\n"
        "  --wireframe                     Pure retro vector wireframe mode\n"
        "  --mute                          Disable procedural SDL2 audio\n"
        "  --fullscreen                    Start in fullscreen\n"
        "  --width <W> --height <H>        Window size (default 1280x720, > 0)\n"
        "  --host [addr:]port              Host 1v1 LAN TCP duel\n"
        "  --join host:port                Join 1v1 LAN TCP duel\n"
        "  --2p-bridge <unix_path|host:port>  2P plain-text (I/S) bot bridge\n"
        "  --screenshot <file.ppm> --screenshot-scene <title|cockpit|chase|onyx> --screenshot-frames <N>\n"
        "In-game keys: WASD:Move  Mouse/QE:Torso  1-4/LMB:Fire  Space:Alpha  Shift:Jets  V/F1-F3:Cam  F4:Wire  F8:MOUSE\n",
        STOMP3D_VERSION
    );
}

int main(int argc, char **argv) {
    GameMode   start_mode      = MODE_TITLE;
    BiomeId    start_biome     = BIOME_DUSK_SNOW;
    ChassisId  start_chassis   = CHASSIS_ANVIL;
    bool       chassis_set     = false;
    CameraMode start_cam       = CAM_COCKPIT;
    bool wireframe  = false;
    bool muted      = false;
    bool fullscreen = false;
    bool dev_mode   = false;
    int  win_w      = 1280;
    int  win_h      = 720;

    const char *host_spec   = NULL;
    const char *join_spec   = NULL;
    const char *bridge_spec = NULL;
    const char *shot_path   = NULL;
    const char *shot_scene  = "cockpit";
    int         shot_frames = 3;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_help();
            return 0;
        } else if (strcmp(argv[i], "--version") == 0) {
            printf("stomp3d %s\n", STOMP3D_VERSION);
            return 0;
        } else if (strcmp(argv[i], "--self-test") == 0) {
            return run_self_test();
        } else if (strcmp(argv[i], "--dev") == 0) {
            dev_mode = true;
        } else if (strcmp(argv[i], "--demo") == 0) {
            start_mode = MODE_DEMO;
        } else if (strcmp(argv[i], "--wireframe") == 0) {
            wireframe = true;
        } else if (strcmp(argv[i], "--mute") == 0) {
            muted = true;
        } else if (strcmp(argv[i], "--fullscreen") == 0) {
            fullscreen = true;
        } else if (strcmp(argv[i], "--width") == 0 && i + 1 < argc) {
            if (!parse_positive_int(argv[++i], &win_w)) {
                fprintf(stderr, "Error: --width must be a positive integer\n");
                return 2;
            }
        } else if (strcmp(argv[i], "--height") == 0 && i + 1 < argc) {
            if (!parse_positive_int(argv[++i], &win_h)) {
                fprintf(stderr, "Error: --height must be a positive integer\n");
                return 2;
            }
        } else if (strcmp(argv[i], "--mode") == 0 && i + 1 < argc) {
            const char *m = argv[++i];
            if (strcmp(m, "title") == 0)         start_mode = MODE_TITLE;
            else if (strcmp(m, "duel") == 0)     start_mode = MODE_DUEL;
            else if (strcmp(m, "wave") == 0)     start_mode = MODE_WAVE;
            else if (strcmp(m, "skirmish") == 0) start_mode = MODE_SKIRMISH;
            else if (strcmp(m, "demo") == 0)     start_mode = MODE_DEMO;
            else { fprintf(stderr, "Unknown --mode: %s\n", m); return 2; }
        } else if (strcmp(argv[i], "--biome") == 0 && i + 1 < argc) {
            const char *b = argv[++i];
            if (strcmp(b, "snow") == 0 || strcmp(b, "arctic") == 0) start_biome = BIOME_DUSK_SNOW;
            else if (strcmp(b, "martian") == 0) start_biome = BIOME_MARTIAN;
            else if (strcmp(b, "canyon") == 0)  start_biome = BIOME_CANYON;
            else if (strcmp(b, "night") == 0)   start_biome = BIOME_NIGHT;
            else { fprintf(stderr, "Unknown --biome: %s\n", b); return 2; }
        } else if (strcmp(argv[i], "--chassis") == 0 && i + 1 < argc) {
            const char *c = argv[++i];
            chassis_set = true;
            if (strcmp(c, "kestrel") == 0)       start_chassis = CHASSIS_KESTREL;
            else if (strcmp(c, "orbital") == 0)  start_chassis = CHASSIS_ORBITAL;
            else if (strcmp(c, "anvil") == 0)    start_chassis = CHASSIS_ANVIL;
            else if (strcmp(c, "monolith") == 0) start_chassis = CHASSIS_MONOLITH;
            else if (strcmp(c, "mantis") == 0)   start_chassis = CHASSIS_MANTIS;
            else if (strcmp(c, "siege") == 0)    start_chassis = CHASSIS_SIEGE;
            else if (strcmp(c, "onyx") == 0)     start_chassis = CHASSIS_ONYX;
            else { fprintf(stderr, "Unknown --chassis: %s\n", c); return 2; }
        } else if (strcmp(argv[i], "--cam") == 0 && i + 1 < argc) {
            const char *cm = argv[++i];
            if (strcmp(cm, "cockpit") == 0)    start_cam = CAM_COCKPIT;
            else if (strcmp(cm, "hud") == 0)   start_cam = CAM_HUD_ONLY;
            else if (strcmp(cm, "chase") == 0) start_cam = CAM_CHASE;
            else { fprintf(stderr, "Unknown --cam: %s\n", cm); return 2; }
        } else if (strcmp(argv[i], "--host") == 0 && i + 1 < argc) {
            host_spec = argv[++i];
        } else if (strcmp(argv[i], "--join") == 0 && i + 1 < argc) {
            join_spec = argv[++i];
        } else if (strcmp(argv[i], "--2p-bridge") == 0 && i + 1 < argc) {
            bridge_spec = argv[++i];
        } else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            shot_path = argv[++i];
        } else if (strcmp(argv[i], "--screenshot-scene") == 0 && i + 1 < argc) {
            shot_scene = argv[++i];
        } else if (strcmp(argv[i], "--screenshot-frames") == 0 && i + 1 < argc) {
            shot_frames = atoi(argv[++i]);
        } else {
            fprintf(stderr, "Unknown or incomplete argument: %s\n", argv[i]);
            return 2;
        }
    }

    if (dev_mode && !chassis_set) {
        start_chassis = CHASSIS_ONYX;
    }

    int net_flags = (host_spec ? 1 : 0) + (join_spec ? 1 : 0) + (bridge_spec ? 1 : 0);
    if (net_flags > 1) {
        fprintf(stderr, "Error: --host, --join, and --2p-bridge are mutually exclusive.\n");
        return 2;
    }

    NetContext nc;
    net_init(&nc);
    if (host_spec) {
        if (!net_start_host(&nc, host_spec)) {
            fprintf(stderr, "Error: %s ('%s')\n", nc.status, host_spec);
            return 2;
        }
        start_mode = MODE_LAN_DUEL;
    } else if (join_spec) {
        if (!net_start_join(&nc, join_spec)) {
            fprintf(stderr, "Error: %s ('%s')\n", nc.status, join_spec);
            return 2;
        }
        start_mode = MODE_LAN_DUEL;
    } else if (bridge_spec) {
        if (!net_start_bridge(&nc, bridge_spec)) {
            fprintf(stderr, "Error: %s ('%s')\n", nc.status, bridge_spec);
            return 2;
        }
        start_mode = MODE_LAN_DUEL;
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        net_close(&nc);
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);

    uint32_t wflags = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_SHOWN;
    if (fullscreen) wflags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

    SDL_Window *win = SDL_CreateWindow("STOMP3D - Mech Combat Simulator",
                                       SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       win_w, win_h, wflags);
    if (!win) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        net_close(&nc);
        return 1;
    }

    SDL_GLContext glctx = SDL_GL_CreateContext(win);
    if (!glctx) {
        fprintf(stderr, "SDL_GL_CreateContext failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        net_close(&nc);
        return 1;
    }
    SDL_GL_SetSwapInterval(shot_path ? 0 : 1);

    render_init_gl();
    input_init();
    audio_init(muted || shot_path != NULL);

    GameState gs;
    sim_init(&gs, MODE_TITLE, start_biome, start_chassis);
    if (!shot_path) {
        sim_load_unlocks(&gs);
    }
    if (dev_mode) {
        gs.dev_mode     = true;
        gs.unlock_flags = UNLOCK_ALL;
    }
    if (!sim_chassis_unlocked(&gs, start_chassis) && !shot_path) {
        start_chassis = CHASSIS_ANVIL;
        gs.player_chassis = start_chassis;
    }
    gs.wireframe = wireframe;
    gs.cam_mode  = start_cam;
    gs.net_role  = nc.role;
    if (start_mode != MODE_TITLE) {
        sim_start_mode(&gs, start_mode);
    }

    if (shot_path) {
        if (strcmp(shot_scene, "title") == 0) {
            sim_init(&gs, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
            gs.sim_time = 0.8f;
        } else if (strcmp(shot_scene, "onyx") == 0) {
            sim_setup_screenshot_onyx(&gs);
        } else if (strcmp(shot_scene, "chase") == 0) {
            sim_setup_screenshot_cockpit(&gs);
            gs.cam_mode = CAM_CHASE;
        } else {
            sim_setup_screenshot_cockpit(&gs);
            gs.cam_mode = CAM_COCKPIT;
        }
        gs.wireframe = wireframe;
        InputState dummy;
        memset(&dummy, 0, sizeof(dummy));
        dummy.camera_set = -1;
        snprintf(dummy.stick_name, sizeof(dummy.stick_name), "NONE (KB+MOUSE)");

        if (shot_frames < 1) shot_frames = 1;
        for (int f = 0; f < shot_frames; f++) {
            int cw, ch;
            SDL_GetWindowSize(win, &cw, &ch);
            if (gs.mode == MODE_TITLE) {
                render_title_turntable(&gs, cw, ch);
                hud_draw_title(&gs, &dummy, cw, ch);
            } else {
                render_frame(&gs, cw, ch);
                hud_draw_cockpit(&gs, &dummy, cw, ch);
            }
            if (f == shot_frames - 1) {
                if (!save_screenshot_ppm(shot_path, cw, ch)) {
                    fprintf(stderr, "Failed to write screenshot: %s\n", shot_path);
                }
            }
            SDL_GL_SwapWindow(win);
        }
        audio_shutdown();
        input_shutdown();
        net_close(&nc);
        SDL_GL_DeleteContext(glctx);
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 0;
    }

    /* Interactive Main Loop */
    bool running         = true;
    uint32_t prev_ticks  = SDL_GetTicks();
    bool mouse_captured  = false;
    bool mouse_grab_user = true;
    bool window_focused  = true;

    while (running) {
        uint32_t now = SDL_GetTicks();
        float dt = (float)(now - prev_ticks) * 0.001f;
        prev_ticks = now;
        if (dt > 0.05f) dt = 0.05f;

        bool in_combat = (gs.mode != MODE_TITLE && !gs.paused && !gs.game_over);
        bool want_grab = (in_combat && gs.mode != MODE_DEMO && mouse_grab_user && window_focused);
        if (want_grab != mouse_captured) {
            SDL_SetRelativeMouseMode(want_grab ? SDL_TRUE : SDL_FALSE);
            mouse_captured = want_grab;
        }

        InputState in;
        bool quit_req = false;
        input_poll(&in, in_combat, &quit_req);
        if (quit_req) running = false;

        if (in.focus_lost)   window_focused = false;
        if (in.focus_gained) window_focused = true;
        if (in.mouse_grab_toggle && gs.mode != MODE_DEMO) {
            mouse_grab_user = !mouse_grab_user;
            snprintf(gs.hud_msg, sizeof(gs.hud_msg),
                     mouse_grab_user ? "MOUSE GRAB: ON" : "MOUSE GRAB: OFF (F8)");
            gs.hud_msg_timer = 1.8f;
        }

        GameMode prev_mode = gs.mode;
        if (in.menu_back) {
            if (gs.mode == MODE_TITLE) {
                running = false;
            } else if (gs.paused || gs.game_over) {
                sim_start_mode(&gs, MODE_TITLE);
            } else {
                gs.paused = true;
            }
        }

        net_poll(&nc, &gs, &in, dt);
        sim_step(&gs, &in, dt);

        /* Returning to Title cleanly closes any active LAN/bridge socket */
        if (prev_mode != MODE_TITLE && gs.mode == MODE_TITLE && nc.role != NET_NONE) {
            net_close(&nc);
            gs.net_role      = NET_NONE;
            gs.net_connected = false;
            snprintf(gs.net_status, sizeof(gs.net_status), "OFFLINE");
        }

        audio_play_mask(gs.sfx_mask);

        int cw, ch;
        SDL_GetWindowSize(win, &cw, &ch);
        if (gs.mode == MODE_TITLE) {
            render_title_turntable(&gs, cw, ch);
            hud_draw_title(&gs, &in, cw, ch);
        } else {
            render_frame(&gs, cw, ch);
            hud_draw_cockpit(&gs, &in, cw, ch);
        }
        SDL_GL_SwapWindow(win);
    }

    audio_shutdown();
    input_shutdown();
    net_close(&nc);
    SDL_GL_DeleteContext(glctx);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}

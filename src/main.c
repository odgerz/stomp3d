#include "stomp3d.h"
#include <GL/gl.h>
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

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
        if (bi == BIOME_CITY) check(h1 == 0.0f && h0 == 0.0f, "city ground is flat");
        else check(h1 > h0, "terrain outer rim rises");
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


    /* 12. v1.1 Mission file parser, fallback, credits persistence (isolated temp profile) */
    {
        Campaign cp;
        const char *good =
            "# comment\n"
            "[mission]\n"
            "id = 1\n"
            "title = BORDER RECON ; trailing comment\n"
            "sector = RED CANYON\n"
            "sky = DUSK\n"
            "objective = ELIMINATE\n"
            "credits = 1500\n"
            "briefing = Patrol sensors picked up hostile recon lances.\n"
            "briefing2 = Sweep the basin.\n"
            "debrief = Sector clear.\n"
            "enemy = KESTREL-35, 1\n"
            "enemy = ORBITAL-50, 1\n"
            "\n"
            "[mission]\n"
            "id = 2\n"
            "title = HOLD\n"
            "sky = night\n"
            "objective = survive\n"
            "time_limit = 75\n"
            "credits = 2000\n"
            "enemy = 1, ANVIL-75, 2\n"
            "enemy = 2, kestrel, 1\n"
            "[mission]\n"
            "id = 3\n"
            "sky = ASH\n"
            "objective = BOSS\n"
            "boss = SIEGE-110\n"
            "enemy = MONOLITH-100, 1\n";
        int n = mission_parse_text(good, &cp);
        check(n == 3 && cp.count == 3, "mission parser reads 3 missions");
        check(cp.warnings == 0, "mission parser clean file has no warnings");
        check(cp.missions[0].id == 1 && strcmp(cp.missions[0].title, "BORDER RECON") == 0, "mission title parsed, inline comment stripped");
        check(strcmp(cp.missions[0].sector, "RED CANYON") == 0, "mission sector parsed");
        check(cp.missions[0].sky == BIOME_DUSK_SNOW && cp.missions[0].credits == 1500, "mission sky + credits parsed");
        check(cp.missions[0].briefing_lines == 2 && cp.missions[0].debrief_lines == 1, "mission briefing/debrief lines parsed");
        check(cp.missions[0].enemy_lines == 2 && cp.missions[0].enemies[1].chassis == CHASSIS_ORBITAL, "mission enemy lines parsed");
        check(cp.missions[1].objective == OBJ_SURVIVE && fabsf(cp.missions[1].time_limit - 75.0f) < 1e-3f, "SURVIVE + time_limit parsed");
        check(cp.missions[1].sky == BIOME_NIGHT, "sky is case-insensitive");
        check(cp.missions[1].enemies[0].wave == 1 && cp.missions[1].enemies[0].count == 2 && cp.missions[1].enemies[1].wave == 2, "WAVE, CHASSIS, COUNT parsed");
        check(cp.missions[1].enemies[1].chassis == CHASSIS_KESTREL, "short chassis name accepted");
        check(cp.missions[2].objective == OBJ_BOSS && cp.missions[2].has_boss && cp.missions[2].boss == CHASSIS_SIEGE, "BOSS chassis parsed");
        check(cp.missions[2].sky == BIOME_ASH, "ASH sky parsed");
        check(mission_find_id(&cp, 3) == 2 && mission_find_id(&cp, 99) == -1, "mission_find_id");

        const char *bad =
            "enemy = KESTREL-35, 1\n"          /* key outside a section */
            "[mission]\n"
            "id = abc\n"
            "sky = PURPLE\n"
            "objective = DANCE\n"
            "credits = -5\n"
            "time_limit = nan\n"
            "warp = 9\n"
            "this line has no equals\n"
            "enemy = NOT-A-CHASSIS, 2\n"
            "enemy = ORBITAL-50\n"
            "enemy = ORBITAL-50, zero\n"
            "boss = MYSTERY-1\n"
            "enemy = ANVIL-75, 99\n"
            "[weird]\n"
            "title = IGNORED\n"
            "[mission]\n"
            "title = NO ENEMIES\n";
        n = mission_parse_text(bad, &cp);
        check(n == 2, "malformed file still yields its mission blocks");
        check(cp.warnings >= 10, "malformed lines counted as warnings");
        check(cp.missions[0].enemy_lines == 1 && cp.missions[0].enemies[0].chassis == CHASSIS_ANVIL, "unknown chassis skipped, valid enemy kept");
        check(cp.missions[0].enemies[0].count == 8, "enemy count clamped to 8");
        check(cp.missions[0].credits == 1000 && cp.missions[0].objective == OBJ_ELIMINATE, "bad credits/objective fall back to defaults");
        check(cp.missions[1].enemy_lines == 1 && cp.missions[1].enemies[0].count >= 1, "mission with no enemies gets default opposition");
        check(mission_parse_text("", &cp) == 0, "empty text yields 0 missions");
        check(mission_parse_text(NULL, &cp) == 0, "NULL text yields 0 missions");

        mission_load_builtin(&cp);
        check(cp.count >= 5 && !cp.from_file, "built-in campaign available");

        /* Missing file fallback: explicit path that does not exist */
        char cwd_save[512];
        bool have_cwd = getcwd(cwd_save, sizeof(cwd_save)) != NULL;
        check(have_cwd, "getcwd for fallback test");
        bool loaded = mission_load(&cp, "/tmp/stomp3d_no_such_missions_file.txt");
        check(cp.count > 0, "missing mission file falls back to a usable campaign");
        (void)loaded;

        /* Shipped missions.txt parses cleanly if present */
        if (access("missions.txt", R_OK) == 0) {
            check(mission_load(&cp, "missions.txt") && cp.from_file && cp.count >= 1 && cp.warnings == 0,
                  "shipped missions.txt loads with no warnings");
        }

        /* Credits award + persistence in a temp profile, never the real $HOME */
        /* Private unique temp profile (mkstemp), never a fixed shared /tmp name. */
        char prof[] = "/tmp/stomp3d_selftest_profile_XXXXXX";
        int prof_fd = mkstemp(prof);
        check(prof_fd >= 0, "mkstemp creates a private self-test profile path");
        if (prof_fd >= 0) close(prof_fd);
        remove(prof); /* name stays unique; file itself is created by the save */
        sim_set_profile_override(prof);
        mission_load_builtin(&g_campaign);
        GameState gm;
        sim_init(&gm, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
        gm.credits = 0;
        gm.completed_mask = 0;
        mission_begin(&gm, 0);
        check(gm.mode == MODE_BRIEFING && gm.mission_index == 0, "mission_begin opens briefing");
        mission_drop(&gm);
        check(gm.mode == MODE_MISSION && gm.mech_count >= 2 && gm.biome == g_campaign.missions[0].sky, "drop spawns mission with its sky");
        InputState mi;
        memset(&mi, 0, sizeof(mi));
        mi.camera_set = -1;
        for (int i = 1; i < gm.mech_count; i++) sim_apply_damage(&gm, &gm.mechs[i], &gm.mechs[0], ZONE_CT, 99999.0f);
        sim_step(&gm, &mi, 0.016f);
        check(gm.game_over && gm.victory, "eliminate mission completes when hostiles are down");
        check(gm.credits == g_campaign.missions[0].credits, "victory awards mission credits");
        check((gm.completed_mask & 1u) != 0, "victory records completed mission id");
        int saved_credits = gm.credits;
        GameState gl;
        sim_init(&gl, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
        gl.credits = 0;
        gl.completed_mask = 0;
        sim_load_unlocks(&gl);
        check(gl.credits == saved_credits && (gl.completed_mask & 1u) != 0, "credits + completed missions persist in profile");

        /* Wave unlock save keeps credits */
        sim_apply_wave_clear_unlocks(&gl, 2, true);
        GameState gl2;
        sim_init(&gl2, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
        gl2.credits = 0;
        sim_load_unlocks(&gl2);
        check(gl2.credits == saved_credits && (gl2.unlock_flags & UNLOCK_STEALTH), "unlock save preserves credits");

        /* Shop purchase */
        gl2.credits = sim_shop_cost(1) - 1;
        check(!sim_buy_unlock(&gl2, 1) && !(gl2.unlock_flags & UNLOCK_MANTIS), "shop refuses purchase without enough credits");
        gl2.credits = sim_shop_cost(1) + 100;
        check(sim_buy_unlock(&gl2, 1) && sim_chassis_unlocked(&gl2, CHASSIS_MANTIS) && gl2.credits == 100, "shop unlocks chassis for credits");

        /* --dev never writes profile */
        remove(prof);
        GameState gd;
        sim_init(&gd, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
        gd.dev_mode = true;
        gd.credits = 777;
        sim_save_profile(&gd);
        check(access(prof, F_OK) != 0, "dev mode never writes profile");
        mission_begin(&gd, 0);
        mission_drop(&gd);
        for (int i = 1; i < gd.mech_count; i++) sim_apply_damage(&gd, &gd.mechs[i], &gd.mechs[0], ZONE_CT, 99999.0f);
        sim_step(&gd, &mi, 0.016f);
        check(gd.victory && access(prof, F_OK) != 0, "dev mode mission victory does not write profile");

        /* Survive objective wins when timer expires */
        mission_load_builtin(&g_campaign);
        int si = -1;
        for (int i = 0; i < g_campaign.count; i++) if (g_campaign.missions[i].objective == OBJ_SURVIVE) si = i;
        if (si >= 0) {
            GameState gsv;
            sim_init(&gsv, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
            mission_begin(&gsv, si);
            mission_drop(&gsv);
            gsv.mission_timer = 0.05f;
            sim_step(&gsv, &mi, 0.1f > 0.05f ? 0.05f : 0.05f);
            check(gsv.game_over && gsv.victory, "SURVIVE mission wins when timer expires");
        }
        /* Boss objective */
        int bi = -1;
        for (int i = 0; i < g_campaign.count; i++) if (g_campaign.missions[i].objective == OBJ_BOSS) bi = i;
        if (bi >= 0) {
            GameState gb;
            sim_init(&gb, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
            mission_begin(&gb, bi);
            mission_drop(&gb);
            int boss = -1;
            for (int i = 1; i < gb.mech_count; i++) if (strcmp(gb.mechs[i].callsign, "BOSS") == 0) boss = i;
            check(boss > 0, "BOSS mission spawns boss");
            if (boss > 0) {
                sim_apply_damage(&gb, &gb.mechs[boss], &gb.mechs[0], ZONE_CT, 99999.0f);
                sim_step(&gb, &mi, 0.016f);
                check(gb.game_over && gb.victory, "BOSS mission wins when boss is destroyed");
            }
        }
        /* Debrief chaining */
        mission_begin(&gm, 0);
        gm.mode = MODE_DEBRIEF;
        gm.victory = true;
        mi.menu_confirm = true;
        sim_step(&gm, &mi, 0.016f);
        check(gm.mode == MODE_BRIEFING && gm.mission_index == 1, "debrief chains to next mission briefing");

        /* Custom BOSS mission whose escorts would fill every mech slot. */
        {
            static const char *crowded =
                "[mission]\n"
                "id = 7\n"
                "title = CROWDED BOSS\n"
                "objective = BOSS\n"
                "boss = SIEGE-110\n"
                "credits = 1234\n"
                "enemy = KESTREL-35, 8\n"
                "enemy = ORBITAL-50, 8\n"
                "enemy = ANVIL-75, 8\n";
            Campaign saved = g_campaign;
            int pn = mission_parse_text(crowded, &g_campaign);
            check(pn == 1 && g_campaign.missions[0].objective == OBJ_BOSS, "crowded custom BOSS mission parses");
            remove(prof);
            sim_set_profile_override(prof);
            GameState gcb;
            sim_init(&gcb, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
            gcb.credits = 0;
            mission_begin(&gcb, 0);
            mission_drop(&gcb);
            int boss_n = 0;
            for (int i = 1; i < gcb.mech_count; i++) {
                if (strcmp(gcb.mechs[i].callsign, "BOSS") == 0) boss_n++;
            }
            check(boss_n == 1, "custom BOSS mission with 24 escorts still spawns the boss");
            check(gcb.mech_count == MAX_MECHS, "crowded BOSS mission fills remaining slots with escorts");
            InputState bi_in;
            memset(&bi_in, 0, sizeof(bi_in));
            bi_in.camera_set = -1;
            sim_step(&gcb, &bi_in, 0.016f);
            check(!gcb.game_over && !gcb.victory, "crowded BOSS mission does not auto-win on tick 1");
            check(gcb.credits == 0 && access(prof, F_OK) != 0, "crowded BOSS mission does not award credits on tick 1");
            g_campaign = saved;
        }

        /* Profile save must not follow a symlink. */
        {
            char linkpath[128];
            snprintf(linkpath, sizeof(linkpath), "%s.link", prof);
            char target[128];
            snprintf(target, sizeof(target), "%s.target", prof);
            remove(linkpath);
            remove(target);
            FILE *tf = fopen(target, "w");
            if (tf) { fputs("ORIGINAL\n", tf); fclose(tf); }
            bool linked = symlink(target, linkpath) == 0;
            check(linked, "symlink profile fixture created");
            sim_set_profile_override(linkpath);
            GameState gsx;
            sim_init(&gsx, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
            gsx.credits = 4242;
            sim_save_profile(&gsx);
            char tbuf[64] = {0};
            FILE *tr = fopen(target, "r");
            if (tr) { size_t nrd = fread(tbuf, 1, sizeof(tbuf) - 1, tr); tbuf[nrd] = '\0'; fclose(tr); }
            check(linked && strcmp(tbuf, "ORIGINAL\n") == 0, "profile save refuses to follow a symlink");
            remove(linkpath);
            remove(target);
        }

        sim_set_profile_override(NULL);
        remove(prof);
    }

    /* 13. Mirrored-city symmetry, collision/slide, occlusion, CTF state machine */
    {
        city_build_layout();
        check(g_building_count >= 12 && g_building_count <= 16, "city has 12-16 buildings");
        check(city_layout_symmetric(), "every building has an exact mirrored twin across the origin");
        check(g_building_count == 14, "mirrored city has 14 buildings");
        {
            bool any_overlap = false;
            for (int i = 0; i < g_building_count; i++) {
                for (int j = i + 1; j < g_building_count; j++) {
                    const Building *ba = &g_buildings[i];
                    const Building *bb = &g_buildings[j];
                    float ox = ba->hw + bb->hw - fabsf(ba->x - bb->x);
                    float oz = ba->hd + bb->hd - fabsf(ba->z - bb->z);
                    if (ox > 0.0f && oz > 0.0f) any_overlap = true;
                }
            }
            check(!any_overlap, "no two mirrored-city building footprints overlap");
        }
        bool overlap_base = false;
        for (int t = 0; t < 2; t++) {
            city_set_active(true);
            if (city_point_in_building(g_base_pos[t].x, g_base_pos[t].z, 8.0f)) overlap_base = true;
        }
        check(!overlap_base, "flag bases are clear of buildings");

        city_set_active(true);
        const Building *b0 = &g_buildings[0];
        /* Slide along +Z face: start just outside -X face, move into wall with +Z motion */
        Vec3 pos = { b0->x - b0->hw - 3.0f, 0.0f, b0->z - 5.0f };
        pos.x += 4.0f;   /* pushes into the wall */
        pos.z += 3.0f;   /* slides along it */
        city_resolve_mech(&pos, 3.0f, 0.0f);
        check(pos.x <= b0->x - b0->hw - 3.0f + 1e-3f, "building AABB blocks movement into wall");
        check(fabsf(pos.z - (b0->z - 2.0f)) < 1e-3f, "mech slides along wall (parallel motion kept)");
        check(!city_point_in_building(pos.x, pos.z, 2.9f), "resolved position is outside building");
        /* Inside -> pushed out, never stuck */
        Vec3 inside = { b0->x, 0.0f, b0->z };
        city_resolve_mech(&inside, 3.0f, 0.0f);
        check(!city_point_in_building(inside.x, inside.z, 2.5f), "mech spawned inside a building is pushed out");
        /* Above low block passes */
        const Building *low = NULL;
        for (int i = 0; i < g_building_count; i++) if (!low || g_buildings[i].h < low->h) low = &g_buildings[i];
        Vec3 over = { low->x, 60.0f, low->z }; /* above every roof */
        city_resolve_mech(&over, 3.0f, over.y);
        check(fabsf(over.x - low->x) < 1e-4f && fabsf(over.z - low->z) < 1e-4f, "mech above a low block is not blocked");

        /* Segment occlusion */
        Vec3 seg_a = { b0->x - b0->hw - 30.0f, 5.0f, b0->z };
        Vec3 seg_c = { b0->x + b0->hw + 30.0f, 5.0f, b0->z };
        float th = -1.0f;
        check(city_segment_hit(seg_a, seg_c, &th) && th > 0.0f && th < 1.0f, "segment through building is occluded");
        Vec3 hi_a = { seg_a.x, b0->h + 10.0f, seg_a.z }, hi_c = { seg_c.x, b0->h + 10.0f, seg_c.z };
        check(!city_segment_hit(hi_a, hi_c, NULL), "segment above building roof is clear");
        Vec3 side_a = { b0->x - b0->hw - 30.0f, 5.0f, b0->z + b0->hd + 20.0f };
        Vec3 side_c = { b0->x + b0->hw + 30.0f, 5.0f, b0->z + b0->hd + 20.0f };
        check(!city_segment_hit(side_a, side_c, NULL), "segment beside building is clear");

        /* Beam occlusion in combat: fire beam from behind a building toward a target */
        GameState gc;
        sim_init(&gc, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
        gc.net_role = NET_NONE;
        sim_start_mode(&gc, MODE_CTF);
        check(gc.mode == MODE_CTF && gc.mech_count == 4 && city_active(), "CTF starts with 4 mechs in the city");
        check(gc.mechs[0].team == 0 && gc.mechs[1].team == 1 && gc.mechs[2].team == 0 && gc.mechs[3].team == 1, "CTF teams 2v2");
        {
            /* Place shooter and target on opposite sides of building 0 along X, aim straight */
            Mech *sh = &gc.mechs[0];
            Mech *tg = &gc.mechs[1];
            sh->pos = (Vec3){ b0->x - b0->hw - 25.0f, 0.0f, b0->z };
            tg->pos = (Vec3){ b0->x + b0->hw + 25.0f, 0.0f, b0->z };
            sh->leg_yaw = PI_F * 0.5f; /* forward = +X */
            sh->torso_yaw = 0.0f;
            sh->pitch = 0.0f;
            float before = sim_mech_armor_pct(tg) + sim_mech_internal_pct(tg);
            int beam_slot = -1;
            for (int w = 0; w < MAX_WEAPONS; w++) if (WEAPON_SPECS[sh->weapons[w].type].is_beam) beam_slot = w;
            if (beam_slot >= 0) {
                sim_fire_weapon(&gc, sh, beam_slot);
                float after = sim_mech_armor_pct(tg) + sim_mech_internal_pct(tg);
                check(fabsf(after - before) < 1e-5f, "beam blocked by building does no damage");
                bool clipped = false;
                for (int i = 0; i < MAX_BEAMS; i++) {
                    if (gc.beams[i].active && gc.beams[i].end.x < b0->x) clipped = true;
                }
                check(clipped, "beam visual stops at building face");
            }
            /* Clear line: move both into open plaza line along z where no building? use high altitude not possible for beams.
               Instead shoot in open space far from buildings: check a known clear segment damages. */
            sh->pos = (Vec3){ 0.0f, 0.0f, -20.0f };
            tg->pos = (Vec3){ 0.0f, 0.0f, -60.0f };
            sh->leg_yaw = PI_F; /* forward -Z? yaw PI => forward (sin pi, -cos pi) = (0, +1) = +Z. Need -Z: yaw 0 */
            sh->leg_yaw = 0.0f;
            Vec3 eye = { 0.0f, 6.0f, -20.0f }, aim = { 0.0f, 4.0f, -60.0f };
            bool clear = !city_segment_hit(eye, aim, NULL);
            before = sim_mech_armor_pct(tg) + sim_mech_internal_pct(tg);
            if (beam_slot >= 0 && clear) {
                sh->weapons[beam_slot].cooldown = 0.0f;
                sim_fire_weapon(&gc, sh, beam_slot);
                float after = sim_mech_armor_pct(tg) + sim_mech_internal_pct(tg);
                check(after < before, "beam with clear line of sight damages target");
            } else {
                check(clear, "center lane segment expected clear");
            }

            /* Projectile occlusion */
            memset(gc.projs, 0, sizeof(gc.projs));
            sh->pos = (Vec3){ b0->x - b0->hw - 25.0f, 0.0f, b0->z };
            tg->pos = (Vec3){ b0->x + b0->hw + 25.0f, 0.0f, b0->z };
            gc.projs[0].active = true;
            gc.projs[0].owner_id = 0;
            gc.projs[0].team = 0;
            gc.projs[0].type = WPN_AUTOCAN;
            gc.projs[0].pos = (Vec3){ b0->x - b0->hw - 6.0f, 5.0f, b0->z };
            gc.projs[0].prev_pos = gc.projs[0].pos;
            gc.projs[0].vel = (Vec3){ 400.0f, 0.0f, 0.0f };
            gc.projs[0].life = 3.0f;
            gc.projs[0].damage = 10.0f;
            gc.projs[0].target_id = -1;
            before = sim_mech_armor_pct(tg) + sim_mech_internal_pct(tg);
            InputState zi;
            memset(&zi, 0, sizeof(zi));
            zi.camera_set = -1;
            /* freeze mechs by making them not matter; step once with big dt? dt clamp 0.1 -> 40m travel */
            sim_step(&gc, &zi, 0.1f);
            check(!gc.projs[0].active, "projectile stopped by building");
            float after = sim_mech_armor_pct(tg) + sim_mech_internal_pct(tg);
            check(fabsf(after - before) < 1e-4f, "projectile blocked by building does no damage");
        }

        /* CTF state machine */
        GameState gt;
        sim_init(&gt, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
        gt.ctf_caps_to_win = 2;
        sim_start_mode(&gt, MODE_CTF);
        check(gt.ctf_flag_state[0] == FLAG_HOME && gt.ctf_flag_state[1] == FLAG_HOME, "CTF flags start HOME");
        /* freeze AI by marking them remote without input? They are AI. Move them far away. */
        for (int i = 1; i < 4; i++) gt.mechs[i].pos = (Vec3){ 200.0f - (float)i * 20.0f, 0.0f, -200.0f };
        gt.mechs[2].pos = (Vec3){ -220.0f, 0.0f, 200.0f };

        /* pickup enemy flag */
        gt.mechs[0].pos = g_base_pos[1];
        ctf_tick(&gt, 0.016f);
        check(gt.ctf_flag_state[1] == FLAG_TAKEN && gt.ctf_carrier[1] == 0, "walking over enemy flag picks it up");

        /* capture requires own flag home */
        gt.ctf_flag_state[0] = FLAG_DROPPED;
        gt.ctf_flag_pos[0] = (Vec3){ 0.0f, 0.0f, 0.0f };
        gt.ctf_drop_timer[0] = 15.0f;
        gt.mechs[0].pos = g_base_pos[0];
        /* own dropped flag is at center, so standing on base doesn't return it */
        ctf_tick(&gt, 0.016f);
        check(gt.ctf_score[0] == 0 && gt.ctf_flag_state[1] == FLAG_TAKEN, "no capture while own flag is away");

        gt.ctf_flag_state[0] = FLAG_HOME;
        gt.ctf_flag_pos[0] = g_base_pos[0];
        ctf_tick(&gt, 0.016f);
        check(gt.ctf_score[0] == 1 && gt.ctf_flag_state[1] == FLAG_HOME, "capture scores when own flag is home");

        /* carrier destroyed -> drop */
        gt.mechs[0].pos = g_base_pos[1];
        ctf_tick(&gt, 0.016f);
        check(gt.ctf_carrier[1] == 0, "enemy flag picked up again");
        gt.mechs[0].pos = (Vec3){ 30.0f, 0.0f, 10.0f };
        sim_apply_damage(&gt, &gt.mechs[0], &gt.mechs[1], ZONE_CT, 99999.0f);
        check(!gt.mechs[0].alive && gt.ctf_flag_state[1] == FLAG_DROPPED, "destroying carrier drops the flag");
        check(!gt.game_over, "CTF does not end when player mech is destroyed");
        check(fabsf(gt.ctf_flag_pos[1].x - 30.0f) < 1e-3f, "dropped flag lies where carrier fell");

        /* auto return after 15 s */
        gt.ctf_drop_timer[1] = 0.01f;
        ctf_tick(&gt, 0.02f);
        check(gt.ctf_flag_state[1] == FLAG_HOME, "dropped flag auto-returns after timer");

        /* respawn */
        for (int k = 0; k < 60; k++) ctf_tick(&gt, 0.1f);
        check(gt.mechs[0].alive, "destroyed mech respawns at base");
        check(vec3_len(vec3_sub((Vec3){gt.mechs[0].pos.x, 0, gt.mechs[0].pos.z}, g_base_pos[0])) < 40.0f, "respawn is at own base");

        /* touch own dropped flag returns it; touch enemy dropped flag picks it up */
        gt.ctf_flag_state[0] = FLAG_DROPPED;
        gt.ctf_flag_pos[0] = (Vec3){ 40.0f, 0.0f, 40.0f };
        gt.ctf_drop_timer[0] = 15.0f;
        gt.mechs[0].pos = (Vec3){ 41.0f, 0.0f, 40.0f };
        ctf_tick(&gt, 0.016f);
        check(gt.ctf_flag_state[0] == FLAG_HOME, "touching own dropped flag returns it");

        gt.ctf_flag_state[1] = FLAG_DROPPED;
        gt.ctf_flag_pos[1] = (Vec3){ 50.0f, 0.0f, 20.0f };
        gt.ctf_drop_timer[1] = 15.0f;
        gt.mechs[0].pos = (Vec3){ 50.0f, 0.0f, 21.0f };
        ctf_tick(&gt, 0.016f);
        check(gt.ctf_flag_state[1] == FLAG_TAKEN && gt.ctf_carrier[1] == 0, "touching enemy dropped flag picks it up");

        /* second capture wins (caps = 2) */
        gt.mechs[0].pos = g_base_pos[0];
        ctf_tick(&gt, 0.016f);
        check(gt.ctf_score[0] == 2 && gt.ctf_winner == 0 && gt.game_over && gt.victory, "reaching --ctf-caps captures wins the match");

        /* LAN snapshot round trip with joiner slot swap */
        GameState gh;
        sim_init(&gh, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
        sim_start_mode(&gh, MODE_CTF);
        gh.ctf_flag_state[1] = FLAG_TAKEN;
        gh.ctf_carrier[1] = 0;
        gh.ctf_score[0] = 2;
        char cbuf[2048];
        int cl = net_encode_ctf(&gh, cbuf, sizeof(cbuf));
        GameState gj;
        sim_init(&gj, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
        gj.net_role = NET_JOIN;
        sim_start_mode(&gj, MODE_CTF);
        check(gj.mechs[0].team == 1 && gj.mechs[0].is_player && gj.mechs[1].team == 0, "joiner pilots red team from mech slot 0");
        check(cl > 0 && net_decode_ctf(cbuf, &gj), "CTF snapshot encodes and decodes");
        check(gj.ctf_score[0] == 2 && gj.ctf_carrier[1] == 1, "CTF snapshot preserves score and remaps carrier to joiner slot");
        check(fabsf(gj.mechs[0].pos.x - gh.mechs[1].pos.x) < 0.05f && fabsf(gj.mechs[0].pos.z - gh.mechs[1].pos.z) < 0.05f,
              "joiner local mech follows host red player");
        check(!net_decode_ctf("C 4 0 0 -1 3 nan", &gj), "CTF snapshot rejects truncated/NaN");

        /* AI navigation: blue AI should move toward red flag over time without getting stuck forever */
        GameState ga;
        sim_init(&ga, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
        sim_start_mode(&ga, MODE_CTF);
        InputState ai_in;
        memset(&ai_in, 0, sizeof(ai_in));
        ai_in.camera_set = -1;
        float start_d = vec3_len(vec3_sub(ga.mechs[2].pos, g_base_pos[1]));
        bool inside_any = false;
        for (int k = 0; k < 1500; k++) {
            sim_step(&ga, &ai_in, 0.02f);
            for (int i = 0; i < ga.mech_count; i++) {
                if (ga.mechs[i].alive && city_point_in_building(ga.mechs[i].pos.x, ga.mechs[i].pos.z, 0.5f)) inside_any = true;
            }
            if (ga.ctf_flag_state[1] != FLAG_HOME || ga.ctf_flag_state[0] != FLAG_HOME) break;
        }
        float end_d = vec3_len(vec3_sub(ga.mechs[2].pos, g_base_pos[1]));
        check(!inside_any, "CTF mechs never end up inside buildings");
        check(end_d < start_d - 20.0f || ga.ctf_flag_state[1] != FLAG_HOME || ga.ctf_flag_state[0] != FLAG_HOME,
              "CTF AI navigates the city toward the enemy flag");
        city_set_active(false);
    }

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
        "  --mode <title|duel|wave|skirmish|mission|ctf|demo>\n"
        "  --missions <path>               Mission campaign file (default ./missions.txt)\n"
        "  --mission <id>                  Start Mission Mode at mission id (briefing)\n"
        "  --ctf                           Mirrored-city Capture the Flag (1P vs AI, or LAN)\n"
        "  --ctf-caps <n>                  CTF captures needed to win (default 3)\n"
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
        "  --screenshot <file.ppm> --screenshot-scene <title|cockpit|chase|onyx|mission|ctf> --screenshot-frames <N>\n"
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
    const char *missions_path = NULL;
    int         mission_id = 0;
    bool        want_ctf = false;
    int         ctf_caps = 3;
    bool        want_mission_select = false;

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
            else if (strcmp(m, "mission") == 0 || strcmp(m, "missions") == 0) want_mission_select = true;
            else if (strcmp(m, "ctf") == 0)      want_ctf = true;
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
        } else if (strcmp(argv[i], "--missions") == 0 && i + 1 < argc) {
            missions_path = argv[++i];
        } else if (strcmp(argv[i], "--mission") == 0 && i + 1 < argc) {
            if (!parse_positive_int(argv[++i], &mission_id)) {
                fprintf(stderr, "Error: --mission must be a positive mission id\n");
                return 2;
            }
        } else if (strcmp(argv[i], "--ctf") == 0) {
            want_ctf = true;
        } else if (strcmp(argv[i], "--ctf-caps") == 0 && i + 1 < argc) {
            if (!parse_positive_int(argv[++i], &ctf_caps) || ctf_caps > 99) {
                fprintf(stderr, "Error: --ctf-caps must be 1..99\n");
                return 2;
            }
        } else if (strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            shot_path = argv[++i];
        } else if (strcmp(argv[i], "--screenshot-scene") == 0 && i + 1 < argc) {
            shot_scene = argv[++i];
        } else if (strcmp(argv[i], "--screenshot-frames") == 0 && i + 1 < argc) {
            if (!parse_positive_int(argv[++i], &shot_frames)) {
                fprintf(stderr, "Error: --screenshot-frames must be a positive integer (1..16384)\n");
                return 2;
            }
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

    mission_load(&g_campaign, missions_path);
    if (want_ctf) start_mode = MODE_CTF;
    if (want_mission_select) start_mode = MODE_MISSION_SELECT;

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
    gs.ctf_caps_to_win = ctf_caps;
    if (start_mode != MODE_TITLE) {
        sim_start_mode(&gs, start_mode);
    }
    if (mission_id > 0 && !shot_path) {
        int mi = mission_find_id(&g_campaign, mission_id);
        if (mi < 0) {
            fprintf(stderr, "Error: mission id %d not found in campaign (%d missions)\n", mission_id, g_campaign.count);
            net_close(&nc);
            return 2;
        } else {
            mission_begin(&gs, mi);
        }
    }

    if (shot_path) {
        if (strcmp(shot_scene, "title") == 0) {
            sim_init(&gs, MODE_TITLE, BIOME_DUSK_SNOW, CHASSIS_ANVIL);
            gs.sim_time = 0.8f;
        } else if (strcmp(shot_scene, "mission") == 0) {
            mission_begin(&gs, 0);
        } else if (strcmp(shot_scene, "ctf") == 0) {
            gs.ctf_caps_to_win = ctf_caps;
            sim_start_mode(&gs, MODE_CTF);
            sim_setup_screenshot_ctf(&gs);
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
            if (gs.mode == MODE_TITLE || gs.mode == MODE_MISSION_SELECT || gs.mode == MODE_BRIEFING || gs.mode == MODE_DEBRIEF) {
                render_title_turntable(&gs, cw, ch);
                if (gs.mode == MODE_TITLE) hud_draw_title(&gs, &dummy, cw, ch);
                else hud_draw_cockpit(&gs, &dummy, cw, ch);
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

        bool menu_screen = (gs.mode == MODE_TITLE || gs.mode == MODE_MISSION_SELECT ||
                            gs.mode == MODE_BRIEFING || gs.mode == MODE_DEBRIEF);
        bool in_combat = (!menu_screen && !gs.paused && !gs.game_over);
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
            } else if (gs.mode == MODE_MISSION_SELECT || gs.mode == MODE_BRIEFING || gs.mode == MODE_DEBRIEF) {
                /* handled by the menu screen itself in sim_step */
            } else if (gs.mode == MODE_MISSION && gs.game_over) {
                gs.mode = MODE_DEBRIEF;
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
        if (menu_screen) {
            render_title_turntable(&gs, cw, ch);
            if (gs.mode == MODE_TITLE) hud_draw_title(&gs, &in, cw, ch);
            else hud_draw_cockpit(&gs, &in, cw, ch);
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

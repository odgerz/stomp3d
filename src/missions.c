#include "stomp3d.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <strings.h>
#include <unistd.h>

Campaign g_campaign;

/* ---------- Small string helpers ---------- */

static char *trim(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = '\0';
    return s;
}

static void copy_text(char *dst, size_t sz, const char *src) {
    snprintf(dst, sz, "%s", src);
}

static bool parse_chassis_name(const char *s, ChassisId *out) {
    char buf[48];
    size_t n = 0;
    for (; s[n] && n < sizeof(buf) - 1; n++) buf[n] = (char)toupper((unsigned char)s[n]);
    buf[n] = '\0';
    char *b = trim(buf);
    for (int c = 0; c < CHASSIS_COUNT; c++) {
        const char *full = CHASSIS_SPECS[c].name;      /* e.g. KESTREL-35 */
        const char *dash = strchr(full, '-');
        size_t base = dash ? (size_t)(dash - full) : strlen(full);
        if (strcmp(b, full) == 0 || (strlen(b) == base && strncmp(b, full, base) == 0)) {
            *out = (ChassisId)c;
            return true;
        }
    }
    return false;
}

static bool parse_sky(const char *s, BiomeId *out) {
    if (strcasecmp(s, "DUSK") == 0)   { *out = BIOME_DUSK_SNOW; return true; }
    if (strcasecmp(s, "ARCTIC") == 0) { *out = BIOME_DUSK_SNOW; return true; }
    if (strcasecmp(s, "SNOW") == 0)   { *out = BIOME_DUSK_SNOW; return true; }
    if (strcasecmp(s, "NIGHT") == 0)  { *out = BIOME_NIGHT; return true; }
    if (strcasecmp(s, "DESERT") == 0) { *out = BIOME_DESERT; return true; }
    if (strcasecmp(s, "MARTIAN") == 0){ *out = BIOME_MARTIAN; return true; }
    if (strcasecmp(s, "CANYON") == 0) { *out = BIOME_CANYON; return true; }
    if (strcasecmp(s, "ASH") == 0)    { *out = BIOME_ASH; return true; }
    return false;
}

const char *mission_objective_name(MissionObjective o) {
    switch (o) {
        case OBJ_SURVIVE: return "SURVIVE";
        case OBJ_BOSS:    return "BOSS";
        default:          return "ELIMINATE";
    }
}

const char *mission_sky_name(BiomeId b) {
    switch (b) {
        case BIOME_NIGHT:  return "NIGHT";
        case BIOME_DESERT: return "DESERT";
        case BIOME_ASH:    return "ASH";
        case BIOME_MARTIAN:return "MARTIAN";
        case BIOME_CANYON: return "CANYON";
        default:           return "DUSK";
    }
}

static void mission_defaults(Mission *m, int ordinal) {
    memset(m, 0, sizeof(*m));
    m->id = ordinal;
    snprintf(m->title, sizeof(m->title), "MISSION %d", ordinal);
    copy_text(m->sector, sizeof(m->sector), "UNKNOWN SECTOR");
    m->sky = BIOME_DUSK_SNOW;
    m->objective = OBJ_ELIMINATE;
    m->time_limit = 120.0f;
    m->credits = 1000;
    m->boss = CHASSIS_SIEGE;
}

/* enemy = CHASSIS, COUNT   or   enemy = WAVE, CHASSIS, COUNT */
static bool parse_enemy_line(char *v, MissionEnemy *e) {
    char *parts[3] = {0};
    int np = 0;
    char *tok = strtok(v, ",");
    while (tok && np < 3) {
        parts[np++] = trim(tok);
        tok = strtok(NULL, ",");
    }
    if (np < 2) return false;
    int wave = 1;
    const char *cname;
    const char *cnt;
    if (np == 3) {
        char *endp = NULL;
        long w = strtol(parts[0], &endp, 10);
        if (!endp || *endp != '\0' || w < 1 || w > 16) return false;
        wave = (int)w;
        cname = parts[1];
        cnt = parts[2];
    } else {
        cname = parts[0];
        cnt = parts[1];
    }
    ChassisId cid;
    if (!parse_chassis_name(cname, &cid)) return false;
    char *endp = NULL;
    long c = strtol(cnt, &endp, 10);
    if (!endp || *endp != '\0' || c < 1) return false;
    if (c > 8) c = 8;
    e->wave = wave;
    e->chassis = cid;
    e->count = (int)c;
    return true;
}

static void finalize_mission(Campaign *out, Mission *cur, bool *have) {
    if (!*have) return;
    if (cur->enemy_lines == 0) {
        /* Graceful default opposition */
        cur->enemies[0].wave = 1;
        cur->enemies[0].chassis = CHASSIS_ORBITAL;
        cur->enemies[0].count = 2;
        cur->enemy_lines = 1;
        out->warnings++;
    }
    if (cur->objective == OBJ_BOSS && !cur->has_boss) {
        /* Boss defaults to the heaviest listed chassis */
        int best = 0;
        for (int i = 1; i < cur->enemy_lines; i++) {
            if (CHASSIS_SPECS[cur->enemies[i].chassis].tonnage > CHASSIS_SPECS[cur->enemies[best].chassis].tonnage) best = i;
        }
        cur->boss = cur->enemies[best].chassis;
        cur->has_boss = true;
    }
    if (out->count < MAX_MISSIONS) {
        out->missions[out->count++] = *cur;
    } else {
        out->warnings++;
    }
    *have = false;
}

int mission_parse_text(const char *text, Campaign *out) {
    memset(out, 0, sizeof(*out));
    if (!text) return 0;
    Mission cur;
    bool have = false;
    const char *p = text;
    char line[512];
    while (*p) {
        size_t n = 0;
        while (*p && *p != '\n') {
            if (n < sizeof(line) - 1) line[n++] = *p;
            p++;
        }
        if (*p == '\n') p++;
        line[n] = '\0';
        char *hash = strchr(line, '#');
        if (hash) *hash = '\0';
        /* ';' also starts a comment */
        char *semi = strchr(line, ';');
        if (semi) *semi = '\0';
        char *s = trim(line);
        if (!*s) continue;
        if (s[0] == '[') {
            finalize_mission(out, &cur, &have);
            char *end = strchr(s, ']');
            if (end) *end = '\0';
            char *sec = trim(s + 1);
            if (strcasecmp(sec, "mission") == 0) {
                mission_defaults(&cur, out->count + 1);
                have = true;
            } else {
                out->warnings++;
            }
            continue;
        }
        char *eq = strchr(s, '=');
        if (!eq) { out->warnings++; continue; }
        *eq = '\0';
        char *key = trim(s);
        char *val = trim(eq + 1);
        if (!have) { out->warnings++; continue; }
        if (strcasecmp(key, "id") == 0) {
            char *endp = NULL;
            long v = strtol(val, &endp, 10);
            if (endp && *endp == '\0' && v > 0 && v < 64) cur.id = (int)v;
            else out->warnings++;
        } else if (strcasecmp(key, "title") == 0) {
            copy_text(cur.title, sizeof(cur.title), val);
        } else if (strcasecmp(key, "sector") == 0) {
            copy_text(cur.sector, sizeof(cur.sector), val);
        } else if (strcasecmp(key, "sky") == 0 || strcasecmp(key, "palette") == 0 || strcasecmp(key, "biome") == 0) {
            if (!parse_sky(val, &cur.sky)) out->warnings++;
        } else if (strcasecmp(key, "objective") == 0) {
            if (strcasecmp(val, "ELIMINATE") == 0)     cur.objective = OBJ_ELIMINATE;
            else if (strcasecmp(val, "SURVIVE") == 0)  cur.objective = OBJ_SURVIVE;
            else if (strcasecmp(val, "BOSS") == 0)     cur.objective = OBJ_BOSS;
            else out->warnings++;
        } else if (strcasecmp(key, "time_limit") == 0 || strcasecmp(key, "time") == 0) {
            char *endp = NULL;
            float v = strtof(val, &endp);
            if (endp != val && isfinite(v) && v >= 5.0f && v <= 3600.0f) cur.time_limit = v;
            else out->warnings++;
        } else if (strcasecmp(key, "credits") == 0) {
            char *endp = NULL;
            long v = strtol(val, &endp, 10);
            if (endp && *endp == '\0' && v >= 0 && v <= 1000000) cur.credits = (int)v;
            else out->warnings++;
        } else if (strcasecmp(key, "boss") == 0) {
            if (parse_chassis_name(val, &cur.boss)) cur.has_boss = true;
            else out->warnings++;
        } else if (strcasecmp(key, "briefing") == 0 || strcasecmp(key, "briefing2") == 0 || strcasecmp(key, "briefing3") == 0) {
            if (cur.briefing_lines < 3) copy_text(cur.briefing[cur.briefing_lines++], MISSION_TEXT, val);
        } else if (strcasecmp(key, "debrief") == 0 || strcasecmp(key, "debrief2") == 0 || strcasecmp(key, "victory") == 0) {
            if (cur.debrief_lines < 2) copy_text(cur.debrief[cur.debrief_lines++], MISSION_TEXT, val);
        } else if (strcasecmp(key, "enemy") == 0) {
            MissionEnemy e;
            char tmp[160];
            copy_text(tmp, sizeof(tmp), val);
            if (parse_enemy_line(tmp, &e)) {
                if (cur.enemy_lines < MAX_MISSION_ENEMIES) cur.enemies[cur.enemy_lines++] = e;
                else out->warnings++;
            } else {
                out->warnings++;
            }
        } else {
            out->warnings++; /* unknown key: ignored */
        }
    }
    finalize_mission(out, &cur, &have);
    return out->count;
}

static const char *BUILTIN_CAMPAIGN =
    "[mission]\n"
    "id = 1\n"
    "title = BORDER RECON\n"
    "sector = RED CANYON\n"
    "sky = DUSK\n"
    "objective = ELIMINATE\n"
    "credits = 1500\n"
    "briefing = Patrol sensors picked up hostile recon lances crossing Sector 4.\n"
    "briefing2 = Sweep the basin and neutralize all contacts.\n"
    "debrief = Sector 4 is clear. Command is pleased, pilot.\n"
    "enemy = KESTREL-35, 1\n"
    "enemy = ORBITAL-50, 1\n"
    "[mission]\n"
    "id = 2\n"
    "title = DUST LINE\n"
    "sector = AMBER FLATS\n"
    "sky = DESERT\n"
    "objective = ELIMINATE\n"
    "credits = 2000\n"
    "briefing = A second lance is probing the desert relay line.\n"
    "briefing2 = Break the first wave, then brace for the follow-up.\n"
    "debrief = The relay line holds.\n"
    "enemy = 1, KESTREL-35, 2\n"
    "enemy = 2, ANVIL-75, 1\n"
    "enemy = 2, ORBITAL-50, 1\n"
    "[mission]\n"
    "id = 3\n"
    "title = HOLD THE PASS\n"
    "sector = GLASS RIDGE\n"
    "sky = NIGHT\n"
    "objective = SURVIVE\n"
    "time_limit = 90\n"
    "credits = 2500\n"
    "briefing = Night drop at Glass Ridge. Hold the pass until the convoy clears.\n"
    "briefing2 = Survive for 90 seconds. Reinforcements will keep coming.\n"
    "debrief = Convoy is through. Extraction inbound.\n"
    "enemy = ORBITAL-50, 1\n"
    "enemy = KESTREL-35, 1\n"
    "[mission]\n"
    "id = 4\n"
    "title = ASHFALL\n"
    "sector = CINDER BASIN\n"
    "sky = ASH\n"
    "objective = ELIMINATE\n"
    "credits = 3000\n"
    "briefing = Ash storms hide a heavy lance moving on the refinery.\n"
    "briefing2 = Destroy every hostile before they reach the tanks.\n"
    "debrief = The refinery stands.\n"
    "enemy = MANTIS-60, 1\n"
    "enemy = ANVIL-75, 1\n"
    "enemy = MONOLITH-100, 1\n"
    "[mission]\n"
    "id = 5\n"
    "title = IRON MONOLITH\n"
    "sector = WHITE SHELF\n"
    "sky = ARCTIC\n"
    "objective = BOSS\n"
    "boss = SIEGE-110\n"
    "credits = 5000\n"
    "briefing = The siege chassis directing the raids has been located on the ice shelf.\n"
    "briefing2 = Cut through its escort and bring down the SIEGE-110.\n"
    "debrief = The siege chassis is down. The border is quiet again.\n"
    "enemy = KESTREL-35, 2\n";

void mission_load_builtin(Campaign *out) {
    mission_parse_text(BUILTIN_CAMPAIGN, out);
    out->from_file = false;
    copy_text(out->source, sizeof(out->source), "built-in");
}

static char *read_whole_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long sz = ftell(f);
    if (sz < 0 || sz > 4 * 1024 * 1024) { fclose(f); return NULL; }
    rewind(f);
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) { fclose(f); return NULL; }
    size_t rd = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    buf[rd] = '\0';
    return buf;
}

static bool try_load_file(Campaign *out, const char *path) {
    char *txt = read_whole_file(path);
    if (!txt) return false;
    int n = mission_parse_text(txt, out);
    free(txt);
    if (n <= 0) return false;
    out->from_file = true;
    copy_text(out->source, sizeof(out->source), path);
    return true;
}

bool mission_load(Campaign *out, const char *explicit_path) {
    if (explicit_path && *explicit_path) {
        if (try_load_file(out, explicit_path)) return true;
        fprintf(stderr, "Warning: could not load missions from '%s'; trying defaults\n", explicit_path);
    }
    if (try_load_file(out, "missions.txt")) return true;
    char path[512];
    const char *xdg = getenv("XDG_CONFIG_HOME");
    const char *home = getenv("HOME");
    int n = -1;
    if (xdg && *xdg) n = snprintf(path, sizeof(path), "%s/stomp3d/missions.txt", xdg);
    else if (home && *home) n = snprintf(path, sizeof(path), "%s/.config/stomp3d/missions.txt", home);
    if (n > 0 && (size_t)n < sizeof(path) && try_load_file(out, path)) return true;
    mission_load_builtin(out);
    return false;
}

int mission_find_id(const Campaign *c, int id) {
    for (int i = 0; i < c->count; i++) {
        if (c->missions[i].id == id) return i;
    }
    return -1;
}

#ifndef STOMP3D_H
#define STOMP3D_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <stdint.h>

#define STOMP3D_VERSION "1.1.0"

#define MAX_MECHS        16
#define MAX_WEAPONS      4
#define MAX_PROJECTILES  192
#define MAX_BEAMS        48
#define MAX_DEBRIS       256
#define MAX_PROPS        48
#define ARENA_RADIUS     280.0f
#define PI_F             3.14159265358979323846f
#define DEG2RAD(d)       ((d) * (PI_F / 180.0f))
#define RAD2DEG(r)       ((r) * (180.0f / PI_F))

/* Wave Survival unlock bitflags */
#define UNLOCK_STEALTH   (1u << 0) /* Wave 2 cleared: Stealth Black paint */
#define UNLOCK_MANTIS    (1u << 1) /* Wave 3 cleared: MANTIS-60 */
#define UNLOCK_SIEGE     (1u << 2) /* Wave 5 cleared: SIEGE-110 */
#define UNLOCK_ONYX      (1u << 3) /* Wave 7 cleared: ONYX-35 */
#define UNLOCK_ALL       (UNLOCK_STEALTH | UNLOCK_MANTIS | UNLOCK_SIEGE | UNLOCK_ONYX)

typedef enum {
    BIOME_DUSK_SNOW = 0, /* Violet-blue -> warm sunset amber -> pale snow/ice */
    BIOME_MARTIAN,       /* Deep dusk crimson -> amber horizon -> dusty Martian red */
    BIOME_CANYON,        /* Ochre badlands & sandstone plateaus */
    BIOME_NIGHT,         /* Dark slate night ops + glowing tactical grid */
    BIOME_DESERT,        /* Mission sky: DESERT */
    BIOME_ASH,           /* Mission sky: ASH */
    BIOME_CITY,          /* Mirrored-city CTF: flat concrete grid */
    BIOME_COUNT
} BiomeId;

typedef enum {
    CAM_COCKPIT = 0,     /* 1st-person with solid black angular struts + chin glass */
    CAM_HUD_ONLY,        /* 1st-person clean minimalist vector HUD (no struts) */
    CAM_CHASE,           /* 3rd-person Chase Cam behind player mech */
    CAM_COUNT
} CameraMode;

typedef enum {
    CHASSIS_KESTREL = 0,
    CHASSIS_ORBITAL,
    CHASSIS_ANVIL,
    CHASSIS_MONOLITH,
    CHASSIS_MANTIS,      /* Wave 3 unlock */
    CHASSIS_SIEGE,       /* Wave 5 unlock */
    CHASSIS_ONYX,        /* Wave 7 unlock */
    CHASSIS_COUNT
} ChassisId;

typedef enum {
    ZONE_HD = 0,
    ZONE_CT,
    ZONE_LT,
    ZONE_RT,
    ZONE_LA,
    ZONE_RA,
    ZONE_LL,
    ZONE_RL,
    ZONE_COUNT
} HitZone;

typedef enum {
    WPN_PLASMA = 0,
    WPN_BEAM_M,
    WPN_BEAM_L,
    WPN_AUTOCAN,
    WPN_RAIL,
    WPN_SEEKER,
    WPN_SALVO,
    WPN_COUNT
} WeaponType;

typedef enum {
    MODE_TITLE = 0,
    MODE_DUEL,
    MODE_WAVE,
    MODE_SKIRMISH,
    MODE_LAN_DUEL,
    MODE_DEMO,
    MODE_MISSION_SELECT,
    MODE_BRIEFING,
    MODE_MISSION,
    MODE_DEBRIEF,
    MODE_CTF
} GameMode;

typedef enum {
    NET_NONE = 0,
    NET_HOST,
    NET_JOIN,
    NET_BRIDGE
} NetRole;

/* SFX bitmask flags */
#define SFX_PLASMA  (1u << 0)
#define SFX_LASER   (1u << 1)
#define SFX_AC      (1u << 2)
#define SFX_MISSILE (1u << 3)
#define SFX_STEP    (1u << 4)
#define SFX_LOCK    (1u << 5)
#define SFX_BOOM    (1u << 6)
#define SFX_HIT     (1u << 7)
#define SFX_ALARM   (1u << 8)

typedef struct {
    float x, y, z;
} Vec3;

typedef struct {
    float m[16]; /* Column-major OpenGL matrix */
} Mat4;

typedef struct {
    WeaponType type;
    const char *name;
    const char *short_name;
    float damage;
    float heat;
    float cooldown;
    float range_opt;
    float range_max;
    float speed;
    int   ammo_max;   /* 0 = infinite energy */
    int   salvo;
    bool  is_beam;
    bool  is_homing;
    float color[3];
} WeaponSpec;

typedef struct {
    WeaponType type;
    float cooldown;
    int   ammo;
    int   ammo_max;
    bool  destroyed;
} WeaponSlot;

typedef struct {
    ChassisId   id;
    const char *name;
    int         tonnage;
    float       max_speed;       /* m/s */
    float       turn_rate;       /* rad/s */
    float       torso_twist_max; /* rad */
    float       jump_thrust;     /* m/s^2 */
    float       heat_sink;       /* heat/s */
    float       height;          /* eye height m */
    float       scale;
    float       armor[ZONE_COUNT];
    float       internal[ZONE_COUNT];
    WeaponType  weapons[MAX_WEAPONS];
    float       primary_col[3];
    float       accent_col[3];
} ChassisSpec;

typedef struct {
    bool        active;
    bool        alive;
    int         id;
    int         team;        /* 0 = player lance, 1 = enemy */
    bool        is_player;
    bool        is_remote;
    char        callsign[24];
    ChassisId   chassis;

    Vec3        pos;
    Vec3        vel;
    float       leg_yaw;      /* radians, 0 = -Z north */
    float       torso_yaw;    /* relative to leg_yaw, radians */
    float       pitch;        /* radians */
    float       throttle;     /* -0.5 .. 1.0 */
    float       speed;        /* m/s */
    bool        grounded;

    float       jump_fuel;    /* 0 .. 1 */
    bool        jump_active;
    float       stride_phase;
    float       last_step_phase;

    float       heat;         /* 0 .. 120 */
    float       prev_heat;
    float       heat_rate;    /* smoothed dH/dT in heat/s */
    float       max_heat;     /* 100 */
    bool        shutdown;
    float       shutdown_timer;
    bool        override_heat;

    float       armor[ZONE_COUNT];
    float       internal[ZONE_COUNT];
    float       armor_max[ZONE_COUNT];
    float       internal_max[ZONE_COUNT];

    WeaponSlot  weapons[MAX_WEAPONS];
    int         selected_group;
    int         target_id;    /* -1 = none */
    float       seeker_lock;  /* 0 .. 1 */
    bool        seeker_locked;
    float       hit_flash;

    /* AI fields */
    float       ai_timer;
    float       ai_strafe_dir;
    float       ai_fire_delay;
    int         kills;
} Mech;

typedef struct {
    bool       active;
    int        owner_id;
    int        team;
    WeaponType type;
    Vec3       pos;
    Vec3       prev_pos;
    Vec3       vel;
    int        target_id;
    float      life;
    float      damage;
    float      color[3];
} Projectile;

typedef struct {
    bool  active;
    Vec3  start;
    Vec3  end;
    float color[3];
    float life;
    float max_life;
    float width;
} BeamFX;

typedef struct {
    bool  active;
    Vec3  pos;
    Vec3  vel;
    Vec3  rot;
    Vec3  rot_vel;
    float size;
    float color[3];
    float life;
    float max_life;
} Debris;

typedef struct {
    int   type; /* 0=radar tower, 1=dropship beacon, 2=mesa obelisk, 3=comms dish */
    Vec3  pos;
    float scale;
    float yaw;
} WorldProp;

typedef struct {
    const char *name;
    float sky_top[3];
    float sky_mid[3];
    float sky_horizon[3];
    float ground_a[3];
    float ground_b[3];
    float ridge[3];
    float grid[3];
    float fog[3];
    float sun_dir[3];
    float sun_col[3];
    float ambient[3];
    bool  has_stars;
} BiomePalette;

typedef struct {
    float throttle_delta;
    float turn;
    float torso_yaw_delta;
    float pitch_delta;
    bool  fire_group[MAX_WEAPONS];
    bool  fire_alpha;
    bool  jump;
    bool  target_cycle;
    bool  override_toggle;
    bool  pause_toggle;
    bool  wireframe_toggle;
    bool  biome_cycle;
    bool  camera_cycle;
    int   camera_set;      /* -1 = unchanged, 0..2 = CAM_COCKPIT/HUD_ONLY/CHASE */
    bool  center_torso;

    bool  menu_up;
    bool  menu_down;
    bool  menu_left;
    bool  menu_right;
    bool  menu_confirm;
    bool  menu_back;
    int   menu_digit;      /* 1..5 or 0 */
    bool  paint_toggle;    /* Title screen P toggle for Stealth Black */

    bool  mouse_grab_toggle;
    bool  focus_lost;
    bool  focus_gained;

    bool  dev_invuln_toggle;
    bool  dev_wave_clear;
    bool  buy_request;     /* Mission select: buy highlighted shop item */

    bool  stick_connected;
    char  stick_name[64];
} InputState;

typedef struct {
    GameMode   mode;
    BiomeId    biome;
    bool       wireframe;
    CameraMode cam_mode;
    bool       paused;
    bool       game_over;
    bool       victory;
    float      win_banner_timer;
    float      sim_time;
    int        wave_num;
    int        score;
    int        kills;
    ChassisId  player_chassis;
    int        title_cursor;

    /* Unlocks & hidden dev mode */
    bool       dev_mode;
    bool       dev_invuln;
    bool       stealth_paint;
    int        best_wave_cleared;
    uint32_t   unlock_flags;

    NetRole    net_role;
    bool       net_connected;
    char       net_status[64];
    InputState remote_in;
    bool       has_remote_in;

    Mech       mechs[MAX_MECHS];
    int        mech_count;
    Projectile projs[MAX_PROJECTILES];
    BeamFX     beams[MAX_BEAMS];
    Debris     debris[MAX_DEBRIS];
    WorldProp  props[MAX_PROPS];
    int        prop_count;

    float      shake_timer;
    float      shake_mag;
    char       hud_msg[64];
    float      hud_msg_timer;
    uint32_t   sfx_mask;

    /* Last rendered camera matrices for 3D->2D HUD target projection */
    /* v1.1 Mission Mode */
    int        mission_cursor;
    int        mission_index;
    int        shop_cursor;
    int        credits;
    uint64_t   completed_mask;
    int        mission_wave;
    float      mission_timer;
    int        credits_earned;
    bool       mission_rewarded;

    /* v1.1 Mirrored-City CTF */
    int        ctf_caps_to_win;
    int        ctf_score[2];
    int        ctf_flag_state[2];
    int        ctf_carrier[2];
    Vec3       ctf_flag_pos[2];
    float      ctf_drop_timer[2];
    float      ctf_respawn[MAX_MECHS];
    int        ctf_winner;
    int        ctf_local_team;

    Mat4       cam_view;
    Mat4       cam_proj;
    Vec3       cam_pos;
} GameState;

/* Network context */
typedef struct {
    NetRole role;
    int     listen_fd;
    int     peer_fd;
    bool    is_unix;
    char    unix_path[256];
    char    bind_host[128];
    int     port;
    bool    connecting;
    bool    connected;
    char    rx_buf[4096];
    size_t  rx_len;
    float   tx_accum;
    char    status[64];
} NetContext;

/* Global spec tables (defined in sim.c) */
extern const WeaponSpec   WEAPON_SPECS[WPN_COUNT];
extern const ChassisSpec  CHASSIS_SPECS[CHASSIS_COUNT];
extern const BiomePalette BIOME_PALETTES[BIOME_COUNT];
extern const char        *ZONE_NAMES[ZONE_COUNT];

/* Math helpers (sim.c) */
float clampf(float v, float lo, float hi);
float wrap_angle(float a);
Vec3  vec3_add(Vec3 a, Vec3 b);
Vec3  vec3_sub(Vec3 a, Vec3 b);
Vec3  vec3_scale(Vec3 a, float s);
float vec3_dot(Vec3 a, Vec3 b);
Vec3  vec3_cross(Vec3 a, Vec3 b);
float vec3_len(Vec3 a);
Vec3  vec3_norm(Vec3 a);
Mat4  mat4_identity(void);
Mat4  mat4_mul(Mat4 a, Mat4 b);
Mat4  mat4_perspective(float fov_deg, float aspect, float znear, float zfar);
Mat4  mat4_lookat(Vec3 eye, Vec3 center, Vec3 up);
bool  mat4_project(Vec3 world, Mat4 view, Mat4 proj, int vp_w, int vp_h, float *sx, float *sy, float *sz);

/* Simulation & Unlocks (sim.c) */
float sim_terrain_height(float x, float z, BiomeId biome);
Vec3  sim_terrain_normal(float x, float z, BiomeId biome);
bool  sim_chassis_unlocked(const GameState *gs, ChassisId cid);
uint32_t sim_unlocks_for_wave(int wave_cleared);
void  sim_apply_wave_clear_unlocks(GameState *gs, int wave_cleared, bool allow_save);
void  sim_load_unlocks(GameState *gs);
void  sim_save_unlocks(const GameState *gs);
void  sim_init(GameState *gs, GameMode mode, BiomeId biome, ChassisId player_chassis);
void  sim_start_mode(GameState *gs, GameMode mode);
void  sim_step(GameState *gs, const InputState *in, float dt);
HitZone sim_compute_hit_zone(const Mech *target, Vec3 incoming_dir, float hit_y_norm);
void  sim_apply_damage(GameState *gs, Mech *target, Mech *attacker, HitZone zone, float dmg);
bool  sim_fire_weapon(GameState *gs, Mech *m, int slot_idx);
float sim_mech_armor_pct(const Mech *m);
float sim_mech_internal_pct(const Mech *m);
void  sim_cycle_target(GameState *gs, Mech *m);
void  sim_setup_screenshot_cockpit(GameState *gs);
void  sim_setup_screenshot_onyx(GameState *gs);
void  sim_setup_screenshot_ctf(GameState *gs);

/* Rendering (render.c) */
void  render_init_gl(void);
void  render_frame(GameState *gs, int win_w, int win_h);
void  render_title_turntable(GameState *gs, int win_w, int win_h);

/* HUD & Title Screen (hud.c) */
void  hud_draw_title(const GameState *gs, const InputState *in, int win_w, int win_h);
void  hud_draw_cockpit(const GameState *gs, const InputState *in, int win_w, int win_h);

/* Input & Hori Fightstick Mini (input.c) */
void  input_init(void);
void  input_shutdown(void);
void  input_poll(InputState *in, bool in_combat, bool *quit_requested);
void  input_map_fightstick(uint8_t hat, int16_t ax_x, int16_t ax_y, uint32_t btn_mask, InputState *out);

/* Netplay & 2P Bridge (net.c) */
bool  net_parse_spec(const char *spec, bool allow_unix, char *host_out, size_t host_sz, int *port_out, bool *is_unix_out);
void  net_init(NetContext *nc);
bool  net_start_host(NetContext *nc, const char *spec);
bool  net_start_join(NetContext *nc, const char *spec);
bool  net_start_bridge(NetContext *nc, const char *spec);
void  net_poll(NetContext *nc, GameState *gs, InputState *local_in, float dt);
void  net_close(NetContext *nc);
int   net_encode_state(const GameState *gs, char *buf, size_t buf_sz);
bool  net_decode_state(const char *line, GameState *gs);
int   net_encode_ctf(const GameState *gs, char *buf, size_t buf_sz);
bool  net_decode_ctf(const char *line, GameState *gs);
int   net_encode_input(const InputState *in, char *buf, size_t buf_sz);
bool  net_decode_input(const char *line, InputState *out);

/* Procedural Audio (audio.c) */
void  audio_init(bool muted);
void  audio_shutdown(void);
void  audio_play_mask(uint32_t sfx_mask);


/* ---------- v1.1 Mission Mode (missions.c) ---------- */
#define MAX_MISSIONS        32
#define MAX_MISSION_ENEMIES 8
#define MISSION_TEXT        160

typedef enum { OBJ_ELIMINATE = 0, OBJ_SURVIVE, OBJ_BOSS } MissionObjective;

typedef struct {
    int       wave;
    ChassisId chassis;
    int       count;
} MissionEnemy;

typedef struct {
    int              id;
    char             title[48];
    char             sector[48];
    BiomeId          sky;
    MissionObjective objective;
    float            time_limit;
    int              credits;
    ChassisId        boss;
    bool             has_boss;
    char             briefing[3][MISSION_TEXT];
    int              briefing_lines;
    char             debrief[2][MISSION_TEXT];
    int              debrief_lines;
    MissionEnemy     enemies[MAX_MISSION_ENEMIES];
    int              enemy_lines;
} Mission;

typedef struct {
    Mission missions[MAX_MISSIONS];
    int     count;
    int     warnings;
    bool    from_file;
    char    source[512];
} Campaign;

extern Campaign g_campaign;

int  mission_parse_text(const char *text, Campaign *out);
void mission_load_builtin(Campaign *out);
bool mission_load(Campaign *out, const char *explicit_path);
int  mission_find_id(const Campaign *c, int id);
const char *mission_objective_name(MissionObjective o);
const char *mission_sky_name(BiomeId b);

void sim_set_profile_override(const char *path);
void sim_save_profile(const GameState *gs);
bool sim_buy_unlock(GameState *gs, int item);
int  sim_shop_cost(int item);
const char *sim_shop_name(int item);
uint32_t sim_shop_flag(int item);
#define SHOP_ITEMS 4

void mission_begin(GameState *gs, int index);
void mission_drop(GameState *gs);

/* ---------- v1.1 Mirrored-City CTF (city.c) ---------- */
#define MAX_BUILDINGS 32
#define FLAG_HOME    0
#define FLAG_TAKEN   1
#define FLAG_DROPPED 2
#define CTF_FLAG_RETURN_TIME 15.0f
#define CTF_RESPAWN_TIME     4.0f

typedef struct {
    float x, z;
    float hw, hd;
    float h;
    int   kind;
} Building;

extern Building g_buildings[MAX_BUILDINGS];
extern int      g_building_count;
extern Vec3     g_base_pos[2];

void  city_build_layout(void);
bool  city_layout_symmetric(void);
void  city_set_active(bool on);
bool  city_active(void);
void  city_resolve_mech(Vec3 *pos, float radius, float feet_y);
bool  city_point_in_building(float x, float z, float margin);
bool  city_segment_hit(Vec3 a, Vec3 b, float *t_hit);
void  ctf_start(GameState *gs, bool lan, bool joiner);
void  ctf_tick(GameState *gs, float dt);
void  ctf_on_mech_destroyed(GameState *gs, int mech_id);
bool  ctf_ai_input(GameState *gs, Mech *m, InputState *ai, float dt);
const char *ctf_flag_state_name(int st);

#endif /* STOMP3D_H */

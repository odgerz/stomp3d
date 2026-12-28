#include "stomp3d.h"
#include <GL/gl.h>
#include <math.h>
#include <string.h>

/* ---------- Low-Poly Flat-Shaded Primitive Helpers ---------- */

static void draw_quad_flat(Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
    Vec3 e1 = vec3_sub(b, a);
    Vec3 e2 = vec3_sub(c, a);
    Vec3 n  = vec3_norm(vec3_cross(e1, e2));
    glNormal3f(n.x, n.y, n.z);
    glVertex3f(a.x, a.y, a.z);
    glVertex3f(b.x, b.y, b.z);
    glVertex3f(c.x, c.y, c.z);
    glVertex3f(d.x, d.y, d.z);
}

/* Tapered hexahedron (frustum box) centered in X/Z, Y from y0 to y1 */
static void draw_tapered_box(float w0, float d0, float w1, float d1, float y0, float y1) {
    float hx0 = w0 * 0.5f, hz0 = d0 * 0.5f;
    float hx1 = w1 * 0.5f, hz1 = d1 * 0.5f;

    Vec3 b0 = {-hx0, y0,  hz0}, b1 = { hx0, y0,  hz0}, b2 = { hx0, y0, -hz0}, b3 = {-hx0, y0, -hz0};
    Vec3 t0 = {-hx1, y1,  hz1}, t1 = { hx1, y1,  hz1}, t2 = { hx1, y1, -hz1}, t3 = {-hx1, y1, -hz1};

    glBegin(GL_QUADS);
    draw_quad_flat(b0, b1, t1, t0); /* +Z */
    draw_quad_flat(b1, b2, t2, t1); /* +X */
    draw_quad_flat(b2, b3, t3, t2); /* -Z (front) */
    draw_quad_flat(b3, b0, t0, t3); /* -X */
    draw_quad_flat(t0, t1, t2, t3); /* +Y top */
    draw_quad_flat(b3, b2, b1, b0); /* -Y bottom */
    glEnd();
}

static void draw_box(float w, float h, float d) {
    draw_tapered_box(w, d, w, d, -h * 0.5f, h * 0.5f);
}

static void draw_octahedron(float r) {
    Vec3 top = {0,  r, 0}, bot = {0, -r, 0};
    Vec3 v[4] = { {r, 0, 0}, {0, 0, r}, {-r, 0, 0}, {0, 0, -r} };
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < 4; i++) {
        Vec3 a = v[i], b = v[(i + 1) & 3];
        Vec3 n1 = vec3_norm(vec3_cross(vec3_sub(b, top), vec3_sub(a, top)));
        glNormal3f(n1.x, n1.y, n1.z);
        glVertex3f(top.x, top.y, top.z); glVertex3f(b.x, b.y, b.z); glVertex3f(a.x, a.y, a.z);
        Vec3 n2 = vec3_norm(vec3_cross(vec3_sub(a, bot), vec3_sub(b, bot)));
        glNormal3f(n2.x, n2.y, n2.z);
        glVertex3f(bot.x, bot.y, bot.z); glVertex3f(a.x, a.y, a.z); glVertex3f(b.x, b.y, b.z);
    }
    glEnd();
}

/* ---------- GL State Setup ---------- */

void render_init_gl(void) {
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glShadeModel(GL_FLAT);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glEnable(GL_NORMALIZE);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_LIGHT1);
}

static void setup_lights_and_fog(const BiomePalette *bp, bool wireframe) {
    GLfloat l0_pos[4]  = { bp->sun_dir[0], bp->sun_dir[1], bp->sun_dir[2], 0.0f };
    GLfloat l0_diff[4] = { bp->sun_col[0], bp->sun_col[1], bp->sun_col[2], 1.0f };
    GLfloat l0_amb[4]  = { bp->ambient[0], bp->ambient[1], bp->ambient[2], 1.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, l0_pos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE,  l0_diff);
    glLightfv(GL_LIGHT0, GL_AMBIENT,  l0_amb);

    /* Subtle cool rim light from opposite side for crisp faceted readability */
    GLfloat l1_pos[4]  = { -bp->sun_dir[0], 0.25f, -bp->sun_dir[2], 0.0f };
    GLfloat l1_diff[4] = { 0.22f, 0.26f, 0.36f, 1.0f };
    GLfloat l1_amb[4]  = { 0.0f, 0.0f, 0.0f, 1.0f };
    glLightfv(GL_LIGHT1, GL_POSITION, l1_pos);
    glLightfv(GL_LIGHT1, GL_DIFFUSE,  l1_diff);
    glLightfv(GL_LIGHT1, GL_AMBIENT,  l1_amb);

    if (!wireframe) {
        glEnable(GL_FOG);
        GLfloat fog_col[4] = { bp->fog[0], bp->fog[1], bp->fog[2], 1.0f };
        glFogi(GL_FOG_MODE, GL_LINEAR);
        glFogfv(GL_FOG_COLOR, fog_col);
        glFogf(GL_FOG_START, 145.0f);
        glFogf(GL_FOG_END,   345.0f);
    } else {
        glDisable(GL_FOG);
    }
}

/* ---------- Sunset / Dusk Gradient Sky & Stars ---------- */

static void draw_sky_backdrop(const BiomePalette *bp, bool wireframe) {
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, 1.0, 0.0, 1.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);

    if (wireframe) {
        glColor3f(0.01f, 0.02f, 0.03f);
        glBegin(GL_QUADS);
        glVertex2f(0.0f, 0.0f); glVertex2f(1.0f, 0.0f);
        glVertex2f(1.0f, 1.0f); glVertex2f(0.0f, 1.0f);
        glEnd();
    } else {
        /* Smooth multi-band MW2 dusk gradient: horizon -> mid -> zenith */
        glShadeModel(GL_SMOOTH);
        glBegin(GL_QUADS);
        /* Lower half below horizon (matches fog/ground) */
        glColor3fv(bp->fog);         glVertex2f(0.0f, 0.00f); glVertex2f(1.0f, 0.00f);
        glColor3fv(bp->sky_horizon); glVertex2f(1.0f, 0.48f); glVertex2f(0.0f, 0.48f);

        /* Horizon glow -> mid dusk */
        glColor3fv(bp->sky_horizon); glVertex2f(0.0f, 0.48f); glVertex2f(1.0f, 0.48f);
        glColor3fv(bp->sky_mid);     glVertex2f(1.0f, 0.72f); glVertex2f(0.0f, 0.72f);

        /* Mid dusk -> deep violet-blue zenith */
        glColor3fv(bp->sky_mid);     glVertex2f(0.0f, 0.72f); glVertex2f(1.0f, 0.72f);
        glColor3fv(bp->sky_top);     glVertex2f(1.0f, 1.00f); glVertex2f(0.0f, 1.00f);
        glEnd();
        glShadeModel(GL_FLAT);

        if (bp->has_stars) {
            glPointSize(2.0f);
            glBegin(GL_POINTS);
            for (int i = 0; i < 65; i++) {
                uint32_t h = (uint32_t)i * 2654435761u;
                float sx = (float)(h & 0xFFFFu) / 65535.0f;
                float sy = 0.68f + 0.30f * ((float)((h >> 16) & 0xFFFFu) / 65535.0f);
                float br = 0.55f + 0.45f * (float)(i & 7) / 7.0f;
                glColor3f(br, br * 0.96f, br);
                glVertex2f(sx, sy);
            }
            glEnd();
        }
    }

    glEnable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

/* ---------- Procedural Flat-Shaded Terrain ---------- */

static void draw_terrain(const GameState *gs, const BiomePalette *bp) {
    const float step = 16.0f;
    const int   half = 18; /* +/- 288m */
    float cx = floorf(gs->cam_pos.x / step) * step;
    float cz = floorf(gs->cam_pos.z / step) * step;

    if (gs->wireframe) {
        glDisable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        glColor3f(0.10f, 0.72f, 0.28f);
    } else {
        glEnable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }

    Vec3 sun_n = vec3_norm((Vec3){bp->sun_dir[0], bp->sun_dir[1], bp->sun_dir[2]});

    glBegin(GL_TRIANGLES);
    for (int gz = -half; gz < half; gz++) {
        for (int gx = -half; gx < half; gx++) {
            float x0 = cx + (float)gx * step;
            float z0 = cz + (float)gz * step;
            float x1 = x0 + step;
            float z1 = z0 + step;

            Vec3 p00 = { x0, sim_terrain_height(x0, z0, gs->biome), z0 };
            Vec3 p10 = { x1, sim_terrain_height(x1, z0, gs->biome), z0 };
            Vec3 p01 = { x0, sim_terrain_height(x0, z1, gs->biome), z1 };
            Vec3 p11 = { x1, sim_terrain_height(x1, z1, gs->biome), z1 };

            /* Two solid flat/cel-shaded triangles per cell (no checkerboard!) */
            Vec3 n1 = vec3_norm(vec3_cross(vec3_sub(p01, p00), vec3_sub(p10, p00)));
            Vec3 n2 = vec3_norm(vec3_cross(vec3_sub(p01, p10), vec3_sub(p11, p10)));

            if (!gs->wireframe) {
                float avg1 = (p00.y + p01.y + p10.y) * 0.333f;
                float mx1  = (p00.x + p01.x + p10.x) * 0.333f;
                float mz1  = (p00.z + p01.z + p10.z) * 0.333f;
                float t1   = clampf((avg1 - 1.5f) / 18.0f, 0.0f, 1.0f);
                /* Gentle cel-stepped directional shading + subtle organic drift */
                float nd1  = clampf(vec3_dot(n1, sun_n), 0.0f, 1.0f);
                float cel1 = 0.86f + 0.16f * (floorf(nd1 * 4.0f) / 4.0f);
                float org1 = 0.5f + 0.5f * sinf(mx1 * 0.011f + mz1 * 0.009f);
                float b0 = bp->ground_a[0] * (1.0f - org1 * 0.28f) + bp->ground_b[0] * (org1 * 0.28f);
                float b1 = bp->ground_a[1] * (1.0f - org1 * 0.28f) + bp->ground_b[1] * (org1 * 0.28f);
                float b2 = bp->ground_a[2] * (1.0f - org1 * 0.28f) + bp->ground_b[2] * (org1 * 0.28f);
                glColor3f(
                    clampf((b0 * (1.0f - t1) + bp->ridge[0] * t1) * cel1, 0.0f, 1.0f),
                    clampf((b1 * (1.0f - t1) + bp->ridge[1] * t1) * cel1, 0.0f, 1.0f),
                    clampf((b2 * (1.0f - t1) + bp->ridge[2] * t1) * cel1, 0.0f, 1.0f)
                );
            }
            glNormal3f(n1.x, n1.y, n1.z);
            glVertex3f(p00.x, p00.y, p00.z);
            glVertex3f(p01.x, p01.y, p01.z);
            glVertex3f(p10.x, p10.y, p10.z);

            if (!gs->wireframe) {
                float avg2 = (p10.y + p01.y + p11.y) * 0.333f;
                float mx2  = (p10.x + p01.x + p11.x) * 0.333f;
                float mz2  = (p10.z + p01.z + p11.z) * 0.333f;
                float t2   = clampf((avg2 - 1.5f) / 18.0f, 0.0f, 1.0f);
                float nd2  = clampf(vec3_dot(n2, sun_n), 0.0f, 1.0f);
                float cel2 = 0.86f + 0.16f * (floorf(nd2 * 4.0f) / 4.0f);
                float org2 = 0.5f + 0.5f * sinf(mx2 * 0.011f + mz2 * 0.009f);
                float b0 = bp->ground_a[0] * (1.0f - org2 * 0.28f) + bp->ground_b[0] * (org2 * 0.28f);
                float b1 = bp->ground_a[1] * (1.0f - org2 * 0.28f) + bp->ground_b[1] * (org2 * 0.28f);
                float b2 = bp->ground_a[2] * (1.0f - org2 * 0.28f) + bp->ground_b[2] * (org2 * 0.28f);
                glColor3f(
                    clampf((b0 * (1.0f - t2) + bp->ridge[0] * t2) * cel2, 0.0f, 1.0f),
                    clampf((b1 * (1.0f - t2) + bp->ridge[1] * t2) * cel2, 0.0f, 1.0f),
                    clampf((b2 * (1.0f - t2) + bp->ridge[2] * t2) * cel2, 0.0f, 1.0f)
                );
            }
            glNormal3f(n2.x, n2.y, n2.z);
            glVertex3f(p10.x, p10.y, p10.z);
            glVertex3f(p01.x, p01.y, p01.z);
            glVertex3f(p11.x, p11.y, p11.z);
        }
    }
    glEnd();

    /* Subtle tactical grid lines on Night Ops or low-alpha ridge lines */
    if (!gs->wireframe && gs->biome == BIOME_NIGHT) {
        glDisable(GL_LIGHTING);
        glLineWidth(1.0f);
        glColor3fv(bp->grid);
        glBegin(GL_LINES);
        for (int gz = -10; gz <= 10; gz++) {
            for (int gx = -10; gx < 10; gx++) {
                float x0 = cx + (float)gx * step;
                float x1 = x0 + step;
                float z0 = cz + (float)gz * step;
                glVertex3f(x0, sim_terrain_height(x0, z0, gs->biome) + 0.12f, z0);
                glVertex3f(x1, sim_terrain_height(x1, z0, gs->biome) + 0.12f, z0);
            }
        }
        glEnd();
    }
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

/* ---------- World Props (Radar Towers, Beacons, Mesas) ---------- */

static void draw_props(const GameState *gs, const BiomePalette *bp) {
    if (gs->wireframe) {
        glDisable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    } else {
        glEnable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }

    for (int i = 0; i < gs->prop_count; i++) {
        const WorldProp *p = &gs->props[i];
        glPushMatrix();
        glTranslatef(p->pos.x, p->pos.y, p->pos.z);
        glRotatef(RAD2DEG(p->yaw), 0.0f, 1.0f, 0.0f);
        glScalef(p->scale, p->scale, p->scale);

        if (p->type == 0) {
            /* Radar Tower */
            glColor3f(0.32f, 0.35f, 0.40f);
            draw_tapered_box(5.0f, 5.0f, 2.2f, 2.2f, 0.0f, 14.0f);
            glPushMatrix();
            glTranslatef(0.0f, 15.2f, 0.0f);
            glRotatef(gs->sim_time * 42.0f, 0.0f, 1.0f, 0.0f);
            glColor3f(0.75f, 0.78f, 0.82f);
            draw_box(7.5f, 2.2f, 1.0f);
            glPopMatrix();
        } else if (p->type == 1) {
            /* Dropship Beacon */
            glColor3f(0.28f, 0.30f, 0.34f);
            draw_tapered_box(6.0f, 6.0f, 3.0f, 3.0f, 0.0f, 4.0f);
            draw_tapered_box(2.0f, 2.0f, 1.0f, 1.0f, 4.0f, 16.0f);
            glDisable(GL_LIGHTING);
            float pulse = 0.6f + 0.4f * sinf(gs->sim_time * 5.0f + (float)i);
            glColor3f(1.0f * pulse, 0.55f * pulse, 0.12f);
            glPushMatrix();
            glTranslatef(0.0f, 17.0f, 0.0f);
            draw_octahedron(1.1f);
            glPopMatrix();
            if (!gs->wireframe) glEnable(GL_LIGHTING);
        } else if (p->type == 2) {
            /* Angular Mesa / Basalt Obelisk */
            glColor3fv(bp->ridge);
            draw_tapered_box(14.0f, 12.0f, 8.0f, 7.0f, -2.0f, 15.0f);
        } else {
            /* Comms Relay Dish */
            glColor3f(0.36f, 0.38f, 0.42f);
            draw_tapered_box(4.4f, 4.4f, 3.2f, 3.2f, 0.0f, 6.5f);
            glPushMatrix();
            glTranslatef(0.0f, 8.2f, 0.0f);
            glRotatef(-25.0f, 1.0f, 0.0f, 0.0f);
            glColor3f(0.62f, 0.66f, 0.72f);
            draw_tapered_box(1.5f, 1.5f, 6.8f, 6.8f, 0.0f, 2.2f);
            glPopMatrix();
        }
        glPopMatrix();
    }
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
}

/* ---------- Articulated Flat-Shaded Mech Geometry ---------- */

static void draw_mech_geometry(const Mech *m, bool edge_pass, bool pure_wire, bool stealth_black) {
    const ChassisSpec *cs = &CHASSIS_SPECS[m->chassis];
    float sc = cs->scale;
    bool is_onyx    = (m->chassis == CHASSIS_ONYX);
    bool is_stealth = (is_onyx || stealth_black);

    float pri[3], sec[3], dark[3], cockpit[3];
    if (pure_wire) {
        pri[0] = 0.18f; pri[1] = 1.00f; pri[2] = 0.38f;
        sec[0] = 0.18f; sec[1] = 1.00f; sec[2] = 0.38f;
        dark[0] = 0.10f; dark[1] = 0.70f; dark[2] = 0.25f;
        cockpit[0] = 1.00f; cockpit[1] = 0.85f; cockpit[2] = 0.20f;
    } else if (edge_pass) {
        if (is_stealth) {
            /* Crisp dark-charcoal edge highlights so matte black-on-black facets read cleanly */
            pri[0] = 0.26f; pri[1] = 0.28f; pri[2] = 0.34f;
            sec[0] = 0.30f; sec[1] = 0.32f; sec[2] = 0.38f;
            dark[0] = 0.22f; dark[1] = 0.24f; dark[2] = 0.29f;
            cockpit[0] = 0.38f; cockpit[1] = 0.14f; cockpit[2] = 0.28f;
        } else {
            pri[0] = pri[1] = pri[2] = 0.07f;
            sec[0] = sec[1] = sec[2] = 0.07f;
            dark[0] = dark[1] = dark[2] = 0.05f;
            cockpit[0] = cockpit[1] = cockpit[2] = 0.05f;
        }
    } else {
        float flash = m->hit_flash * 1.8f;
        if (is_stealth) {
            /* Matte black-on-black stealth armor + dark gunmetal bevels + crimson-violet visor */
            pri[0] = clampf(0.08f + flash, 0.0f, 1.0f);
            pri[1] = clampf(0.08f + flash * 0.5f, 0.0f, 1.0f);
            pri[2] = clampf(0.10f + flash * 0.4f, 0.0f, 1.0f);
            sec[0] = clampf(0.16f + flash, 0.0f, 1.0f);
            sec[1] = clampf(0.17f + flash * 0.5f, 0.0f, 1.0f);
            sec[2] = clampf(0.20f + flash * 0.4f, 0.0f, 1.0f);
            dark[0] = 0.04f; dark[1] = 0.04f; dark[2] = 0.055f;
            cockpit[0] = 0.92f; cockpit[1] = 0.14f; cockpit[2] = 0.42f;
        } else {
            if (m->team == 0) {
                pri[0] = clampf(cs->primary_col[0] + flash, 0.0f, 1.0f);
                pri[1] = clampf(cs->primary_col[1] + flash * 0.5f, 0.0f, 1.0f);
                pri[2] = clampf(cs->primary_col[2] + flash * 0.4f, 0.0f, 1.0f);
            } else {
                pri[0] = clampf(cs->primary_col[0] * 0.88f + 0.06f + flash, 0.0f, 1.0f);
                pri[1] = clampf(cs->primary_col[1] * 0.80f + flash * 0.4f, 0.0f, 1.0f);
                pri[2] = clampf(cs->primary_col[2] * 0.78f + flash * 0.3f, 0.0f, 1.0f);
            }
            sec[0]  = clampf(cs->accent_col[0] + flash, 0.0f, 1.0f);
            sec[1]  = clampf(cs->accent_col[1] + flash * 0.5f, 0.0f, 1.0f);
            sec[2]  = clampf(cs->accent_col[2] + flash * 0.4f, 0.0f, 1.0f);
            dark[0] = pri[0] * 0.58f;
            dark[1] = pri[1] * 0.58f;
            dark[2] = pri[2] * 0.62f;
            cockpit[0] = (m->team == 0) ? 0.16f : 0.95f;
            cockpit[1] = (m->team == 0) ? 0.72f : 0.32f;
            cockpit[2] = (m->team == 0) ? 0.95f : 0.12f;
        }
    }

    float stride_l = sinf(m->stride_phase) * 24.0f;
    float stride_r = -stride_l;
    float bob      = fabsf(cosf(m->stride_phase)) * 0.28f * clampf(fabsf(m->speed) / 14.0f, 0.0f, 1.0f);

    glPushMatrix();
    glTranslatef(m->pos.x, m->pos.y + bob, m->pos.z);
    glRotatef(-RAD2DEG(m->leg_yaw), 0.0f, 1.0f, 0.0f);
    glScalef(sc, sc, sc);

    /* ---- PELVIS ---- */
    glColor3fv(dark);
    glPushMatrix();
    glTranslatef(0.0f, 4.3f, 0.0f);
    if (is_onyx) {
        draw_tapered_box(3.1f, 2.8f, 2.5f, 2.1f, -0.55f, 0.65f);
    } else {
        draw_tapered_box(3.4f, 2.6f, 2.8f, 2.2f, -0.6f, 0.7f);
    }
    glPopMatrix();

    /* ---- LEGS (Left & Right) ---- */
    for (int side = -1; side <= 1; side += 2) {
        float ang = (side < 0) ? stride_l : stride_r;
        bool reverse_joint = (m->chassis == CHASSIS_KESTREL || m->chassis == CHASSIS_ANVIL ||
                              m->chassis == CHASSIS_MANTIS  || m->chassis == CHASSIS_ONYX);

        glPushMatrix();
        glTranslatef((float)side * (is_onyx ? 1.95f : 1.85f), 4.1f, 0.0f);
        glRotatef(ang, 1.0f, 0.0f, 0.0f);

        /* Upper thigh */
        glColor3fv(pri);
        glPushMatrix();
        glRotatef(reverse_joint ? (is_onyx ? -28.0f : -22.0f) : 12.0f, 1.0f, 0.0f, 0.0f);
        draw_tapered_box(1.15f, 1.40f, 1.48f, 1.72f, -2.3f, 0.2f);
        glPopMatrix();

        /* Knee + Lower shin */
        glTranslatef(0.0f, -2.0f, reverse_joint ? (is_onyx ? 0.95f : 0.75f) : -0.35f);
        glRotatef(-ang * 0.6f + (reverse_joint ? (is_onyx ? 30.0f : 24.0f) : -12.0f), 1.0f, 0.0f, 0.0f);
        glColor3fv(is_onyx ? sec : dark);
        draw_tapered_box(1.25f, 1.45f, 1.05f, 1.25f, -2.2f, 0.1f);

        /* Armored foot (ONYX-35 gets wide split digitigrade toes + rear spur!) */
        glTranslatef(0.0f, -2.1f, -0.35f);
        if (is_onyx) {
            glColor3fv(dark);
            draw_box(1.15f, 0.55f, 1.40f);
            /* Splayed left & right front toes */
            for (int toe = -1; toe <= 1; toe += 2) {
                glPushMatrix();
                glTranslatef((float)toe * 0.68f, -0.08f, -1.05f);
                glRotatef((float)toe * -18.0f, 0.0f, 1.0f, 0.0f);
                glColor3fv(pri);
                draw_tapered_box(0.68f, 1.65f, 0.48f, 1.15f, -0.18f, 0.32f);
                glPopMatrix();
            }
            /* Rear stabilizing claw */
            glPushMatrix();
            glTranslatef(0.0f, -0.06f, 0.95f);
            glColor3fv(sec);
            draw_tapered_box(0.60f, 1.10f, 0.42f, 0.78f, -0.16f, 0.26f);
            glPopMatrix();
        } else {
            glColor3fv(pri);
            draw_tapered_box(1.75f, 2.85f, 1.20f, 1.90f, -0.25f, 0.45f);
        }
        glPopMatrix();
    }

    /* ---- UPPER TORSO (independent yaw twist!) ---- */
    glPushMatrix();
    glTranslatef(0.0f, is_onyx ? 4.85f : 5.1f, 0.0f);
    glRotatef(-RAD2DEG(m->torso_yaw), 0.0f, 1.0f, 0.0f);

    if (is_onyx) {
        /* ONYX-35: Low-slung wedge-nose stealth reverse-joint hunter */
        glColor3fv(pri);
        draw_tapered_box(3.3f, 3.8f, 4.1f, 4.8f, 0.0f, 2.05f);
        /* Gunmetal dorsal armor spine bevel */
        glPushMatrix();
        glTranslatef(0.0f, 2.05f, 0.35f);
        glColor3fv(sec);
        draw_tapered_box(2.0f, 2.8f, 1.3f, 2.1f, 0.0f, 0.48f);
        glPopMatrix();

        /* Sloped forward wedge nose cockpit */
        glPushMatrix();
        glTranslatef(0.0f, 1.05f, -3.15f);
        glColor3fv(pri);
        draw_tapered_box(2.35f, 2.80f, 1.35f, 1.55f, -0.55f, 0.72f);
        /* Gunmetal brow cowl */
        glPushMatrix();
        glTranslatef(0.0f, 0.48f, -0.45f);
        glColor3fv(sec);
        draw_box(1.65f, 0.22f, 1.45f);
        glPopMatrix();
        /* Glowing crimson-violet visor slit */
        if (!edge_pass && !pure_wire) glDisable(GL_LIGHTING);
        glColor3fv(cockpit);
        glTranslatef(0.0f, 0.16f, -1.12f);
        draw_box(1.52f, 0.26f, 0.38f);
        if (!edge_pass && !pure_wire) glEnable(GL_LIGHTING);
        glPopMatrix();

        /* Wide swept/angled shoulder missile pods with dark recessed launch tubes */
        for (int s = -1; s <= 1; s += 2) {
            glPushMatrix();
            glTranslatef((float)s * 2.75f, 2.15f, 0.10f);
            glRotatef((float)s * -16.0f, 0.0f, 0.0f, 1.0f);
            glColor3fv(pri);
            draw_tapered_box(2.05f, 3.00f, 1.75f, 2.45f, -0.45f, 1.35f);
            /* Gunmetal outer bevel plate */
            glPushMatrix();
            glTranslatef((float)s * 0.96f, 0.45f, 0.05f);
            glColor3fv(sec);
            draw_box(0.22f, 1.25f, 2.50f);
            glPopMatrix();
            /* Dark recessed missile launch bay face + tube dividers */
            glPushMatrix();
            glTranslatef(0.0f, 0.42f, -1.42f);
            glColor3fv(dark);
            draw_box(1.48f, 1.08f, 0.22f);
            glColor3fv(sec);
            glTranslatef(0.0f, 0.0f, -0.06f);
            draw_box(1.50f, 0.12f, 0.16f);
            draw_box(0.12f, 1.08f, 0.16f);
            glPopMatrix();
            glPopMatrix();
        }
    } else if (m->chassis == CHASSIS_ANVIL) {
        /* ANVIL-75: Heavy missile/plasma brawler with twin boxy shoulder pods */
        glColor3fv(pri);
        draw_tapered_box(3.2f, 3.6f, 4.2f, 4.8f, 0.0f, 2.7f);
        glPushMatrix();
        glTranslatef(0.0f, 1.4f, -2.8f);
        draw_tapered_box(2.1f, 2.2f, 1.5f, 1.5f, -0.6f, 0.8f);
        glColor3fv(cockpit);
        glTranslatef(0.0f, 0.25f, -0.95f);
        draw_box(1.45f, 0.55f, 0.45f);
        glPopMatrix();
        for (int s = -1; s <= 1; s += 2) {
            glPushMatrix();
            glTranslatef((float)s * 2.55f, 2.85f, 0.35f);
            glColor3fv(pri);
            draw_tapered_box(1.85f, 2.70f, 1.70f, 2.35f, -0.5f, 1.65f);
            glColor3fv(sec);
            glTranslatef(0.0f, 0.55f, -1.28f);
            draw_box(1.35f, 1.25f, 0.25f);
            glPopMatrix();
        }
    } else if (m->chassis == CHASSIS_MONOLITH) {
        /* MONOLITH-100: Massive hunched Assault Juggernaut */
        glColor3fv(pri);
        draw_tapered_box(4.6f, 3.8f, 5.4f, 4.2f, 0.0f, 3.5f);
        glPushMatrix();
        glTranslatef(0.0f, 3.6f, -0.8f);
        glColor3fv(dark);
        draw_tapered_box(2.0f, 2.1f, 1.5f, 1.7f, 0.0f, 1.25f);
        glColor3fv(cockpit);
        glTranslatef(0.0f, 0.65f, -0.95f);
        draw_box(1.25f, 0.42f, 0.35f);
        glPopMatrix();
        /* Right-shoulder Rail Cannon */
        glPushMatrix();
        glTranslatef(2.65f, 3.7f, -1.2f);
        glColor3fv(sec);
        draw_box(1.35f, 1.35f, 4.8f);
        glPopMatrix();
    } else if (m->chassis == CHASSIS_SIEGE) {
        /* SIEGE-110: Super-heavy twin-rail/missile fortress */
        glColor3fv(pri);
        draw_tapered_box(5.0f, 4.2f, 5.8f, 4.6f, 0.0f, 3.6f);
        glPushMatrix();
        glTranslatef(0.0f, 2.8f, -2.5f);
        glColor3fv(dark);
        draw_box(2.4f, 1.25f, 1.6f);
        glColor3fv(cockpit);
        glTranslatef(0.0f, 0.1f, -0.85f);
        draw_box(1.85f, 0.36f, 0.30f);
        glPopMatrix();
        /* Twin shoulder Rail-20 cannons */
        for (int s = -1; s <= 1; s += 2) {
            glPushMatrix();
            glTranslatef((float)s * 2.85f, 3.85f, -1.4f);
            glColor3fv(sec);
            draw_box(1.25f, 1.25f, 5.4f);
            glPopMatrix();
        }
        /* Dorsal missile carapace */
        glPushMatrix();
        glTranslatef(0.0f, 3.85f, 0.9f);
        glColor3fv(dark);
        draw_box(3.2f, 1.1f, 2.0f);
        glPopMatrix();
    } else if (m->chassis == CHASSIS_MANTIS) {
        /* MANTIS-60: Agile forward-canted jump-jet hunter */
        glColor3fv(pri);
        draw_tapered_box(2.8f, 3.6f, 3.6f, 4.6f, 0.0f, 2.4f);
        glPushMatrix();
        glTranslatef(0.0f, 1.45f, -2.5f);
        glColor3fv(cockpit);
        draw_box(1.55f, 0.42f, 0.85f);
        glPopMatrix();
        /* Swept dorsal jump-jet wings */
        for (int s = -1; s <= 1; s += 2) {
            glPushMatrix();
            glTranslatef((float)s * 1.9f, 2.35f, 1.25f);
            glRotatef((float)s * 28.0f, 0.0f, 0.0f, 1.0f);
            glColor3fv(sec);
            draw_tapered_box(0.8f, 2.2f, 1.5f, 1.2f, -0.3f, 1.5f);
            glPopMatrix();
        }
    } else if (m->chassis == CHASSIS_ORBITAL) {
        /* ORBITAL-50: Angular winged-shoulder medium brawler */
        glColor3fv(pri);
        draw_tapered_box(3.0f, 2.8f, 4.0f, 3.2f, 0.0f, 2.8f);
        for (int s = -1; s <= 1; s += 2) {
            glPushMatrix();
            glTranslatef((float)s * 2.55f, 2.4f, 0.1f);
            glRotatef((float)s * -24.0f, 0.0f, 0.0f, 1.0f);
            glColor3fv(sec);
            draw_tapered_box(1.5f, 2.2f, 2.2f, 1.6f, -0.4f, 1.3f);
            glPopMatrix();
        }
        glPushMatrix();
        glTranslatef(0.0f, 2.9f, -0.5f);
        glColor3fv(cockpit);
        draw_box(1.4f, 0.65f, 1.6f);
        glPopMatrix();
    } else {
        /* KESTREL-35 sleek scout */
        glColor3fv(pri);
        draw_tapered_box(2.4f, 3.2f, 2.9f, 4.4f, 0.0f, 2.1f);
        glPushMatrix();
        glTranslatef(0.0f, 1.3f, -2.1f);
        glColor3fv(cockpit);
        draw_box(1.35f, 0.50f, 0.90f);
        glPopMatrix();
        glPushMatrix();
        glTranslatef(0.0f, 2.1f, 1.1f);
        glColor3fv(sec);
        draw_tapered_box(2.2f, 1.4f, 1.6f, 1.1f, 0.0f, 1.1f);
        glPopMatrix();
    }

    /* ---- ARMS / WEAPON BARRELS (pitch-elevated!) ---- */
    for (int side = -1; side <= 1; side += 2) {
        glPushMatrix();
        float arm_x = (m->chassis == CHASSIS_MONOLITH || m->chassis == CHASSIS_SIEGE) ? 3.35f : (is_onyx ? 2.55f : 2.65f);
        float arm_y = is_onyx ? 1.10f : 1.65f;
        glTranslatef((float)side * arm_x, arm_y, -0.1f);
        glRotatef(RAD2DEG(m->pitch), 1.0f, 0.0f, 0.0f);

        /* Upper arm strut */
        glColor3fv(dark);
        draw_box(is_onyx ? 0.95f : 1.05f, is_onyx ? 1.35f : 1.65f, 1.10f);

        /* Underslung forearm cannon housing + twin/heavy barrel */
        glTranslatef(0.0f, is_onyx ? -0.95f : -0.95f, is_onyx ? -1.85f : -1.65f);
        glColor3fv(is_onyx ? sec : pri);
        draw_box(is_onyx ? 1.05f : 1.25f, is_onyx ? 0.85f : 1.05f, is_onyx ? 3.15f : 2.85f);
        glTranslatef(0.0f, 0.0f, is_onyx ? -2.25f : -1.95f);
        glColor3fv(dark);
        draw_box(is_onyx ? 0.44f : 0.55f, is_onyx ? 0.44f : 0.55f, is_onyx ? 2.55f : 2.25f);
        glPopMatrix();
    }

    /* Jump-Jet Thruster Cones */
    if (m->jump_active && !edge_pass) {
        glDisable(GL_LIGHTING);
        glColor3f(1.0f, 0.68f, 0.18f);
        for (int s = -1; s <= 1; s += 2) {
            glPushMatrix();
            glTranslatef((float)s * 1.1f, -0.4f, 1.85f);
            draw_tapered_box(0.15f, 0.15f, 0.75f, 0.75f, -2.4f, 0.0f);
            glPopMatrix();
        }
        if (!pure_wire) glEnable(GL_LIGHTING);
    }

    glPopMatrix(); /* torso */
    glPopMatrix(); /* root */
}

static void draw_mech(const Mech *m, bool wireframe, bool stealth_black) {
    if (!m->active || !m->alive) return;
    if (wireframe) {
        glDisable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        glLineWidth(1.4f);
        draw_mech_geometry(m, false, true, stealth_black);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        glEnable(GL_LIGHTING);
        return;
    }

    /* Pass 1: Solid flat-shaded faceted armor */
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.0f, 1.0f);
    draw_mech_geometry(m, false, false, stealth_black);
    glDisable(GL_POLYGON_OFFSET_FILL);

    /* Pass 2: Crisp dark edge outlines */
    glDisable(GL_LIGHTING);
    glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
    glLineWidth((stealth_black || m->chassis == CHASSIS_ONYX) ? 1.25f : 1.05f);
    draw_mech_geometry(m, true, false, stealth_black);
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glEnable(GL_LIGHTING);
}

/* ---------- Projectiles, Beams, Debris ---------- */

static void draw_fx(const GameState *gs) {
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);

    /* Beams (Laser rays) */
    for (int i = 0; i < MAX_BEAMS; i++) {
        const BeamFX *b = &gs->beams[i];
        if (!b->active) continue;
        float a = clampf(b->life / b->max_life, 0.0f, 1.0f);
        glLineWidth(b->width + 1.5f);
        glColor3f(b->color[0] * a, b->color[1] * a, b->color[2] * a);
        glBegin(GL_LINES);
        glVertex3f(b->start.x, b->start.y, b->start.z);
        glVertex3f(b->end.x,   b->end.y,   b->end.z);
        glEnd();
        /* Hot white core */
        glLineWidth(1.5f);
        glColor3f(1.0f * a, 1.0f * a, 1.0f * a);
        glBegin(GL_LINES);
        glVertex3f(b->start.x, b->start.y, b->start.z);
        glVertex3f(b->end.x,   b->end.y,   b->end.z);
        glEnd();
    }

    /* Projectiles (plasma bolts, autocannon/rail tracers, seeker/salvo trails) */
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        const Projectile *p = &gs->projs[i];
        if (!p->active) continue;
        Vec3 tail = vec3_sub(p->pos, vec3_scale(vec3_norm(p->vel), (p->type == WPN_SEEKER) ? 6.5f : 4.2f));
        glLineWidth((p->type == WPN_PLASMA) ? 4.0f : 2.5f);
        glColor3fv(p->color);
        glBegin(GL_LINES);
        glVertex3f(tail.x, tail.y, tail.z);
        glVertex3f(p->pos.x, p->pos.y, p->pos.z);
        glEnd();

        glPushMatrix();
        glTranslatef(p->pos.x, p->pos.y, p->pos.z);
        float rad = (p->type == WPN_PLASMA) ? 0.95f : (p->type == WPN_RAIL ? 0.70f : 0.45f);
        glColor3f(1.0f, 1.0f, 1.0f);
        draw_octahedron(rad * 0.55f);
        glColor3fv(p->color);
        draw_octahedron(rad);
        glPopMatrix();
    }

    /* Tumbling flat-shaded Debris */
    glEnable(GL_CULL_FACE);
    if (!gs->wireframe) glEnable(GL_LIGHTING);
    for (int i = 0; i < MAX_DEBRIS; i++) {
        const Debris *d = &gs->debris[i];
        if (!d->active) continue;
        glPushMatrix();
        glTranslatef(d->pos.x, d->pos.y, d->pos.z);
        glRotatef(RAD2DEG(d->rot.x), 1.0f, 0.0f, 0.0f);
        glRotatef(RAD2DEG(d->rot.y), 0.0f, 1.0f, 0.0f);
        glColor3fv(d->color);
        draw_octahedron(d->size);
        glPopMatrix();
    }
    glLineWidth(1.0f);
}


/* ---------- v1.1 Mirrored City: flat-shaded blocks + CTF flag beacons ---------- */

static void draw_city_box(float x0, float y0, float z0, float x1, float y1, float z1) {
    Vec3 a = {x0, y0, z1}, b = {x1, y0, z1}, c = {x1, y0, z0}, d = {x0, y0, z0};
    Vec3 e = {x0, y1, z1}, f = {x1, y1, z1}, g = {x1, y1, z0}, h = {x0, y1, z0};
    glBegin(GL_QUADS);
    draw_quad_flat(a, b, f, e);
    draw_quad_flat(b, c, g, f);
    draw_quad_flat(c, d, h, g);
    draw_quad_flat(d, a, e, h);
    draw_quad_flat(e, f, g, h);
    glEnd();
}

static void draw_city(const GameState *gs) {
    if (!city_active()) return;
    if (gs->wireframe) {
        glDisable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        glColor3f(0.10f, 0.72f, 0.28f);
    } else {
        glEnable(GL_LIGHTING);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
    for (int i = 0; i < g_building_count; i++) {
        const Building *b = &g_buildings[i];
        float base = 0.0f;
        if (b->kind == 0)      glColor3f(0.46f, 0.48f, 0.56f);
        else if (b->kind == 1) glColor3f(0.58f, 0.52f, 0.44f);
        else                   glColor3f(0.40f, 0.44f, 0.50f);
        draw_city_box(b->x - b->hw, base, b->z - b->hd, b->x + b->hw, base + b->h, b->z + b->hd);
        /* darker roof lip for a retro block silhouette */
        if (!gs->wireframe) glColor3f(0.30f, 0.31f, 0.36f);
        draw_city_box(b->x - b->hw - 0.6f, base + b->h, b->z - b->hd - 0.6f,
                      b->x + b->hw + 0.6f, base + b->h + 1.2f, b->z + b->hd + 0.6f);
    }
    glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    if (gs->mode != MODE_CTF) return;

    /* Flag pedestals + beacons */
    glDisable(GL_LIGHTING);
    for (int t = 0; t < 2; t++) {
        const float *col = (t == 0) ? (const float[]){0.25f, 0.55f, 1.0f} : (const float[]){1.0f, 0.22f, 0.18f};
        Vec3 bp = g_base_pos[t];
        glEnable(GL_LIGHTING);
        glColor3f(col[0] * 0.6f, col[1] * 0.6f, col[2] * 0.6f);
        glPushMatrix();
        glTranslatef(bp.x, 0.0f, bp.z);
        draw_city_box(-6.0f, 0.0f, -6.0f, 6.0f, 1.6f, 6.0f);
        glPopMatrix();
        glDisable(GL_LIGHTING);

        Vec3 fp = bp;
        bool carried = (gs->ctf_flag_state[t] == FLAG_TAKEN);
        if (gs->ctf_flag_state[t] == FLAG_DROPPED) fp = gs->ctf_flag_pos[t];
        if (carried) {
            int c = gs->ctf_carrier[t];
            if (c >= 0 && c < gs->mech_count) fp = gs->mechs[c].pos;
        }
        float top = carried ? fp.y + 34.0f : 30.0f;
        float pulse = 0.55f + 0.45f * sinf(gs->sim_time * (carried ? 9.0f : 3.0f));
        /* pole */
        glLineWidth(3.0f);
        glColor3f(0.8f, 0.8f, 0.85f);
        glBegin(GL_LINES);
        glVertex3f(fp.x, fp.y, fp.z);
        glVertex3f(fp.x, carried ? top : 14.0f, fp.z);
        glEnd();
        /* beacon column visible over low blocks */
        glLineWidth(carried ? 6.0f : 4.0f);
        glColor4f(col[0], col[1], col[2], pulse);
        glBegin(GL_LINES);
        glVertex3f(fp.x, carried ? fp.y + 12.0f : 2.0f, fp.z);
        glVertex3f(fp.x, top + 40.0f, fp.z);
        glEnd();
        /* flag cloth */
        float fy = carried ? fp.y + 26.0f : 13.0f;
        glColor3f(col[0], col[1], col[2]);
        glBegin(GL_TRIANGLES);
        glVertex3f(fp.x, fy, fp.z);
        glVertex3f(fp.x + 7.0f, fy - 2.0f, fp.z);
        glVertex3f(fp.x, fy - 4.0f, fp.z);
        glEnd();
    }
    glLineWidth(1.0f);
    glEnable(GL_LIGHTING);
}

/* ---------- Main 3D Frame Render ---------- */

void render_frame(GameState *gs, int win_w, int win_h) {
    if (win_w < 1) win_w = 1;
    if (win_h < 1) win_h = 1;
    const BiomePalette *bp = &BIOME_PALETTES[gs->biome];

    glViewport(0, 0, win_w, win_h);
    glClearColor(bp->fog[0], bp->fog[1], bp->fog[2], 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    draw_sky_backdrop(bp, gs->wireframe);

    const Mech *p = &gs->mechs[0];
    const ChassisSpec *cs = &CHASSIS_SPECS[p->chassis];
    float wy = p->leg_yaw + p->torso_yaw;
    float cp = cosf(p->pitch);
    Vec3 aim = { sinf(wy) * cp, sinf(p->pitch), -cosf(wy) * cp };

    float bob = p->grounded ? fabsf(cosf(p->stride_phase)) * 0.25f * clampf(fabsf(p->speed) / 14.0f, 0.0f, 1.0f) : 0.0f;
    float shake_x = (gs->shake_timer > 0.0f) ? sinf(gs->sim_time * 95.0f) * gs->shake_mag : 0.0f;
    float shake_y = (gs->shake_timer > 0.0f) ? cosf(gs->sim_time * 82.0f) * gs->shake_mag : 0.0f;

    Vec3 eye, center;
    if (gs->cam_mode == CAM_CHASE) {
        Vec3 behind = { -sinf(wy) * 20.0f, cs->height + 5.5f, cosf(wy) * 20.0f };
        eye    = vec3_add(p->pos, behind);
        float gy = sim_terrain_height(eye.x, eye.z, gs->biome) + 2.0f;
        if (eye.y < gy) eye.y = gy;
        center = vec3_add(p->pos, (Vec3){ sinf(wy) * 28.0f, cs->height * 0.85f + sinf(p->pitch) * 14.0f, -cosf(wy) * 28.0f });
    } else {
        eye    = vec3_add(p->pos, (Vec3){ shake_x, cs->height + bob + shake_y, 0.0f });
        center = vec3_add(eye, vec3_scale(aim, 60.0f));
    }

    gs->cam_pos  = eye;
    gs->cam_proj = mat4_perspective(62.0f, (float)win_w / (float)win_h, 0.6f, 650.0f);
    gs->cam_view = mat4_lookat(eye, center, (Vec3){0.0f, 1.0f, 0.0f});

    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(gs->cam_proj.m);
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(gs->cam_view.m);

    setup_lights_and_fog(bp, gs->wireframe);
    draw_terrain(gs, bp);
    draw_props(gs, bp);
    draw_city(gs);

    for (int i = 0; i < gs->mech_count; i++) {
        if (i == 0 && gs->cam_mode != CAM_CHASE) continue; /* Don't draw own mech in 1st-person */
        draw_mech(&gs->mechs[i], gs->wireframe, gs->stealth_paint && gs->mechs[i].team == 0);
    }

    draw_fx(gs);
}

/* ---------- Title Screen 3D Rotating Mech Turntable ---------- */

void render_title_turntable(GameState *gs, int win_w, int win_h) {
    if (win_w < 1) win_w = 1;
    if (win_h < 1) win_h = 1;

    glViewport(0, 0, win_w, win_h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    Mat4 proj = mat4_perspective(46.0f, (float)win_w / (float)win_h, 0.5f, 200.0f);
    /* Frame the rotating hero mech slightly right-of-center so menu stays ultra clean */
    Mat4 view = mat4_lookat((Vec3){-5.4f, 9.2f, 25.5f}, (Vec3){-4.0f, 6.8f, 0.0f}, (Vec3){0.0f, 1.0f, 0.0f});

    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(proj.m);
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(view.m);

    glDisable(GL_FOG);
    GLfloat l0_pos[4]  = { 0.6f, 0.7f, 0.8f, 0.0f };
    GLfloat l0_diff[4] = { 0.95f, 0.92f, 0.96f, 1.0f };
    GLfloat l0_amb[4]  = { 0.24f, 0.22f, 0.26f, 1.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, l0_pos);
    glLightfv(GL_LIGHT0, GL_DIFFUSE,  l0_diff);
    glLightfv(GL_LIGHT0, GL_AMBIENT,  l0_amb);

    GLfloat l1_pos[4]  = { -0.8f, 0.2f, -0.5f, 0.0f };
    GLfloat l1_diff[4] = { 0.75f, 0.16f, 0.16f, 1.0f }; /* Crimson rim light! */
    glLightfv(GL_LIGHT1, GL_POSITION, l1_pos);
    glLightfv(GL_LIGHT1, GL_DIFFUSE,  l1_diff);

    /* Tactical rotating turntable grid under the mech */
    glDisable(GL_LIGHTING);
    glLineWidth(1.0f);
    glColor3f(0.55f, 0.12f, 0.14f);
    glBegin(GL_LINES);
    for (int i = -6; i <= 6; i++) {
        float c = (float)i * 1.4f;
        glVertex3f(c, 0.0f, -8.4f); glVertex3f(c, 0.0f, 8.4f);
        glVertex3f(-8.4f, 0.0f, c); glVertex3f(8.4f, 0.0f, c);
    }
    glEnd();

    Mech hero;
    memset(&hero, 0, sizeof(hero));
    hero.active    = true;
    hero.alive     = true;
    hero.team      = 0;
    hero.chassis   = gs->player_chassis;
    hero.leg_yaw   = gs->sim_time * 0.55f + 2.25f;
    hero.torso_yaw = sinf(gs->sim_time * 0.9f) * 0.22f;
    draw_mech(&hero, gs->wireframe, gs->stealth_paint);
}

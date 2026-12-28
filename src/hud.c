#include "stomp3d.h"
#include <GL/gl.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

/* ---------- Built-in 5x7 Pixel-Quad HUD Font (Zero External Files) ---------- */

typedef struct { char ch; uint8_t rows[7]; } Glyph5x7;

static const Glyph5x7 FONT_5X7[] = {
    {'A', {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'B', {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
    {'C', {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}},
    {'D', {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}},
    {'E', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}},
    {'F', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
    {'G', {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}},
    {'H', {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'I', {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}},
    {'J', {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}},
    {'K', {0x11,0x12,0x14,0x18,0x14,0x12,0x11}},
    {'L', {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
    {'M', {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}},
    {'N', {0x11,0x19,0x15,0x13,0x11,0x11,0x11}},
    {'O', {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}},
    {'P', {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
    {'Q', {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}},
    {'R', {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
    {'S', {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}},
    {'T', {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
    {'U', {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}},
    {'V', {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
    {'W', {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}},
    {'X', {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
    {'Y', {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}},
    {'Z', {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}},
    {'0', {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}},
    {'1', {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
    {'2', {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}},
    {'3', {0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}},
    {'4', {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}},
    {'5', {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
    {'6', {0x0E,0x10,0x10,0x1E,0x11,0x11,0x0E}},
    {'7', {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
    {'8', {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}},
    {'9', {0x0E,0x11,0x11,0x0F,0x01,0x01,0x0E}},
    {'.', {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}},
    {',', {0x00,0x00,0x00,0x00,0x00,0x04,0x08}},
    {':', {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}},
    {'-', {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}},
    {'+', {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}},
    {'/', {0x01,0x02,0x02,0x04,0x08,0x08,0x10}},
    {'!', {0x04,0x04,0x04,0x04,0x04,0x00,0x04}},
    {'%', {0x18,0x19,0x02,0x04,0x08,0x13,0x03}},
    {'[', {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}},
    {']', {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}},
    {'(', {0x02,0x04,0x08,0x08,0x08,0x04,0x02}},
    {')', {0x08,0x04,0x02,0x02,0x02,0x04,0x08}},
    {'*', {0x00,0x04,0x15,0x0E,0x15,0x04,0x00}},
    {'<', {0x02,0x04,0x08,0x10,0x08,0x04,0x02}},
    {'>', {0x08,0x04,0x02,0x01,0x02,0x04,0x08}},
    {'_', {0x00,0x00,0x00,0x00,0x00,0x00,0x1F}},
    {' ', {0x00,0x00,0x00,0x00,0x00,0x00,0x00}},
};

static const uint8_t *find_glyph(char c) {
    char u = (char)toupper((unsigned char)c);
    size_t n = sizeof(FONT_5X7) / sizeof(FONT_5X7[0]);
    for (size_t i = 0; i < n; i++) {
        if (FONT_5X7[i].ch == u) return FONT_5X7[i].rows;
    }
    return FONT_5X7[n - 1].rows;
}

static void draw_text(float x, float y, float scale, float r, float g, float b, float a, const char *s) {
    if (!s || !*s) return;
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    float cx = x;
    for (; *s; s++) {
        const uint8_t *rows = find_glyph(*s);
        for (int row = 0; row < 7; row++) {
            uint8_t bits = rows[row];
            for (int col = 0; col < 5; col++) {
                if (bits & (1u << (4 - col))) {
                    float px = cx + (float)col * scale;
                    float py = y  + (float)row * scale;
                    glVertex2f(px,         py);
                    glVertex2f(px + scale, py);
                    glVertex2f(px + scale, py + scale);
                    glVertex2f(px,         py + scale);
                }
            }
        }
        cx += 6.0f * scale;
    }
    glEnd();
}

static float text_width(const char *s, float scale) {
    return s ? (float)strlen(s) * 6.0f * scale : 0.0f;
}

/* ---------- 2D Ortho Primitives (Normalized 1280x720) ---------- */

static void begin_hud_2d(int win_w, int win_h) {
    glViewport(0, 0, win_w, win_h);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, 1280.0, 720.0, 0.0, -1.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

static void end_hud_2d(void) {
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

static void fill_rect(float x, float y, float w, float h, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y);
    glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

static void stroke_rect(float x, float y, float w, float h, float lw, float r, float g, float b, float a) {
    glLineWidth(lw);
    glColor4f(r, g, b, a);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y); glVertex2f(x + w, y);
    glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

static void draw_line(float x0, float y0, float x1, float y1, float lw, float r, float g, float b, float a) {
    glLineWidth(lw);
    glColor4f(r, g, b, a);
    glBegin(GL_LINES);
    glVertex2f(x0, y0); glVertex2f(x1, y1);
    glEnd();
}

static void draw_circle(float cx, float cy, float rad, int segs, float lw, float r, float g, float b, float a) {
    glLineWidth(lw);
    glColor4f(r, g, b, a);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < segs; i++) {
        float ang = (float)i * (2.0f * PI_F / (float)segs);
        glVertex2f(cx + cosf(ang) * rad, cy + sinf(ang) * rad);
    }
    glEnd();
}

/* MW2 Armor Color Ramp: Blue (healthy) -> Cyan -> Amber (damaged) -> Red (critical) -> Dark (blown) */
static void zone_color_mw2(const Mech *m, HitZone z, float out[3]) {
    if (m->internal[z] <= 0.0f) {
        out[0] = 0.20f; out[1] = 0.20f; out[2] = 0.22f;
        return;
    }
    float ap = (m->armor_max[z] > 0.0f) ? (m->armor[z] / m->armor_max[z]) : 0.0f;
    if (ap > 0.72f) {
        out[0] = 0.18f; out[1] = 0.62f; out[2] = 1.00f; /* Classic MW2 crisp blue */
    } else if (ap > 0.40f) {
        out[0] = 0.98f; out[1] = 0.76f; out[2] = 0.14f; /* Amber */
    } else if (ap > 0.05f) {
        out[0] = 1.00f; out[1] = 0.36f; out[2] = 0.12f; /* Orange-red */
    } else {
        out[0] = 1.00f; out[1] = 0.12f; out[2] = 0.12f; /* Internal exposed red */
    }
}

/* ---------- MW2 Mech Paper Doll (Wireframe or Solid Silhouette) ---------- */

static void draw_mech_paperdoll(const Mech *m, float cx, float cy, float sc, bool solid) {
    /* 8 mech damage zones: HD, CT, LT, RT, LA, RA, LL, RL */
    const float rects[ZONE_COUNT][4] = {
        /* x_off, y_off, w, h */
        [ZONE_HD] = { -11, -64, 22, 16 },
        [ZONE_CT] = { -14, -44, 28, 40 },
        [ZONE_LT] = { -32, -46, 15, 36 },
        [ZONE_RT] = {  17, -46, 15, 36 },
        [ZONE_LA] = { -50, -40, 14, 42 },
        [ZONE_RA] = {  36, -40, 14, 42 },
        [ZONE_LL] = { -26,   2, 20, 48 },
        [ZONE_RL] = {   6,   2, 20, 48 },
    };

    for (int z = 0; z < ZONE_COUNT; z++) {
        float col[3];
        zone_color_mw2(m, (HitZone)z, col);
        float x = cx + rects[z][0] * sc;
        float y = cy + rects[z][1] * sc;
        float w = rects[z][2] * sc;
        float h = rects[z][3] * sc;
        if (solid) {
            fill_rect(x, y, w, h, col[0], col[1], col[2], 0.88f);
            stroke_rect(x, y, w, h, 1.2f, 0.05f, 0.08f, 0.12f, 0.95f);
        } else {
            fill_rect(x, y, w, h, col[0], col[1], col[2], 0.18f);
            stroke_rect(x, y, w, h, 1.8f, col[0], col[1], col[2], 0.95f);
        }
    }
}

/* ---------- Solid Black Angular MW2 Cockpit Struts + Chin-Glass Viewport ---------- */

static void draw_cockpit_struts(void) {
    /*
     * Classic 1995 DOS MechWarrior 2 cockpit canopy frame:
     * - Thick solid black left & right angular pillars
     * - Upper corner brow braces
     * - Horizontal lower crossbar at y=528..564 with VISIBLE CHIN-GLASS VIEWPORT below (y=564..720)!
     */
    glColor4f(0.02f, 0.02f, 0.03f, 1.0f);

    /* Left angled pillar */
    glBegin(GL_QUADS);
    glVertex2f(0.0f,   0.0f); glVertex2f(58.0f,  0.0f);
    glVertex2f(22.0f, 540.0f); glVertex2f(0.0f,  540.0f);
    glEnd();
    /* Left lower diagonal brace into chin glass */
    glBegin(GL_QUADS);
    glVertex2f(0.0f,  528.0f); glVertex2f(175.0f, 528.0f);
    glVertex2f(92.0f, 720.0f); glVertex2f(0.0f,   720.0f);
    glEnd();

    /* Right angled pillar */
    glBegin(GL_QUADS);
    glVertex2f(1222.0f, 0.0f); glVertex2f(1280.0f, 0.0f);
    glVertex2f(1280.0f, 540.0f); glVertex2f(1258.0f, 540.0f);
    glEnd();
    /* Right lower diagonal brace into chin glass */
    glBegin(GL_QUADS);
    glVertex2f(1105.0f, 528.0f); glVertex2f(1280.0f, 528.0f);
    glVertex2f(1280.0f, 720.0f); glVertex2f(1188.0f, 720.0f);
    glEnd();

    /* Top canopy brow */
    glBegin(GL_QUADS);
    glVertex2f(0.0f,   0.0f); glVertex2f(1280.0f, 0.0f);
    glVertex2f(1230.0f, 20.0f); glVertex2f(50.0f, 20.0f);
    glEnd();

    /* Horizontal lower crossbar (leaves open chin-glass viewport from y=560..704!) */
    glBegin(GL_QUADS);
    glVertex2f(0.0f,    528.0f); glVertex2f(1280.0f, 528.0f);
    glVertex2f(1280.0f, 560.0f); glVertex2f(0.0f,    560.0f);
    glEnd();

    /* Thin bottom chin-frame lip */
    glBegin(GL_QUADS);
    glVertex2f(0.0f, 706.0f); glVertex2f(1280.0f, 706.0f);
    glVertex2f(1280.0f, 720.0f); glVertex2f(0.0f, 720.0f);
    glEnd();

    /* Subtle dark gunmetal bevel edges so angular struts read cleanly */
    draw_line(58.0f,   20.0f,  22.0f,  528.0f, 1.5f, 0.16f, 0.18f, 0.22f, 0.9f);
    draw_line(1222.0f, 20.0f, 1258.0f, 528.0f, 1.5f, 0.16f, 0.18f, 0.22f, 0.9f);
    draw_line(22.0f,  528.0f, 1258.0f, 528.0f, 1.5f, 0.18f, 0.20f, 0.24f, 0.9f);
    draw_line(160.0f, 560.0f, 1120.0f, 560.0f, 1.5f, 0.14f, 0.16f, 0.20f, 0.9f);
    draw_line(160.0f, 560.0f,   92.0f, 706.0f, 1.5f, 0.14f, 0.16f, 0.20f, 0.9f);
    draw_line(1120.0f, 560.0f, 1188.0f, 706.0f, 1.5f, 0.14f, 0.16f, 0.20f, 0.9f);
}

/* ---------- 1995 DOS MechWarrior 2 Minimalist Vector Cockpit HUD ---------- */

void hud_draw_cockpit(const GameState *gs, const InputState *in, int win_w, int win_h) {
    begin_hud_2d(win_w, win_h);

    if (gs->cam_mode == CAM_COCKPIT) {
        draw_cockpit_struts();
    }

    const Mech *p = &gs->mechs[0];
    const ChassisSpec *cs = &CHASSIS_SPECS[p->chassis];
    const float GRN[3] = { 0.16f, 0.96f, 0.30f };
    const float AMB[3] = { 0.98f, 0.80f, 0.16f };
    const float RED[3] = { 1.00f, 0.20f, 0.16f };
    const float BLU[3] = { 0.22f, 0.66f, 1.00f };

    /* ===== 1. TOP-LEFT: CIRCULAR YELLOW/AMBER WIREFRAME RADAR ===== */
    {
        float rcx = 112.0f, rcy = 104.0f, rrad = 64.0f;
        /* Faint dark tint inside radar ring for readability */
        glColor4f(0.0f, 0.02f, 0.01f, 0.32f);
        glBegin(GL_TRIANGLE_FAN);
        glVertex2f(rcx, rcy);
        for (int i = 0; i <= 32; i++) {
            float a = (float)i * (2.0f * PI_F / 32.0f);
            glVertex2f(rcx + cosf(a) * rrad, rcy + sinf(a) * rrad);
        }
        glEnd();

        draw_circle(rcx, rcy, rrad, 40, 1.8f, AMB[0], AMB[1], AMB[2], 0.92f);
        draw_circle(rcx, rcy, rrad * 0.50f, 32, 1.0f, AMB[0], AMB[1], AMB[2], 0.32f);

        /* 90-degree FOV cone lines */
        float wy = p->leg_yaw + p->torso_yaw;
        float cone = DEG2RAD(45.0f);
        draw_line(rcx, rcy, rcx - sinf(cone) * rrad, rcy - cosf(cone) * rrad, 1.2f, GRN[0], GRN[1], GRN[2], 0.70f);
        draw_line(rcx, rcy, rcx + sinf(cone) * rrad, rcy - cosf(cone) * rrad, 1.2f, GRN[0], GRN[1], GRN[2], 0.70f);

        /* Green player wedge at center */
        glColor4f(GRN[0], GRN[1], GRN[2], 0.95f);
        glBegin(GL_TRIANGLES);
        glVertex2f(rcx, rcy - 6.0f);
        glVertex2f(rcx - 4.5f, rcy + 5.0f);
        glVertex2f(rcx + 4.5f, rcy + 5.0f);
        glEnd();

        /* Blips for all other mechs (relative to torso heading) */
        const float radar_range = 240.0f;
        for (int i = 1; i < gs->mech_count; i++) {
            const Mech *o = &gs->mechs[i];
            if (!o->active || !o->alive) continue;
            float dx = o->pos.x - p->pos.x;
            float dz = o->pos.z - p->pos.z;
            /* Rotate by -wy so player forward (-Z) is UP on radar */
            float rx =  dx * cosf(wy) + dz * sinf(wy);
            float rz = -dx * sinf(wy) + dz * cosf(wy);
            float bx = rcx + (rx / radar_range) * rrad;
            float by = rcy + (rz / radar_range) * rrad;
            float d2 = sqrtf((bx - rcx)*(bx - rcx) + (by - rcy)*(by - rcy));
            if (d2 > rrad - 4.0f) {
                bx = rcx + (bx - rcx) * ((rrad - 4.0f) / d2);
                by = rcy + (by - rcy) * ((rrad - 4.0f) / d2);
            }
            const float *bc = (o->team == 0) ? GRN : ((i == p->target_id) ? RED : AMB);
            fill_rect(bx - 3.0f, by - 3.0f, 6.0f, 6.0f, bc[0], bc[1], bc[2], 1.0f);
            if (i == p->target_id) {
                stroke_rect(bx - 5.5f, by - 5.5f, 11.0f, 11.0f, 1.2f, RED[0], RED[1], RED[2], 0.95f);
            }
        }
        draw_text(rcx - rrad - 4.0f, rcy - rrad - 16.0f, 1.8f, GRN[0], GRN[1], GRN[2], 0.95f, "R: 1.0KM");
    }

    /* ===== 2. TOP-CENTER: BRIGHT GREEN COMPASS TAPE ===== */
    {
        float cx0 = 420.0f, cx1 = 860.0f, cy = 44.0f;
        float mid = (cx0 + cx1) * 0.5f;
        draw_line(cx0, cy, cx1, cy, 1.5f, GRN[0], GRN[1], GRN[2], 0.88f);

        float ly = isfinite(p->leg_yaw)   ? p->leg_yaw   : 0.0f;
        float ty = isfinite(p->torso_yaw) ? p->torso_yaw : 0.0f;
        float torso_deg = fmodf(RAD2DEG(ly + ty), 360.0f);
        if (torso_deg < 0.0f) torso_deg += 360.0f;
        torso_deg = clampf(torso_deg, 0.0f, 359.999f);
        float leg_deg = fmodf(RAD2DEG(ly), 360.0f);
        if (leg_deg < 0.0f) leg_deg += 360.0f;
        leg_deg = clampf(leg_deg, 0.0f, 359.999f);

        float base_tick = floorf(torso_deg / 5.0f) * 5.0f;
        /* Draw ticks for headings within +/- 75 deg of torso_deg */
        for (int deg = -75; deg <= 75; deg += 5) {
            float hf = fmodf(base_tick + (float)deg + 360.0f, 360.0f);
            if (hf < 0.0f) hf += 360.0f;
            int h = ((int)(hf + 0.5f)) % 360;
            float diff = (float)h - torso_deg;
            if (diff > 180.0f)  diff -= 360.0f;
            if (diff < -180.0f) diff += 360.0f;
            float tx = mid + diff * 2.8f;
            if (tx < cx0 + 4.0f || tx > cx1 - 4.0f) continue;
            bool major = (h % 30 == 0);
            float th = major ? 10.0f : 5.0f;
            draw_line(tx, cy - th, tx, cy, 1.3f, GRN[0], GRN[1], GRN[2], major ? 0.95f : 0.60f);
            if (major) {
                char buf[8];
                snprintf(buf, sizeof(buf), "%03d", h);
                draw_text(tx - 11.0f, cy - 23.0f, 1.5f, GRN[0], GRN[1], GRN[2], 0.95f, buf);
            }
        }
        /* Green torso chevron at center */
        draw_line(mid - 6.0f, cy + 9.0f, mid, cy + 2.0f, 2.0f, GRN[0], GRN[1], GRN[2], 1.0f);
        draw_line(mid + 6.0f, cy + 9.0f, mid, cy + 2.0f, 2.0f, GRN[0], GRN[1], GRN[2], 1.0f);

        /* Red leg-heading chevron */
        float ldiff = leg_deg - torso_deg;
        if (ldiff > 180.0f)  ldiff -= 360.0f;
        if (ldiff < -180.0f) ldiff += 360.0f;
        float lx = clampf(mid + ldiff * 2.8f, cx0 + 8.0f, cx1 - 8.0f);
        draw_line(lx - 6.0f, cy + 16.0f, lx, cy + 9.0f, 2.0f, RED[0], RED[1], RED[2], 1.0f);
        draw_line(lx + 6.0f, cy + 16.0f, lx, cy + 9.0f, 2.0f, RED[0], RED[1], RED[2], 1.0f);
    }

    /* ===== 3. TOP-RIGHT: CLEAN 2-COLUMN MW2 WEAPON LIST ===== */
    {
        float wx = 986.0f, wy0 = 28.0f;
        for (int w = 0; w < MAX_WEAPONS; w++) {
            const WeaponSlot *ws = &p->weapons[w];
            const WeaponSpec *sp = &WEAPON_SPECS[ws->type];
            float ry = wy0 + (float)w * 26.0f;

            const float *col = GRN;
            if (ws->destroyed || (ws->ammo_max > 0 && ws->ammo <= 0)) col = RED;
            else if (ws->cooldown > 0.0f) col = AMB;

            if (w == p->selected_group) {
                stroke_rect(wx - 8.0f, ry - 4.0f, 242.0f, 22.0f, 1.5f, GRN[0], GRN[1], GRN[2], 0.92f);
            }
            char line_l[32], line_r[16];
            snprintf(line_l, sizeof(line_l), "%d %s", w + 1, sp->short_name);
            if (ws->destroyed)     snprintf(line_r, sizeof(line_r), "OUT");
            else if (ws->ammo_max) snprintf(line_r, sizeof(line_r), "%3d", ws->ammo);
            else                   snprintf(line_r, sizeof(line_r), "INF");

            draw_text(wx, ry, 2.0f, col[0], col[1], col[2], 0.96f, line_l);
            draw_text(wx + 178.0f, ry, 2.0f, col[0], col[1], col[2], 0.96f, line_r);
        }
    }

    /* ===== 4. CENTER: MW2 8-SPOKE RADIAL CROSSHAIR + RED 4-CORNER TARGET LOCK BOX ===== */
    {
        float cx = 640.0f, cy = 360.0f;
        float r_in = 14.0f, r_out = 28.0f;
        draw_circle(cx, cy, r_in, 24, 1.4f, GRN[0], GRN[1], GRN[2], 0.85f);
        for (int i = 0; i < 8; i++) {
            float a = (float)i * (PI_F * 0.25f);
            float len = (i % 2 == 0) ? r_out : (r_out - 6.0f);
            draw_line(cx + cosf(a) * r_in, cy + sinf(a) * r_in,
                      cx + cosf(a) * len,  cy + sinf(a) * len,
                      1.5f, GRN[0], GRN[1], GRN[2], 0.92f);
        }

        if (p->target_id >= 0 && p->target_id < gs->mech_count) {
            const Mech *tgt = &gs->mechs[p->target_id];
            if (tgt->active && tgt->alive) {
                float dist = vec3_len(vec3_sub(tgt->pos, p->pos));
                const WeaponSpec *act = &WEAPON_SPECS[p->weapons[p->selected_group].type];
                const float *rcol = (dist <= act->range_opt) ? GRN : ((dist <= act->range_max) ? AMB : RED);
                char rbuf[24];
                snprintf(rbuf, sizeof(rbuf), "%dM", (int)dist);
                draw_text(cx - text_width(rbuf, 1.8f) * 0.5f, cy + 36.0f, 1.8f, rcol[0], rcol[1], rcol[2], 0.95f, rbuf);

                if (p->seeker_locked) {
                    const char *lk = "[ SEEKER LOCKED! ]";
                    draw_text(cx - text_width(lk, 1.9f) * 0.5f, cy - 52.0f, 1.9f, RED[0], RED[1], RED[2], 0.96f, lk);
                } else if (p->seeker_lock > 0.05f) {
                    char lb[32];
                    snprintf(lb, sizeof(lb), "[ LOCK %d%% ]", (int)(p->seeker_lock * 100.0f));
                    draw_text(cx - text_width(lb, 1.7f) * 0.5f, cy - 50.0f, 1.7f, AMB[0], AMB[1], AMB[2], 0.92f, lb);
                }

                /* 3D-projected bright red 4-corner bracket lock box around locked enemy! */
                const ChassisSpec *tcs = &CHASSIS_SPECS[tgt->chassis];
                Vec3 tcenter = vec3_add(tgt->pos, (Vec3){0.0f, tcs->height * 0.52f, 0.0f});
                float sx = 0.0f, sy = 0.0f, sz = 0.0f;
                if (mat4_project(tcenter, gs->cam_view, gs->cam_proj, 1280, 720, &sx, &sy, &sz)) {
                    float bw = clampf(3200.0f / (dist > 12.0f ? dist : 12.0f), 26.0f, 130.0f);
                    float bh = bw * 1.25f;
                    float x0 = sx - bw * 0.5f, x1 = sx + bw * 0.5f;
                    float y0 = sy - bh * 0.5f, y1 = sy + bh * 0.5f;
                    float cl = clampf(bw * 0.28f, 8.0f, 22.0f);
                    /* 4 crisp red corner brackets */
                    draw_line(x0, y0, x0 + cl, y0, 2.2f, RED[0], RED[1], RED[2], 0.95f);
                    draw_line(x0, y0, x0, y0 + cl, 2.2f, RED[0], RED[1], RED[2], 0.95f);
                    draw_line(x1, y0, x1 - cl, y0, 2.2f, RED[0], RED[1], RED[2], 0.95f);
                    draw_line(x1, y0, x1, y0 + cl, 2.2f, RED[0], RED[1], RED[2], 0.95f);
                    draw_line(x0, y1, x0 + cl, y1, 2.2f, RED[0], RED[1], RED[2], 0.95f);
                    draw_line(x0, y1, x0, y1 - cl, 2.2f, RED[0], RED[1], RED[2], 0.95f);
                    draw_line(x1, y1, x1 - cl, y1, 2.2f, RED[0], RED[1], RED[2], 0.95f);
                    draw_line(x1, y1, x1, y1 - cl, 2.2f, RED[0], RED[1], RED[2], 0.95f);
                }
            }
        }
    }

    /* ===== 5. LEFT: ALTITUDE READOUT + VERTICAL JUMP-ALTITUDE LADDER ===== */
    {
        float gy = sim_terrain_height(p->pos.x, p->pos.z, gs->biome);
        float alt = p->pos.y - gy;
        if (alt < 0.0f) alt = 0.0f;
        char abuf[32];
        snprintf(abuf, sizeof(abuf), "ALT: %.2f M", alt);
        draw_text(44.0f, 344.0f, 1.9f, GRN[0], GRN[1], GRN[2], 0.95f, abuf);

        /* Subtle vertical green altitude/pitch tick ladder */
        float lx = 44.0f, ly0 = 220.0f, ly1 = 330.0f;
        draw_line(lx, ly0, lx, ly1, 1.2f, GRN[0], GRN[1], GRN[2], 0.55f);
        for (int t = 0; t <= 5; t++) {
            float ty = ly1 - (float)t * ((ly1 - ly0) / 5.0f);
            draw_line(lx, ty, lx + ((t % 5 == 0) ? 12.0f : 7.0f), ty, 1.2f, GRN[0], GRN[1], GRN[2], 0.65f);
        }
        float py = ly1 - clampf(alt / 30.0f, 0.0f, 1.0f) * (ly1 - ly0);
        draw_line(lx - 6.0f, py, lx + 14.0f, py, 2.0f, AMB[0], AMB[1], AMB[2], 0.95f);
    }

    /* ===== 6. RIGHT: SPEED READOUT + FAR-RIGHT VERTICAL THROTTLE BAR ===== */
    {
        float kph = p->speed * 3.6f;
        char sbuf[32];
        snprintf(sbuf, sizeof(sbuf), "SPEED: %d KPH", (int)roundf(kph));
        draw_text(1042.0f, 344.0f, 1.9f, GRN[0], GRN[1], GRN[2], 0.95f, sbuf);

        float bx = 1236.0f, by = 220.0f, bw = 16.0f, bh = 250.0f;
        float zero_y = by + bh * 0.67f; /* 0 throttle line (1/3 reverse, 2/3 forward) */
        stroke_rect(bx, by, bw, bh, 1.8f, RED[0], RED[1], RED[2], 0.92f);
        draw_line(bx - 4.0f, zero_y, bx + bw + 4.0f, zero_y, 1.4f, RED[0], RED[1], RED[2], 0.92f);

        if (p->throttle >= 0.0f) {
            float fh = p->throttle * (zero_y - by - 2.0f);
            fill_rect(bx + 2.0f, zero_y - fh, bw - 4.0f, fh, GRN[0], GRN[1], GRN[2], 0.90f);
        } else {
            float fh = (-p->throttle / 0.5f) * (by + bh - zero_y - 2.0f);
            fill_rect(bx + 2.0f, zero_y, bw - 4.0f, fh, AMB[0], AMB[1], AMB[2], 0.90f);
        }
    }

    /* ===== 7. BOTTOM-LEFT: BLACK TARGET-DAMAGE MFD BOX ===== */
    {
        float mx = 34.0f, my = 566.0f, mw = 164.0f, mh = 132.0f;
        fill_rect(mx, my, mw, mh, 0.01f, 0.02f, 0.03f, 0.88f);
        stroke_rect(mx, my, mw, mh, 1.6f, GRN[0], GRN[1], GRN[2], 0.88f);

        if (p->target_id >= 0 && p->target_id < gs->mech_count && gs->mechs[p->target_id].alive) {
            const Mech *tgt = &gs->mechs[p->target_id];
            draw_mech_paperdoll(tgt, mx + mw * 0.5f, my + 56.0f, 0.72f, true);
            float dist = vec3_len(vec3_sub(tgt->pos, p->pos));
            char tbuf[40];
            snprintf(tbuf, sizeof(tbuf), "%s / %dM", tgt->callsign, (int)dist);
            draw_text(mx + 8.0f, my + mh - 18.0f, 1.55f, RED[0], RED[1], RED[2], 0.96f, tbuf);
        } else {
            draw_text(mx + 22.0f, my + 58.0f, 1.7f, AMB[0], AMB[1], AMB[2], 0.85f, "NO TARGET");
        }
    }

    /* ===== 8. BOTTOM-CENTER: HEAT + dH/dT (BLUE) + JETS (GREEN) GAUGES ===== */
    {
        float gx = 435.0f, gy = 576.0f, gw = 410.0f;
        /* Subtle translucent strip so gauges pop cleanly over chin-glass ground */
        fill_rect(gx - 12.0f, gy - 8.0f, gw + 24.0f, 120.0f, 0.01f, 0.02f, 0.03f, 0.62f);

        /* HEAT bar */
        float hp = clampf(p->heat / p->max_heat, 0.0f, 1.0f);
        const float *hcol = (hp > 0.80f) ? RED : ((hp > 0.50f) ? AMB : GRN);
        draw_text(gx, gy + 2.0f, 1.8f, GRN[0], GRN[1], GRN[2], 0.95f, "HEAT");
        stroke_rect(gx + 82.0f, gy, 270.0f, 18.0f, 1.4f, GRN[0], GRN[1], GRN[2], 0.85f);
        fill_rect(gx + 84.0f, gy + 2.0f, 266.0f * hp, 14.0f, hcol[0], hcol[1], hcol[2], 0.92f);
        char htxt[16];
        snprintf(htxt, sizeof(htxt), "%3d%%", (int)(hp * 100.0f));
        draw_text(gx + 360.0f, gy + 2.0f, 1.8f, hcol[0], hcol[1], hcol[2], 0.95f, htxt);

        /* dH/dT (Heat Rate of Change — classic MW2 blue bar!) */
        float dy = gy + 32.0f;
        float dr = clampf((p->heat_rate + 20.0f) / 40.0f, 0.0f, 1.0f);
        draw_text(gx, dy + 2.0f, 1.8f, BLU[0], BLU[1], BLU[2], 0.95f, "DH/DT");
        stroke_rect(gx + 82.0f, dy, 270.0f, 16.0f, 1.4f, BLU[0], BLU[1], BLU[2], 0.85f);
        float midx = gx + 82.0f + 135.0f;
        draw_line(midx, dy - 2.0f, midx, dy + 18.0f, 1.5f, 1.0f, 1.0f, 1.0f, 0.7f);
        if (dr >= 0.5f) {
            fill_rect(midx, dy + 2.0f, (dr - 0.5f) * 266.0f, 12.0f, BLU[0], BLU[1], BLU[2], 0.92f);
        } else {
            float fw = (0.5f - dr) * 266.0f;
            fill_rect(midx - fw, dy + 2.0f, fw, 12.0f, 0.14f, 0.85f, 0.95f, 0.92f);
        }

        /* JETS (Bright Green Bar) */
        float jy = gy + 62.0f;
        draw_text(gx, jy + 2.0f, 1.8f, GRN[0], GRN[1], GRN[2], 0.95f, "JETS");
        stroke_rect(gx + 82.0f, jy, 270.0f, 16.0f, 1.4f, GRN[0], GRN[1], GRN[2], 0.85f);
        fill_rect(gx + 84.0f, jy + 2.0f, 266.0f * clampf(p->jump_fuel, 0.0f, 1.0f), 12.0f, GRN[0], GRN[1], GRN[2], 0.92f);

        /* Compact status footer: Chassis / Cam / Stick / Net */
        char st[96];
        const char *cam_names[CAM_COUNT] = { "COCKPIT", "HUD-ONLY", "CHASE" };
        snprintf(st, sizeof(st), "%s  CAM:%s  %s%s",
                 cs->name, cam_names[gs->cam_mode],
                 (gs->mode == MODE_DEMO) ? "DEMO" : (in->stick_connected ? "STICK:ON" : "KB+MOUSE"),
                 gs->dev_mode ? (gs->dev_invuln ? "  [DEV:INVULN]" : "  [DEV]") : "");
        draw_text(gx, gy + 90.0f, 1.45f, GRN[0], GRN[1], GRN[2], 0.80f, st);
    }

    /* ===== 9. BOTTOM-RIGHT: WIREFRAME MECH PAPER DOLL ===== */
    {
        float px = 1152.0f, py = 626.0f;
        fill_rect(1080.0f, 558.0f, 168.0f, 144.0f, 0.01f, 0.02f, 0.03f, 0.72f);
        stroke_rect(1080.0f, 558.0f, 168.0f, 144.0f, 1.4f, BLU[0], BLU[1], BLU[2], 0.75f);
        draw_mech_paperdoll(p, px, py - 4.0f, 0.82f, false);
        char apbuf[24];
        snprintf(apbuf, sizeof(apbuf), "ARMOR %d%%", (int)(sim_mech_armor_pct(p) * 100.0f));
        draw_text(1096.0f, 684.0f, 1.55f, BLU[0], BLU[1], BLU[2], 0.95f, apbuf);
    }

    /* ===== 10. ALERTS: REACTOR SHUTDOWN / OVERRIDE / HUD MSG / PAUSE / GAME OVER ===== */
    if (p->shutdown) {
        const char *sd = "FUSION REACTOR SHUT DOWN";
        float w = text_width(sd, 3.0f);
        fill_rect(640.0f - w * 0.5f - 16.0f, 224.0f, w + 32.0f, 38.0f, 0.15f, 0.0f, 0.0f, 0.85f);
        stroke_rect(640.0f - w * 0.5f - 16.0f, 224.0f, w + 32.0f, 38.0f, 2.0f, RED[0], RED[1], RED[2], 1.0f);
        draw_text(640.0f - w * 0.5f, 232.0f, 3.0f, RED[0], RED[1], RED[2], 1.0f, sd);
    } else if (p->override_heat) {
        const char *ov = "THERMAL OVERRIDE ACTIVE";
        draw_text(640.0f - text_width(ov, 2.0f) * 0.5f, 80.0f, 2.0f, AMB[0], AMB[1], AMB[2], 0.95f, ov);
    }

    if (gs->hud_msg_timer > 0.0f && gs->hud_msg[0]) {
        float w = text_width(gs->hud_msg, 2.2f);
        draw_text(640.0f - w * 0.5f, 118.0f, 2.2f, AMB[0], AMB[1], AMB[2], 0.96f, gs->hud_msg);
    }

    if (gs->paused) {
        fill_rect(420.0f, 290.0f, 440.0f, 120.0f, 0.02f, 0.03f, 0.05f, 0.90f);
        stroke_rect(420.0f, 290.0f, 440.0f, 120.0f, 2.0f, GRN[0], GRN[1], GRN[2], 1.0f);
        draw_text(566.0f, 316.0f, 3.2f, GRN[0], GRN[1], GRN[2], 1.0f, "PAUSED");
        draw_text(468.0f, 366.0f, 1.8f, AMB[0], AMB[1], AMB[2], 0.95f, "[P] RESUME   [ESC] TITLE");
    } else if (gs->game_over) {
        const char *hdr = gs->victory ? "MISSION ACCOMPLISHED!" : "MECH DESTROYED!";
        const float *hc = gs->victory ? GRN : RED;
        fill_rect(350.0f, 275.0f, 580.0f, 130.0f, 0.02f, 0.02f, 0.04f, 0.90f);
        stroke_rect(350.0f, 275.0f, 580.0f, 130.0f, 2.2f, hc[0], hc[1], hc[2], 1.0f);
        draw_text(640.0f - text_width(hdr, 3.0f) * 0.5f, 300.0f, 3.0f, hc[0], hc[1], hc[2], 1.0f, hdr);
        char scb[64];
        snprintf(scb, sizeof(scb), "KILLS: %d   SCORE: %d   [ENTER/ESC]", gs->kills, gs->score);
        draw_text(640.0f - text_width(scb, 1.8f) * 0.5f, 358.0f, 1.8f, AMB[0], AMB[1], AMB[2], 0.95f, scb);
    }

    end_hud_2d();
}

/* ---------- Metal Storm x TDU-JAM! Chrome-Band STOMP3D Title Screen ---------- */

static void draw_chrome_band(float y, float h) {
    /* Metallic white -> silver -> steel -> dark -> crimson accent stripe */
    fill_rect(0.0f, y,            1280.0f, h * 0.25f, 0.94f, 0.96f, 1.00f, 0.95f);
    fill_rect(0.0f, y + h*0.25f,  1280.0f, h * 0.28f, 0.62f, 0.66f, 0.72f, 0.95f);
    fill_rect(0.0f, y + h*0.53f,  1280.0f, h * 0.22f, 0.22f, 0.24f, 0.28f, 0.95f);
    fill_rect(0.0f, y + h*0.75f,  1280.0f, h * 0.25f, 0.80f, 0.14f, 0.16f, 0.95f);
}

void hud_draw_title(const GameState *gs, const InputState *in, int win_w, int win_h) {
    begin_hud_2d(win_w, win_h);

    /* Top & bottom Metal Storm chrome horizontal bands */
    draw_chrome_band(34.0f, 14.0f);
    draw_chrome_band(212.0f, 10.0f);
    draw_chrome_band(666.0f, 10.0f);

    /* Bold angular metallic silver-to-crimson STOMP3D logo (multi-layer drop shadow + bevel!) */
    const char *logo = "STOMP3D";
    float ls = 14.0f;
    float lx = 640.0f - text_width(logo, ls) * 0.5f;
    float ly = 72.0f;

    /* Deep crimson drop-shadow */
    draw_text(lx + 6.0f, ly + 6.0f, ls, 0.55f, 0.06f, 0.08f, 0.95f, logo);
    /* Bright crimson body */
    draw_text(lx + 2.0f, ly + 2.0f, ls, 0.88f, 0.14f, 0.16f, 1.00f, logo);
    /* Crisp silver-white metallic top highlight */
    draw_text(lx,        ly,        ls, 0.92f, 0.95f, 1.00f, 0.96f, logo);

    /* Subtitle (NO copyright line!) */
    const char *sub = "PRODUCED BY GROK  *  PRESENTED BY ODGERZ";
    draw_text(640.0f - text_width(sub, 2.2f) * 0.5f, 184.0f, 2.2f, 0.78f, 0.82f, 0.88f, 0.95f, sub);

    /* Left-side translucent menu panel so the rotating 3D mech shines on the right! */
    float mx = 68.0f, my = 248.0f, mw = 486.0f, mh = 392.0f;
    fill_rect(mx, my, mw, mh, 0.03f, 0.03f, 0.05f, 0.80f);
    stroke_rect(mx, my, mw, mh, 2.0f, 0.78f, 0.16f, 0.18f, 0.90f);

    const char *items[5] = {
        "1. DUEL",
        "2. WAVE SURVIVAL",
        "3. LANCE SKIRMISH",
        "4. LAN DUEL",
        "5. DEMO"
    };
    for (int i = 0; i < 5; i++) {
        float iy = my + 24.0f + (float)i * 42.0f;
        bool sel = (i == gs->title_cursor);
        if (sel) {
            fill_rect(mx + 14.0f, iy - 6.0f, mw - 28.0f, 32.0f, 0.78f, 0.12f, 0.16f, 0.92f);
            draw_text(mx + 26.0f, iy, 2.6f, 1.0f, 1.0f, 1.0f, 1.0f, items[i]);
        } else {
            draw_text(mx + 26.0f, iy, 2.6f, 0.82f, 0.85f, 0.90f, 0.92f, items[i]);
        }
    }

    /* Chassis, Biome & Paint selectors */
    char cbuf[64], bbuf[64], pbuf[64];
    snprintf(cbuf, sizeof(cbuf), "<A/D> CHASSIS: %s", CHASSIS_SPECS[gs->player_chassis].name);
    snprintf(bbuf, sizeof(bbuf), "<B>   BIOME:   %s", BIOME_PALETTES[gs->biome].name);
    draw_text(mx + 22.0f, my + 240.0f, 1.85f, 0.98f, 0.78f, 0.20f, 0.95f, cbuf);
    draw_text(mx + 22.0f, my + 266.0f, 1.85f, 0.30f, 0.88f, 0.98f, 0.95f, bbuf);
    if ((gs->unlock_flags & UNLOCK_STEALTH) || gs->dev_mode) {
        snprintf(pbuf, sizeof(pbuf), "<P>   PAINT:   %s", gs->stealth_paint ? "STEALTH BLACK" : "STANDARD");
        draw_text(mx + 22.0f, my + 292.0f, 1.75f, 0.78f, 0.82f, 0.90f, 0.95f, pbuf);
    } else {
        draw_text(mx + 22.0f, my + 292.0f, 1.60f, 0.55f, 0.58f, 0.64f, 0.85f, "PAINT: CLEAR WAVE 2 FOR STEALTH");
    }

    /* Wave Survival Unlock Badges */
    {
        char ubuf[96];
        snprintf(ubuf, sizeof(ubuf), "WAVE BEST: W%d%s", gs->best_wave_cleared, gs->dev_mode ? "  [DEV]" : "");
        draw_text(mx + 22.0f, my + 318.0f, 1.50f, 0.85f, 0.88f, 0.94f, 0.90f, ubuf);
        const char *blabs[4] = { "W2:STEALTH", "W3:MANTIS", "W5:SIEGE", "W7:ONYX" };
        const uint32_t bflg[4] = { UNLOCK_STEALTH, UNLOCK_MANTIS, UNLOCK_SIEGE, UNLOCK_ONYX };
        float bx = mx + 22.0f;
        for (int i = 0; i < 4; i++) {
            bool got = ((gs->unlock_flags & bflg[i]) != 0) || gs->dev_mode;
            draw_text(bx, my + 338.0f, 1.30f,
                      got ? 0.22f : 0.45f,
                      got ? 0.98f : 0.47f,
                      got ? 0.36f : 0.52f, 0.95f, blabs[i]);
            bx += text_width(blabs[i], 1.30f) + 12.0f;
        }
    }

    /* Live Hori Fightstick / Controller Status */
    char sbuf[96];
    snprintf(sbuf, sizeof(sbuf), "STICK: %s", in->stick_name);
    draw_text(mx + 22.0f, my + 362.0f, 1.55f,
              in->stick_connected ? 0.20f : 0.72f,
              in->stick_connected ? 0.98f : 0.74f,
              in->stick_connected ? 0.35f : 0.78f, 0.95f, sbuf);

    if (gs->hud_msg_timer > 0.0f && gs->hud_msg[0]) {
        float mw2 = text_width(gs->hud_msg, 1.9f);
        fill_rect(640.0f - mw2 * 0.5f - 14.0f, 224.0f, mw2 + 28.0f, 26.0f, 0.06f, 0.02f, 0.03f, 0.88f);
        stroke_rect(640.0f - mw2 * 0.5f - 14.0f, 224.0f, mw2 + 28.0f, 26.0f, 1.5f, 0.98f, 0.74f, 0.16f, 0.95f);
        draw_text(640.0f - mw2 * 0.5f, 230.0f, 1.9f, 0.98f, 0.78f, 0.20f, 0.98f, gs->hud_msg);
    }

    /* Bottom controls bar */
    const char *ctrl = "WASD:MOVE  MOUSE/QE:TORSO  1-4/LMB:FIRE  SPACE:ALPHA  SHIFT:JETS  V/F1-F3:CAM  F4:WIRE  F8:MOUSE";
    draw_text(640.0f - text_width(ctrl, 1.55f) * 0.5f, 688.0f, 1.55f, 0.75f, 0.78f, 0.84f, 0.90f, ctrl);

    end_hud_2d();
}

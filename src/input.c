#include "stomp3d.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>

static SDL_Joystick *g_joy = NULL;
static SDL_JoystickID g_joy_id = -1;
static char g_joy_name[64] = "";
static uint32_t g_prev_joy_btns = 0;
static uint8_t  g_prev_joy_hat  = 0;
static uint8_t  g_prev_joy_axis = 0;

static void try_open_joystick(int index) {
    if (g_joy != NULL) return;
    SDL_Joystick *j = SDL_JoystickOpen(index);
    if (j) {
        g_joy = j;
        g_joy_id = SDL_JoystickInstanceID(j);
        const char *nm = SDL_JoystickName(j);
        snprintf(g_joy_name, sizeof(g_joy_name), "%s", nm ? nm : "USB FIGHTSTICK");
        g_prev_joy_btns = 0;
        g_prev_joy_hat  = 0;
        g_prev_joy_axis = 0;
    }
}

static void scan_fallback_joystick(void) {
    if (g_joy != NULL) return;
    int n = SDL_NumJoysticks();
    for (int i = 0; i < n; i++) {
        try_open_joystick(i);
        if (g_joy) break;
    }
}

void input_init(void) {
    SDL_JoystickEventState(SDL_ENABLE);
    scan_fallback_joystick();
}

void input_shutdown(void) {
    if (g_joy) {
        SDL_JoystickClose(g_joy);
        g_joy = NULL;
        g_joy_id = -1;
        g_joy_name[0] = '\0';
    }
}

/*
 * Pure deterministic Hori Fighting Stick Mini mapper (also unit-tested in --self-test):
 *  - D-pad Hat OR Digital/Analog X/Y axes (deadzone 8000): Up/Down = throttle, Left/Right = turn
 *  - Buttons 0..3 = Fire Weapon Groups 1..4
 *  - Button 4     = Alpha Strike
 *  - Button 5     = Jump Jets
 *  - Button 6     = Target Cycle (edge-triggered in combat)
 *  - Button 7     = Thermal Override (edge-triggered in combat)
 *  - Button 8     = Select / Cycle Camera (edge-triggered in combat)
 *  - Button 9     = Start / Pause (in combat) / Confirm (in menu)
 */
void input_map_fightstick(uint8_t hat, int16_t ax_x, int16_t ax_y, uint32_t btn_mask, InputState *out) {
    const int16_t DZ = 8000;
    bool up    = (hat & SDL_HAT_UP)    || (ax_y < -DZ);
    bool down  = (hat & SDL_HAT_DOWN)  || (ax_y >  DZ);
    bool left  = (hat & SDL_HAT_LEFT)  || (ax_x < -DZ);
    bool right = (hat & SDL_HAT_RIGHT) || (ax_x >  DZ);

    if (up)    out->throttle_delta += 1.0f;
    if (down)  out->throttle_delta -= 1.0f;
    if (left)  out->turn           -= 1.0f;
    if (right) out->turn           += 1.0f;

    for (int b = 0; b < 4; b++) {
        if (btn_mask & (1u << b)) out->fire_group[b] = true;
    }
    if (btn_mask & (1u << 4)) out->fire_alpha      = true;
    if (btn_mask & (1u << 5)) out->jump            = true;
    if (btn_mask & (1u << 6)) out->target_cycle    = true;
    if (btn_mask & (1u << 7)) out->override_toggle = true;
    if (btn_mask & (1u << 9)) out->pause_toggle    = true;
}

void input_poll(InputState *in, bool in_combat, bool *quit_requested) {
    memset(in, 0, sizeof(*in));
    in->camera_set = -1;

    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_QUIT) {
            if (quit_requested) *quit_requested = true;
        } else if (ev.type == SDL_JOYDEVICEADDED) {
            try_open_joystick(ev.jdevice.which);
        } else if (ev.type == SDL_JOYDEVICEREMOVED) {
            if (g_joy && ev.jdevice.which == g_joy_id) {
                SDL_JoystickClose(g_joy);
                g_joy = NULL;
                g_joy_id = -1;
                g_joy_name[0] = '\0';
                scan_fallback_joystick();
            }
        } else if (ev.type == SDL_WINDOWEVENT) {
            if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST)   in->focus_lost   = true;
            if (ev.window.event == SDL_WINDOWEVENT_FOCUS_GAINED) in->focus_gained = true;
        } else if (ev.type == SDL_MOUSEMOTION && in_combat && SDL_GetRelativeMouseMode() == SDL_TRUE) {
            in->torso_yaw_delta += (float)ev.motion.xrel * 0.0032f;
            in->pitch_delta     -= (float)ev.motion.yrel * 0.0026f;
        } else if (ev.type == SDL_KEYDOWN && !ev.key.repeat) {
            SDL_Keycode k = ev.key.keysym.sym;
            if (k == SDLK_UP)     in->menu_up      = true;
            if (k == SDLK_DOWN)   in->menu_down    = true;
            if (k == SDLK_LEFT)   in->menu_left    = true;
            if (k == SDLK_RIGHT)  in->menu_right   = true;
            if (k == SDLK_RETURN || k == SDLK_KP_ENTER) in->menu_confirm = true;
            if (k == SDLK_ESCAPE) in->menu_back    = true;

            if (!in_combat) {
                if (k == SDLK_w) in->menu_up      = true;
                if (k == SDLK_s) in->menu_down    = true;
                if (k == SDLK_a) in->menu_left    = true;
                if (k == SDLK_d) in->menu_right   = true;
                if (k >= SDLK_1 && k <= SDLK_7) in->menu_digit = (int)(k - SDLK_0);
                if (k == SDLK_u) in->buy_request = true;
                if (k == SDLK_b) in->biome_cycle  = true;
                if (k == SDLK_p) in->paint_toggle = true;
            } else {
                if (k == SDLK_t || k == SDLK_TAB) in->target_cycle = true;
                if (k == SDLK_o) in->override_toggle = true;
                if (k == SDLK_p) in->pause_toggle    = true;
                if (k == SDLK_v) in->camera_cycle    = true;
                if (k == SDLK_F1) in->camera_set     = CAM_COCKPIT;
                if (k == SDLK_F2) in->camera_set     = CAM_HUD_ONLY;
                if (k == SDLK_F3) in->camera_set     = CAM_CHASE;
                if (k == SDLK_F4) in->wireframe_toggle = true;
                if (k == SDLK_F5 || k == SDLK_b) in->biome_cycle = true;
                if (k == SDLK_F8)  in->mouse_grab_toggle = true;
                if (k == SDLK_F9)  in->dev_invuln_toggle = true;
                if (k == SDLK_F10) in->dev_wave_clear    = true;
            }
        }
    }

    in->stick_connected = (g_joy != NULL);
    snprintf(in->stick_name, sizeof(in->stick_name), "%s",
             g_joy ? g_joy_name : "NONE (KB+MOUSE)");

    const uint8_t *ks = SDL_GetKeyboardState(NULL);
    if (in_combat) {
        if (ks[SDL_SCANCODE_W]) in->throttle_delta += 1.0f;
        if (ks[SDL_SCANCODE_S]) in->throttle_delta -= 1.0f;
        if (ks[SDL_SCANCODE_A]) in->turn           -= 1.0f;
        if (ks[SDL_SCANCODE_D]) in->turn           += 1.0f;
        if (ks[SDL_SCANCODE_Q]) in->torso_yaw_delta -= 0.032f;
        if (ks[SDL_SCANCODE_E]) in->torso_yaw_delta += 0.032f;
        if (ks[SDL_SCANCODE_R]) in->pitch_delta     += 0.025f;
        if (ks[SDL_SCANCODE_F]) in->pitch_delta     -= 0.025f;
        if (ks[SDL_SCANCODE_C]) in->center_torso     = true;
        if (ks[SDL_SCANCODE_LSHIFT] || ks[SDL_SCANCODE_RSHIFT] || ks[SDL_SCANCODE_J]) in->jump = true;
        if (ks[SDL_SCANCODE_1]) in->fire_group[0] = true;
        if (ks[SDL_SCANCODE_2]) in->fire_group[1] = true;
        if (ks[SDL_SCANCODE_3]) in->fire_group[2] = true;
        if (ks[SDL_SCANCODE_4]) in->fire_group[3] = true;
        if (ks[SDL_SCANCODE_SPACE]) in->fire_alpha = true;

        uint32_t mb = SDL_GetMouseState(NULL, NULL);
        if (mb & SDL_BUTTON(SDL_BUTTON_LEFT))  in->fire_group[0] = true;
        if (mb & SDL_BUTTON(SDL_BUTTON_RIGHT)) in->fire_alpha    = true;
    }

    /* Hori Fighting Stick Mini / Generic USB Fightstick */
    if (g_joy) {
        uint8_t hat = (SDL_JoystickNumHats(g_joy) > 0) ? SDL_JoystickGetHat(g_joy, 0) : 0;
        int16_t ax_x = (SDL_JoystickNumAxes(g_joy) > 0) ? SDL_JoystickGetAxis(g_joy, 0) : 0;
        int16_t ax_y = (SDL_JoystickNumAxes(g_joy) > 1) ? SDL_JoystickGetAxis(g_joy, 1) : 0;
        uint32_t btns = 0;
        int nb = SDL_JoystickNumButtons(g_joy);
        if (nb > 24) nb = 24;
        for (int b = 0; b < nb; b++) {
            if (SDL_JoystickGetButton(g_joy, b)) btns |= (1u << b);
        }

        const int16_t MENU_DZ = 12000;
        uint8_t axis_dir = 0;
        if (ax_y < -MENU_DZ) axis_dir |= SDL_HAT_UP;
        if (ax_y >  MENU_DZ) axis_dir |= SDL_HAT_DOWN;
        if (ax_x < -MENU_DZ) axis_dir |= SDL_HAT_LEFT;
        if (ax_x >  MENU_DZ) axis_dir |= SDL_HAT_RIGHT;

        uint32_t pressed  = btns & ~g_prev_joy_btns;
        uint8_t  hat_new  = hat  & ~g_prev_joy_hat;
        uint8_t  axis_new = axis_dir & ~g_prev_joy_axis;
        uint8_t  dir_new  = (uint8_t)(hat_new | axis_new);

        if (in_combat) {
            /* Continuous stick + fire buttons, edge-triggered toggles for 6/7/8/9 */
            uint32_t mask = (btns & 0x3Fu) | (pressed & ((1u << 6) | (1u << 7) | (1u << 9)));
            input_map_fightstick(hat, ax_x, ax_y, mask, in);
            if (pressed & (1u << 8)) in->camera_cycle = true; /* Select cycles cam */
        } else {
            if (dir_new & SDL_HAT_UP)    in->menu_up    = true;
            if (dir_new & SDL_HAT_DOWN)  in->menu_down  = true;
            if (dir_new & SDL_HAT_LEFT)  in->menu_left  = true;
            if (dir_new & SDL_HAT_RIGHT) in->menu_right = true;
            if (pressed & ((1u << 0) | (1u << 9))) in->menu_confirm = true;
            if (pressed & (1u << 1))               in->menu_back    = true;
        }
        g_prev_joy_btns = btns;
        g_prev_joy_hat  = hat;
        g_prev_joy_axis = axis_dir;
    }

    in->throttle_delta = clampf(in->throttle_delta, -1.0f, 1.0f);
    in->turn           = clampf(in->turn, -1.0f, 1.0f);
}

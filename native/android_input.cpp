// Controller input for OpenMoHAA on Android handhelds and the Steam Deck (our own code, GPL-2.0
// like the engine). On Linux (RP_PAD, the Steam Deck build) the same controller code runs
// without the touch and JNI parts, rumble goes straight to the controller, and the gyro and
// right trackpad come from the Deck's own controls (see "Steam Deck: gyro and right trackpad").
//
// Aiming (right stick): radial dead zone, response curve, turn ramp at full deflection, rates
// in degrees per second (independent of the frame rate), scaled down while zoomed like the
// mouse. Moving (left stick): analog. Buttons: the game's own commands; crouch (L3) is the
// game's own toggle (each press crouches or stands up) and walk (R3) a click-on/click-off one.
// Start and Android's Back open the menu. In menus the sticks move the pointer, A clicks and B
// goes back. Select + Start opens Android's keyboard.
//
// Tunable with rp_* cvars (saved in the config):
//   rp_aim_scale                overall aim speed, set by the launcher (1.0)
//   rp_aim_yaw / rp_aim_pitch   turn rate at full deflection, degrees/second (200 / 140)
//   rp_map                      buttons for the actions, set by the launcher ("jump=A,...")
//   rp_aim_deadzone             inner dead zone, fraction of the stick's travel (0.12)
//   rp_aim_outer                where full deflection starts (0.94)
//   rp_aim_curve                response exponent: 1 linear, higher = finer near centre (2.0)
//   rp_aim_ramp_delay           seconds at full deflection before the ramp starts (0.20)
//   rp_aim_ramp_time            seconds the ramp takes to reach full boost (0.30)
//   rp_aim_ramp_boost           extra yaw rate the ramp adds, as a fraction (0.9)
//   rp_aim_invert               1: pushing up looks down (0)
//   rp_move_deadzone            left stick dead zone (0.15)
//   rp_cursor_speed             menu pointer speed at full deflection, pixels/second (1400)
//   rp_touch_aim                touch aiming: degrees turned per dp the finger moves (0.20)
//   rp_aim_aspect               1: aim speed follows the picture's aspect ratio (1), see aspectScale
//   rp_aimassist                aim assist in single player, set by the launcher (0)
//   rp_gyro                     Steam Deck gyro aiming: view turn per Deck turn, 0 off (0)
//   rp_gyro_touch               1: the gyro aims only while a finger is on the right trackpad (0)
//   rp_gyrohold                 the gyro aims only while this button is held (NONE: always)
//   rp_trackpad                 Steam Deck right trackpad: degrees per full width of the pad (120)
//   rp_trackball                1: the trackpad speeds up with fast swipes and keeps turning
//                               after a flick, slowing down (1); 0: one to one
//   rp_aa_slow                  aim speed with the crosshair over an enemy, as a fraction (0.75)
//   rp_aa_fulldist / rp_aa_maxdist  full help up to this distance, fading to none at the
//                               second (605 / 1330 units, about 15 m / 34 m)
//   rp_aa_track                 how much of the enemy's movement the crosshair follows (0.65)
//   rp_aa_nudge                 seconds of the nudge toward the chest on reaching an enemy (0.12)
//   rp_aa_v*                    the same on a moving vehicle's gun (the truck), much stronger:
//                               vslow 0.4, vfulldist / vmaxdist 1000 / 2000, vtrack 1, vpull
//                               (how fast the crosshair is drawn to the chest, per second) 3,
//                               vmargin (degrees around the body that still count) 3
//
// Aim assist, like a "free aim, assisted" mode: the crosshair is the player's alone until it
// is over an enemy's body (the game names the nearest one in rp_aimtarget, see
// fgame/player.cpp UpdateAimAssist). Over it, aiming slows down (friction) and the crosshair
// follows the enemy's movement and the player's, keeping the spot aimed at (so the player can
// still go for the head); on reaching the body there's a short nudge toward the chest, never
// the head. Never in multiplayer.
//
// Touch (TouchControls.java, an Android view over the game): it sets a move vector, adds aim
// movement and presses actions through the JNI functions at the end; this file applies them
// on the game's thread, once a frame, like the controller. In menus a tap puts the pointer
// where the finger is and clicks.

#include "client.h"
#include "cl_ui.h"
void UI_CheckRestart(void);  // cl_ui.cpp (not in its header)
void CL_SetMousePos(int x, int y);  // cl_input.cpp
#ifndef __ANDROID__
static void padMenuMove(float* x, float* y);  // the right trackpad in menus (below)
static int wheelTicks(void);                  // the left trackpad's scrolling (below)
#endif

#include <string.h>
#include <stdio.h>

#include <math.h>
#include "SDL.h"
#ifdef __ANDROID__
#include <jni.h>
#else
#include <unistd.h>
#endif
#include <stdlib.h>

static SDL_GameController* pad;
static cvar_t* buttonMap;
static void loadButtonMap(void);

static cvar_t *aaOn, *aaSlow, *aaTrack, *aaNudge, *aaTarget, *gametype, *aaFull, *aaMax;
static cvar_t *aaVSlow, *aaVFull, *aaVMax, *aaVTrack, *aaVPull, *aaVMargin;
static cvar_t *aimScale, *aimYaw, *aimPitch, *aimDead, *aimOuter, *aimCurve, *rampDelay, *rampTime, *rampBoost,
              *aimInvert, *moveDead, *cursorSpeed, *touchAim, *leanToggle, *rumbleLevel, *turretShots, *gyroHold;

static cvar_t *gyroScale, *gyroTouch, *trackpadDeg, *trackball;

static void registerCvars(void) {
    if (aimYaw) {
        if (buttonMap->modified) loadButtonMap();
        return;
    }
    buttonMap   = Cvar_Get("rp_map", "", CVAR_ARCHIVE);
    loadButtonMap();
    aimScale    = Cvar_Get("rp_aim_scale", "1.0", CVAR_ARCHIVE);
    aaOn        = Cvar_Get("rp_aimassist", "0", 0);
    aaSlow      = Cvar_Get("rp_aa_slow", "0.75", 0);
    aaFull      = Cvar_Get("rp_aa_fulldist", "605", 0);
    aaMax       = Cvar_Get("rp_aa_maxdist", "1330", 0);
    aaTrack     = Cvar_Get("rp_aa_track", "0.65", 0);
    aaNudge     = Cvar_Get("rp_aa_nudge", "0.12", 0);
    aaTarget    = Cvar_Get("rp_aimtarget", "", 0);
    aaVSlow     = Cvar_Get("rp_aa_vslow", "0.4", 0);
    aaVFull     = Cvar_Get("rp_aa_vfulldist", "1000", 0);
    aaVMax      = Cvar_Get("rp_aa_vmaxdist", "2000", 0);
    aaVTrack    = Cvar_Get("rp_aa_vtrack", "1", 0);
    aaVPull     = Cvar_Get("rp_aa_vpull", "3", 0);
    aaVMargin   = Cvar_Get("rp_aa_vmargin", "3", 0);
    gametype    = Cvar_Get("g_gametype", "0", 0);
    aimYaw      = Cvar_Get("rp_aim_yaw", "200", CVAR_ARCHIVE);
    aimPitch    = Cvar_Get("rp_aim_pitch", "140", CVAR_ARCHIVE);
    aimDead     = Cvar_Get("rp_aim_deadzone", "0.12", CVAR_ARCHIVE);
    aimOuter    = Cvar_Get("rp_aim_outer", "0.94", CVAR_ARCHIVE);
    aimCurve    = Cvar_Get("rp_aim_curve", "2.0", CVAR_ARCHIVE);
    rampDelay   = Cvar_Get("rp_aim_ramp_delay", "0.20", CVAR_ARCHIVE);
    rampTime    = Cvar_Get("rp_aim_ramp_time", "0.30", CVAR_ARCHIVE);
    rampBoost   = Cvar_Get("rp_aim_ramp_boost", "0.9", CVAR_ARCHIVE);
    aimInvert   = Cvar_Get("rp_aim_invert", "0", CVAR_ARCHIVE);
    moveDead    = Cvar_Get("rp_move_deadzone", "0.15", CVAR_ARCHIVE);
    cursorSpeed = Cvar_Get("rp_cursor_speed", "1400", CVAR_ARCHIVE);
    touchAim    = Cvar_Get("rp_touch_aim", "0.20", CVAR_ARCHIVE);
    leanToggle  = Cvar_Get("rp_lean_toggle", "0", 0);  // the launcher's: lean on a press, off on the next
    rumbleLevel = Cvar_Get("rp_rumble", "1", 0);
    turretShots = Cvar_Get("rp_turretshots", "0", 0);  // counted by the game (weapturret.cpp)
    gyroHold    = Cvar_Get("rp_gyrohold", "NONE", 0);    // the launcher's: NONE (always) or a button
    gyroScale   = Cvar_Get("rp_gyro", "0", 0);      // the launcher's (Steam Deck)
    gyroTouch   = Cvar_Get("rp_gyro_touch", "0", 0);
    trackpadDeg = Cvar_Get("rp_trackpad", "120", 0);
    trackball   = Cvar_Get("rp_trackball", "1", 0);
}

// ---- Rumble ----------------------------------------------------------------------------------
//
// The PC game has none: this reads the player's state the game sends (health, the weapon's
// clip, the view's shake) and rumbles the controller, or the device itself without one (touch).
// One effect at a time (each call replaces the last): a weaker one waits for a stronger to end.
// SDL on Android rumbles a controller only through its haptic devices: one per input device
// with a vibrator (named as the device) and the device's own vibrator ("VIBRATOR_SERVICE").
static SDL_Haptic* haptic;          // the one in use: the controller's, else the device's
static SDL_GameController* hapticFor;  // the controller it was picked for (NULL: touch)
static bool hapticPicked;
static Uint32 rumbleEnd;           // when the current effect ends (SDL ticks)
static float rumbleNow;            // its strength

#ifdef __ANDROID__
static void pickHaptic(void) {
    if (hapticPicked && hapticFor == pad) return;
    if (haptic) SDL_HapticClose(haptic);
    haptic = NULL;
    hapticPicked = true;
    hapticFor = pad;
    if (!SDL_WasInit(SDL_INIT_HAPTIC) && SDL_InitSubSystem(SDL_INIT_HAPTIC) != 0) return;
    // A controller's own motors (matched by name), or, with touch only, the device's. A
    // controller without motors rumbles nothing: no buzzing of a phone held elsewhere.
    const char* want = pad ? SDL_GameControllerName(pad) : "VIBRATOR_SERVICE";
    for (int i = 0; want && i < SDL_NumHaptics() && !haptic; i++) {
        const char* n = SDL_HapticName(i);
        if (!n || strcmp(n, want) != 0) continue;
        SDL_Haptic* h = SDL_HapticOpen(i);
        if (!h) continue;
        if (SDL_HapticRumbleSupported(h) && SDL_HapticRumbleInit(h) == 0) haptic = h;
        else SDL_HapticClose(h);
    }
    Com_Printf("Rumble: %s\n", haptic ? want : "none");
}
#endif

static void rumble(float low, float high, int ms) {
    if (!rumbleLevel || rumbleLevel->integer <= 0) return;
    // Light and strong differ in length as much as in strength: a handheld's small motor
    // makes short pulses of different strengths feel much the same.
    bool strong = rumbleLevel->integer >= 2;
    float strength = fminf(1.0f, fmaxf(low, high) * (strong ? 1.25f : 0.4f));
    if (strong) strength = fmaxf(strength, 0.6f);
    ms = (int)(ms * (strong ? 1.6f : 0.6f));
    Uint32 t = SDL_GetTicks();
    if (t < rumbleEnd && strength < rumbleNow) return;
#ifdef __ANDROID__
    pickHaptic();
    if (!haptic) return;
    rumbleEnd = t + ms;
    rumbleNow = strength;
    SDL_HapticRumblePlay(haptic, strength, ms);
#else
    // Linux: the controller's own motors (the Steam Deck's, or Steam Input's virtual pad).
    (void) hapticPicked; (void) hapticFor;
    if (!pad) return;
    rumbleEnd = t + ms;
    rumbleNow = strength;
    // Both motors at the effect's strength, in the proportion it asks for.
    float top = fmaxf(fmaxf(low, high), 1e-3f);
    Uint16 lo = (Uint16) (strength * low / top * 65535);
    Uint16 hi = (Uint16) (strength * high / top * 65535);
    SDL_GameControllerRumble(pad, lo, hi, ms);
#endif
}

static void stopRumble(void) {
    if (!rumbleEnd) return;
    rumbleEnd = 0;
    rumbleNow = 0;
    if (haptic) SDL_HapticRumbleStop(haptic);
#ifndef __ANDROID__
    if (pad) SDL_GameControllerRumble(pad, 0, 0, 0);
#endif
}

static void updateRumble(bool menu) {
    static int lastTime, lastHealth, lastClip, lastWeapon, lastShots;
    static bool known;
    // A mounted gun's shot (its clip never runs down): the game counts them in rp_turretshots.
    // Checked every frame, as a machine gun can fire more than once between snapshots.
    if (turretShots && turretShots->integer != lastShots) {
        bool shot = known && turretShots->integer > lastShots && !menu && clc.state == CA_ACTIVE;
        lastShots = turretShots->integer;
        if (shot && rumbleLevel && rumbleLevel->integer > 0) rumble(0.3f, 0.45f, 60);
    }
    if (menu || clc.state != CA_ACTIVE || !rumbleLevel || rumbleLevel->integer <= 0) {
        if (SDL_GetTicks() < rumbleEnd) stopRumble();
        known = false;
        return;
    }
    const playerState_t* ps = &cl.snap.ps;
    if (cl.snap.serverTime == lastTime) return;  // a new snapshot only
    lastTime = cl.snap.serverTime;
    int health = ps->stats[STAT_HEALTH], clip = ps->stats[STAT_CLIPAMMO],
        maxClip = ps->stats[STAT_MAXCLIPAMMO], weapon = ps->stats[STAT_EQUIPPED_WEAPON];
    bool hurt = false;
    if (known) {
        // Hit: stronger and longer the more it took; dying, one long rumble.
        if (health < lastHealth) {
            int d = lastHealth - health;
            hurt = true;
            if (health <= 0) rumble(1.0f, 0.8f, 700);
            else rumble(0.35f + d / 40.0f, 0.25f + d / 50.0f, 120 + (d > 60 ? 240 : d * 4));
        }
        // A shot: the clip went down with the same weapon in hand. Rockets kick hardest, rifles,
        // pistols and shotguns (small clips) firmly, machine guns lightly, shot after shot.
        if (weapon == lastWeapon && clip < lastClip && clip >= 0 && health > 0 && !(ps->pm_flags & PMF_TURRET)) {
            if (maxClip <= 1) rumble(0.9f, 0.6f, 230);
            else if (maxClip <= 8) rumble(0.55f, 0.45f, 90);
            else rumble(0.22f, 0.35f, 55);
        }
        // The view shaking without a hit: an explosion near, an earthquake, a tank's gun.
        float shake = fabsf(ps->damage_angles[0]) + fabsf(ps->damage_angles[1]) + fabsf(ps->damage_angles[2]);
        if (!hurt && shake > 0.4f) {
            float k = fminf(1.0f, shake / 6.0f);
            rumble(0.3f + 0.7f * k, 0.2f + 0.5f * k, 120);
        }
    }
    lastHealth = health;
    lastClip = clip;
    lastWeapon = weapon;
    known = true;
}

#ifdef __ANDROID__
// Whether a button, a trigger or a stick of the controller is being used.
static bool padInUse(SDL_GameController* c) {
    for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++)
        if (SDL_GameControllerGetButton(c, (SDL_GameControllerButton) b)) return true;
    for (int a = 0; a < SDL_CONTROLLER_AXIS_MAX; a++)
        if (abs(SDL_GameControllerGetAxis(c, (SDL_GameControllerAxis) a)) > 16000) return true;
    return false;
}

// Every game controller is open and the one last used plays: a handheld's own comes before one
// connected to it, and a phone's desktop mode may add an on-screen one, so the first in the
// list can be one nobody holds.
static void updatePad(void) {
    static SDL_GameController* pads[8];
    static bool used[8];  // on the last look: starting to use one takes over, a stuck axis doesn't
    const int max = (int) (sizeof(pads) / sizeof(pads[0]));

    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER)) SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
    int count = 0;
    for (int n = 0; n < max; n++) {
        if (pads[n] && !SDL_GameControllerGetAttached(pads[n])) {
            if (pad == pads[n]) pad = NULL;
            SDL_GameControllerClose(pads[n]);
            pads[n] = NULL;
        }
        if (pads[n]) count++;
    }
    // Looking for new ones only when there are more devices than last time or some went away.
    static int seen = -1, had = 0;
    int devices = SDL_NumJoysticks();
    if (devices != seen || count != had) {
        for (int i = 0; i < devices; i++) {
            if (!SDL_IsGameController(i)) continue;
            SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
            int slot = -1;
            bool known = false;
            for (int n = 0; n < max; n++) {
                if (!pads[n]) { if (slot < 0) slot = n; continue; }
                if (SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[n])) == id) known = true;
            }
            if (known || slot < 0 || !(pads[slot] = SDL_GameControllerOpen(i))) continue;
            count++;
            used[slot] = true;
            Com_Printf("Controller: %s\n", SDL_GameControllerName(pads[slot]));
        }
        seen = devices;
        had = count;
    }
    for (int n = 0; n < max && count > 1; n++) {
        bool now = pads[n] && padInUse(pads[n]);
        if (now && !used[n] && pad != pads[n]) {
            pad = pads[n];
            Com_Printf("Controller in use: %s\n", SDL_GameControllerName(pad));
        }
        used[n] = now;
    }
    for (int n = 0; n < max && !pad; n++) pad = pads[n];
}
#else
// The game controller, opened when it appears and dropped when it goes away.
static void updatePad(void) {
    if (pad && !SDL_GameControllerGetAttached(pad)) {
        SDL_GameControllerClose(pad);
        pad = NULL;
    }
    if (pad) return;
    if (!SDL_WasInit(SDL_INIT_GAMECONTROLLER)) SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
    // Started from Steam with Steam Input on, both Steam's virtual gamepad and the Deck itself
    // are here (the launcher lifts Steam's hint to hide the Deck): the one with a gyro is the
    // Deck, with its gyro and trackpads; the other would repeat its buttons.
    static Uint32 nextTry;
    if (SDL_GetTicks() < nextTry) return;
    nextTry = SDL_GetTicks() + 1000;
    SDL_GameController* first = NULL;
    for (int i = 0; i < SDL_NumJoysticks() && !pad; i++) {
        if (!SDL_IsGameController(i)) continue;
        SDL_GameController* c = SDL_GameControllerOpen(i);
        if (c == NULL) continue;
        if (SDL_GameControllerHasSensor(c, SDL_SENSOR_GYRO)) pad = c;
        else if (first == NULL) first = c;
        else SDL_GameControllerClose(c);
    }
    if (pad && first) SDL_GameControllerClose(first);
    if (pad == NULL) pad = first;
    if (pad) {
        bool gyro = SDL_GameControllerHasSensor(pad, SDL_SENSOR_GYRO) &&
                    SDL_GameControllerSetSensorEnabled(pad, SDL_SENSOR_GYRO, SDL_TRUE) == 0;
        // The accelerometer tells which way is up, for turning left and right (deckEvents).
        if (SDL_GameControllerHasSensor(pad, SDL_SENSOR_ACCEL))
            SDL_GameControllerSetSensorEnabled(pad, SDL_SENSOR_ACCEL, SDL_TRUE);
        Com_Printf("Controller: %s (gyro %s, %d touchpads)\n", SDL_GameControllerName(pad), gyro ? "on" : "none",
                   SDL_GameControllerGetNumTouchpads(pad));
    }
}
#endif

static float axis(SDL_GameControllerAxis a) {
    float v = SDL_GameControllerGetAxis(pad, a) / 32767.0f;
    return v < -1 ? -1 : v > 1 ? 1 : v;
}

// A stick as a direction and an amount 0-1 after a radial dead zone (inner to outer edge),
// so diagonals behave like straight pushes.
static float stick(float x, float y, float inner, float outer, float* dx, float* dy) {
    float r = sqrtf(x * x + y * y);
    if (r <= inner || r < 1e-4f) { *dx = *dy = 0; return 0; }
    float n = (r - inner) / (outer - inner);
    if (n > 1) n = 1;
    *dx = x / r;
    *dy = y / r;
    return n;
}

static bool inMenu(void) {
    return in_guimouse || (Key_GetCatcher() & (KEYCATCH_UI | KEYCATCH_CONSOLE)) || clc.state != CA_ACTIVE;
}

// ---- Buttons -------------------------------------------------------------------------------

enum { B_A, B_B, B_X, B_Y, B_LB, B_RB, B_LT, B_RT, B_L3, B_R3, B_UP, B_DOWN, B_LEFT, B_RIGHT,
       B_START, B_BACK, B_C, B_Z,
       B_L4, B_R4, B_L5, B_R5, B_COUNT };  // the Steam Deck's back buttons
// C and Z: the extra buttons of Retroid handhelds (on the back of the Pocket 6, on top of the
// Nova), which Android reports as BUTTON_C / BUTTON_Z; no default action, the player gives them one.
static const char* buttonNames[B_COUNT] = {"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "L3", "R3",
                                           "UP", "DOWN", "LEFT", "RIGHT", "START", "BACK", "C", "Z",
                                           "L4", "R4", "L5", "R5"};

typedef struct {
    const char* name;   // as in rp_map
    int button;         // default button
    const char* hold;   // "+cmd": sent as +cmd on press and -cmd on release
    const char* press;  // a command sent once on press
    const char* toggle; // "+cmd": one click turns it on (+cmd), the next turns it off (-cmd)
} Action;

// The game's actions and their default buttons (Xbox naming, as the Retroid Pocket 6 reports
// its buttons). Handhelds are awkward to hold buttons down on, so walk is a toggle. Crouch
// needs none: the game itself crouches or stands up at each press (its state machine reacts to
// the button going down, +CROUCH), so the button is only pressed and let go. (Holding it while
// crouched, as before, made the second press do nothing and a loaded game stand up, as the held
// button looked like a new press to it: issue #20.)
// The launcher can move them to other buttons with rp_map ("jump=A,use=B,...").
enum { A_JUMP = 0, A_CROUCH = 8, A_LEANLEFT = 12, A_LEANRIGHT = 13, A_MENU = 14, A_OBJECTIVES = 15, A_PREVWEAPON = 4, A_NEXTWEAPON = 5,
       A_QUICKSAVE = 16, A_QUICKLOAD = 17, A_COUNT = 18 };
static const Action actions[A_COUNT] = {
    {"jump",       B_A,     "+moveup", NULL, NULL},
    {"use",        B_B,     "+use", NULL, NULL},           // doors, mounted guns
    {"reload",     B_X,     NULL, "reload", NULL},
    {"item",       B_Y,     NULL, "toggleitem", NULL},     // binoculars / items
    {"prevweapon", B_LB,    NULL, "weapprev", NULL},
    {"nextweapon", B_RB,    NULL, "weapnext", NULL},
    {"altfire",    B_LT,    "+attacksecondary", NULL, NULL},
    {"fire",       B_RT,    "+attackprimary", NULL, NULL},
    {"crouch",     B_L3,    "+movedown", NULL, NULL},      // the game toggles it on each press
    {"walk",       B_R3,    NULL, NULL, "+speed"},         // click on, click off
    {"grenade",    B_UP,    NULL, "useweaponclass grenade", NULL},
    {"holster",    B_DOWN,  NULL, "holster", NULL},
    {"leanleft",   B_LEFT,  "+leanleft", NULL, NULL},
    {"leanright",  B_RIGHT, "+leanright", NULL, NULL},
    {"menu",       B_START, NULL, NULL, NULL},             // sent as Esc
    {"objectives", B_BACK,  "+scores", NULL, NULL},        // objectives / scores while held
    {"quicksave",  -1,      NULL, "savegame quick", NULL}, // no button unless the player picks one
    {"quickload",  -1,      NULL, "loadgame quick", NULL},
};

static int buttonAction[B_COUNT];  // the action on each button (-1: none)
static int actionButton[A_COUNT];

// rp_map: "action=BUTTON" pairs separated by commas; actions not named keep their default.
static void loadButtonMap(void) {
    for (int i = 0; i < A_COUNT; i++) actionButton[i] = actions[i].button;
    char map[MAX_STRING_CHARS];
    Q_strncpyz(map, buttonMap ? buttonMap->string : "", sizeof(map));
    for (char* pair = strtok(map, ","); pair; pair = strtok(NULL, ",")) {
        char* eq = strchr(pair, '=');
        if (!eq) continue;
        *eq = 0;
        for (int i = 0; i < A_COUNT; i++) {
            if (Q_stricmp(pair, actions[i].name)) continue;
            if (!eq[1] || !Q_stricmp(eq + 1, "NONE")) actionButton[i] = -1;  // no button
            for (int b = 0; b < B_COUNT; b++) if (!Q_stricmp(eq + 1, buttonNames[b])) actionButton[i] = b;
        }
    }
    for (int b = 0; b < B_COUNT; b++) buttonAction[b] = -1;
    for (int i = 0; i < A_COUNT; i++) {
        if (actionButton[i] >= 0) buttonAction[actionButton[i]] = i;  // a later action wins
    }
    if (buttonMap) buttonMap->modified = qfalse;
}

static bool toggled[A_COUNT];  // a toggle action is on
static bool down[B_COUNT];

// The action's button is held (false for an action without a button).
static bool actionDown(int act) {
    return actionButton[act] >= 0 && down[actionButton[act]];
}
static bool held[A_COUNT];     // an action's "+cmd" is active
// A held action stays down at least this long: the game reads buttons 20 times a second, and a
// quick click could come and go between two reads (a crouch or jump missed). Its release waits.
#define MIN_PRESS_MS 120
static Uint32 heldSince[A_COUNT];
static bool releaseDue[A_COUNT]; // released early: let go once MIN_PRESS_MS have passed

#ifdef __ANDROID__
// The C and Z buttons as GameActivity sees them (bit 1 C, bit 2 Z).
static SDL_atomic_t extraButtons;
extern "C" JNIEXPORT void JNICALL
Java_io_github_cricastrocoli_openmohaa_GameActivity_nativeExtraButton(JNIEnv*, jclass, jint which, jboolean isDown) {
    int bit = which ? 2 : 1;
    int v;
    do { v = SDL_AtomicGet(&extraButtons); } while (!SDL_AtomicCAS(&extraButtons, v, isDown ? (v | bit) : (v & ~bit)));
}
#endif

static bool readButton(int b) {
    switch (b) {
        case B_A: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A);
        case B_B: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_B);
        case B_X: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_X);
        case B_Y: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_Y);
        case B_LB: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER);
        case B_RB: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER);
        // Triggers with hysteresis: on above 40%, off below 25%.
        case B_LT: return axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT) > (down[B_LT] ? 0.25f : 0.40f);
        case B_RT: return axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > (down[B_RT] ? 0.25f : 0.40f);
        case B_L3: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSTICK);
        case B_R3: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSTICK);
        case B_UP: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP);
        case B_DOWN: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN);
        case B_LEFT: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT);
        case B_RIGHT: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT);
        case B_START: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_START);
        case B_BACK: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_BACK);
        // The Deck's back buttons, as SDL's Steam Deck driver numbers them.
        case B_L4: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_PADDLE2);
        case B_R4: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_PADDLE1);
        case B_L5: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_PADDLE4);
        case B_R5: return SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_PADDLE3);
#ifdef __ANDROID__
        // Not in the controller mapping: SDL's Android joystick numbers them 17 and 18.
        case B_C: case B_Z: {
            if (SDL_AtomicGet(&extraButtons) & (b == B_C ? 1 : 2)) return true;
            SDL_Joystick* j = SDL_GameControllerGetJoystick(pad);
            int n = b == B_C ? 17 : 18;
            return j && SDL_JoystickNumButtons(j) > n && SDL_JoystickGetButton(j, n);
        }
#endif
    }
    return false;
}

static void releaseHeld(void) {
    for (int i = 0; i < A_COUNT; i++) {
        releaseDue[i] = false;
        if (!held[i]) continue;
        Cbuf_AddText(va("-%s\n", actions[i].hold + 1));
        held[i] = false;
    }
}

// Toggles (crouch, walk) stay on through menus: the game gets them back on returning.
static void sendToggles(bool on) {
    for (int i = 0; i < A_COUNT; i++) {
        if (toggled[i]) Cbuf_AddText(va("%s%s\n", on ? "+" : "-", actions[i].toggle + 1));
    }
}

static void menuKey(int key, bool isDown) {
    Com_QueueEvent(Sys_Milliseconds(), SE_KEY, key, isDown ? qtrue : qfalse, 0, NULL);
}

// Esc opens or closes the menu as it goes down, so the release would land in the other mode
// and be lost (leaving the key "held"): it is sent down and up together, on press.
static void escape(bool isDown) {
    if (!isDown) return;
    menuKey(K_ESCAPE, true);
    menuKey(K_ESCAPE, false);
}

// An action pressed or released in the game (from a controller button or a touch button).
static void actionChanged(int act, bool isDown) {
    if (act < 0) return;
    if (act == A_MENU) {
        // The game's menu opens with Esc (its key handler), not with a console command.
        escape(isDown);
        return;
    }
    // Lean as a toggle (the launcher's option; touch and controller): a press leans, the next
    // stands straight; the other side's lean switches sides. Moving keeps it, as holding the
    // button does: Allied Assault leans while moving, Spearhead and Breakthrough straighten up
    // while the player moves and lean again on stopping (issue #22).
    if ((act == A_LEANLEFT || act == A_LEANRIGHT) && leanToggle && leanToggle->integer) {
        if (!isDown) return;
        int other = act == A_LEANLEFT ? A_LEANRIGHT : A_LEANLEFT;
        if (held[other]) { Cbuf_AddText(va("-%s\n", actions[other].hold + 1)); held[other] = false; }
        if (held[act]) { Cbuf_AddText(va("-%s\n", actions[act].hold + 1)); held[act] = false; }
        else { Cbuf_AddText(va("%s\n", actions[act].hold)); held[act] = true; }
        return;
    }
    const Action* a = &actions[act];
    if (a->hold) {
        if (isDown && releaseDue[act]) releaseDue[act] = false;  // pressed again before the release
        else if (isDown && !held[act]) {
            Cbuf_AddText(va("%s\n", a->hold));
            held[act] = true;
            heldSince[act] = SDL_GetTicks();
        } else if (!isDown && held[act]) {
            if (SDL_GetTicks() - heldSince[act] < MIN_PRESS_MS) releaseDue[act] = true;
            else { Cbuf_AddText(va("-%s\n", a->hold + 1)); held[act] = false; }
        }
    } else if (a->press && isDown) {
        Cbuf_AddText(va("%s\n", a->press));
    } else if (a->toggle && isDown) {
        toggled[act] = !toggled[act];
        Cbuf_AddText(va("%s%s\n", toggled[act] ? "+" : "-", a->toggle + 1));
    }
}

// The held actions let go early (see MIN_PRESS_MS), released once their time has passed.
static void releaseDueActions(void) {
    Uint32 now = SDL_GetTicks();
    for (int i = 0; i < A_COUNT; i++) {
        if (!releaseDue[i] || now - heldSince[i] < MIN_PRESS_MS) continue;
        releaseDue[i] = false;
        if (held[i]) { Cbuf_AddText(va("-%s\n", actions[i].hold + 1)); held[i] = false; }
    }
}

// Android's keyboard, opened or closed on the game's thread (IN_Android_Commands): by the
// touch keyboard button, or by Select + Start (objectives + menu buttons) on a controller.
static SDL_atomic_t keyboardToggle;

#include "settings_menu.h"  // the settings menu over the game's pause menu

// ---- The D-pad in menus ----
// It takes the pointer to the next control that way (uiwinman.cpp, UIWindowManager::PadMove),
// steps along lists and moves sliders; where there are no controls it is the arrow keys.
extern "C" int UI_PadMove(int dx, int dy, int* x, int* y);
extern "C" int UI_PadPulldownOpen(int* x, int* y);

static bool dpadArrow[4];     // sent as an arrow key: its release is too (up, down, left, right)
static Uint32 dpadNext;       // when a D-pad direction held down steps again
static bool pulldownLatched;  // a pulldown's list kept open by a click (see menuClick)
static bool clickSwallow;     // the click that ended it: its release is not another

static bool padMove(int d) {
    int x = cl.mousex, y = cl.mousey;
    if (!UI_PadMove(d == 2 ? -1 : d == 3 ? 1 : 0, d == 0 ? -1 : d == 1 ? 1 : 0, &x, &y)) return false;
    CL_SetMousePos(x, y);
    return true;
}

static void menuDpad(int d, bool isDown) {
    static const int keys[4] = {K_UPARROW, K_DOWNARROW, K_LEFTARROW, K_RIGHTARROW};
    if (isDown) {
        dpadNext = SDL_GetTicks() + 400;
        if (padMove(d)) return;
        dpadArrow[d] = true;
        menuKey(keys[d], true);
    } else if (dpadArrow[d]) {
        dpadArrow[d] = false;
        menuKey(keys[d], false);
    }
}

// Held down, it repeats.
static void menuDpadRepeat(void) {
    int d = down[B_UP] ? 0 : down[B_DOWN] ? 1 : down[B_LEFT] ? 2 : down[B_RIGHT] ? 3 : -1;
    if (d < 0 || dpadArrow[d] || (Sint32) (SDL_GetTicks() - dpadNext) < 0) return;
    dpadNext = SDL_GetTicks() + 110;
    padMove(d);
}

// A in menus is the mouse's button. A pulldown's list is open only while that is held, over one
// of its items when it is let go: a click on the title keeps it held instead, until the next one
// (on an item, picked with the D-pad or the stick) or B.
static void menuClick(bool isDown) {
    int x, y;
    if (isDown) {
        bool open = pulldownLatched && UI_PadPulldownOpen(&x, &y);
        if (pulldownLatched) menuKey(K_MOUSE1, false);
        pulldownLatched = false;
        clickSwallow = open;
        if (!open) menuKey(K_MOUSE1, true);
        return;
    }
    if (clickSwallow) { clickSwallow = false; return; }
    // (Let go away from the title, it was held and dragged: that picks the item, as a mouse does.)
    if (UI_PadPulldownOpen(&x, &y) && abs(cl.mousex - x) < cls.glconfig.vidHeight / 24
        && abs(cl.mousey - y) < cls.glconfig.vidHeight / 24) {
        pulldownLatched = true;
        return;
    }
    menuKey(K_MOUSE1, false);
}

// Closes a list kept open, without picking anything; false if there is none.
static bool pulldownClose(void) {
    if (!pulldownLatched) return false;
    pulldownLatched = false;
    int x, y;
    bool open = UI_PadPulldownOpen(&x, &y);
    if (open) CL_SetMousePos(x, y);
    menuKey(K_MOUSE1, false);
    return open;
}

static void buttonChanged(int b, bool isDown, bool menu) {
    int act = buttonAction[b];
    // Objectives + menu (Select + Start): the keyboard, in menus and in play.
    if (isDown && ((act == A_MENU && actionDown(A_OBJECTIVES))
                   || (act == A_OBJECTIVES && actionDown(A_MENU)))) {
        if (held[A_OBJECTIVES]) { Cbuf_AddText("-scores\n"); held[A_OBJECTIVES] = false; }
        SDL_AtomicSet(&keyboardToggle, 1);
        return;
    }
    if (menu && settingsPad(b, isDown, act == A_MENU)) return;
    if (menu) {
        // Menus: A clicks, and RT too (the Deck's click when the trackpad is the mouse); B and
        // Start (or the menu button) go back, the D-pad goes from control to control.
        if (isDown && (act == A_MENU || b == B_B || b == B_START) && pulldownClose()) return;
        if (act == A_MENU) { escape(isDown); return; }
        switch (b) {
            case B_A: case B_RT: menuClick(isDown); break;
            case B_B: case B_START: escape(isDown); break;
            case B_UP: menuDpad(0, isDown); break;
            case B_DOWN: menuDpad(1, isDown); break;
            case B_LEFT: menuDpad(2, isDown); break;
            case B_RIGHT: menuDpad(3, isDown); break;
            default: break;
        }
        return;
    }
    // Objectives button + previous / next weapon: quick save / quick load (single player).
    if (isDown && act >= 0 && actionDown(A_OBJECTIVES) && (act == A_PREVWEAPON || act == A_NEXTWEAPON)) {
        if (held[A_OBJECTIVES]) { Cbuf_AddText("-scores\n"); held[A_OBJECTIVES] = false; }
        Cbuf_AddText(act == A_PREVWEAPON ? "savegame quick\n" : "loadgame quick\n");
        return;
    }
    actionChanged(act, isDown);
}

// ---- Touch ---------------------------------------------------------------------------------

// Written by the UI thread (JNI below), read by the game's thread once a frame.
static SDL_SpinLock touchLock;
static float touchMoveX, touchMoveY;  // the touch stick, -1..1 (y down)
static float touchAimX, touchAimY;    // finger movement for aiming not yet applied, in dp
static bool touchAction[A_COUNT];     // touch buttons held
static bool touchPressed[A_COUNT];    // pressed since the last frame (a tap may already be over)
static bool touchApplied[A_COUNT];    // as last applied to the game
static int tapCount;                  // menu touches waiting: tapX/tapY (0-1 of the screen), tapDown
static float tapX[16], tapY[16];
static bool tapDown[16];
static volatile int touchInMenu = 1;  // for the view: menus show no touch controls
// Taps on the buttons that act once (next weapon, reload, crouch...), counted so that quick
// taps in a row all count: each is applied on its own, a few frames apart, as the game sends a
// weapon command for three frames and only sees a new one after a frame without it.
static int touchTaps[A_COUNT];
static int tapWait[A_COUNT];          // frames before the next tap of the action may go
#define TAP_GAP_FRAMES 4
// Commands from the touch buttons that run a command (the weapon slots), in order.
static char touchCommands[8][64];
static int touchCommandCount;
static SDL_atomic_t consoleToggle;    // the console button
static float dragX, dragY;            // where the finger on a menu moved to (0-1 of the screen)
static bool dragPending;

// The touch buttons' changes and the menu taps, on the game's thread.
static void applyTouch(bool menu) {
    bool now[A_COUNT];
    float x = 0, y = 0;
    bool isDown = false, tap = false, drag = false;
    float dx = 0, dy = 0;
    SDL_AtomicLock(&touchLock);
    memcpy(now, touchAction, sizeof(now));
    // A tap shorter than a frame still presses its button for one frame.
    for (int i = 0; i < A_COUNT; i++) if (touchPressed[i]) now[i] = true;
    memset(touchPressed, 0, sizeof(touchPressed));
    // One menu touch a frame, so a quick tap's press and release reach the menu in different
    // frames, as a mouse click's do.
    if (tapCount > 0) {
        tap = true;
        x = tapX[0];
        y = tapY[0];
        isDown = tapDown[0];
        tapCount--;
        memmove(tapX, tapX + 1, tapCount * sizeof(float));
        memmove(tapY, tapY + 1, tapCount * sizeof(float));
        memmove(tapDown, tapDown + 1, tapCount * sizeof(bool));
    } else if (dragPending) {
        // The finger moving on a menu (taps go first, so a drag starts where the press was).
        drag = true;
        dx = dragX;
        dy = dragY;
        dragPending = false;
    }
    int taps[A_COUNT];
    memcpy(taps, touchTaps, sizeof(taps));
    char commands[8][64];
    int commandCount = touchCommandCount;
    memcpy(commands, touchCommands, sizeof(commands));
    touchCommandCount = 0;
    SDL_AtomicUnlock(&touchLock);

    if (!menu) {
        for (int i = 0; i < commandCount; i++) Cbuf_AddText(va("%s\n", commands[i]));
    }
    for (int act = 0; act < A_COUNT; act++) {
        if (tapWait[act] > 0) { tapWait[act]--; continue; }
        if (taps[act] <= 0) continue;
        if (!menu) actionChanged(act, true);  // these act on press; the release does nothing
        tapWait[act] = TAP_GAP_FRAMES;
        SDL_AtomicLock(&touchLock);
        if (touchTaps[act] > 0) touchTaps[act]--;
        SDL_AtomicUnlock(&touchLock);
    }

    if ((tap || drag) && menu) {
        // The finger goes down: the pointer moves under it and the button goes down; while it
        // moves, the pointer follows with the button held (sliders, scroll bars); it lifts: the
        // button comes up (a click, as with a mouse; menus act on the release).
        // Menus in 4:3 (r_pillarbox2d): the picture is a centred 4:3 area of the screen.
        static cvar_t* pillarbox = Cvar_Get("r_pillarbox2d", "0", CVAR_TEMP);
        float W = cls.glconfig.vidWidth, H = cls.glconfig.vidHeight;
        if (drag) {
            x = dx;
            y = dy;
        }
        if (pillarbox->integer && W * 3 > H * 4) {
            float f = H * 4 / 3 / W;
            x = (x - (1 - f) / 2) / f;
            x = x < 0 ? 0 : x > 1 ? 1 : x;
        }
        CL_SetMousePos((int) (x * W), (int) (y * H));
        if (tap) menuKey(K_MOUSE1, isDown);
    }
    for (int act = 0; act < A_COUNT; act++) {
        if (now[act] == touchApplied[act]) continue;
        touchApplied[act] = now[act];
        if (!menu) actionChanged(act, now[act]);
    }
}

// ---- Background ----------------------------------------------------------------------------

// When Android sends the app to the background (the screen locked, another app), SDL stops the
// game's loop, but the sound goes through OpenAL, whose own thread kept playing the music. Its
// output device is paused while the app is in the background (ALC_SOFT_pause_device) and
// resumed when it returns. OpenAL is the engine's (dlopen'd), already loaded by then.
#ifdef __ANDROID__
#include <dlfcn.h>

static void pauseSound(bool pause) {
    void* lib = dlopen("libopenal.so", RTLD_NOW | RTLD_NOLOAD);
    if (!lib) return;
    typedef void* (*GetContext)(void);
    typedef void* (*ContextDevice)(void*);
    typedef void* (*GetProc)(void*, const char*);
    typedef void (*DeviceFn)(void*);
    GetContext getContext = (GetContext) dlsym(lib, "alcGetCurrentContext");
    ContextDevice contextDevice = (ContextDevice) dlsym(lib, "alcGetContextsDevice");
    GetProc getProc = (GetProc) dlsym(lib, "alcGetProcAddress");
    void* context = getContext ? getContext() : NULL;
    void* device = context && contextDevice ? contextDevice(context) : NULL;
    DeviceFn fn = device && getProc ? (DeviceFn) getProc(device, pause ? "alcDevicePauseSOFT" : "alcDeviceResumeSOFT") : NULL;
    if (fn) fn(device);
    dlclose(lib);
    Com_DPrintf("Sound %s (app %s)\n", pause ? "paused" : "resumed", pause ? "in the background" : "back");
}

// Called by SDL as each event is posted (on Android's thread, while the game's may be stopped).
static int SDLCALL appEvents(void*, SDL_Event* e) {
    switch (e->type) {
        case SDL_APP_WILLENTERBACKGROUND: pauseSound(true); break;
        case SDL_APP_DIDENTERFOREGROUND: pauseSound(false); break;
        default: break;
    }
    return 0;
}
#endif

// ---- Per frame -----------------------------------------------------------------------------

static float cursorRemX, cursorRemY;
static Uint32 lastCursorTime;
#ifndef __ANDROID__
static void watchDeck(void);  // Steam Deck: gyro and right trackpad, below
#endif

// Called once a frame from Com_Frame, before events: the controller's buttons, and the menu
// pointer.
extern "C" void IN_Android_Commands(void) {
    if (SDL_AtomicSet(&keyboardToggle, 0)) {
#ifdef __ANDROID__
        // (SDL counts text input as active from the start, so ask whether the keyboard shows.)
        SDL_Window* w = SDL_GL_GetCurrentWindow();
        if (w && SDL_IsScreenKeyboardShown(w)) SDL_StopTextInput(); else SDL_StartTextInput();
#else
        // Steam's on-screen keyboard (Game Mode, or Steam running in Desktop Mode); outside
        // the AppImage's libraries, which the system's programs mustn't load.
        if (fork() == 0) {
            unsetenv("LD_LIBRARY_PATH");
            unsetenv("LD_PRELOAD");
            execlp("xdg-open", "xdg-open", "steam://open/keyboard", (char*) NULL);
            _exit(127);
        }
#endif
    }
    if (SDL_AtomicSet(&consoleToggle, 0) && clc.state >= CA_DISCONNECTED) {
        // The console button: opens the console with the keyboard to type in it, or closes
        // both (turning the game's console option on if needed).
        SDL_Window* w = SDL_GL_GetCurrentWindow();
        // The game makes its console only with ui_console on: the button turns it on.
        if (!Cvar_VariableIntegerValue("ui_console")) {
            Cvar_Set("ui_console", "1");
            UI_CheckRestart();
        }
        bool open = (Key_GetCatcher() & KEYCATCH_CONSOLE) || UI_ConsoleIsVisible();
        UI_ToggleConsole();
        bool nowOpen = (Key_GetCatcher() & KEYCATCH_CONSOLE) || UI_ConsoleIsVisible();
        // The keyboard follows, the next frame, the way the keyboard button opens it.
        bool shown = w && SDL_IsScreenKeyboardShown(w);
        if (nowOpen != open && nowOpen != shown) SDL_AtomicSet(&keyboardToggle, 1);
    }
    registerCvars();
#ifndef __ANDROID__
    watchDeck();
#endif
#ifdef __ANDROID__
    static bool watching;
    if (!watching) {
        SDL_AddEventWatch(appEvents, NULL);
        watching = true;
    }
#endif
    updatePad();

    static bool wasMenu;
    bool menu = inMenu();
    touchInMenu = menu;
    applyTouch(menu);
    releaseDueActions();
    updateRumble(menu);
    if (!pad) {
        if (menu != wasMenu) {
            releaseHeld();
            sendToggles(!menu);
            wasMenu = menu;
        }
        return;
    }
    if (menu != wasMenu) {
        // Switching between menu and game: let go of everything held in the other mode;
        // toggles come back when the game does.
        releaseHeld();
        pulldownClose();
        clickSwallow = false;
        for (int d = 0; d < 4; d++) menuDpad(d, false);
        sendToggles(!menu);
        for (int b = 0; b < B_COUNT; b++) down[b] = readButton(b);
        wasMenu = menu;
        lastCursorTime = SDL_GetTicks();
        return;
    }

    for (int b = 0; b < B_COUNT; b++) {
        bool now = readButton(b);
        if (now != down[b]) {
            down[b] = now;
            buttonChanged(b, now, menu);
        }
    }

    Uint32 t = SDL_GetTicks();
    float dt = (t - lastCursorTime) / 1000.0f;
    lastCursorTime = t;
#ifndef __ANDROID__
    // The left trackpad's circles: the mouse wheel. In menus a step every 30 degrees (the save
    // list, the console...); in play every 60, as the wheel changes weapons there (its keys'
    // binds: weapnext / weapprev by default) and one weapon at a time is easier to pick.
    static int wheelHalf;
    int ticks = wheelTicks();
    if (!menu) {
        wheelHalf += ticks;
        ticks = wheelHalf / 2;
        wheelHalf -= ticks * 2;
    } else {
        wheelHalf = 0;
    }
    // A click felt under the thumb for each step, as Steam's own scroll wheel does: the Deck's
    // left motor is the left trackpad's. Not over a rumble the game is playing.
    if (ticks && SDL_GetTicks() >= rumbleEnd) SDL_GameControllerRumble(pad, 0x9000, 0, 18);
    for (int i = 0; i < abs(ticks); i++) {
        menuKey(ticks > 0 ? K_MWHEELDOWN : K_MWHEELUP, true);
        menuKey(ticks > 0 ? K_MWHEELDOWN : K_MWHEELUP, false);
    }
#endif
    if (!menu || dt <= 0 || dt > 0.1f) return;
    if (settingsOpen()) settingsStick(); else menuDpadRepeat();
    // Either stick moves the pointer, faster the further it's pushed.
    float x = axis(SDL_CONTROLLER_AXIS_LEFTX) + axis(SDL_CONTROLLER_AXIS_RIGHTX);
    float y = axis(SDL_CONTROLLER_AXIS_LEFTY) + axis(SDL_CONTROLLER_AXIS_RIGHTY);
    float dx, dy, n = stick(x, y, 0.15f, 0.95f, &dx, &dy);
    if (n > 0 && !settingsOpen()) {
        float speed = cursorSpeed->value * n * n * dt;
        cursorRemX += dx * speed;
        cursorRemY += dy * speed;
    }
#ifndef __ANDROID__
    // The Steam Deck's right trackpad, like a mouse: across the pad is across the screen.
    float px, py;
    padMenuMove(&px, &py);
    cursorRemX += px * cls.glconfig.vidWidth;
    cursorRemY += py * cls.glconfig.vidHeight;
#endif
    int mx = (int) cursorRemX, my = (int) cursorRemY;
    cursorRemX -= mx;
    cursorRemY -= my;
#ifdef __ANDROID__
    if (mx || my) Com_QueueEvent(Sys_Milliseconds(), SE_MOUSE, mx, my, 0, NULL);
#else
    // Straight to the cursor: as a mouse movement it would be taken for the pointer's (see
    // RP_MenuPointer) and land where the pointer is.
    if (mx || my) {
        int x = cl.mousex + mx, y = cl.mousey + my;
        if (x < 0) x = 0; else if (x > cls.glconfig.vidWidth) x = cls.glconfig.vidWidth;
        if (y < 0) y = 0; else if (y > cls.glconfig.vidHeight) y = cls.glconfig.vidHeight;
        CL_SetMousePos(x, y);
    }
#endif
}

static float rampHeld;  // seconds the aim stick has been at full deflection

// Called from CL_CreateCmd after the keyboard, mouse and joystick: movement and aiming.
// Zoomed weapons scale the turn down as they do for the mouse.
// The game widens its horizontal view on wider pictures (the vertical one stays), so a turn
// of so many degrees crosses less of a wide screen and more of a 4:3 one: the same aim speed
// felt slower on 19.5:9 and faster on 4:3. Aiming is scaled by the picture's horizontal view
// against 16:9's, so it feels the same on any aspect ratio (whatever the device).
static float aspectScale(void) {
    static cvar_t* on = Cvar_Get("rp_aim_aspect", "1", 0);
    float w = cls.glconfig.vidWidth, h = cls.glconfig.vidHeight;
    if (!on->integer || w <= 0 || h <= 0) return 1.0f;
    const float half = tanf(DEG2RAD(80.0f / 2));  // the game's 80 degree view at 4:3
    float fov = atanf(half * (w / h) * 0.75f), fov169 = atanf(half * (16.0f / 9) * 0.75f);
    return fov / fov169;
}

static float zoomScale(void) {
    if (cge && cge->CG_SensitivityScale() >= 0.0f) return cge->CG_SensitivityScale();
    return 1.0f;
}

static void addMove(usercmd_t* cmd, float x, float y) {
    int fwd = cmd->forwardmove - (int) (y * 127);
    int side = cmd->rightmove + (int) (x * 127);
    cmd->forwardmove = (signed char) (fwd < -127 ? -127 : fwd > 127 ? 127 : fwd);
    cmd->rightmove = (signed char) (side < -127 ? -127 : side > 127 ? 127 : side);
}

// Aim assist state: the enemy under the crosshair last frame and where it was (angles from
// the eye), and how long the entry nudge still runs.
static int aaNum = -1;
static float aaYaw, aaPitch, aaNudgeLeft;
// The enemy's position comes from the game a few times a second (with each server frame),
// not every rendered frame: tracking its moves at once turns the view in small jumps. They
// are queued here and handed out over the next frames instead. And the friction eases in
// and out instead of switching on the edge of the body.
static float aaPendYaw, aaPendPitch, aaSlowNow = 1.0f;
// Aiming with a mouse (Steam Deck, Desktop Mode): no aim assist, by choice. Set by the mouse's
// movement, cleared by the stick, the touch screen, the trackpad or the gyro.
static SDL_atomic_t mouseAiming;

// Whether the crosshair is over the named enemy's body; err gets the angle to its chest
// {yaw, pitch}, at gets the chest's angles from the eye.
static bool aimOver(int* num, float* err, float* at, float* strength, bool* vehicle) {
    if (!aaOn || !aaOn->integer || gametype->integer != 0 || !aaTarget->string[0]) return false;
    vec3_t chest, eye, dir, ang, view;
    float bottom, top;
    int onVehicle = 0;
    int n = sscanf(aaTarget->string, "%d %f %f %f %f %f %f %f %f %d", num, &chest[0], &chest[1], &chest[2], &bottom,
                   &top, &view[0], &view[1], &view[2], &onVehicle);
    if (n < 6) return false;
    *vehicle = n >= 10 && onVehicle && (cl.snap.ps.pm_flags & PMF_TURRET);
    if (*vehicle) {
        // On a vehicle's gun the view is the turret's camera.
        VectorCopy(cl.snap.ps.camera_origin, eye);
    } else {
        // The eye: the player's origin plus view height (vEyePos isn't sent to the client).
        VectorCopy(cl.snap.ps.origin, eye);
        eye[2] += cl.snap.ps.viewheight;
    }
    VectorSubtract(chest, eye, dir);
    float flat = sqrtf(dir[0] * dir[0] + dir[1] * dir[1]);
    if (flat < 8) return false;
    // Full help up close, fading out with distance.
    float dist = VectorLength(dir);
    float full = *vehicle ? aaVFull->value : aaFull->value, far = *vehicle ? aaVMax->value : aaMax->value;
    *strength = dist <= full ? 1.0f : dist >= far ? 0.0f : (far - dist) / (far - full);
    if (*strength <= 0) return false;
    vectoangles(dir, ang);
    at[0] = ang[YAW];
    at[1] = ang[PITCH];
    // The view's direction: the command angles plus the game's delta_angles (set when the
    // player spawns or is turned by the game), as the engine itself combines them.
    float viewYaw = cl.viewangles[YAW] + SHORT2ANGLE(cl.snap.ps.delta_angles[YAW]);
    float viewPitch = cl.viewangles[PITCH] + SHORT2ANGLE(cl.snap.ps.delta_angles[PITCH]);
    if (*vehicle) {
        // The turret's camera can point a few degrees away from those angles (the vehicle
        // turns under it); the snapshot has its angles. Measure the difference once per
        // snapshot and apply it, so aim moves made since then still count.
        static int snapTime = -1;
        static float offYaw, offPitch;
        if (cl.snap.serverTime != snapTime) {
            snapTime = cl.snap.serverTime;
            offYaw = AngleSubtract(cl.snap.ps.camera_angles[YAW], viewYaw);
            offPitch = AngleSubtract(cl.snap.ps.camera_angles[PITCH], viewPitch);
        }
        viewYaw += offYaw;
        viewPitch += offPitch;
    }
    err[0] = AngleSubtract(ang[YAW], viewYaw);
    err[1] = AngleSubtract(ang[PITCH], viewPitch);
    // The body's extent seen from the eye: about 20 units either side, feet to head, plus a
    // degree of margin. (Pitch grows downward.)
    // On a vehicle's gun the margin is wider, and wider still while already on this enemy, so
    // the crosshair holds on while the truck moves.
    float margin = 1.0f;
    if (*vehicle) margin = aaVMargin->value * (*num == aaNum ? 1.5f : 1.0f);
    float half = RAD2DEG(atanf(20.0f / flat)) + margin;
    float pTop = -RAD2DEG(atan2f(top - eye[2], flat)) - margin;
    float pBottom = -RAD2DEG(atan2f(bottom - eye[2], flat)) + margin;
    float pitch = AngleNormalize180(viewPitch);
    return fabsf(err[0]) < half && pitch > pTop && pitch < pBottom;
}

// Runs once a frame before the aim input: returns the aim speed factor (friction), and moves
// the crosshair with the enemy (tracking) and toward the chest on arrival (nudge).
static float aimAssist(float dt) {
    int num;
    float err[2], at[2], strength;
    bool vehicle = false;
    bool over = dt > 0 && !SDL_AtomicGet(&mouseAiming) && aimOver(&num, err, at, &strength, &vehicle);
    // Friction toward its value (none when off the enemy), in about a tenth of a second.
    float ease = dt > 0 ? 1.0f - expf(-dt / 0.08f) : 0.0f;
    float slowTarget = over ? 1.0f - (1.0f - (vehicle ? aaVSlow->value : aaSlow->value)) * strength : 1.0f;
    aaSlowNow += (slowTarget - aaSlowNow) * ease;
    if (!over) {
        aaNum = -1;
        aaPendYaw = aaPendPitch = 0;
        return aaSlowNow;
    }
    if (num == aaNum) {
        // Tracking: follow the chest's movement since last frame (the enemy's and the
        // player's), keeping the offset the player chose. Capped, in case of a jump.
        float dy = AngleSubtract(at[0], aaYaw), dp = AngleSubtract(at[1], aaPitch);
        float k = (vehicle ? aaVTrack->value : aaTrack->value) * strength;
        if (fabsf(dy) < 5 && fabsf(dp) < 5) {
            aaPendYaw += dy * k;
            aaPendPitch += dp * k;
        }
        // Hand out the queued movement over about one server frame.
        float f = fminf(1.0f, 1.0f - expf(-dt / 0.035f));
        cl.viewangles[YAW] += aaPendYaw * f;
        cl.viewangles[PITCH] += aaPendPitch * f;
        aaPendYaw -= aaPendYaw * f;
        aaPendPitch -= aaPendPitch * f;
    } else {
        aaNudgeLeft = strength > 0.5f ? aaNudge->value : 0;  // just reached this enemy
        aaPendYaw = aaPendPitch = 0;
    }
    if (aaNudgeLeft > 0) {
        // Nudge: a short, gentle move toward the chest (a quarter of the gap per 0.1 s).
        float f = fminf(1.0f, dt * 2.5f);
        cl.viewangles[YAW] += err[0] * f;
        cl.viewangles[PITCH] += err[1] * f;
        aaNudgeLeft -= dt;
    }
    if (vehicle && aaVPull->value > 0) {
        // On a moving vehicle's gun: a steady pull toward the chest while over the enemy, so
        // the crosshair sticks to it.
        float f = fminf(1.0f, dt * aaVPull->value * strength);
        cl.viewangles[YAW] += err[0] * f;
        cl.viewangles[PITCH] += err[1] * f;
    }
    aaNum = num;
    aaYaw = at[0];
    aaPitch = at[1];
    return aaSlowNow;
}

// Gyro aiming (GyroAim.java): degrees turned since the last frame.
static float gyroYaw, gyroPitch;

#ifdef __ANDROID__
extern "C" JNIEXPORT void JNICALL
Java_io_github_cricastrocoli_openmohaa_GyroAim_nativeGyro(JNIEnv*, jclass, jfloat yaw, jfloat pitch) {
    SDL_AtomicLock(&touchLock);
    gyroYaw += yaw;
    gyroPitch += pitch;
    SDL_AtomicUnlock(&touchLock);
}
#endif

#ifndef __ANDROID__
// ---- Steam Deck: gyro and right trackpad ---------------------------------------------------
//
// Read from SDL's events as they come (an event watch, on the thread that pumps them): the
// gyro's turn is summed from each reading's rate and time, so none is lost between frames;
// the trackpad's finger movement is summed the same way. Both are applied with the touch aim
// in touchMove. Steam's own mapping of the trackpad (a mouse, by default) is dropped while the
// finger is on it (RP_PadOwnsMouse), or the view would turn twice.
static Uint64 gyroLastUs;
static float padX, padY;      // the finger on the right trackpad, 0-1
static float padAimX, padAimY;  // its movement not yet applied, in pad widths
static SDL_atomic_t padTouched;
static float wheelLast = -100, wheelTurn;  // the left trackpad: the finger's angle, the turn not yet a step
static SDL_atomic_t wheelPending;          // its steps waiting (+ down, - up)
static int gyroEvents;            // rp_gyro_debug: readings since the last report
static float gyroPeak, gyroSum;   // the largest rate (rad/s) and the turn kept (degrees)
static float upX, upY = 1, upZ;   // which way is up, in the Deck's axes (from the accelerometer)

static void menuTouchEvent(SDL_Event* e);  // the touch screen in menus, below

static int SDLCALL deckEvents(void*, SDL_Event* e) {
    if (e->type == SDL_FINGERDOWN || e->type == SDL_FINGERMOTION || e->type == SDL_MOUSEMOTION ||
        e->type == SDL_MOUSEBUTTONDOWN) {
        // A real mouse (not a touch, nor Steam's mouse from the trackpad under the finger).
        if (e->type == SDL_MOUSEMOTION && e->motion.which != SDL_TOUCH_MOUSEID && !SDL_AtomicGet(&padTouched) &&
            (e->motion.xrel || e->motion.yrel))
            SDL_AtomicSet(&mouseAiming, 1);
        menuTouchEvent(e);
        return 0;
    }
    if (pad == NULL) return 0;
    SDL_JoystickID id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad));
    if (e->type == SDL_CONTROLLERSENSORUPDATE && e->csensor.which == id && e->csensor.sensor == SDL_SENSOR_ACCEL) {
        // Gravity, smoothed so shaking and quick moves don't tip it.
        float ax = e->csensor.data[0], ay = e->csensor.data[1], az = e->csensor.data[2];
        float len = sqrtf(ax * ax + ay * ay + az * az);
        if (len > 4 && len < 16) {  // about 1 g: not in the middle of a jolt
            const float A = 0.05f;
            upX += (ax / len - upX) * A;
            upY += (ay / len - upY) * A;
            upZ += (az / len - upZ) * A;
            float n = sqrtf(upX * upX + upY * upY + upZ * upZ);
            if (n > 0.01f) { upX /= n; upY /= n; upZ /= n; }
        }
    } else if (e->type == SDL_CONTROLLERSENSORUPDATE && e->csensor.which == id && e->csensor.sensor == SDL_SENSOR_GYRO) {
        gyroEvents++;
        for (int i = 0; i < 3; i++) gyroPeak = fmaxf(gyroPeak, fabsf(e->csensor.data[i]));
        Uint64 t = e->csensor.timestamp_us;
        float dt = gyroLastUs && t > gyroLastUs ? (t - gyroLastUs) / 1e6f : 0;
        gyroLastUs = t;
        if (dt <= 0 || dt > 0.1f) return 0;
        if (gyroScale == NULL || gyroScale->value <= 0) return 0;
        if (gyroTouch && gyroTouch->integer && !SDL_AtomicGet(&padTouched)) return 0;
        // Rates in radians per second: x (pitch) positive tilting the top toward the player.
        // Left and right ("player space"): the turn around the real vertical, so turning the
        // body or the wrists turns the view however the Deck is held: flat, upright, or tilted
        // toward the face (where much of that turn shows on the roll axis z, not on y). The
        // Deck's y and z are mixed by how much each points up; the result is boosted a little
        // so a turn half on each axis isn't weak, never beyond the two together. Positive is
        // turning left. Below DEAD it's sensor noise.
        const float DEAD = 0.015f;
        float wy = e->csensor.data[1], wz = e->csensor.data[2];
        float world = wy * upY + wz * upZ;
        float both = sqrtf(wy * wy + wz * wz);
        float yaw = copysignf(fminf(fabsf(world) * 1.41f, both), world);
        float pitch = e->csensor.data[0];
        if (fabsf(pitch) < DEAD) pitch = 0;
        if (fabsf(yaw) < DEAD) yaw = 0;
        if (pitch == 0 && yaw == 0) return 0;
        float k = dt * (180.0f / (float) M_PI) * gyroScale->value;
        SDL_AtomicLock(&touchLock);
        gyroYaw += yaw * k;      // left +
        gyroPitch -= pitch * k;  // down +
        gyroSum += fabsf(yaw * k) + fabsf(pitch * k);
        SDL_AtomicUnlock(&touchLock);
    } else if ((e->type == SDL_CONTROLLERTOUCHPADDOWN || e->type == SDL_CONTROLLERTOUCHPADMOTION) &&
               e->ctouchpad.which == id && e->ctouchpad.touchpad == 0) {
        // The left trackpad: circles scroll, as Steam's own scroll wheel does (clockwise down),
        // a step every 30 degrees. Near the middle the angle means little: skipped.
        float x = e->ctouchpad.x - 0.5f, y = e->ctouchpad.y - 0.5f;
        if (x * x + y * y < 0.15f * 0.15f) { wheelLast = -100; return 0; }
        float a = atan2f(y, x) * 180.0f / (float) M_PI;
        if (e->type == SDL_CONTROLLERTOUCHPADMOTION && wheelLast > -99) {
            float d = a - wheelLast;
            if (d > 180) d -= 360; else if (d < -180) d += 360;
            wheelTurn += d;
            while (wheelTurn >= 30) { SDL_AtomicAdd(&wheelPending, 1); wheelTurn -= 30; }
            while (wheelTurn <= -30) { SDL_AtomicAdd(&wheelPending, -1); wheelTurn += 30; }
        } else {
            wheelTurn = 0;
        }
        wheelLast = a;
    } else if ((e->type == SDL_CONTROLLERTOUCHPADDOWN || e->type == SDL_CONTROLLERTOUCHPADMOTION ||
                e->type == SDL_CONTROLLERTOUCHPADUP) && e->ctouchpad.which == id && e->ctouchpad.touchpad == 1) {
        float x = e->ctouchpad.x, y = e->ctouchpad.y;
        if (e->type == SDL_CONTROLLERTOUCHPADDOWN) {
            SDL_AtomicSet(&padTouched, 1);
        } else if (e->type == SDL_CONTROLLERTOUCHPADUP) {
            SDL_AtomicSet(&padTouched, 0);
        } else if (SDL_AtomicGet(&padTouched)) {
            SDL_AtomicLock(&touchLock);
            padAimX += x - padX;
            padAimY += y - padY;
            SDL_AtomicUnlock(&touchLock);
        }
        padX = x;
        padY = y;
    }
    return 0;
}

static void watchDeck(void) {
    static cvar_t* debug = Cvar_Get("rp_gyro_debug", "0", 0);
    static Uint32 nextReport;
    static int playReports;  // the first few reports in play are always logged (for checking)
    bool early = !inMenu() && playReports < 5;
    if ((debug->integer || early) && SDL_GetTicks() >= nextReport) {
        if (early) playReports++;
        nextReport = SDL_GetTicks() + 2000;
        Com_Printf("gyro: up %.2f %.2f %.2f, %d readings, peak %.3f rad/s, %.2f degrees kept, scale %s, pad %s, menu %d\n",
                   upX, upY, upZ, gyroEvents,
                   gyroPeak, gyroSum, gyroScale ? gyroScale->string : "?", pad ? SDL_GameControllerName(pad) : "none",
                   (int) inMenu());
        gyroEvents = 0;
        gyroPeak = gyroSum = 0;
    }
    static bool watching;
    if (watching) return;
    SDL_AddEventWatch(deckEvents, NULL);
    watching = true;
}

extern "C" int RP_PadOwnsMouse(void) { return SDL_AtomicGet(&padTouched); }

static int wheelTicks(void) { return SDL_AtomicSet(&wheelPending, 0); }

// In menus: the trackpad's movement since last time, in pad widths, for the pointer.
static void padMenuMove(float* x, float* y) {
    SDL_AtomicLock(&touchLock);
    *x = padAimX;
    *y = padAimY;
    padAimX = padAimY = 0;
    SDL_AtomicUnlock(&touchLock);
}

// ---- Touch screen in the menus ----------------------------------------------------------------
//
// The game's menu cursor moves by the mouse's relative movement, so a touch (which SDL and
// gamescope turn into a jump of the pointer and a click) left it somewhere else. In menus the
// cursor goes where the finger is: the touch's own position, or under gamescope (Game Mode,
// where a touch moves the real pointer there) the pointer's position. In play nothing changes.
static float touchPosX, touchPosY;  // the last touch, 0-1 of the window
static int touchMoves;              // touch movements queued for the game, not yet applied
static bool touchKnown;

static SDL_Window* gameWindow(void) { return SDL_GL_GetCurrentWindow(); }

extern "C" int RP_MenuPointer(int* x, int* y) {
    SDL_Window* w = gameWindow();
    int ww = 0, wh = 0;
    if (w) SDL_GetWindowSize(w, &ww, &wh);
    if (ww <= 0 || wh <= 0) return 0;
    float fx, fy;
    if (touchMoves > 0 && touchKnown) {
        touchMoves--;
        fx = touchPosX;
        fy = touchPosY;
    } else if (getenv("GAMESCOPE_WAYLAND_DISPLAY")) {
        int gx, gy, wx, wy;
        SDL_GetGlobalMouseState(&gx, &gy);
        SDL_GetWindowPosition(w, &wx, &wy);
        fx = (gx - wx) / (float) ww;
        fy = (gy - wy) / (float) wh;
        if (fx < 0 || fy < 0 || fx > 1 || fy > 1) return 0;
    } else {
        return 0;
    }
    // Menus in 4:3 (r_pillarbox2d): the picture is a centred 4:3 area of the screen.
    static cvar_t* pillarbox = Cvar_Get("r_pillarbox2d", "0", CVAR_TEMP);
    const float W = cls.glconfig.vidWidth, H = cls.glconfig.vidHeight;
    if (pillarbox->integer && W * 3 > H * 4) {
        const float f = H * 4 / 3 / W;
        fx = (fx - (1 - f) / 2) / f;
        fx = fx < 0 ? 0 : fx > 1 ? 1 : fx;
    }
    *x = (int) (fx * cls.glconfig.vidWidth);
    *y = (int) (fy * cls.glconfig.vidHeight);
    return 1;
}

static void menuTouchEvent(SDL_Event* e) {
    if (!inMenu()) { touchMoves = 0; return; }
    SDL_Window* w = gameWindow();
    int ww = 0, wh = 0;
    if (w) SDL_GetWindowSize(w, &ww, &wh);
    bool press = false;
    if (e->type == SDL_FINGERDOWN || e->type == SDL_FINGERMOTION) {
        touchPosX = e->tfinger.x;
        touchPosY = e->tfinger.y;
        touchKnown = true;
        press = e->type == SDL_FINGERDOWN;
    } else if (e->type == SDL_MOUSEMOTION && e->motion.which == SDL_TOUCH_MOUSEID && ww > 0 && wh > 0) {
        touchPosX = e->motion.x / (float) ww;
        touchPosY = e->motion.y / (float) wh;
        touchKnown = true;
        if (e->motion.xrel || e->motion.yrel) touchMoves++;  // the game gets this one as a move
    } else if (e->type == SDL_MOUSEBUTTONDOWN) {
        press = true;
        if (e->button.which == SDL_TOUCH_MOUSEID && ww > 0 && wh > 0) {
            touchPosX = e->button.x / (float) ww;
            touchPosY = e->button.y / (float) wh;
            touchKnown = true;
            touchMoves++;
        }
    }
    // A press: the cursor goes there now, before the game sees the click.
    int x, y;
    if (press && RP_MenuPointer(&x, &y)) CL_SetMousePos(x, y);
}

// The right trackpad's turn this frame. Trackball style: a fast swipe turns more per width of
// the pad than a slow one (slow movement stays one to one, for precise aim), and a flick keeps
// the view turning after the thumb leaves, slowing down until it stops or the thumb comes back.
static float glideYaw, glidePitch;  // degrees per second while gliding
static float padSpeed;              // smoothed, pad widths per second
static bool padWasTouched, gliding;

static void stopGlide(void) {
    glideYaw = glidePitch = padSpeed = 0;
    gliding = false;
}

static void trackpadMove(float px, float py, float dt, float slow) {
    bool touched = SDL_AtomicGet(&padTouched);
    bool ball = trackball->integer != 0;
    float deg = trackpadDeg->value * zoomScale() * aspectScale() * slow;
    if (px || py) {
        float speed = dt > 0 ? sqrtf(px * px + py * py) / dt : 0;
        padSpeed = padSpeed * 0.6f + speed * 0.4f;
        float gain = ball ? fminf(3.0f, 1.0f + 0.45f * fmaxf(0.0f, padSpeed - 0.8f)) : 1.0f;
        float yaw = -px * deg * gain, pitch = (aimInvert->integer ? -py : py) * deg * gain;
        cl.viewangles[YAW] += yaw;
        cl.viewangles[PITCH] += pitch;
        if (dt > 0) {
            glideYaw = glideYaw * 0.5f + yaw / dt * 0.5f;
            glidePitch = glidePitch * 0.5f + pitch / dt * 0.5f;
        }
    } else if (touched) {
        // The thumb rests: what it was doing fades, so stopping then lifting doesn't glide.
        padSpeed *= 0.5f;
        glideYaw *= 0.5f;
        glidePitch *= 0.5f;
    }
    if (touched) {
        gliding = false;
    } else if (padWasTouched) {
        // Lifted: a flick (fast enough) glides on.
        gliding = ball && padSpeed > 1.5f;
        if (!gliding) stopGlide();
        padSpeed = 0;
    }
    padWasTouched = touched;
    if (gliding && dt > 0) {
        cl.viewangles[YAW] += glideYaw * dt;
        cl.viewangles[PITCH] += glidePitch * 0.5f * dt;  // looking up and down glides less
        float f = expf(-3.5f * dt);  // friction
        glideYaw *= f;
        glidePitch *= f;
        if (fabsf(glideYaw) < 8 && fabsf(glidePitch) < 8) stopGlide();
    }
}
#endif

// Touch: the stick's move and the finger movement for aiming since the last frame.
static void touchMove(usercmd_t* cmd, float slow, float dt) {
    SDL_AtomicLock(&touchLock);
    float mx = touchMoveX, my = touchMoveY, ax = touchAimX, ay = touchAimY;
    float gy = gyroYaw, gp = gyroPitch;
    touchAimX = touchAimY = 0;
    gyroYaw = gyroPitch = 0;
#ifndef __ANDROID__
    float px = padAimX, py = padAimY;
    padAimX = padAimY = 0;
#endif
    SDL_AtomicUnlock(&touchLock);
#ifndef __ANDROID__
    trackpadMove(px, py, dt, slow);  // the right trackpad, like a mouse
    if (px || py) SDL_AtomicSet(&mouseAiming, 0);
#else
    (void) dt;
#endif
    // The gyro only while its button is held (the launcher's option), with a controller.
    if ((gy || gp) && pad && gyroHold) {
        for (int b = 0; b < B_COUNT; b++) {
            if (!Q_stricmp(gyroHold->string, buttonNames[b])) {
                if (!down[b]) gy = gp = 0;
                break;
            }
        }
    }
    if (fabsf(gy) + fabsf(gp) > 0.3f) SDL_AtomicSet(&mouseAiming, 0);  // a real turn, not drift
    if (gy || gp) {
        // Slower while zoomed, like the other aiming; aim assist's friction applies too.
        float z = zoomScale() * aspectScale() * slow;
        cl.viewangles[YAW] += gy * z;
        cl.viewangles[PITCH] += (aimInvert->integer ? -gp : gp) * z;
    }
    if (mx || my) addMove(cmd, mx, my);
    if (ax || ay) {
        SDL_AtomicSet(&mouseAiming, 0);
        float deg = touchAim->value * aimScale->value * zoomScale() * aspectScale() * slow;
        cl.viewangles[YAW] -= ax * deg;
        cl.viewangles[PITCH] += (aimInvert->integer ? -ay : ay) * deg;
    }
}

extern "C" void CL_AndroidMove(usercmd_t* cmd, float frame_msec) {
    if (inMenu()) {
        rampHeld = 0;
        SDL_AtomicLock(&touchLock);
        touchAimX = touchAimY = 0;  // aiming done over a menu isn't kept for later
        gyroYaw = gyroPitch = 0;
#ifndef __ANDROID__
        stopGlide();  // (the trackpad's movement moves the pointer: see padMenuMove)
#endif
        SDL_AtomicUnlock(&touchLock);
        return;
    }
    float dt = frame_msec / 1000.0f;
    if (dt > 0.1f) dt = 0.1f;

    // Aim assist (single player, if on): see aimAssist.
    float slow = aimAssist(dt);
    touchMove(cmd, slow, dt);

    if (!pad) { rampHeld = 0; return; }
    if (dt <= 0) return;

    // Move: the left stick, analog, added to whatever the keys did.
    float dx, dy;
    float m = stick(axis(SDL_CONTROLLER_AXIS_LEFTX), axis(SDL_CONTROLLER_AXIS_LEFTY),
                    moveDead->value, 0.95f, &dx, &dy);
    if (m > 0) {
        int fwd = cmd->forwardmove - (int) (dy * m * 127);
        int side = cmd->rightmove + (int) (dx * m * 127);
        cmd->forwardmove = (signed char) (fwd < -127 ? -127 : fwd > 127 ? 127 : fwd);
        cmd->rightmove = (signed char) (side < -127 ? -127 : side > 127 ? 127 : side);
    }

    // Aim: the right stick.
    float n = stick(axis(SDL_CONTROLLER_AXIS_RIGHTX), axis(SDL_CONTROLLER_AXIS_RIGHTY),
                    aimDead->value, aimOuter->value, &dx, &dy);
    if (n <= 0) { rampHeld = 0; return; }
    SDL_AtomicSet(&mouseAiming, 0);
    float curved = powf(n, aimCurve->value > 0.1f ? aimCurve->value : 1.0f);

    // Turn ramp: held at full deflection, the turn speeds up (for quick 180s) after a delay.
    float boost = 0;
    if (n >= 0.999f) {
        rampHeld += dt;
        float t = rampHeld - rampDelay->value;
        if (t > 0) boost = rampBoost->value * (rampTime->value > 0 ? fminf(1.0f, t / rampTime->value) : 1.0f);
    } else {
        rampHeld = 0;
    }

    float zoom = zoomScale() * aspectScale();

    float yawRate = aimYaw->value * aimScale->value * curved * (1.0f + boost) * zoom * slow;
    float pitchRate = aimPitch->value * aimScale->value * curved * zoom * slow;
    cl.viewangles[YAW] -= dx * yawRate * dt;
    cl.viewangles[PITCH] += (aimInvert->integer ? -dy : dy) * pitchRate * dt;
}

#ifdef __ANDROID__
// ---- JNI: TouchControls.java ---------------------------------------------------------------


extern "C" JNIEXPORT void JNICALL
Java_io_github_cricastrocoli_openmohaa_TouchControls_nativeMove(JNIEnv*, jclass, jfloat x, jfloat y) {
    SDL_AtomicLock(&touchLock);
    touchMoveX = x;
    touchMoveY = y;
    SDL_AtomicUnlock(&touchLock);
}

extern "C" JNIEXPORT void JNICALL
Java_io_github_cricastrocoli_openmohaa_TouchControls_nativeAim(JNIEnv*, jclass, jfloat dx, jfloat dy) {
    SDL_AtomicLock(&touchLock);
    touchAimX += dx;
    touchAimY += dy;
    SDL_AtomicUnlock(&touchLock);
}

extern "C" JNIEXPORT void JNICALL
Java_io_github_cricastrocoli_openmohaa_TouchControls_nativeAction(JNIEnv*, jclass, jint action, jboolean isDown) {
    if (action < 0 || action >= A_COUNT) return;
    SDL_AtomicLock(&touchLock);
    touchAction[action] = isDown;
    if (isDown) touchPressed[action] = true;
    SDL_AtomicUnlock(&touchLock);
}

extern "C" JNIEXPORT void JNICALL
Java_io_github_cricastrocoli_openmohaa_TouchControls_nativeMenuMove(JNIEnv*, jclass, jfloat x, jfloat y) {
    SDL_AtomicLock(&touchLock);
    dragX = x;
    dragY = y;
    dragPending = true;
    SDL_AtomicUnlock(&touchLock);
}

extern "C" JNIEXPORT void JNICALL
Java_io_github_cricastrocoli_openmohaa_TouchControls_nativeMenuTouch(JNIEnv*, jclass, jfloat x, jfloat y,
                                                                     jboolean isDown) {
    SDL_AtomicLock(&touchLock);
    if (tapCount < 16) {
        tapX[tapCount] = x;
        tapY[tapCount] = y;
        tapDown[tapCount] = isDown;
        tapCount++;
    }
    SDL_AtomicUnlock(&touchLock);
}

// The keyboard button: opens or closes Android's keyboard (SDL text input) on the game's
// thread; typed keys reach the game as key presses and text, like a real keyboard.

extern "C" JNIEXPORT void JNICALL
Java_io_github_cricastrocoli_openmohaa_TouchControls_nativeToggleKeyboard(JNIEnv*, jclass) {
    SDL_AtomicSet(&keyboardToggle, 1);
}

// Lets go of everything touch holds (a controller came, the controls were hidden).
extern "C" JNIEXPORT void JNICALL
Java_io_github_cricastrocoli_openmohaa_TouchControls_nativeReleaseAll(JNIEnv*, jclass) {
    SDL_AtomicLock(&touchLock);
    touchMoveX = touchMoveY = touchAimX = touchAimY = 0;
    memset(touchAction, 0, sizeof(touchAction));
    memset(touchPressed, 0, sizeof(touchPressed));
    memset(touchTaps, 0, sizeof(touchTaps));
    touchCommandCount = 0;
    SDL_AtomicUnlock(&touchLock);
}

// A tap on a button that acts once: counted, so quick taps in a row all reach the game.
extern "C" JNIEXPORT void JNICALL
Java_io_github_cricastrocoli_openmohaa_TouchControls_nativeTap(JNIEnv*, jclass, jint action) {
    if (action < 0 || action >= A_COUNT) return;
    SDL_AtomicLock(&touchLock);
    if (touchTaps[action] < 8) touchTaps[action]++;
    SDL_AtomicUnlock(&touchLock);
}

// A button that runs a command (the weapon slots: "useweaponclass rifle"...).
extern "C" JNIEXPORT void JNICALL
Java_io_github_cricastrocoli_openmohaa_TouchControls_nativeCommand(JNIEnv* env, jclass, jstring cmd) {
    const char* c = env->GetStringUTFChars(cmd, NULL);
    if (!c) return;
    SDL_AtomicLock(&touchLock);
    if (touchCommandCount < 8) Q_strncpyz(touchCommands[touchCommandCount++], c, sizeof(touchCommands[0]));
    SDL_AtomicUnlock(&touchLock);
    env->ReleaseStringUTFChars(cmd, c);
}

// The console button: opens or closes the console, on the game's thread.
extern "C" JNIEXPORT void JNICALL
Java_io_github_cricastrocoli_openmohaa_TouchControls_nativeToggleConsole(JNIEnv*, jclass) {
    SDL_AtomicSet(&consoleToggle, 1);
}

extern "C" JNIEXPORT jboolean JNICALL
Java_io_github_cricastrocoli_openmohaa_TouchControls_nativeInMenu(JNIEnv*, jclass) {
    return touchInMenu ? JNI_TRUE : JNI_FALSE;
}

// The actions that stay on after a press (crouch, walk, a lean in Tap mode), one bit each, so
// the touch buttons can show it. Read from the UI thread: a frame late at worst.
extern "C" JNIEXPORT jint JNICALL
Java_io_github_cricastrocoli_openmohaa_TouchControls_nativeLatched(JNIEnv*, jclass) {
    int mask = 0;
    for (int i = 0; i < A_COUNT; i++) {
        if (toggled[i]) mask |= 1 << i;
    }
    // Crouched: as the game has it (the button only toggles it there).
    if (clc.state == CA_ACTIVE && (cl.snap.ps.pm_flags & PMF_DUCKED)) mask |= 1 << A_CROUCH;
    if (leanToggle && leanToggle->integer) {
        if (held[A_LEANLEFT]) mask |= 1 << A_LEANLEFT;
        if (held[A_LEANRIGHT]) mask |= 1 << A_LEANRIGHT;
    }
    return mask;
}
#endif  // __ANDROID__

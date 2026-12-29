// The Steam Deck launcher for OpenMoHAA: the Android app's home screen (LauncherActivity.java),
// drawn with SDL3 (src/ui.c, from TP4Droid's desktop launcher): the campaign and Play,
// Settings, Controls, Game files (install from the GOG installer or a game folder, saves) and
// Mods, plus Add to Steam. It starts the game (the OpenMoHAA engine, a program of its own
// built on SDL2) with the chosen options and comes back when the game closes.
//
// Works with the Deck's controls (or any gamepad), a mouse, a keyboard or touch. Its options
// live in launcher.txt in the files' root (gamedata.h).

#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>

#include "gamedata.h"
#include "steam_shortcut.h"
#include "steamdeck.h"
#include "ui.h"

#ifndef MOHAA_VERSION
#define MOHAA_VERSION "1.0.0"
#endif
#define GITHUB_URL "https://github.com/cricastrocoli/openmohaa-android"
#define YOUTUBE_URL "https://www.youtube.com/@cricas"
#define SITE_URL "https://cricas.net"

// ---- Options (launcher.txt: "name value" lines) --------------------------------------------

static const int kResolutions[] = {0, 720, 600, 540};
static const int kFrameRates[] = {30, 60, 90, 120, 0, -1};  // 0: unlimited, -1: the screen's
#define FPS_AUTO 5
static const int kMouseSpeeds[] = {50, 75, 100, 125, 150, 200, 250, 300, 400};
#define MOUSE_DEFAULT 2
static const int kAimSpeeds[] = {50, 60, 70, 80, 90, 100, 110, 120, 130, 140, 150};
static const int kBrightness[] = {80, 90, 100, 110, 120, 130, 140, 150, 160, 170, 180, 190, 200};
static const int kHudSizes[] = {100, 125, 150};
// Gyro aiming: the view turns this many times the Deck's own turn (off, low, medium, high), as
// on Android (GyroAim.SENSITIVITY).
static const float kGyro[] = {0, 0.75f, 1.5f, 2.5f};
// The right trackpad: percent of 60 degrees turned per full width of the pad.
static const int kTrackpad[] = {25, 50, 75, 100, 125, 150, 200, 250};
#define TRACKPAD_DEFAULT 3  // 100%

// Graphics presets, as on Android (Prefs.GRAPHICS): 0 custom (the game's own menus), then low,
// medium, high and very high. Each sets the same cvars, with values the game's own menus know
// (see Prefs.java). Real OpenGL here: very high also gets 4x multisampling.
static const char* const kGraphicsCvars[] = {
  "r_picmip", "r_textureMode", "r_ext_texture_filter_anisotropic", "r_ext_max_anisotropy",
  "r_ext_multisample", "r_lodscale", "r_lodcap", "r_lodviewmodelcap", "r_subdivisions",
  "cg_shadows", "r_flares", "r_drawSun", "cg_effectdetail", "cg_marks_max", "vss_maxcount"};
static const char* const kGraphics[][15] = {
  {"1", "GL_LINEAR_MIPMAP_NEAREST", "0", "2", "0", "0.55", "0.5", "0.55", "10", "0", "0", "0", "0.5", "64", "22"},
  {"0", "GL_LINEAR_MIPMAP_LINEAR", "0", "2", "0", "0.9", "0.9", "0.9", "4", "1", "0", "0", "0.7", "128", "20"},
  {"0", "GL_LINEAR_MIPMAP_LINEAR", "0", "2", "0", "1.1", "1.0", "1.0", "3", "1", "0", "0", "1.0", "256", "10"},
  {"0", "GL_LINEAR_MIPMAP_LINEAR", "1", "8", "4", "1.1", "1.0", "1.0", "2", "2", "1", "1", "1.0", "512", "10"},
};
// Object detail distance (rp_loddistance): the game's own, twice and four times as far.
static const char* const kDetailDistances[] = {"1", "2", "4"};

// The game's actions (as android_input.cpp names them in rp_map) and their default buttons.
#define NACTIONS 18
static const char* const kActions[NACTIONS] = {"fire", "altfire", "jump", "use", "reload", "item",
  "prevweapon", "nextweapon", "crouch", "walk", "grenade", "holster", "leanleft", "leanright", "menu", "objectives",
  "quicksave", "quickload"};
static const int kActionLabels[NACTIONS] = {S_act_fire, S_act_altfire, S_act_jump, S_act_use, S_act_reload,
  S_act_item, S_act_prevweapon, S_act_nextweapon, S_act_crouch, S_act_walk, S_act_grenade, S_act_holster,
  S_act_leanleft, S_act_leanright, S_act_menu, S_act_objectives, S_act_quicksave, S_act_quickload};
// The back buttons are 16-19; NONE (no button) is last.
#define NBUTTONS 21
#define B_NONE 20
static const char* const kButtons[NBUTTONS] = {"A", "B", "X", "Y", "LB", "RB", "LT", "RT", "L3", "R3",
  "UP", "DOWN", "LEFT", "RIGHT", "START", "BACK", "L4", "R4", "L5", "R5", "NONE"};
// Shown with the Deck's names.
static const char* const kButtonLabels[NBUTTONS] = {"A", "B", "X", "Y", "L1", "R1", "L2", "R2", "L3", "R3",
  "D-pad ↑", "D-pad ↓", "D-pad ←", "D-pad →", "Start (☰)", "Select", "L4", "R4", "L5", "R5", "—"};
static const int kDefaultButtons[NACTIONS] = {7, 6, 0, 1, 2, 3, 4, 5, 8, 9, 10, 11, 12, 13, 14, 15, B_NONE, B_NONE};
// "Gyro active": always, with a finger on the right trackpad, or while one of these is held.
#define NGYROHOLD 8
static const int kGyroHold[NGYROHOLD] = {6, 7, 4, 5, 16, 17, 18, 19};  // L2 R2 L1 R1 L4 R4 L5 R5

typedef struct { char key[32]; int value; } Setting;

typedef enum { P_HOME, P_SETTINGS, P_CONTROLS, P_FILES, P_MODS, P_BRIGHTNESS, P_UPDATE } Page;

enum { H_CHIP0, H_PLAY = H_CHIP0 + GD_GAMES, H_SETTINGS, H_CONTROLS, H_FILES, H_MODS, H_GITHUB, H_YOUTUBE, H_SITE, H_UPDATE, H_COUNT };

// Row ids on the list pages.
enum {
  R_NONE = 1000, R_STEAM, R_GAME, R_FULLSCREEN, R_RESOLUTION, R_ASPECT, R_GRAPHICS, R_BRIGHTNESS, R_FPS, R_HUD,
  R_AIMASSIST, R_AIM, R_MOUSE, R_INVERT, R_GARAND, R_LANGUAGE,
  R_LEAN, R_CAMPAIGN_LEAN, R_RUMBLE, R_RESET, R_GYRO, R_GYRO_WHEN, R_TRACKPAD, R_TRACKBALL,
  R_STATUS, R_INSTALL_PICK, R_COPY_PICK, R_SAVES_IMPORT, R_SAVES_EXPORT, R_OPEN_FOLDER,
  R_MODS_IMPORT, R_BRIGHT_SLIDER, R_SHORTCUT, R_UPDATE_NOW, R_UPDATE_LATER, R_DETAIL,
  R_ACTION = 2000,   // + the action
  R_INSTALL = 3000,  // + the installer found
  R_COPY = 3100,     // + the folder found
  R_MOD = 4000,      // + the mod
};

#define MAX_FOUND 4
#define MAX_MODS 64
#define MAX_SHOTS 60

static struct {
  SDL_Window* window;
  SDL_Renderer* renderer;
  SDL_Gamepad* pads[4];
  Setting set[96];
  int setCount;
  char settingsPath[1200];
  char gammaPath[1200];
  bool have[GD_GAMES];
  Page page;
  int homeFocus;
  bool homeFocusShown;
  SDL_FRect homeRect[H_COUNT];
  SDL_FRect backRect;
  UiList list;
  SDL_Texture* background;
  bool dialogOpen;
  SDL_Mutex* lock;
  char picked[16][1024];  // set by a file dialog's callback
  int pickedCount;
  int pickedFor;          // what the dialog was for (a row id)
  bool pickedReady;
  char message[600];
  bool messageGood;
  Uint64 messageUntil;
  bool touchDown, touchDragged;
  float touchY, touchScroll;
  int heldDir;
  Uint64 nextRepeat;
  bool usingPad;
  bool keyboardUsed;
  bool gameMode;      // Steam's Game Mode (gamescope): always fullscreen, no file dialogs
  int screenW, screenH;  // the screen's real pixels (not the scaled desktop's size)
  float refresh;
  float scale;           // the desktop's scaling (KDE at 135%: 1.35), 1 if none
  // Steam
  int shortcutState;  // the desktop shortcut: 0 none, 1 made (pointing here)
  bool steamShown;
  int steamState;
  char exe[1024];     // the program Steam is to start: the AppImage
  // Controls page: the action waiting for a button (-1: none)
  int capturing;
  // Files page
  char installers[MAX_FOUND][1024];
  int installerCount;
  char folders[MAX_FOUND][1024];
  int folderCount;
  char usedText[64];
  bool jobWasRunning;
  // Mods page
  int modsGame;
  GdMod mods[MAX_MODS];
  int modCount;
  int removeArmed;  // the mod row asked to be removed once (-1: none)
  // Brightness page
  SDL_Texture* shots[MAX_SHOTS];
  Uint8* shotPixels[MAX_SHOTS];
  int shotW[MAX_SHOTS], shotH[MAX_SHOTS];
  float shotGamma[MAX_SHOTS];
  int shotCount, shot;
  bool shotIsSave;
  int shotForBrightness;  // the brightness the shown texture was made for
  SDL_FRect shotRect;
} L;

static int get(const char* key, int def) {
  for(int i = 0; i < L.setCount; i++) if(strcmp(L.set[i].key, key) == 0) return L.set[i].value;
  return def;
}

static bool has(const char* key) {
  for(int i = 0; i < L.setCount; i++) if(strcmp(L.set[i].key, key) == 0) return true;
  return false;
}

static void put(const char* key, int value) {
  for(int i = 0; i < L.setCount; i++) if(strcmp(L.set[i].key, key) == 0) { L.set[i].value = value; return; }
  if(L.setCount < (int) SDL_arraysize(L.set)) {
    SDL_strlcpy(L.set[L.setCount].key, key, sizeof(L.set[0].key));
    L.set[L.setCount++].value = value;
  }
}

static bool on(const char* key) { return get(key, 0) != 0; }
static int wrap(int v, int n) { return ((v % n) + n) % n; }
static int clampi(int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; }

static bool testRun;  // MOHAA_SHOT: a picture for checking the layout; nothing is saved
static void openPad(SDL_JoystickID id);

static void saveSettings(void) {
  if(testRun) return;
  FILE* f = fopen(L.settingsPath, "w");
  if(f == NULL) return;
  for(int i = 0; i < L.setCount; i++) fprintf(f, "%s %d\n", L.set[i].key, L.set[i].value);
  fclose(f);
}

// What the player changed in the game's settings menu (native/settings_menu.h), which writes
// "name value" lines to this file: read when the game ends, or at the next start if the launcher
// was closed with the game.
static void gameSettingsPath(char* out, size_t size) { SDL_snprintf(out, size, "%s/ingame.txt", gd_root()); }

static void mergeGameSettings(void) {
  if(testRun) return;
  char path[1200], name[32];
  int v;
  bool any = false;
  gameSettingsPath(path, sizeof(path));
  FILE* f = fopen(path, "r");
  if(f == NULL) return;
  while(fscanf(f, "%31s %d", name, &v) == 2) { put(name, v); any = true; }
  fclose(f);
  if(any) saveSettings();
  remove(path);
}

static void loadSettings(void) {
  L.setCount = 0;
  char* text = SDL_LoadFile(L.settingsPath, NULL);
  if(text) {
    for(char* line = text; line && *line; ) {
      char* next = strchr(line, '\n');
      if(next) *next++ = 0;
      char name[32];
      int v;
      if(sscanf(line, "%31s %d", name, &v) == 2) put(name, v);
      line = next;
    }
    SDL_free(text);
  }
  mergeGameSettings();
  // First run: what suits the screen. A 4:3 screen starts in 4:3; the frame rate follows the
  // screen's (60 on the Deck's LCD, 90 on the OLED); graphics start at very high (the Deck
  // runs it easily), the language at Steam's (or the system's).
  if(!has("aspect")) put("aspect", L.screenW * 3 <= L.screenH * 4 ? 2 : 0);
  // The frame rate follows the screen by itself (an external monitor at 120 Hz, say). Earlier
  // versions saved the screen's rate on the first run: that becomes Auto once.
  if(!has("fps") || !has("fps_auto")) { put("fps", FPS_AUTO); put("fps_auto", 1); }
  if(!has("graphics")) put("graphics", 4);
  if(!has("language")) {
    int n = 0;
    bool pt = false;
    SDL_Locale** locales = SDL_GetPreferredLocales(&n);
    if(locales && n > 0 && locales[0]->language && strcmp(locales[0]->language, "pt") == 0) pt = true;
    SDL_free(locales);
    if(tg_steam_language_pt()) pt = true;
    put("language", pt);
  }
  if(!has("brightness")) put("brightness", 2);
  if(!has("hud")) put("hud", 1);
  if(!has("aim")) put("aim", 5);
  if(!has("rumble")) put("rumble", 1);
  if(!has("fullscreen")) put("fullscreen", 1);
  if(!has("gyro")) put("gyro", 2);       // medium
  // "Gyro active" was a switch (gyro_touch); now 0 always, 1 finger on the trackpad, 2+ a button.
  if(!has("gyro_when")) put("gyro_when", on("gyro_touch") ? 1 : 0);
  // ("trackpad" was another scale: its 50% is now 100%.)
  if(!has("trackpad_speed")) put("trackpad_speed", TRACKPAD_DEFAULT);
  if(!has("trackball")) put("trackball", 1);
  ui_portuguese = on("language");
}

static int buttonOf(int action) {
  char key[48];
  SDL_snprintf(key, sizeof(key), "btn_%s", kActions[action]);
  return clampi(get(key, kDefaultButtons[action]), NBUTTONS);
}

// Puts a button on an action; the action that had it gets this one's old button (a swap).
static void setButton(int action, int button) {
  int old = buttonOf(action);
  for(int i = 0; i < NACTIONS && button != B_NONE; i++) {
    if(i == action || buttonOf(i) != button) continue;
    char key[48];
    SDL_snprintf(key, sizeof(key), "btn_%s", kActions[i]);
    put(key, old);
  }
  char key[48];
  SDL_snprintf(key, sizeof(key), "btn_%s", kActions[action]);
  put(key, button);
}

static float gamma(void) { return kBrightness[clampi(get("brightness", 2), (int) SDL_arraysize(kBrightness))] / 100.0f; }

// The gamma of each run ("time gamma" lines, only when it changed), so a save's picture can be
// matched with the gamma it was taken with (before the first one: the game's own 1).
static float gammaAt(int64_t when) {
  float g = 1;
  char* text = SDL_LoadFile(L.gammaPath, NULL);
  if(text == NULL) return g;
  for(char* line = text; line && *line; ) {
    char* next = strchr(line, '\n');
    if(next) *next++ = 0;
    long long t;
    float v;
    if(sscanf(line, "%lld %f", &t, &v) == 2 && t <= when) g = v;
    line = next;
  }
  SDL_free(text);
  return g;
}

static void recordRunGamma(void) {
  float g = gamma();
  if(SDL_fabsf(gammaAt(INT64_MAX) - g) < 0.001f) return;
  FILE* f = fopen(L.gammaPath, "a");
  if(f == NULL) return;
  fprintf(f, "%lld %.2f\n", (long long) time(NULL), g);
  fclose(f);
}

// ---- Small things --------------------------------------------------------------------------

static void note(bool good, const char* s) {
  SDL_strlcpy(L.message, s, sizeof(L.message));
  L.messageGood = good;
  L.messageUntil = SDL_GetTicks() + 6500;
}

static void openLink(const char* url) {
  // Outside the AppImage's libraries (the system's programs mustn't load them).
  SDL_Environment* env = SDL_CreateEnvironment(true);
  SDL_UnsetEnvironmentVariable(env, "LD_LIBRARY_PATH");
  SDL_UnsetEnvironmentVariable(env, "LD_PRELOAD");
  const char* args[] = {"xdg-open", url, NULL};
  SDL_PropertiesID p = SDL_CreateProperties();
  SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void*) args);
  SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, env);
  SDL_SetBooleanProperty(p, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
  SDL_Process* proc = SDL_CreateProcessWithProperties(p);
  SDL_DestroyProperties(p);
  SDL_DestroyEnvironment(env);
  if(proc) SDL_DestroyProcess(proc);
  else {
    char msg[600];
    SDL_snprintf(msg, sizeof(msg), S(S_link_failed), url);
    note(false, msg);
  }
}

static const char* gameName(int g) { return S(g == 1 ? S_game_sh : g == 2 ? S_game_bt : S_game_aa); }

static bool anyInstalled(void) { return L.have[0]; }

static void refreshInstalled(void) {
  gd_installed(L.have);
  int g = get("game", 0);
  if(g < 0 || g >= GD_GAMES || !L.have[g]) put("game", 0);
}

// The background: a briefing picture from the player's own files, made small so that drawing
// it large blurs it (as the Android launcher's blur).
static void loadBackground(void) {
  if(L.background) { SDL_DestroyTexture(L.background); L.background = NULL; }
  int w, h;
  Uint8* px = gd_briefing_picture(&w, &h);
  if(px == NULL) return;
  int f = SDL_max(1, w / 96);
  int sw = w / f, sh = h / f;
  Uint8* small = SDL_malloc((size_t) sw * sh * 4);
  if(small) {
    for(int y = 0; y < sh; y++)
      for(int x = 0; x < sw; x++) {
        unsigned sum[4] = {0, 0, 0, 0};
        for(int dy = 0; dy < f; dy++)
          for(int dx = 0; dx < f; dx++)
            for(int c = 0; c < 4; c++) sum[c] += px[((size_t) (y * f + dy) * w + x * f + dx) * 4 + c];
        for(int c = 0; c < 4; c++) small[((size_t) y * sw + x) * 4 + c] = (Uint8) (sum[c] / (f * f));
        small[((size_t) y * sw + x) * 4 + 3] = 255;
      }
    L.background = ui_rgba(small, sw, sh, false);
    SDL_free(small);
  }
  SDL_free(px);
}

// ---- Steam ---------------------------------------------------------------------------------

static void artDir(char* out, size_t size) {
  const char* base = SDL_GetBasePath();
  SDL_snprintf(out, size, "%s../share/openmohaa/steam/", base ? base : "");
}

static void drawAll(void);

static void present(void) {
  drawAll();
  SDL_RenderPresent(L.renderer);
}

static bool closeSteam(void) {
  if(!tg_steam_running()) return true;
  note(true, S(S_steam_closing));
  present();
  const char* args[] = {"steam", "-shutdown", NULL};
  SDL_Environment* env = SDL_CreateEnvironment(true);
  SDL_UnsetEnvironmentVariable(env, "LD_LIBRARY_PATH");
  SDL_PropertiesID p = SDL_CreateProperties();
  SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void*) args);
  SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, env);
  SDL_Process* proc = SDL_CreateProcessWithProperties(p);
  SDL_DestroyProperties(p);
  if(proc) { SDL_WaitProcess(proc, true, NULL); SDL_DestroyProcess(proc); }
  SDL_DestroyEnvironment(env);
  Uint64 until = SDL_GetTicks() + 30000;
  while(tg_steam_running() && SDL_GetTicks() < until) {
    SDL_PumpEvents();
    present();
    SDL_Delay(250);
  }
  if(tg_steam_running()) {
    note(false, S(S_steam_not_closed));
    return false;
  }
  return true;
}

static void openSteam(void) {
  const char* args[] = {"steam", NULL};
  SDL_Environment* env = SDL_CreateEnvironment(true);
  SDL_UnsetEnvironmentVariable(env, "LD_LIBRARY_PATH");
  SDL_PropertiesID p = SDL_CreateProperties();
  SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void*) args);
  SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, env);
  SDL_SetNumberProperty(p, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
  SDL_SetNumberProperty(p, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_NULL);
  SDL_SetNumberProperty(p, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
  SDL_SetBooleanProperty(p, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
  SDL_Process* proc = SDL_CreateProcessWithProperties(p);
  SDL_DestroyProperties(p);
  SDL_DestroyEnvironment(env);
  if(proc) SDL_DestroyProcess(proc);
}

// Adds the shortcut, or points it here again. quiet: only if Steam is closed (at start).
static bool steamAdd(bool quiet) {
  char art[1100], dir[1024], why[256];
  artDir(art, sizeof(art));
  SDL_strlcpy(dir, L.exe, sizeof(dir));
  char* slash = strrchr(dir, '/');
  if(slash) slash[1] = 0;
  bool closed = false;
  if(tg_steam_running()) {
    if(quiet) return false;
    if(!closeSteam()) return false;
    closed = true;
  }
  bool moved = L.steamState == TG_STEAM_MOVED;
  bool ok = tg_steam_add(L.exe, dir, art, why, sizeof(why));
  if(ok) {
    L.steamState = TG_STEAM_OK;
    note(true, S(moved ? S_steam_fixed : S_steam_done));
  } else if(!quiet) {
    static const struct { const char* en; int id; } kWhy[] = {
      {"Steam isn't installed.", S_steam_no_steam}, {"Steam has no account here yet.", S_steam_no_account},
      {"Steam's shortcuts.vdf isn't in the expected format.", S_steam_bad_format},
      {"Steam's shortcuts.vdf couldn't be read.", S_steam_unreadable}, {"Couldn't write Steam's shortcuts.vdf.", S_steam_unwritable},
    };
    const char* shown = why;
    for(size_t i = 0; i < SDL_arraysize(kWhy); i++) if(strcmp(why, kWhy[i].en) == 0) shown = S(kWhy[i].id);
    note(false, shown);
  }
  if(closed) openSteam();
  return ok;
}

// At start: where the AppImage is now, and whether Steam's shortcut still points to it. One that
// points to an old place is fixed right away when Steam is closed (else the Settings page offers
// it). Started from Steam, the shortcut that started it is the right one: nothing to do.
static void steamCheck(void) {
  const char* image = SDL_getenv("APPIMAGE");  // the AppImage file, set by its runtime
  const char* base = SDL_GetBasePath();
  if(image && image[0]) SDL_strlcpy(L.exe, image, sizeof(L.exe));
  else SDL_snprintf(L.exe, sizeof(L.exe), "%sopenmohaa-launcher", base ? base : "");
  L.steamShown = tg_steam_available();
  if(!L.steamShown) return;
  L.steamState = tg_steam_state(L.exe);
  if(L.steamState == TG_STEAM_MOVED) steamAdd(true);
}

// ---- Desktop shortcut --------------------------------------------------------------------
//
// An icon on the desktop (Desktop Mode) and an entry in the app menu (Games), both starting this
// AppImage. Named after the app's id, so KDE shows the window with that icon too.
#define SHORTCUT_NAME "io.github.cricastrocoli.openmohaa.desktop"

static void dataHome(char* out, size_t size) {
  const char* x = SDL_getenv("XDG_DATA_HOME");
  if(x && x[0]) SDL_strlcpy(out, x, size);
  else SDL_snprintf(out, size, "%s/.local/share", SDL_getenv("HOME") ? SDL_getenv("HOME") : "");
}

// The desktop folder: XDG_DESKTOP_DIR in ~/.config/user-dirs.dirs, else ~/Desktop.
static void desktopDir(char* out, size_t size) {
  const char* home = SDL_getenv("HOME") ? SDL_getenv("HOME") : "";
  SDL_snprintf(out, size, "%s/Desktop", home);
  char path[1100];
  SDL_snprintf(path, sizeof(path), "%s/.config/user-dirs.dirs", home);
  FILE* f = fopen(path, "r");
  if(!f) return;
  char line[1200];
  while(fgets(line, sizeof(line), f)) {
    char* v = strstr(line, "XDG_DESKTOP_DIR=\"");
    if(v != line) continue;
    v += strlen("XDG_DESKTOP_DIR=\"");
    char* end = strchr(v, '"');
    if(!end) break;
    *end = 0;
    if(strncmp(v, "$HOME", 5) == 0) SDL_snprintf(out, size, "%s%s", home, v + 5);
    else SDL_strlcpy(out, v, size);
    break;
  }
  fclose(f);
}

// The Exec line: the path in quotes, escaped as desktop files want.
static void execLine(char* out, size_t size) {
  size_t n = 0;
  out[n++] = '"';
  for(const char* c = L.exe; *c && n + 4 < size; c++) {
    if(*c == '"' || *c == '`' || *c == '$') { out[n++] = '\\'; out[n++] = '\\'; }
    else if(*c == '\\') { out[n++] = '\\'; out[n++] = '\\'; out[n++] = '\\'; }
    out[n++] = *c;
  }
  out[n++] = '"';
  out[n] = 0;
}

static bool writeText(const char* path, const char* text, mode_t mode) {
  char tmp[1200];
  SDL_snprintf(tmp, sizeof(tmp), "%s.new", path);
  FILE* f = fopen(tmp, "w");
  if(!f) return false;
  bool ok = fputs(text, f) >= 0;
  ok = fclose(f) == 0 && ok;
  if(ok) chmod(tmp, mode);
  if(ok) ok = rename(tmp, path) == 0;
  if(!ok) remove(tmp);
  return ok;
}

static bool shortcutMake(void) {
  char data[1100], dir[1200], icon[1200], entry[3000], ex[2200], path[1300];
  dataHome(data, sizeof(data));
  // The icon, copied out of the AppImage (gone when it isn't running).
  SDL_snprintf(dir, sizeof(dir), "%s/icons/hicolor/256x256/apps", data);
  SDL_CreateDirectory(dir);
  SDL_snprintf(icon, sizeof(icon), "%s/io.github.cricastrocoli.openmohaa.png", dir);
  char art[1100];
  artDir(art, sizeof(art));
  SDL_strlcat(art, "icon.png", sizeof(art));
  if(!SDL_CopyFile(art, icon)) return false;
  execLine(ex, sizeof(ex));
  SDL_snprintf(entry, sizeof(entry),
               "[Desktop Entry]\nType=Application\nName=OpenMoHAA\n"
               "Comment=Medal of Honor: Allied Assault, Spearhead and Breakthrough\n"
               "Exec=%s\nIcon=%s\nCategories=Game;\nTerminal=false\n"
               "StartupWMClass=io.github.cricastrocoli.openmohaa\n",
               ex, icon);
  SDL_snprintf(dir, sizeof(dir), "%s/applications", data);
  SDL_CreateDirectory(dir);
  SDL_snprintf(path, sizeof(path), "%s/" SHORTCUT_NAME, dir);
  if(!writeText(path, entry, 0755)) return false;
  // On the desktop: executable, so KDE trusts it.
  desktopDir(dir, sizeof(dir));
  SDL_CreateDirectory(dir);
  SDL_snprintf(path, sizeof(path), "%s/OpenMoHAA.desktop", dir);
  if(!writeText(path, entry, 0755)) return false;
  L.shortcutState = 1;
  return true;
}

// At start: whether the shortcut exists, and pointing it here again if the AppImage moved.
static void shortcutCheck(void) {
  char data[1100], path[1300], ex[2200];
  dataHome(data, sizeof(data));
  SDL_snprintf(path, sizeof(path), "%s/applications/" SHORTCUT_NAME, data);
  char* text = (char*) SDL_LoadFile(path, NULL);
  L.shortcutState = 0;
  if(!text) return;
  execLine(ex, sizeof(ex));
  char want[2300];
  SDL_snprintf(want, sizeof(want), "Exec=%s\n", ex);
  bool here = strstr(text, want) != NULL;
  SDL_free(text);
  if(here) L.shortcutState = 1;
  else if(SDL_getenv("APPIMAGE")) shortcutMake();
}

static UiRow* noteRow(const char* text, float size, UiColor c);

// ---- Updates -------------------------------------------------------------------------------
//
// As on Android (UpdateCheck.java): at most once a day the launcher asks GitHub for the Deck
// edition's latest release (only GitHub's public release information; nothing about the Deck
// or the player is sent). When it is newer, the home page offers it: its notes, then the new
// AppImage is downloaded next to this one, checked, put in its place (the same path, so Steam's
// shortcut and the desktop's keep working) and started. curl, which SteamOS has, does the
// downloading. MOHAA_UPDATE_API=url: another release (a file:// one, for testing).
#define UPDATE_API "https://api.github.com/repos/cricastrocoli/openmohaa-steamdeck/releases/latest"
#define UPDATE_PAGE "https://github.com/cricastrocoli/openmohaa-steamdeck/releases/tag/"
#define UPDATE_AGENT "OpenMoHAA-SteamDeck"

enum { UP_IDLE, UP_DOWNLOADING, UP_FAILED, UP_READY };
static struct {
  bool on;                  // running as an AppImage, which can update
  char tag[40], url[1024];  // the latest release's tag and AppImage address
  long long size;           // and the AppImage's size in bytes
  char* notes;              // and its notes (Markdown)
  bool available;           // newer than this one
  SDL_AtomicInt fetched;    // the check's thread found a release (into the fields below)
  char ftag[40], furl[1024];
  long long fsize;
  char* fnotes;
  SDL_AtomicInt state;      // UP_*
  char tmp[1100];           // the download, next to the AppImage
  int argc;
  char** argv;
} U;

static void updateCachePath(char* out, size_t size) { SDL_snprintf(out, size, "%s/update.txt", gd_root()); }

// "2.10.0" > "2.9.1": by number, part by part ("v" in front ignored).
static bool versionNewer(const char* tag, const char* current) {
  if(*tag == 'v') tag++;
  if(*current == 'v') current++;
  for(int i = 0; i < 4; i++) {
    long a = strtol(tag, (char**) &tag, 10), b = strtol(current, (char**) &current, 10);
    if(a != b) return a > b;
    if(*tag == '.') tag++;
    if(*current == '.') current++;
  }
  return false;
}

// JSON, just enough for GitHub's release: the value after "key": (from p on).
static const char* jsonValue(const char* p, const char* key) {
  char k[64];
  SDL_snprintf(k, sizeof(k), "\"%s\"", key);
  const char* at = strstr(p, k);
  if(!at) return NULL;
  at += strlen(k);
  while(*at == ' ' || *at == ':' || *at == '\n' || *at == '\r' || *at == '\t') at++;
  return at;
}

static void utf8(char** o, unsigned c) {
  if(c < 0x80) *(*o)++ = (char) c;
  else if(c < 0x800) { *(*o)++ = (char) (0xC0 | c >> 6); *(*o)++ = (char) (0x80 | (c & 0x3F)); }
  else if(c < 0x10000) { *(*o)++ = (char) (0xE0 | c >> 12); *(*o)++ = (char) (0x80 | (c >> 6 & 0x3F)); *(*o)++ = (char) (0x80 | (c & 0x3F)); }
  else { *(*o)++ = (char) (0xF0 | c >> 18); *(*o)++ = (char) (0x80 | (c >> 12 & 0x3F)); *(*o)++ = (char) (0x80 | (c >> 6 & 0x3F)); *(*o)++ = (char) (0x80 | (c & 0x3F)); }
}

// A string value (p at its opening quote), decoded into a new buffer (SDL_free it), or NULL.
static char* jsonString(const char* p) {
  if(!p || *p != '"') return NULL;
  p++;
  char* out = SDL_malloc(strlen(p) + 1);
  char* o = out;
  while(*p && *p != '"') {
    if(*p != '\\') { *o++ = *p++; continue; }
    p++;
    switch(*p) {
      case 'n': *o++ = '\n'; break;
      case 't': *o++ = '\t'; break;
      case 'r': break;
      case 'b': case 'f': break;
      case 'u': {
        unsigned c = (unsigned) strtoul((char[5]) {p[1], p[2], p[3], p[4], 0}, NULL, 16);
        p += 4;
        if(c >= 0xD800 && c < 0xDC00 && p[1] == '\\' && p[2] == 'u') {
          unsigned lo = (unsigned) strtoul((char[5]) {p[3], p[4], p[5], p[6], 0}, NULL, 16);
          c = 0x10000 + ((c - 0xD800) << 10) + (lo - 0xDC00);
          p += 6;
        }
        utf8(&o, c);
        break;
      }
      case 0: p--; break;
      default: *o++ = *p; break;  // \" \\ \/
    }
    p++;
  }
  *o = 0;
  return out;
}

// curl, outside the AppImage's libraries. out: its output (SDL_free it), else NULL.
static bool runCurl(const char** args, char** out) {
  SDL_Environment* env = SDL_CreateEnvironment(true);
  SDL_UnsetEnvironmentVariable(env, "LD_LIBRARY_PATH");
  SDL_UnsetEnvironmentVariable(env, "LD_PRELOAD");
  SDL_PropertiesID p = SDL_CreateProperties();
  SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void*) args);
  SDL_SetPointerProperty(p, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, env);
  SDL_SetNumberProperty(p, SDL_PROP_PROCESS_CREATE_STDIN_NUMBER, SDL_PROCESS_STDIO_NULL);
  SDL_SetNumberProperty(p, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, out ? SDL_PROCESS_STDIO_APP : SDL_PROCESS_STDIO_NULL);
  SDL_SetNumberProperty(p, SDL_PROP_PROCESS_CREATE_STDERR_NUMBER, SDL_PROCESS_STDIO_NULL);
  SDL_Process* proc = SDL_CreateProcessWithProperties(p);
  SDL_DestroyProperties(p);
  SDL_DestroyEnvironment(env);
  if(out) *out = NULL;
  if(!proc) return false;
  int code = -1;
  if(out) {
    *out = SDL_ReadProcess(proc, NULL, &code);
  } else {
    SDL_WaitProcess(proc, true, &code);
  }
  SDL_DestroyProcess(proc);
  if(code != 0 && out) { SDL_free(*out); *out = NULL; }
  return code == 0;
}

static void updateSet(const char* tag, const char* url, long long size, const char* notes) {
  SDL_strlcpy(U.tag, tag, sizeof(U.tag));
  SDL_strlcpy(U.url, url, sizeof(U.url));
  U.size = size;
  SDL_free(U.notes);
  U.notes = SDL_strdup(notes ? notes : "");
  U.available = U.on && U.url[0] && versionNewer(U.tag, MOHAA_VERSION);
}

// The last check's result, saved: "checked <time>", tag, url, size, then the notes after "---".
static long long updateLoad(void) {
  char path[1200];
  updateCachePath(path, sizeof(path));
  char* text = (char*) SDL_LoadFile(path, NULL);
  if(!text) return 0;
  long long checked = 0, size = 0;
  char tag[40] = "", url[1024] = "";
  char* notes = strstr(text, "\n---\n");
  if(notes) { *notes = 0; notes += 5; }
  for(char* line = text; line && *line;) {
    char* next = strchr(line, '\n');
    if(next) *next++ = 0;
    if(strncmp(line, "checked ", 8) == 0) checked = SDL_strtoll(line + 8, NULL, 10);
    else if(strncmp(line, "tag ", 4) == 0) SDL_strlcpy(tag, line + 4, sizeof(tag));
    else if(strncmp(line, "url ", 4) == 0) SDL_strlcpy(url, line + 4, sizeof(url));
    else if(strncmp(line, "size ", 5) == 0) size = SDL_strtoll(line + 5, NULL, 10);
    line = next;
  }
  if(tag[0]) updateSet(tag, url, size, notes);
  SDL_free(text);
  return checked;
}

static int SDLCALL updateCheckThread(void* data) {
  const char* api = (const char*) data;
  const char* args[] = {"curl", "-fsSL", "--max-time", "15", "-A", UPDATE_AGENT, "-H", "Accept: application/vnd.github+json", api, NULL};
  char* json = NULL;
  if(!runCurl(args, &json) || !json) return 0;
  char* tag = jsonString(jsonValue(json, "tag_name"));
  char* notes = jsonString(jsonValue(json, "body"));
  // The AppImage among the assets, and its size (given before its address).
  char* url = NULL;
  long long size = 0;
  for(const char* p = json; (p = jsonValue(p, "browser_download_url"));) {
    char* u = jsonString(p);
    size_t n = u ? strlen(u) : 0;
    if(n > 9 && strcmp(u + n - 9, ".AppImage") == 0) {
      for(const char* s = json; (s = strstr(s, "\"size\"")) && s < p; s++) size = SDL_strtoll(jsonValue(s, "size"), NULL, 10);
      url = u;
      break;
    }
    SDL_free(u);
  }
  if(tag) {
    char path[1200];
    updateCachePath(path, sizeof(path));
    FILE* f = fopen(path, "w");
    if(f) {
      fprintf(f, "checked %lld\ntag %s\nurl %s\nsize %lld\n---\n%s", (long long) time(NULL), tag, url ? url : "", size,
              notes ? notes : "");
      fclose(f);
    }
    SDL_strlcpy(U.ftag, tag, sizeof(U.ftag));
    SDL_strlcpy(U.furl, url ? url : "", sizeof(U.furl));
    U.fsize = size;
    U.fnotes = notes;
    notes = NULL;
    SDL_SetAtomicInt(&U.fetched, 1);
  }
  SDL_free(tag);
  SDL_free(url);
  SDL_free(notes);
  SDL_free(json);
  return 0;
}

static void updatePoll(void);

static void updateStart(int argc, char** argv) {
  U.argc = argc;
  U.argv = argv;
  const char* api = SDL_getenv("MOHAA_UPDATE_API");
  U.on = (SDL_getenv("APPIMAGE") && !testRun) || api;
  if(!U.on) return;
  long long checked = updateLoad();
  if(!api && time(NULL) - checked < 24 * 60 * 60 && checked <= time(NULL)) return;
  if(testRun) { updateCheckThread((void*) api); updatePoll(); return; }  // a picture: right away
  SDL_Thread* t = SDL_CreateThread(updateCheckThread, "update check", (void*) (api ? api : UPDATE_API));
  if(t) SDL_DetachThread(t);
}

static void showUpdatePage(void);

// Once a frame: a check that has just finished.
static void updatePoll(void) {
  if(SDL_GetAtomicInt(&U.fetched) != 1) return;
  SDL_SetAtomicInt(&U.fetched, 2);
  updateSet(U.ftag, U.furl, U.fsize, U.fnotes);
  SDL_free(U.fnotes);
  U.fnotes = NULL;
  if(U.available && SDL_getenv("MOHAA_UPDATE_START")) showUpdatePage();
}

// Whether the file is an AppImage (ELF, with "AI" and type 2 in its header) of the right size.
static bool looksLikeAppImage(const char* path, long long size) {
  struct stat st;
  if(stat(path, &st) != 0 || (size > 0 && st.st_size != size) || st.st_size < 1024 * 1024) return false;
  unsigned char h[11] = {0};
  FILE* f = fopen(path, "rb");
  if(!f) return false;
  size_t n = fread(h, 1, sizeof(h), f);
  fclose(f);
  return n == sizeof(h) && memcmp(h, "\x7f" "ELF", 4) == 0 && h[8] == 'A' && h[9] == 'I' && h[10] == 2;
}

static int SDLCALL updateDownloadThread(void* data) {
  (void) data;
  remove(U.tmp);
  const char* args[] = {"curl", "-fsSL", "--max-time", "1200", "-A", UPDATE_AGENT, "-o", U.tmp, U.url, NULL};
  bool ok = runCurl(args, NULL) && looksLikeAppImage(U.tmp, U.size);
  if(ok) ok = chmod(U.tmp, 0755) == 0 && rename(U.tmp, L.exe) == 0;
  if(!ok) remove(U.tmp);
  SDL_SetAtomicInt(&U.state, ok ? UP_READY : UP_FAILED);
  return 0;
}

static void updateDownload(void) {
  if(SDL_GetAtomicInt(&U.state) == UP_DOWNLOADING) return;
  SDL_snprintf(U.tmp, sizeof(U.tmp), "%s.update", L.exe);
  char dir[1100];
  SDL_strlcpy(dir, L.exe, sizeof(dir));
  char* slash = strrchr(dir, '/');
  if(slash) *slash = 0;
  SDL_Thread* t = NULL;
  if(access(dir, W_OK) == 0) {
    SDL_SetAtomicInt(&U.state, UP_DOWNLOADING);
    t = SDL_CreateThread(updateDownloadThread, "update download", NULL);
  }
  if(t) {
    SDL_DetachThread(t);
  } else {
    // Can't replace it here: its page, to download by hand.
    SDL_SetAtomicInt(&U.state, UP_FAILED);
  }
}

// The download's progress, 0-100 (from the file's size so far).
static int updatePercent(void) {
  struct stat st;
  if(U.size <= 0 || stat(U.tmp, &st) != 0) return 0;
  return (int) SDL_min(100, st.st_size * 100 / U.size);
}

// The notes in the launcher's language (English, then Portuguese after "**Português:**"): the
// bullets only, as plain text (no ** marks, links as their words).
static char upLines[24][1200];

static void updateNotesRows(void) {
  if(!U.notes || !U.notes[0]) return;
  int count = 0;
  char* body = SDL_strdup(U.notes);
  char* pt = strstr(body, "**Português:**");
  char* text = body;
  if(pt) {
    if(on("language")) text = pt + strlen("**Português:**");
    else *pt = 0;
  }
  for(char* line = text; line && *line;) {
    char* next = strchr(line, '\n');
    if(next) *next++ = 0;
    while(*line == ' ' || *line == '\r') line++;
    if((line[0] == '-' || line[0] == '*') && line[1] == ' ' && count < 24) {
      char* clean = upLines[count++];
      size_t n = 0;
      clean[n++] = '\xe2'; clean[n++] = '\x80'; clean[n++] = '\xa2'; clean[n++] = ' ';  // •
      for(const char* c = line + 2; *c && n + 2 < sizeof(upLines[0]); c++) {
        if(*c == '*' || *c == '`' || *c == '\r') continue;
        if(*c == '[') continue;
        if(*c == ']' && c[1] == '(') {  // [words](address): the words
          const char* end = strchr(c, ')');
          if(end) { c = end; continue; }
        }
        clean[n++] = *c;
      }
      clean[n] = 0;
      noteRow(clean, 15, UI_INK);
    }
    line = next;
  }
  SDL_free(body);
}

// ---- File dialogs --------------------------------------------------------------------------

static void SDLCALL onPicked(void* user, const char* const* files, int filter) {
  (void) filter;
  SDL_LockMutex(L.lock);
  L.pickedCount = 0;
  for(int i = 0; files && files[i] && i < 16; i++) SDL_strlcpy(L.picked[L.pickedCount++], files[i], sizeof(L.picked[0]));
  L.pickedFor = (int) (intptr_t) user;
  L.pickedReady = L.pickedCount > 0;
  L.dialogOpen = false;
  SDL_UnlockMutex(L.lock);
}

static bool dialogsWork(void) {
  if(L.gameMode) {
    note(false, S(S_files_no_dialog));
    return false;
  }
  return !L.dialogOpen;
}

static void pickFiles(int forRow) {
  if(!dialogsWork()) return;
  static const SDL_DialogFileFilter gog[] = {{"GOG installer (setup_….exe)", "exe"}};
  static const SDL_DialogFileFilter mods[] = {{"Mods (.pk3, .zip)", "pk3;zip"}};
  static const SDL_DialogFileFilter saves[] = {{"Saves (.zip, .sav, .ssv, .tga)", "zip;sav;ssv;tga"}};
  const char* home = SDL_getenv("HOME");
  char start[1100];
  SDL_snprintf(start, sizeof(start), "%s/Downloads", home ? home : "");
  L.dialogOpen = true;
  void* u = (void*) (intptr_t) forRow;
  if(forRow == R_INSTALL_PICK) SDL_ShowOpenFileDialog(onPicked, u, L.window, gog, 1, start, false);
  else if(forRow == R_MODS_IMPORT) SDL_ShowOpenFileDialog(onPicked, u, L.window, mods, 1, start, true);
  else if(forRow == R_SAVES_IMPORT) SDL_ShowOpenFileDialog(onPicked, u, L.window, saves, 1, start, true);
  else if(forRow == R_COPY_PICK) SDL_ShowOpenFolderDialog(onPicked, u, L.window, NULL, false);
  else L.dialogOpen = false;
}

// ---- Jobs and imports ----------------------------------------------------------------------

static const char* innoextract(void) {
  static char path[1100];
  const char* base = SDL_GetBasePath();
  SDL_snprintf(path, sizeof(path), "%sinnoextract", base ? base : "");
  return path;
}

static void startInstall(const char* setup) {
  if(gd_job().running) return;
  if(gd_start_gog(setup, innoextract())) L.jobWasRunning = true;
}

static void startCopy(const char* folder) {
  if(gd_job().running) return;
  if(gd_start_copy(folder)) L.jobWasRunning = true;
}

static void showPage(Page p);

static void jobFinished(void) {
  GdJob j = gd_job();
  gd_job_take();
  refreshInstalled();
  char msg[700];
  if(j.good) {
    note(true, S(S_files_done));
    loadBackground();
    L.usedText[0] = 0;
  } else if(j.error == GD_ERR_NOFILES) {
    note(false, S(S_gog_not_game));
  } else if(j.error == GD_ERR_MISSING) {
    note(false, S(S_files_gog_missing));
  } else if(j.error == GD_ERR_NOSPACE) {
    SDL_snprintf(msg, sizeof(msg), S(S_files_nospace), j.message);
    note(false, msg);
  } else {
    SDL_snprintf(msg, sizeof(msg), S(S_files_error), j.message);
    note(false, msg);
  }
}

static void importSaves(char paths[][1024], int count) {
  const char* list[16];
  for(int i = 0; i < count; i++) list[i] = paths[i];
  int r[2 + GD_GAMES];
  char why[300], msg[700];
  if(!gd_import_saves(list, count, get("game", 0), r, why, sizeof(why))) {
    if(why[0]) { SDL_snprintf(msg, sizeof(msg), S(S_saves_error), why); note(false, msg); }
    else note(false, S(S_saves_none));
    return;
  }
  if(r[0] == 0) { note(true, S(S_saves_already)); return; }
  char per[200] = "";
  for(int g = 0; g < GD_GAMES; g++) {
    if(!r[2 + g]) continue;
    char one[80];
    SDL_snprintf(one, sizeof(one), "%s%s %d", per[0] ? ", " : "", gameName(g), r[2 + g]);
    SDL_strlcat(per, one, sizeof(per));
  }
  if(r[1]) SDL_snprintf(msg, sizeof(msg), S(S_saves_imported_some), r[0], per, r[1]);
  else SDL_snprintf(msg, sizeof(msg), S(S_saves_imported), r[0], per);
  note(true, msg);
}

static void exportSaves(void) {
  if(!gd_has_saves()) { note(false, S(S_saves_export_none)); return; }
  const char* home = SDL_getenv("HOME");
  char dir[1100], path[1300], why[300], msg[1600];
  SDL_snprintf(dir, sizeof(dir), "%s/Downloads", home ? home : "");
  mkdir(dir, 0755);
  time_t t = time(NULL);
  struct tm tm;
  localtime_r(&t, &tm);
  SDL_snprintf(path, sizeof(path), "%s/OpenMoHAA-saves-%04d-%02d-%02d-%02d%02d.zip", dir, tm.tm_year + 1900, tm.tm_mon + 1,
               tm.tm_mday, tm.tm_hour, tm.tm_min);
  int n = gd_export_saves(path, why, sizeof(why));
  if(n < 0) { SDL_snprintf(msg, sizeof(msg), S(S_saves_export_error), why); note(false, msg); return; }
  SDL_snprintf(msg, sizeof(msg), S(S_saves_exported_to), n, path);
  note(true, msg);
}

static void importMods(char paths[][1024], int count) {
  const char* list[16];
  for(int i = 0; i < count; i++) list[i] = paths[i];
  char why[300], msg[700];
  int n = gd_import_mods(list, count, L.modsGame, why, sizeof(why));
  if(n < 0) {
    if(why[0]) { SDL_snprintf(msg, sizeof(msg), S(S_mods_error), why); note(false, msg); }
    else note(false, S(S_mods_none_imported));
  } else {
    SDL_snprintf(msg, sizeof(msg), S(S_mods_imported), n);
    note(true, msg);
  }
}

static void handlePicked(void) {
  SDL_LockMutex(L.lock);
  if(!L.pickedReady) { SDL_UnlockMutex(L.lock); return; }
  L.pickedReady = false;
  static char paths[16][1024];
  int n = L.pickedCount, forRow = L.pickedFor;
  for(int i = 0; i < n; i++) SDL_strlcpy(paths[i], L.picked[i], sizeof(paths[i]));
  SDL_UnlockMutex(L.lock);
  if(forRow == R_INSTALL_PICK) startInstall(paths[0]);
  else if(forRow == R_COPY_PICK) startCopy(paths[0]);
  else if(forRow == R_SAVES_IMPORT) importSaves(paths, n);
  else if(forRow == R_MODS_IMPORT) importMods(paths, n);
}

// ---- Playing -------------------------------------------------------------------------------

static void arg(const char** a, int* n, const char* name, const char* value) {
  static char store[96][700];  // rp_map is the longest
  static int used;
  if(*n == 0) used = 0;
  a[(*n)++] = "+set";
  a[(*n)++] = name;
  SDL_strlcpy(store[used], value, sizeof(store[0]));
  a[(*n)++] = store[used++];
}

// The screen the launcher is on (the first one before its window opens): its size in real
// pixels and its refresh rate. On a scaled desktop SDL gives the scaled size (1423x800 for
// 1920x1080 at 135%) and the pixel density that undoes it.
static void readScreen(void) {
  SDL_DisplayID d = L.window ? SDL_GetDisplayForWindow(L.window) : 0;
  if(!d) d = SDL_GetPrimaryDisplay();
  const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(d);
  float density = mode && mode->pixel_density > 0 ? mode->pixel_density : 1.0f;
  L.screenW = mode && mode->w > 0 ? (int) SDL_roundf(mode->w * density) : 1280;
  L.screenH = mode && mode->h > 0 ? (int) SDL_roundf(mode->h * density) : 800;
  L.refresh = mode && mode->refresh_rate > 0 ? mode->refresh_rate : 60;
  L.scale = density;
  if(SDL_getenv("MOHAA_SCREEN")) sscanf(SDL_getenv("MOHAA_SCREEN"), "%dx%d", &L.screenW, &L.screenH);
  // The Deck's panel is a portrait one turned sideways: the game always runs in landscape.
  if(L.screenH > L.screenW) { int t = L.screenW; L.screenW = L.screenH; L.screenH = t; }
}

// Desktop Mode with the screen scaled (and the launcher on Wayland, which tells the scale).
static bool scaledDesktop(void) {
  return !L.gameMode && L.scale > 1.01f;
}

static int frameRate(void) {
  int f = kFrameRates[clampi(get("fps", FPS_AUTO), (int) SDL_arraysize(kFrameRates))];
  return f < 0 ? (int) SDL_roundf(L.refresh) : f;
}

static void renderSize(int* w, int* h) {
  int res = kResolutions[clampi(get("resolution", 0), (int) SDL_arraysize(kResolutions))];
  *w = L.screenW;
  *h = L.screenH;
  if(res && res < L.screenH) {
    *w = (int) SDL_roundf(res * (float) L.screenW / L.screenH / 2) * 2;
    *h = res;
  }
  if(get("aspect", 0) == 2 && *w * 3 > *h * 4) *w = (*h * 4 / 3) & ~1;
}

// The opening screen, as on Android (CreditsActivity.java): credits for the port and the free
// software it is built on, and the trademark notice, between Play and the game. Any button, key,
// click or tap continues (on its release, and only one pressed here: the press that started Play
// doesn't count); it also moves on by itself. False: the launcher was closed meanwhile.
static void creditsLine(float cx, float* y, float maxW, float size, bool bold, UiColor c, const char* text) {
  // Each line centred; one too long for the width wraps.
  const char* p = text;
  while(*p) {
    const char* nl = strchr(p, '\n');
    size_t n = nl ? (size_t) (nl - p) : strlen(p);
    char line[600];
    SDL_snprintf(line, sizeof(line), "%.*s", (int) SDL_min(n, sizeof(line) - 1), p);
    // Word by word into lines no wider than maxW, each centred.
    char* word = line;
    char row[600] = "";
    while(word && *word) {
      char* space = strchr(word, ' ');
      if(space) *space = 0;
      char tryRow[600];
      SDL_snprintf(tryRow, sizeof(tryRow), "%s%s%s", row, row[0] ? " " : "", word);
      if(row[0] && ui_text_width(size, bold, tryRow) > maxW) {
        float w = ui_text_width(size, bold, row);
        ui_text(cx - w / 2, *y, size, bold, c, row);
        *y += ui_line(size) * 1.15f;
        SDL_strlcpy(row, word, sizeof(row));
      } else {
        SDL_strlcpy(row, tryRow, sizeof(row));
      }
      word = space ? space + 1 : NULL;
    }
    if(row[0]) {
      float w = ui_text_width(size, bold, row);
      ui_text(cx - w / 2, *y, size, bold, c, row);
      *y += ui_line(size) * 1.15f;
    }
    p += n;
    if(*p == '\n') p++;
  }
}

static float creditsBlock(float W2, float H2, float y0, bool draw, float alpha) {
  float maxW = SDL_min(W2 - dp(96), dp(760)), cx = W2 / 2, y = y0;
  UiColor title = {232, 226, 205, (Uint8) (255 * alpha)}, body = {214, 208, 188, (Uint8) (255 * alpha)};
  UiColor head = {176, 150, 92, (Uint8) (255 * alpha)}, list = {170, 166, 150, (Uint8) (255 * alpha)};
  UiColor note = {128, 125, 114, (Uint8) (255 * alpha)};
  (void) H2;
  if(!draw) {
    // Measured off screen: the same calls with no colour.
    title.a = body.a = head.a = list.a = note.a = 0;
  }
  creditsLine(cx, &y, maxW, 30, true, title, S(S_credits_title));
  y += dp(14);
  creditsLine(cx, &y, maxW, 16, false, body, S(S_credits_port));
  y += dp(10);
  y += dp(4);
  creditsLine(cx, &y, maxW, 14, true, head, S(S_credits_built_on_title));
  y += dp(6);
  creditsLine(cx, &y, maxW, 13, false, list, S(S_credits_built_on));
  y += dp(12);
  creditsLine(cx, &y, maxW, 14, true, head, S(S_credits_support_title));
  y += dp(6);
  SDL_FRect logo = {cx - dp(92) * 720 / 361 / 2, y, dp(92) * 720 / 361, dp(92)};  // cricas.png's shape
  if(draw) ui_picture(ui_image(UI_IMG_CRICAS), logo, alpha);
  y += logo.h + dp(2);
  creditsLine(cx, &y, maxW, 16, true, title, S(S_credits_support));
  y += dp(12);
  creditsLine(cx, &y, maxW, 12, false, note, S(S_credits_notice));
  y += dp(14);
  return y - y0;
}

static bool showCredits(void) {
  Uint64 start = SDL_GetTicks();
  bool pressed = false, running = true;
  int fitW = 0, fitH = 0;
  float fit = 1;
  while(running) {
    SDL_Event e;
    while(SDL_PollEvent(&e)) {
      switch(e.type) {
        case SDL_EVENT_QUIT: return false;
        case SDL_EVENT_GAMEPAD_ADDED: openPad(e.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_KEY_DOWN: case SDL_EVENT_MOUSE_BUTTON_DOWN:
          pressed = true;
          break;
        case SDL_EVENT_GAMEPAD_BUTTON_UP: case SDL_EVENT_KEY_UP: case SDL_EVENT_MOUSE_BUTTON_UP:
          if(pressed) running = false;
          break;
      }
    }
    Uint64 t = SDL_GetTicks() - start;
    if(t >= 15000) running = false;
    int ow, oh;
    SDL_GetCurrentRenderOutputSize(L.renderer, &ow, &oh);
    ui_frame((float) ow, (float) oh);
    SDL_SetRenderDrawColor(L.renderer, 12, 13, 11, 255);
    SDL_RenderClear(L.renderer);
    float fade = SDL_min(1.0f, t / 500.0f);
    // All of it on the screen: smaller where it would be taller. Worked out once for each size.
    float full = ui_dp, textH;
    bool sized = ow == fitW && oh == fitH;
    if(!sized) fit = 1;
    for(int i = 0;; i++) {
      ui_dp = full * fit;
      textH = creditsBlock((float) ow, (float) oh, 0, false, 0) + ui_line(13);
      if(sized || i == 8 || textH <= oh - dp(24)) break;
      fit *= 0.94f;
    }
    fitW = ow;
    fitH = oh;
    float y = SDL_max(dp(12), (oh - textH) / 2);
    y += creditsBlock((float) ow, (float) oh, y, true, fade);
    // "Press any button", pulsing.
    float pulse = 0.35f + 0.65f * (0.5f + 0.5f * SDL_cosf(t / 900.0f * SDL_PI_F));
    const char* cont = S(S_credits_continue);
    float cw = ui_text_width(13, true, cont);
    ui_text((ow - cw) / 2, y, 13, true, (UiColor) {232, 226, 205, (Uint8) (255 * fade * pulse)}, cont);
    SDL_RenderPresent(L.renderer);
    if(testRun && t > 600) {
      SDL_FlushRenderer(L.renderer);
      return true;
    }
  }
  // Black, then the game.
  SDL_SetRenderDrawColor(L.renderer, 0, 0, 0, 255);
  SDL_RenderClear(L.renderer);
  SDL_RenderPresent(L.renderer);
  return true;
}

static void play(void) {
  if(!anyInstalled()) { showPage(P_FILES); return; }
  saveSettings();
  if(!showCredits()) {
    SDL_Event q = {.type = SDL_EVENT_QUIT};
    SDL_PushEvent(&q);
    return;
  }
  recordRunGamma();
  char engine[1200], fmt[64];
  const char* env = SDL_getenv("OPENMOHAA_ENGINE");
  const char* base = SDL_GetBasePath();
  if(env && env[0]) SDL_strlcpy(engine, env, sizeof(engine));
  else SDL_snprintf(engine, sizeof(engine), "%s../lib/openmohaa/openmohaa", base ? base : "");
  const char* a[160];
  int n = 0;
  a[n++] = engine;
  arg(a, &n, "fs_basepath", gd_game_dir());
  arg(a, &n, "fs_homepath", gd_home_dir());
  bool full = L.gameMode || on("fullscreen");
  int w, h;
  readScreen();  // the screen the launcher is on now
  renderSize(&w, &h);
  arg(a, &n, "r_fullscreen", full ? "1" : "0");
  if(full && w == L.screenW && h == L.screenH && !scaledDesktop()) {
    arg(a, &n, "r_mode", "-2");  // the screen's own size
  } else {
    if(!full && w == L.screenW && h == L.screenH) { w = L.screenW * 3 / 4 & ~1; h = L.screenH * 3 / 4 & ~1; }
    arg(a, &n, "r_mode", "-1");
    SDL_snprintf(fmt, sizeof(fmt), "%d", w);
    arg(a, &n, "r_customwidth", fmt);
    SDL_snprintf(fmt, sizeof(fmt), "%d", h);
    arg(a, &n, "r_customheight", fmt);
  }
  int g = get("graphics", 4);
  if(g > 0 && g <= (int) SDL_arraysize(kGraphics))
    for(size_t i = 0; i < SDL_arraysize(kGraphicsCvars); i++) arg(a, &n, kGraphicsCvars[i], kGraphics[g - 1][i]);
  arg(a, &n, "rp_loddistance", kDetailDistances[clampi(get("detail", 0), 3)]);
  arg(a, &n, "rp_menu43", get("aspect", 0) == 1 ? "1" : "0");
  SDL_snprintf(fmt, sizeof(fmt), "%.2f", kHudSizes[clampi(get("hud", 1), 3)] / 100.0f);
  arg(a, &n, "rp_hudscale", fmt);
  SDL_snprintf(fmt, sizeof(fmt), "%d", frameRate());
  arg(a, &n, "com_maxfps", fmt);
  SDL_snprintf(fmt, sizeof(fmt), "%d", get("game", 0));
  arg(a, &n, "com_target_game", fmt);
  // Brightness: the engine's software gamma (no hardware gamma ramps under gamescope or
  // Wayland), which also brightens the lighting (engine tr_bsp.c).
  arg(a, &n, "r_ignorehwgamma", "1");
  SDL_snprintf(fmt, sizeof(fmt), "%.2f", gamma());
  arg(a, &n, "r_gamma", fmt);
  SDL_snprintf(fmt, sizeof(fmt), "%.2f", kAimSpeeds[clampi(get("aim", 5), (int) SDL_arraysize(kAimSpeeds))] / 100.0f);
  arg(a, &n, "rp_aim_scale", fmt);
  arg(a, &n, "rp_aim_invert", on("invert") ? "1" : "0");
  // The mouse: the game's own sensitivity (5 at 100%).
  SDL_snprintf(fmt, sizeof(fmt), "%.2f", 5.0f * kMouseSpeeds[clampi(get("mouse", MOUSE_DEFAULT), (int) SDL_arraysize(kMouseSpeeds))] / 100.0f);
  arg(a, &n, "sensitivity", fmt);
  arg(a, &n, "g_garandreload", on("garand") ? "1" : "0");
  arg(a, &n, "rp_aimassist", on("aimassist") ? "1" : "0");
  arg(a, &n, "rp_lean_toggle", on("lean_toggle") ? "1" : "0");
  arg(a, &n, "g_splean", on("campaign_lean") ? "1" : "0");
  SDL_snprintf(fmt, sizeof(fmt), "%d", clampi(get("rumble", 1), 3));
  arg(a, &n, "rp_rumble", fmt);
  SDL_snprintf(fmt, sizeof(fmt), "%.2f", kGyro[clampi(get("gyro", 2), (int) SDL_arraysize(kGyro))]);
  arg(a, &n, "rp_gyro", fmt);
  int when = clampi(get("gyro_when", 0), 2 + NGYROHOLD);
  arg(a, &n, "rp_gyro_touch", when == 1 ? "1" : "0");
  arg(a, &n, "rp_gyrohold", when >= 2 ? kButtons[kGyroHold[when - 2]] : "NONE");
  SDL_snprintf(fmt, sizeof(fmt), "%.1f", 0.6f * kTrackpad[clampi(get("trackpad_speed", TRACKPAD_DEFAULT), (int) SDL_arraysize(kTrackpad))]);
  arg(a, &n, "rp_trackpad", fmt);
  arg(a, &n, "rp_trackball", on("trackball") ? "1" : "0");
  arg(a, &n, "rp_lang", on("language") ? "pt" : "en");
  // The controller is ours (android_input.cpp), not the engine's own joystick code.
  arg(a, &n, "in_joystick", "0");
  char map[600] = "";
  for(int i = 0; i < NACTIONS; i++) {
    char one[48];
    SDL_snprintf(one, sizeof(one), "%s%s=%s", i ? "," : "", kActions[i], kButtons[buttonOf(i)]);
    SDL_strlcat(map, one, sizeof(map));
  }
  arg(a, &n, "rp_map", map);
  a[n] = NULL;

  // The game's output goes to a log next to the files.
  char logPath[1200];
  SDL_snprintf(logPath, sizeof(logPath), "%s/openmohaa.log", gd_root());
  pid_t pid = fork();
  if(pid == 0) {
    int fd = open(logPath, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if(fd >= 0) { dup2(fd, 1); dup2(fd, 2); close(fd); }
    // Started from Steam, Steam Input tells SDL to ignore the Deck's own controls (only its
    // virtual gamepad shows, without gyro or trackpads): the game reads the Deck itself
    // (android_input.cpp picks it over the virtual one).
    unsetenv("SDL_GAMECONTROLLER_IGNORE_DEVICES");
    unsetenv("SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT");
    char changed[1200];
    gameSettingsPath(changed, sizeof(changed));
    setenv("RP_SETTINGS_FILE", changed, 1);
    // On a scaled desktop the game draws at the screen's real pixels (engine sdl_glimp.c,
    // RP_SCALE) and on Wayland itself: through XWayland it would be drawn at the scaled size
    // and stretched, and the mouse would move less.
    if(scaledDesktop()) {
      char sc[16];
      SDL_snprintf(sc, sizeof(sc), "%.3f", L.scale);
      setenv("RP_SCALE", sc, 1);
      setenv("SDL_VIDEODRIVER", "wayland,x11", 1);
    }
    execv(engine, (char* const*) a);
    fprintf(stderr, "exec %s: %s\n", engine, strerror(errno));
    _exit(127);
  }
  if(pid < 0) {
    char msg[600];
    SDL_snprintf(msg, sizeof(msg), S(S_launch_failed), strerror(errno));
    note(false, msg);
    return;
  }
  // While the game runs the launcher hides (Game Mode then shows the game's window) and only
  // waits; it comes back when the game closes, as the Android launcher does.
  SDL_HideWindow(L.window);
  int status = 0;
  for(;;) {
    pid_t r = waitpid(pid, &status, WNOHANG);
    if(r == pid || (r < 0 && errno != EINTR)) break;
    SDL_Event e;
    while(SDL_PollEvent(&e)) {
      if(e.type == SDL_EVENT_GAMEPAD_ADDED) { /* opened below, after the game */ }
    }
    SDL_Delay(100);
  }
  mergeGameSettings();
  SDL_ShowWindow(L.window);
  SDL_RaiseWindow(L.window);
  // Buttons held when the game closed shouldn't act here.
  SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
  L.heldDir = -1;
  if(!WIFEXITED(status) || (WEXITSTATUS(status) != 0)) {
    char msg[1400];
    SDL_snprintf(msg, sizeof(msg), S(S_game_closed_error), logPath);
    note(false, msg);
  }
  loadBackground();
}

// ---- Pages ---------------------------------------------------------------------------------

static const char* onOff(bool b) { return S(b ? S_on : S_off); }

static UiRow* option(int id, int label, int desc, const char* value) {
  UiRow* r = ui_list_add(&L.list, UI_ROW_OPTION, id, S(label), desc >= 0 ? S(desc) : NULL);
  SDL_strlcpy(r->value, value, sizeof(r->value));
  r->keepDesc = true;
  return r;
}

static void section(int title) { ui_list_add(&L.list, UI_ROW_SECTION, 0, S(title), NULL); }

static UiRow* noteRow(const char* text, float size, UiColor c) {
  UiRow* r = ui_list_add(&L.list, UI_ROW_NOTE, 0, text, NULL);
  r->noteSize = size;
  r->noteColor = c;
  return r;
}

static UiRow* action(int id, const char* label, const char* desc) {
  UiRow* r = ui_list_add(&L.list, UI_ROW_ACTION, id, label, desc);
  r->keepDesc = true;
  return r;
}

static UiRow* item(int id, const char* label, const char* value) {
  UiRow* r = ui_list_add(&L.list, UI_ROW_ITEM, id, label, NULL);
  SDL_strlcpy(r->value, value, sizeof(r->value));
  return r;
}

static char textBuf[48][400];
static int textUsed;
static char* tmpText(void) { return textBuf[textUsed++ % 48]; }

static const char* resolutionLabel(void) {
  int w, h;
  renderSize(&w, &h);
  char* t = tmpText();
  bool native = kResolutions[clampi(get("resolution", 0), (int) SDL_arraysize(kResolutions))] == 0;
  SDL_snprintf(t, 400, native ? S(S_res_native) : S(S_res_size), w, h);
  return t;
}

static const char* fpsLabel(void) {
  int f = kFrameRates[clampi(get("fps", FPS_AUTO), (int) SDL_arraysize(kFrameRates))];
  char* t = tmpText();
  if(f < 0) SDL_snprintf(t, 400, S(S_fps_auto), frameRate());
  else if(f == 0) SDL_strlcpy(t, S(S_fps_unlimited), 400);
  else SDL_snprintf(t, 400, S(S_fps_value), f);
  return t;
}

static const char* percent(int v) {
  char* t = tmpText();
  SDL_snprintf(t, 400, "%d%%", v);
  return t;
}

static void buildSettings(void) {
  if(L.steamShown) {
    section(S_section_steam);
    if(L.steamState == TG_STEAM_MOVED) action(R_STEAM, S(S_steam_moved), S(S_steam_moved_desc));
    else action(R_STEAM, S(L.steamState == TG_STEAM_OK ? S_steam_added : S_steam_add), S(S_steam_add_desc));
  }
  section(S_section_general);
  if(SDL_getenv("APPIMAGE"))
    action(R_SHORTCUT, S(L.shortcutState ? S_shortcut_made : S_shortcut_make), S(S_shortcut_desc));
  option(R_GAME, S_game, S_setting_game_desc, gameName(get("game", 0)));
  option(R_LANGUAGE, S_setting_language, S_setting_language_desc, S(on("language") ? S_language_pt : S_language_en));
  section(S_section_video);
  if(!L.gameMode) option(R_FULLSCREEN, S_setting_fullscreen, S_setting_fullscreen_desc, onOff(on("fullscreen")));
  option(R_RESOLUTION, S_setting_resolution, S_setting_resolution_desc, resolutionLabel());
  static const int aspects[3] = {S_aspect_wide, S_aspect_menus43, S_aspect_43};
  option(R_ASPECT, S_setting_aspect, S_setting_aspect_desc, S(aspects[clampi(get("aspect", 0), 3)]));
  static const int graphics[5] = {S_graphics_custom, S_graphics_low, S_graphics_medium, S_graphics_high, S_graphics_ultra};
  option(R_GRAPHICS, S_setting_graphics, S_setting_graphics_desc, S(graphics[clampi(get("graphics", 4), 5)]));
  static const int details[3] = {S_detail_original, S_detail_far, S_detail_farthest};
  option(R_DETAIL, S_setting_detail_distance, S_setting_detail_distance_desc, S(details[clampi(get("detail", 0), 3)]));
  option(R_BRIGHTNESS, S_setting_brightness, S_setting_brightness_desc, percent((int) SDL_roundf(gamma() * 100)));
  option(R_FPS, S_setting_fps, S_setting_fps_desc, fpsLabel());
  option(R_HUD, S_setting_hud, S_setting_hud_desc, percent(kHudSizes[clampi(get("hud", 1), 3)]));
  section(S_section_gameplay);
  option(R_AIMASSIST, S_setting_aimassist, S_setting_aimassist_desc, onOff(on("aimassist")));
  option(R_AIM, S_setting_aim, S_setting_aim_desc, percent(kAimSpeeds[clampi(get("aim", 5), (int) SDL_arraysize(kAimSpeeds))]));
  option(R_MOUSE, S_setting_mouse, S_setting_mouse_desc,
         percent(kMouseSpeeds[clampi(get("mouse", MOUSE_DEFAULT), (int) SDL_arraysize(kMouseSpeeds))]));
  option(R_INVERT, S_setting_invert, -1, onOff(on("invert")));
  option(R_GARAND, S_setting_garand, S_setting_garand_desc, onOff(on("garand")));
}

static void buildControls(void) {
  noteRow(S(S_controls_desc), 14, UI_INK_DIM);
  option(R_LEAN, S_setting_lean, S_setting_lean_desc, S(on("lean_toggle") ? S_lean_tap : S_lean_hold));
  option(R_CAMPAIGN_LEAN, S_setting_campaign_lean, S_setting_campaign_lean_desc, onOff(on("campaign_lean")));
  static const int rumble[3] = {S_off, S_rumble_light, S_rumble_strong};
  option(R_RUMBLE, S_setting_rumble, S_setting_rumble_desc, S(rumble[clampi(get("rumble", 1), 3)]));
  section(S_section_deck_aim);
  static const int gyro[4] = {S_off, S_gyro_low, S_gyro_medium, S_gyro_high};
  option(R_GYRO, S_setting_gyro, S_setting_gyro_desc, S(gyro[clampi(get("gyro", 2), 4)]));
  int w = clampi(get("gyro_when", 0), 2 + NGYROHOLD);
  const char* whenText = S(w == 1 ? S_gyro_with_pad : S_gyro_always);
  if(w >= 2) {
    char* t = tmpText();
    SDL_snprintf(t, 400, S(S_gyro_holding), kButtonLabels[kGyroHold[w - 2]]);
    whenText = t;
  }
  UiRow* when = option(R_GYRO_WHEN, S_setting_gyro_when, S_setting_gyro_when_desc, whenText);
  when->dim = get("gyro", 2) == 0;
  option(R_TRACKPAD, S_setting_trackpad, S_setting_trackpad_desc,
         percent(kTrackpad[clampi(get("trackpad_speed", TRACKPAD_DEFAULT), (int) SDL_arraysize(kTrackpad))]));
  option(R_TRACKBALL, S_setting_trackball, S_setting_trackball_desc, S(on("trackball") ? S_trackpad_trackball : S_trackpad_classic));
  section(S_controls);
  for(int i = 0; i < NACTIONS; i++) {
    const char* value = kButtonLabels[buttonOf(i)];
    if(L.capturing == i) {
      char* t = tmpText();
      SDL_snprintf(t, 400, S(S_controls_press), S(kActionLabels[i]));
      value = t;
    }
    item(R_ACTION + i, S(kActionLabels[i]), value);
  }
  action(R_RESET, S(S_controls_reset), NULL);
  noteRow(S(S_controls_combo), 13, UI_INK_DIM);
}

static void buildFiles(void) {
  GdJob j = gd_job();
  noteRow(S(S_files_desc), 14, UI_INK_DIM);
  for(int g = 0; g < GD_GAMES; g++) {
    char* t = tmpText();
    SDL_snprintf(t, 400, "%s  %s", L.have[g] ? "✓" : "✗", S(L.have[g] ? S_files_installed : S_files_not_installed));
    UiRow* r = item(R_STATUS, gameName(g), t);
    r->alpha = L.have[g] ? 1 : 0.7f;
  }
  if(!L.usedText[0]) {
    uint64_t used = gd_size(gd_game_dir());
    SDL_snprintf(L.usedText, sizeof(L.usedText), "%.2f GB", used / 1e9);
  }
  char* used = tmpText();
  SDL_snprintf(used, 400, S(S_files_storage), L.usedText);
  noteRow(used, 14, UI_INK_DIM);
  if(j.running) {
    char* t = tmpText();
    if(j.percent < 0) SDL_strlcpy(t, S(S_files_working), 400);
    else SDL_snprintf(t, 400, S(S_files_extracting), j.percent);
    noteRow(t, 17, UI_ACCENT);
  }
  section(S_import_files);
  for(int i = 0; i < L.installerCount; i++) {
    const char* name = strrchr(L.installers[i], '/');
    char* label = tmpText();
    char* desc = tmpText();
    char dir[1024];
    SDL_strlcpy(dir, L.installers[i], sizeof(dir));
    char* slash = strrchr(dir, '/');
    if(slash) *slash = 0;
    SDL_snprintf(label, 400, "⤓  %s", S(S_files_install_found));
    char shortName[200];
    SDL_snprintf(shortName, sizeof(shortName), "%.60s%s", name ? name + 1 : L.installers[i], name && strlen(name + 1) > 60 ? "…" : "");
    char tmp[400];
    SDL_snprintf(tmp, sizeof(tmp), label, shortName);
    SDL_strlcpy(label, tmp, 400);
    SDL_snprintf(desc, 400, S(S_files_install_found_desc), dir);
    UiRow* r = action(R_INSTALL + i, label, desc);
    r->dim = j.running;
  }
  {
    char* label = tmpText();
    SDL_snprintf(label, 400, "⤓  %s", S(S_files_install_pick));
    UiRow* r = action(R_INSTALL_PICK, label, S(S_files_install_pick_desc));
    r->dim = j.running;
  }
  for(int i = 0; i < L.folderCount; i++) {
    const char* name = strrchr(L.folders[i], '/');
    char* label = tmpText();
    char* desc = tmpText();
    char tmp[400];
    SDL_snprintf(tmp, sizeof(tmp), S(S_files_copy_found), name ? name + 1 : L.folders[i]);
    SDL_snprintf(label, 400, "⤓  %s", tmp);
    SDL_snprintf(desc, 400, S(S_files_copy_found_desc), L.folders[i]);
    UiRow* r = action(R_COPY + i, label, desc);
    r->dim = j.running;
  }
  {
    char* label = tmpText();
    SDL_snprintf(label, 400, "⤓  %s", S(S_files_import));
    UiRow* r = action(R_COPY_PICK, label, S(S_files_import_desc));
    r->dim = j.running;
  }
  section(S_section_saves);
  {
    char* label = tmpText();
    char tmp[300];
    SDL_snprintf(tmp, sizeof(tmp), S(S_files_import_saves), gameName(get("game", 0)));
    SDL_snprintf(label, 400, "⤓  %s", tmp);
    action(R_SAVES_IMPORT, label, S(S_files_saves_desc));
    char* ex = tmpText();
    SDL_snprintf(ex, 400, "↑  %s", S(S_files_export_saves));
    action(R_SAVES_EXPORT, ex, NULL);
  }
  if(!L.gameMode) {
    char* label = tmpText();
    SDL_snprintf(label, 400, "▤  %s", S(S_files_open_folder));
    action(R_OPEN_FOLDER, label, gd_root());
  }
}

static void loadMods(void) { L.modCount = gd_mods(L.modsGame, L.mods, MAX_MODS); }

static void buildMods(void) {
  char* desc = tmpText();
  SDL_snprintf(desc, 400, S(S_mods_for), gameName(L.modsGame));
  noteRow(S(S_mods_desc), 14, UI_INK_DIM);
  char* label = tmpText();
  SDL_snprintf(label, 400, "⤓  %s", S(S_mods_import));
  action(R_MODS_IMPORT, label, desc);
  section(S_mods);
  if(L.modCount == 0) noteRow(S(S_mods_none), 14, UI_INK_DIM);
  for(int i = 0; i < L.modCount; i++) {
    char* name = tmpText();
    if(L.mods[i].groupSize) SDL_snprintf(name, 400, S(S_mods_group), L.mods[i].name, L.mods[i].groupSize);
    else SDL_strlcpy(name, L.mods[i].name, 400);
    UiRow* r = ui_list_add(&L.list, UI_ROW_OPTION, R_MOD + i, name, L.removeArmed == i ? S(S_mods_remove_confirm) : NULL);
    SDL_strlcpy(r->value, onOff(L.mods[i].on), sizeof(r->value));
    r->keepDesc = true;
  }
  noteRow(S(S_mods_note), 13, UI_INK_DIM);
}

// The new version: what's new, then Update / Not now (or the download's progress).
static void buildUpdate(void) {
  char* t = tmpText();
  SDL_snprintf(t, 400, S(S_update_whats_new), U.tag[0] == 'v' ? U.tag + 1 : U.tag);
  noteRow(t, 17, UI_ACCENT);
  updateNotesRows();
  if(SDL_GetAtomicInt(&U.state) == UP_DOWNLOADING) {
    char* d = tmpText();
    SDL_snprintf(d, 400, S(S_update_downloading), U.tag[0] == 'v' ? U.tag + 1 : U.tag, updatePercent());
    action(R_UPDATE_NOW, d, NULL);
  } else {
    action(R_UPDATE_NOW, S(S_update_now), NULL);
    action(R_UPDATE_LATER, S(S_update_later), NULL);
  }
}

static void showUpdatePage(void) {
  showPage(P_UPDATE);
  if(SDL_getenv("MOHAA_UPDATE_START")) updateDownload();
}

static void buildPage(void) {
  textUsed = 0;
  ui_list_begin(&L.list);
  L.list.margin = 20;
  L.list.gap = 8;
  L.list.padY = 12;
  L.list.descOnSelected = false;
  switch(L.page) {
    case P_SETTINGS: buildSettings(); break;
    case P_CONTROLS: buildControls(); break;
    case P_FILES: buildFiles(); break;
    case P_MODS: buildMods(); break;
    case P_UPDATE: buildUpdate(); break;
    case P_BRIGHTNESS: {
      UiRow* r = option(R_BRIGHT_SLIDER, S_setting_brightness, S_brightness_desc, percent((int) SDL_roundf(gamma() * 100)));
      (void) r;
      break;
    }
    default: break;
  }
  ui_list_fix_selection(&L.list);
}

// ---- Brightness ----------------------------------------------------------------------------

static void freeShots(void) {
  for(int i = 0; i < L.shotCount; i++) {
    if(L.shots[i]) SDL_DestroyTexture(L.shots[i]);
    SDL_free(L.shotPixels[i]);
    L.shots[i] = NULL;
    L.shotPixels[i] = NULL;
  }
  L.shotCount = 0;
  L.shot = 0;
}

static float meanLuminance(const Uint8* px, int w, int h) {
  uint64_t sum = 0;
  for(int i = 0; i < w * h; i++) sum += (px[i * 4] * 299 + px[i * 4 + 1] * 587 + px[i * 4 + 2] * 114) / 1000;
  return sum / (float) SDL_max(1, w * h);
}

typedef struct { Uint8* px; int w, h; float lum, gamma; } ShotTmp;

static int darkFirst(const void* a, const void* b) {
  float x = ((const ShotTmp*) a)->lum, y = ((const ShotTmp*) b)->lum;
  return x < y ? -1 : x > y ? 1 : 0;
}

// The player's save pictures, darkest first (near-black fades last), in the screen's shape;
// else a briefing picture.
static void loadShots(void) {
  freeShots();
  static char paths[MAX_SHOTS][1024];
  int64_t times[MAX_SHOTS];
  int n = gd_save_pictures(get("game", 0), paths, times, MAX_SHOTS);
  ShotTmp found[MAX_SHOTS];
  int count = 0;
  int outW = 640, outH = SDL_max(1, (int) (640.0f * L.screenH / SDL_max(1, L.screenW)));
  for(int i = 0; i < n; i++) {
    int w, h;
    Uint8* px = gd_load_tga(paths[i], &w, &h);
    if(px == NULL) continue;
    // The picture squeezes the whole screen into a square: back to its shape (nearest
    // sampling, then linear filtering when drawn).
    Uint8* out = SDL_malloc((size_t) outW * outH * 4);
    if(out) {
      for(int y = 0; y < outH; y++)
        for(int x = 0; x < outW; x++) memcpy(out + ((size_t) y * outW + x) * 4, px + ((size_t) (y * h / outH) * w + x * w / outW) * 4, 4);
      float lum = meanLuminance(out, outW, outH);
      found[count++] = (ShotTmp) {out, outW, outH, lum < 8 ? 999 : lum, gammaAt(times[i])};
    }
    free(px);
  }
  qsort(found, count, sizeof(ShotTmp), darkFirst);
  L.shotIsSave = count > 0;
  if(count == 0) {
    int w, h;
    Uint8* px = gd_briefing_picture(&w, &h);
    if(px) found[count++] = (ShotTmp) {px, w, h, 0, 1};
  }
  for(int i = 0; i < count; i++) {
    L.shotPixels[i] = found[i].px;
    L.shotW[i] = found[i].w;
    L.shotH[i] = found[i].h;
    L.shotGamma[i] = found[i].gamma;
    L.shots[i] = NULL;
  }
  L.shotCount = count;
  L.shotForBrightness = -1;
}

// The engine (software gamma) maps each colour value i to 255 * (i/255)^(1/gamma) as textures
// load. A save's picture already went through the gamma of its run, so undoing that and
// applying the new one is one power: (c/255)^(old/new).
static SDL_Texture* shotTexture(void) {
  if(L.shotCount == 0) return NULL;
  int i = L.shot;
  int b = get("brightness", 2);
  if(L.shots[i] && L.shotForBrightness == b) return L.shots[i];
  for(int k = 0; k < L.shotCount; k++) if(L.shots[k]) { SDL_DestroyTexture(L.shots[k]); L.shots[k] = NULL; }
  float e = L.shotGamma[i] / gamma();
  Uint8 lut[256];
  for(int v = 0; v < 256; v++) lut[v] = (Uint8) SDL_min(255, (int) SDL_roundf(255 * SDL_powf(v / 255.0f, e)));
  int w = L.shotW[i], h = L.shotH[i];
  Uint8* px = SDL_malloc((size_t) w * h * 4);
  if(px == NULL) return NULL;
  const Uint8* src = L.shotPixels[i];
  for(int p = 0; p < w * h; p++) {
    px[p * 4] = lut[src[p * 4]];
    px[p * 4 + 1] = lut[src[p * 4 + 1]];
    px[p * 4 + 2] = lut[src[p * 4 + 2]];
    px[p * 4 + 3] = 255;
  }
  L.shots[i] = ui_rgba(px, w, h, false);
  SDL_free(px);
  L.shotForBrightness = b;
  return L.shots[i];
}

static void stepShot(int d) {
  if(L.shotCount < 2) return;
  L.shot = wrap(L.shot + d, L.shotCount);
  L.shotForBrightness = -1;
}

// ---- Navigation ----------------------------------------------------------------------------

static void showPage(Page p) {
  if(L.page == P_BRIGHTNESS && p != P_BRIGHTNESS) freeShots();
  L.capturing = -1;
  L.removeArmed = -1;
  if(p == P_FILES) {
    L.installerCount = gd_find_installers(L.installers, MAX_FOUND);
    L.folderCount = gd_find_folders(L.folders, MAX_FOUND);
    L.usedText[0] = 0;
    refreshInstalled();
  }
  if(p == P_MODS) {
    L.modsGame = get("game", 0);
    loadMods();
  }
  if(p == P_BRIGHTNESS) loadShots();
  L.page = p;
  L.list.sel = 0;
  L.list.scroll = 0;
  L.list.freeScroll = false;
  buildPage();
  if(p == P_FILES && !anyInstalled()) {
    // Straight to the first way in.
    ui_list_select_id(&L.list, L.installerCount ? R_INSTALL : L.folderCount ? R_COPY : R_INSTALL_PICK);
  }
}

static void goBack(void) {
  if(L.capturing >= 0) { L.capturing = -1; return; }
  if(L.page == P_HOME) {
    SDL_Event q = {.type = SDL_EVENT_QUIT};
    SDL_PushEvent(&q);
    return;
  }
  Page from = L.page;
  if(from == P_BRIGHTNESS) {
    showPage(P_SETTINGS);
    ui_list_select_id(&L.list, R_BRIGHTNESS);
    return;
  }
  showPage(P_HOME);
  if(from == P_UPDATE) { L.homeFocus = U.available ? H_UPDATE : H_PLAY; return; }
  L.homeFocus = from == P_SETTINGS ? H_SETTINGS : from == P_CONTROLS ? H_CONTROLS : from == P_FILES ? H_FILES : H_MODS;
}

static void setGame(int g) {
  // The next installed campaign that way.
  int cur = get("game", 0), step = g > cur ? 1 : -1;
  if(g == cur) return;
  for(int i = 0; i < GD_GAMES; i++) {
    int n = wrap(cur + step * (i + 1), GD_GAMES);
    if(L.have[n]) { put("game", n); break; }
  }
  saveSettings();
}

static void rowActivate(int id, int dir, bool chosen) {
  int s = dir < 0 ? -1 : 1;
  switch(id) {
    case R_STEAM: if(chosen) steamAdd(false); return;
    case R_UPDATE_NOW:
      if(chosen && SDL_GetAtomicInt(&U.state) != UP_DOWNLOADING) { updateDownload(); buildPage(); }
      return;
    case R_UPDATE_LATER: if(chosen) goBack(); return;
    case R_SHORTCUT:
      if(chosen) {
        if(shortcutMake()) note(true, S(S_shortcut_done));
        else {
          char msg[600];
          SDL_snprintf(msg, sizeof(msg), S(S_shortcut_failed), SDL_GetError()[0] ? SDL_GetError() : strerror(errno));
          note(false, msg);
        }
      }
      return;
    case R_GAME: {
      int g = get("game", 0);
      for(int i = 1; i <= GD_GAMES; i++) {
        int n = wrap(g + s * i, GD_GAMES);
        if(L.have[n]) { g = n; break; }
      }
      put("game", g);
      break;
    }
    case R_LANGUAGE: put("language", !on("language")); ui_portuguese = on("language"); break;
    case R_FULLSCREEN: put("fullscreen", !on("fullscreen")); break;
    case R_RESOLUTION: put("resolution", wrap(get("resolution", 0) + s, (int) SDL_arraysize(kResolutions))); break;
    case R_ASPECT: put("aspect", wrap(get("aspect", 0) + s, 3)); break;
    case R_GRAPHICS: put("graphics", wrap(get("graphics", 4) + s, 5)); break;
    case R_DETAIL: put("detail", wrap(get("detail", 0) + s, 3)); break;
    case R_BRIGHTNESS:
      if(chosen && dir == 0) { showPage(P_BRIGHTNESS); return; }
      put("brightness", clampi(get("brightness", 2) + s, (int) SDL_arraysize(kBrightness)));
      break;
    case R_BRIGHT_SLIDER: put("brightness", clampi(get("brightness", 2) + s, (int) SDL_arraysize(kBrightness))); break;
    case R_FPS: put("fps", wrap(get("fps", FPS_AUTO) + s, (int) SDL_arraysize(kFrameRates))); break;
    case R_MOUSE: put("mouse", clampi(get("mouse", MOUSE_DEFAULT) + s, (int) SDL_arraysize(kMouseSpeeds))); break;
    case R_HUD: put("hud", wrap(get("hud", 1) + s, 3)); break;
    case R_AIMASSIST: put("aimassist", !on("aimassist")); break;
    case R_AIM: put("aim", clampi(get("aim", 5) + s, (int) SDL_arraysize(kAimSpeeds))); break;
    case R_INVERT: put("invert", !on("invert")); break;
    case R_GARAND: put("garand", !on("garand")); break;
    case R_LEAN: put("lean_toggle", !on("lean_toggle")); break;
    case R_CAMPAIGN_LEAN: put("campaign_lean", !on("campaign_lean")); break;
    case R_RUMBLE: put("rumble", wrap(get("rumble", 1) + s, 3)); break;
    case R_GYRO: put("gyro", wrap(get("gyro", 2) + s, 4)); break;
    case R_GYRO_WHEN: put("gyro_when", wrap(get("gyro_when", 0) + s, 2 + NGYROHOLD)); break;
    case R_TRACKBALL: put("trackball", !on("trackball")); break;
    case R_TRACKPAD: put("trackpad_speed", clampi(get("trackpad_speed", TRACKPAD_DEFAULT) + s, (int) SDL_arraysize(kTrackpad))); break;
    case R_RESET:
      if(!chosen) return;
      for(int i = 0; i < NACTIONS; i++) {
        char key[48];
        SDL_snprintf(key, sizeof(key), "btn_%s", kActions[i]);
        put(key, kDefaultButtons[i]);
      }
      break;
    case R_INSTALL_PICK: case R_COPY_PICK:
      if(chosen && !gd_job().running) pickFiles(id);
      return;
    case R_SAVES_IMPORT: if(chosen) pickFiles(id); return;
    case R_SAVES_EXPORT: if(chosen) exportSaves(); return;
    case R_OPEN_FOLDER: {
      if(!chosen) return;
      char url[1200];
      SDL_snprintf(url, sizeof(url), "file://%s", gd_root());
      openLink(url);
      return;
    }
    case R_MODS_IMPORT: if(chosen) pickFiles(id); return;
    default:
      if(id >= R_ACTION && id < R_ACTION + NACTIONS) {
        if(chosen) L.capturing = id - R_ACTION;
        return;
      }
      if(id >= R_INSTALL && id < R_INSTALL + MAX_FOUND) { if(chosen) startInstall(L.installers[id - R_INSTALL]); return; }
      if(id >= R_COPY && id < R_COPY + MAX_FOUND) { if(chosen) startCopy(L.folders[id - R_COPY]); return; }
      if(id >= R_MOD && id < R_MOD + MAX_MODS) {
        GdMod* m = &L.mods[id - R_MOD];
        gd_mod_set(m, !m->on);
        L.removeArmed = -1;
        loadMods();
        return;
      }
      return;
  }
  saveSettings();
}

static void removeSelectedMod(void) {
  if(L.page != P_MODS || L.list.sel < 0) return;
  int id = L.list.rows[L.list.sel].id;
  if(id < R_MOD || id >= R_MOD + L.modCount) return;
  int i = id - R_MOD;
  if(L.removeArmed != i) { L.removeArmed = i; return; }
  L.removeArmed = -1;
  gd_mod_remove(&L.mods[i]);
  loadMods();
}

static void homeActivate(int f) {
  if(f < H_PLAY) {
    if(L.have[f - H_CHIP0]) { put("game", f - H_CHIP0); saveSettings(); }
    return;
  }
  switch(f) {
    case H_PLAY: if(anyInstalled()) play(); else showPage(P_FILES); break;
    case H_SETTINGS: showPage(P_SETTINGS); break;
    case H_CONTROLS: showPage(P_CONTROLS); break;
    case H_FILES: showPage(P_FILES); break;
    case H_MODS: showPage(P_MODS); break;
    case H_GITHUB: openLink(GITHUB_URL); break;
    case H_YOUTUBE: openLink(YOUTUBE_URL); break;
    case H_SITE: openLink(SITE_URL); break;
    case H_UPDATE: if(U.available) showUpdatePage(); break;
  }
}

static void choose(void) {
  if(L.page == P_HOME) { homeActivate(L.homeFocus); return; }
  if(L.list.sel < 0) return;
  int id = L.list.rows[L.list.sel].id;
  // On option rows A steps forward (as on Android); brightness opens its page.
  rowActivate(id, id == R_BRIGHTNESS ? 0 : 1, true);
}

static void direction(int dir) {
  if(L.page == P_HOME) {
    if(!L.homeFocusShown) { L.homeFocusShown = true; return; }
    bool ok[H_COUNT];
    for(int i = 0; i < H_COUNT; i++) ok[i] = i >= H_PLAY || L.have[i - H_CHIP0];
    ok[H_UPDATE] = U.available;
    if(!anyInstalled()) for(int i = 0; i < GD_GAMES; i++) ok[H_CHIP0 + i] = false;
    L.homeFocus = ui_nav(L.homeRect, ok, H_COUNT, L.homeFocus, dir);
    return;
  }
  if(dir < 2) { ui_list_move(&L.list, dir == 0 ? -1 : 1); L.removeArmed = -1; return; }
  if(L.list.sel >= 0 && L.list.rows[L.list.sel].kind == UI_ROW_OPTION && L.list.rows[L.list.sel].value[0]) {
    int id = L.list.rows[L.list.sel].id;
    if(id >= R_MOD && id < R_MOD + MAX_MODS) { rowActivate(id, 1, true); return; }
    rowActivate(id, dir == 2 ? -1 : 1, false);
  }
}

static void shoulder(int d) {
  if(L.page == P_HOME) setGame(get("game", 0) + d);
  else if(L.page == P_BRIGHTNESS) stepShot(d);
  else if(L.page == P_MODS) {
    L.modsGame = wrap(L.modsGame + d, GD_GAMES);
    L.removeArmed = -1;
    loadMods();
  }
}

// ---- Drawing -------------------------------------------------------------------------------

static float W, H;

static bool anyPad(void) { return L.pads[0] || L.pads[1] || L.pads[2] || L.pads[3]; }

static void drawHeader(void) {
  float x = dp(32), y = dp(20);
  ui_picture(ui_image(UI_IMG_LOGO), (SDL_FRect) {x, y, dp(40), dp(40)}, 1);
  float cy = y + dp(20);
  float nx = x + dp(40) + dp(12);
  nx += ui_text(nx, cy - ui_line(24) / 2, 24, true, UI_INK, "OpenMoHAA");
  ui_text_spaced(nx + dp(10), cy - ui_line(13) / 2 + dp(3), 13, true, 0.2f, UI_ACCENT, S(S_tagline));
  GdJob j = gd_job();
  char status[200];
  bool ready = anyInstalled();
  if(j.running) {
    if(j.percent >= 0) SDL_snprintf(status, sizeof(status), S(S_files_extracting), j.percent);
    else SDL_strlcpy(status, S(S_files_working), sizeof(status));
  } else {
    SDL_strlcpy(status, S(ready ? S_status_ready : S_status_missing), sizeof(status));
  }
  float sw = ui_text_width(14, false, status), right = W - dp(32);
  ui_text(right - sw, cy - ui_line(14) / 2, 14, false, UI_INK_DIM, status);
  float dw = ui_text_width(12, false, "●");
  ui_text(right - sw - dp(8) - dw, cy - ui_line(12) / 2, 12, false, ready || j.running ? (j.running ? UI_ACCENT : UI_OK) : UI_WARN, "●");
  // A newer version (see Updates), on the home page: a button to it, before the status.
  L.homeRect[H_UPDATE] = (SDL_FRect) {0, 0, 0, 0};
  if(U.available && L.page == P_HOME) {
    char label[120];
    SDL_snprintf(label, sizeof(label), S(S_update_available), U.tag[0] == 'v' ? U.tag + 1 : U.tag);
    float h = ui_line(13) + dp(10), w = ui_text_width(13, true, label) + dp(24);
    SDL_FRect r = {right - sw - dp(8) - dw - dp(16) - w, cy - h / 2, w, h};
    bool focus = L.homeFocusShown && L.homeFocus == H_UPDATE;
    ui_rrect(r, dp(16), focus ? UI_CARD_FOCUS : UI_ACCENT);
    if(focus) ui_rrect_stroke(r, dp(16), dp(3), UI_ACCENT);
    ui_text(r.x + dp(12), r.y + dp(5), 13, true, focus ? UI_TEXT_ON_FOCUS : UI_TEXT_ON_FOCUS, label);
    L.homeRect[H_UPDATE] = r;
  }
}

static float footerTop(void) { return H - dp(16) - (ui_line(13) + dp(10)); }

static float footerLink(float x, float y, int which, bool focus, SDL_FRect* out) {
  const char* label = which == H_GITHUB ? S(S_link_github) : which == H_SITE ? S(S_link_site) : S(S_link_youtube);
  float iconW = which == H_YOUTUBE ? dp(22) : dp(16);
  float w = dp(10) + iconW + dp(7) + ui_text_width(13, true, label) + dp(12), h = ui_line(13) + dp(10);
  SDL_FRect r = {x, y, w, h};
  *out = r;
  ui_rrect(r, dp(16), focus ? UI_CARD_FOCUS : UI_CARD);
  if(focus) ui_rrect_stroke(r, dp(16), dp(3), UI_ACCENT);
  float iy = y + (h - dp(16)) / 2;
  if(which == H_GITHUB) {
    SDL_Texture* gh = ui_image(UI_IMG_GITHUB);
    if(gh) {
      UiColor c = focus ? UI_TEXT_ON_FOCUS : UI_INK;
      SDL_SetTextureColorMod(gh, c.r, c.g, c.b);
      ui_picture(gh, (SDL_FRect) {x + dp(10), iy, dp(16), dp(16)}, 1);
      SDL_SetTextureColorMod(gh, 255, 255, 255);
    }
  } else if(which == H_SITE) {
    ui_globe((SDL_FRect) {x + dp(10), iy, dp(16), dp(16)}, focus ? UI_TEXT_ON_FOCUS : UI_INK);
  } else {
    ui_youtube((SDL_FRect) {x + dp(10), iy, dp(22), dp(16)});
  }
  ui_text(x + dp(10) + iconW + dp(7), y + dp(5), 13, true, focus ? UI_TEXT_ON_FOCUS : UI_INK, label);
  return w;
}

static void drawFooter(void) {
  float y = footerTop(), h = ui_line(13) + dp(10), ty = y + (h - ui_line(13)) / 2;
  float x = dp(32);
  const char* pairs[14];
  int n = 0;
  bool list = L.page != P_HOME;
  bool change = L.page == P_SETTINGS || L.page == P_CONTROLS || L.page == P_BRIGHTNESS;
  bool pad = L.usingPad || (anyPad() && !L.keyboardUsed);
  pairs[n++] = pad ? "✥" : S(S_hint_keys_move); pairs[n++] = S(S_hint_move);
  pairs[n++] = pad ? "A" : S(S_hint_keys_select); pairs[n++] = S(L.page == P_MODS ? S_hint_toggle : S_hint_select);
  if(change) { pairs[n++] = "◀▶"; pairs[n++] = S(S_hint_change); }
  if(L.page == P_MODS) { pairs[n++] = pad ? "X" : "Del"; pairs[n++] = S(S_hint_remove); }
  if(!list || L.page == P_MODS) { pairs[n++] = pad ? "L1 R1" : S(S_hint_keys_game); pairs[n++] = S(S_hint_campaign); }
  if(L.page == P_BRIGHTNESS) { pairs[n++] = pad ? "L1 R1" : S(S_hint_keys_game); pairs[n++] = S(S_hint_picture); }
  pairs[n++] = pad ? "B" : S(S_hint_keys_back); pairs[n++] = S(list ? S_hint_back : S_hint_quit);
  pairs[n] = NULL;
  float hintsW = ui_hints(x, ty, 13, pairs, true);
  char ver[32];
  SDL_snprintf(ver, sizeof(ver), "v%s", MOHAA_VERSION);
  float right = W - dp(32);
  float vw = ui_text_width(12, false, ver);
  ui_text(right - vw, y + (h - ui_line(12)) / 2, 12, false, UI_INK_DIM, ver);
  right -= vw + dp(6);
  float sw = dp(10) + dp(16) + dp(7) + ui_text_width(13, true, S(S_link_site)) + dp(12);
  footerLink(right - sw, y, H_SITE, L.page == P_HOME && L.homeFocusShown && L.homeFocus == H_SITE, &L.homeRect[H_SITE]);
  right -= sw + dp(6);
  float ytw = dp(10) + dp(22) + dp(7) + ui_text_width(13, true, S(S_link_youtube)) + dp(12);
  footerLink(right - ytw, y, H_YOUTUBE, L.page == P_HOME && L.homeFocusShown && L.homeFocus == H_YOUTUBE, &L.homeRect[H_YOUTUBE]);
  right -= ytw + dp(6);
  float ghw = dp(10) + dp(16) + dp(7) + ui_text_width(13, true, S(S_link_github)) + dp(12);
  footerLink(right - ghw, y, H_GITHUB, L.page == P_HOME && L.homeFocusShown && L.homeFocus == H_GITHUB, &L.homeRect[H_GITHUB]);
  right -= ghw + dp(6) + dp(10);
  const char* made = S(S_made_by);
  const char* name = strrchr(made, ' ');
  if(name) {
    float nw = ui_text_width(13, true, name + 1), pw = ui_text_width(13, false, made) - ui_text_width(13, false, name + 1);
    float left = right - nw - pw;
    if(left > x + hintsW) {
      char lead[160];
      SDL_snprintf(lead, sizeof(lead), "%.*s", (int) (name + 1 - made), made);
      ui_text(left, ty, 13, false, UI_INK_DIM, lead);
      ui_text(right - nw, ty, 13, true, UI_INK_DIM, name + 1);
    }
  }
}

static float fitSize(float max, float width, float avail) {
  if(width <= avail || width <= 0) return max;
  return SDL_floorf(max * avail / width * 2) / 2;
}

static void card(SDL_FRect r, const char* title, const char* sub, const char* icon, bool big, bool focus) {
  SDL_FRect shown = focus ? (SDL_FRect) {r.x - r.w * 0.01f, r.y - r.h * 0.01f, r.w * 1.02f, r.h * 1.02f} : r;
  ui_rrect(shown, dp(16), focus ? UI_CARD_FOCUS : UI_CARD);
  if(focus) ui_rrect_stroke(shown, dp(16), dp(3), UI_ACCENT);
  UiColor ink = focus ? UI_TEXT_ON_FOCUS : UI_INK, dim = focus ? UI_TEXT_ON_FOCUS : UI_INK_DIM, accent = focus ? UI_ACCENT_DARK : UI_ACCENT;
  if(big) {
    float pl = dp(22), pr = dp(18), pt = dp(14), pb = dp(16);
    ui_text(r.x + pl, r.y + pt, 34, false, accent, icon);
    float tsize = SDL_strlen(title) > 12 ? 26 : 32;
    float w = r.w - pl - pr;
    float subH = ui_wrap(0, 0, w, 15, false, dim, sub, 2, false);
    float titleH = ui_wrap(0, 0, w, tsize, true, ink, title, 2, false);
    float y = r.y + r.h - pb - subH - titleH;
    ui_wrap(r.x + pl, y, w, tsize, true, ink, title, 2, true);
    ui_wrap(r.x + pl, y + titleH, w, 15, false, dim, sub, 2, true);
    return;
  }
  // Small: icon beside the title and words, the group centred in the card.
  float side = dp(18), gap = dp(14);
  float iconW = ui_text_width(24, false, icon);
  float beside = r.w - 2 * side - iconW - gap;
  float tsize = fitSize(19, ui_text_width(19, true, title), beside);
  float tw = SDL_min(beside, SDL_max(ui_text_width(tsize, true, title), SDL_min(beside, ui_text_width(13, false, sub))));
  float subH = ui_wrap(0, 0, tw, 13, false, dim, sub, 2, false);
  float textH = ui_line(tsize) + subH;
  float gx = r.x + (r.w - (iconW + gap + tw)) / 2;
  ui_text(gx, r.y + (r.h - ui_line(24)) / 2, 24, false, accent, icon);
  float ty = r.y + (r.h - textH) / 2;
  ui_text(gx + iconW + gap, ty, tsize, true, ink, title);
  ui_wrap(gx + iconW + gap, ty + ui_line(tsize), tw, 13, false, dim, sub, 2, true);
}

static void drawHome(SDL_FRect area) {
  bool ready = anyInstalled();
  int game = get("game", 0);
  float W2 = area.w;
  // A 16:10 screen (the Deck) has height to spare: taller cards, as on a 4:3 handheld.
  bool tall = W2 / area.h < 2.3f;
  float grow = tall ? 1.15f : 1;
  float chipH = ui_line(14) + dp(10);
  float cardH = dp(98 * grow), bigH = 2 * cardH + dp(14);
  float missingH = ready ? 0 : ui_wrap(0, 0, W2 * 0.9f, 15, false, UI_INK_DIM, S(S_home_missing_sub), 2, false);
  float total = ui_line(34) + dp(4) + (ready ? ui_line(15) + dp(10) + chipH + dp(18) : missingH + dp(12)) + bigH;
  float y = area.y + SDL_max(0.0f, (area.h - total) / 2);
  ui_text(area.x, y, 34, true, UI_INK, S(ready ? S_home_ready : S_home_missing));
  y += ui_line(34) + dp(4);
  char summary[200];
  if(ready) {
    SDL_snprintf(summary, sizeof(summary), S(S_summary_short), resolutionLabel(), fpsLabel());
    ui_text_fit(area.x, y, W2, 15, false, UI_INK_DIM, summary);
    y += ui_line(15) + dp(10);
  } else {
    y += ui_wrap(area.x, y, W2 * 0.9f, 15, false, UI_INK_DIM, S(S_home_missing_sub), 2, true) + dp(12);
  }
  bool show = L.homeFocusShown;
  if(ready) {
    float cx = area.x + ui_text(area.x, y + dp(5), 14, false, UI_INK_DIM, S(S_campaign)) + dp(12);
    for(int g = 0; g < GD_GAMES; g++) {
      char name[120];
      if(L.have[g]) SDL_strlcpy(name, gameName(g), sizeof(name));
      else SDL_snprintf(name, sizeof(name), S(S_campaign_missing), gameName(g));
      cx += ui_chip(cx, y, name, g == game, show && L.homeFocus == H_CHIP0 + g, !L.have[g], &L.homeRect[H_CHIP0 + g]) + dp(8);
    }
    y += chipH + dp(18);
  } else {
    for(int g = 0; g < GD_GAMES; g++) L.homeRect[H_CHIP0 + g] = (SDL_FRect) {0, 0, 0, 0};
  }
  float mainW = (W2 - dp(14)) * 1.05f / 3.05f, rightW = W2 - dp(14) - mainW, rx = area.x + mainW + dp(14);
  L.homeRect[H_PLAY] = (SDL_FRect) {area.x, y, mainW, bigH};
  char playSub[200];
  SDL_snprintf(playSub, sizeof(playSub), S(S_play_sub), gameName(game));
  GdJob j = gd_job();
  const char* importSub = S(S_import_sub);
  char progress[120];
  if(j.running) {
    if(j.percent >= 0) SDL_snprintf(progress, sizeof(progress), S(S_files_extracting), j.percent);
    else SDL_strlcpy(progress, S(S_files_working), sizeof(progress));
    importSub = progress;
  }
  card(L.homeRect[H_PLAY], S(ready ? S_play : S_import_files), ready ? playSub : importSub, ready ? "▶" : "⤓", true,
       show && L.homeFocus == H_PLAY);
  float tile = (rightW - dp(14)) / 2;
  L.homeRect[H_SETTINGS] = (SDL_FRect) {rx, y, tile, cardH};
  L.homeRect[H_CONTROLS] = (SDL_FRect) {rx + tile + dp(14), y, tile, cardH};
  L.homeRect[H_FILES] = (SDL_FRect) {rx, y + cardH + dp(14), tile, cardH};
  L.homeRect[H_MODS] = (SDL_FRect) {rx + tile + dp(14), y + cardH + dp(14), tile, cardH};
  card(L.homeRect[H_SETTINGS], S(S_settings), S(S_settings_sub), "⚙", false, show && L.homeFocus == H_SETTINGS);
  card(L.homeRect[H_CONTROLS], S(S_controls), S(S_controls_sub), "✥", false, show && L.homeFocus == H_CONTROLS);
  card(L.homeRect[H_FILES], S(S_files), S(S_files_sub), "▤", false, show && L.homeFocus == H_FILES);
  card(L.homeRect[H_MODS], S(S_mods), S(S_mods_sub), "✚", false, show && L.homeFocus == H_MODS);
}

static int pageTitle(void) {
  switch(L.page) {
    case P_SETTINGS: return S_settings;
    case P_CONTROLS: return S_controls;
    case P_FILES: return S_files;
    case P_MODS: return S_mods;
    case P_UPDATE: return S_update_title;
    default: return S_setting_brightness;
  }
}

static float drawTitle(SDL_FRect area) {
  float y = area.y + dp(14);
  float x = area.x + dp(24);
  float tw = ui_text(x, y, 28, true, UI_INK, S(pageTitle()));
  if(L.page == P_MODS) {
    // The campaign the mods are for, as chips.
    float cx = x + tw + dp(18);
    for(int g = 0; g < GD_GAMES; g++) cx += ui_chip(cx, y + dp(4), gameName(g), g == L.modsGame, false, false, NULL) + dp(8);
  }
  L.backRect = (SDL_FRect) {0, 0, 0, 0};
  if(!L.usingPad) {
    SDL_FRect b = {area.x + area.w - dp(6) - dp(44), y - dp(4), dp(44), dp(44)};
    L.backRect = b;
    ui_rrect(b, dp(22), UI_CARD);
    ui_rrect_stroke(b, dp(22), dp(2), UI_ACCENT);
    float aw = ui_text_width(17, true, "◀");
    ui_text(b.x + (b.w - aw) / 2 - dp(1), b.y + (b.h - ui_line(17)) / 2, 17, true, UI_ACCENT, "◀");
  }
  return y + SDL_max(ui_line(28) + dp(8), dp(50));
}

static void drawListPage(SDL_FRect area) {
  float y = drawTitle(area);
  ui_list_draw(&L.list, (SDL_FRect) {area.x, y, area.w - dp(6), area.y + area.h - y});
}

static void drawBrightness(SDL_FRect area) {
  float y = drawTitle(area);
  float rowH = dp(84);
  float capH = ui_line(13) + dp(12);
  float picH = area.y + area.h - y - rowH - capH;
  SDL_Texture* t = shotTexture();
  L.shotRect = (SDL_FRect) {0, 0, 0, 0};
  if(t && picH > dp(40)) {
    float tw, th;
    SDL_GetTextureSize(t, &tw, &th);
    float s = SDL_min((area.w - dp(48)) / tw, picH / th);
    SDL_FRect r = {area.x + (area.w - tw * s) / 2, y, tw * s, th * s};
    ui_rrect((SDL_FRect) {r.x - dp(3), r.y - dp(3), r.w + dp(6), r.h + dp(6)}, dp(8), UI_CARD);
    ui_picture(t, r, 1);
    L.shotRect = r;
  }
  char cap[300];
  if(L.shotCount == 0) SDL_strlcpy(cap, S(S_brightness_none), sizeof(cap));
  else if(L.shotIsSave) SDL_snprintf(cap, sizeof(cap), S(S_brightness_picture), L.shot + 1, L.shotCount);
  else SDL_strlcpy(cap, S(S_brightness_no_saves), sizeof(cap));
  float cw = ui_text_width(13, false, cap);
  ui_text_fit(area.x + SDL_max(0.0f, (area.w - cw) / 2), y + picH + dp(6), area.w, 13, false, UI_INK_DIM, cap);
  // The slider row: the list (one option), with a bar drawn under the value.
  ui_list_draw(&L.list, (SDL_FRect) {area.x, area.y + area.h - rowH, area.w - dp(6), rowH});
  if(L.list.count > 0) {
    SDL_FRect box = L.list.rowRect[0];
    float bx = box.x + box.w * 0.45f, bw = box.w * 0.30f, by = box.y + box.h / 2 - dp(3);
    ui_rrect((SDL_FRect) {bx, by, bw, dp(6)}, dp(3), (UiColor) {90, 86, 74, 255});
    float f = clampi(get("brightness", 2), (int) SDL_arraysize(kBrightness)) / (float) (SDL_arraysize(kBrightness) - 1);
    ui_rrect((SDL_FRect) {bx, by, bw * f, dp(6)}, dp(3), UI_ACCENT);
    ui_rrect((SDL_FRect) {bx + bw * f - dp(9), by - dp(6), dp(18), dp(18)}, dp(9), UI_ACCENT);
  }
}

static void drawMessage(void) {
  if(!L.message[0] || SDL_GetTicks() >= L.messageUntil) return;
  float w = SDL_min(W - dp(80), dp(600));
  float th = ui_wrap(0, 0, w - dp(40), 15, false, UI_INK, L.message, 0, false);
  SDL_FRect r = {(W - w) / 2, footerTop() - dp(14) - th - dp(28), w, th + dp(28)};
  ui_rrect(r, dp(18), (UiColor) {20, 22, 17, 245});
  ui_rrect_stroke(r, dp(18), dp(2), L.messageGood ? UI_OK : UI_WARN);
  ui_wrap(r.x + dp(20), r.y + dp(14), w - dp(40), 15, false, UI_INK, L.message, 0, true);
}

static void drawAll(void) {
  int ow, oh;
  SDL_GetCurrentRenderOutputSize(L.renderer, &ow, &oh);
  W = (float) ow;
  H = (float) oh;
  SDL_SetRenderViewport(L.renderer, NULL);
  ui_frame(W, H);
  ui_background(W, H, L.background);
  drawHeader();
  float top = dp(20) + dp(40) + dp(8), bottom = footerTop() - dp(6);
  SDL_FRect area = {dp(32) + dp(8), top, W - 2 * (dp(32) + dp(8)), bottom - top};
  if(L.page == P_HOME) {
    drawHome(area);
  } else if(L.page == P_BRIGHTNESS) {
    buildPage();
    drawBrightness(area);
  } else {
    buildPage();
    drawListPage(area);
  }
  drawFooter();
  drawMessage();
}

// ---- Input ---------------------------------------------------------------------------------

static void openPad(SDL_JoystickID id) {
  for(int i = 0; i < 4; i++) if(L.pads[i] && SDL_GetGamepadID(L.pads[i]) == id) return;
  for(int i = 0; i < 4; i++) if(L.pads[i] == NULL) { L.pads[i] = SDL_OpenGamepad(id); return; }
}

static void closePad(SDL_JoystickID id) {
  for(int i = 0; i < 4; i++) if(L.pads[i] && SDL_GetGamepadID(L.pads[i]) == id) { SDL_CloseGamepad(L.pads[i]); L.pads[i] = NULL; }
  if(!anyPad()) L.usingPad = false;
}

// Started from Steam, the Deck's own controls show next to Steam's virtual gamepad (see main):
// then the Deck itself is only for its back buttons, which the virtual one doesn't have, or
// every press would count twice.
// (Steam's virtual gamepad reports the Deck's ids too: the Deck itself is the one read through
// hidraw.)
static bool deckItself(SDL_Gamepad* g) {
  const char* path = SDL_GetGamepadPath(g);
  return SDL_GetGamepadVendor(g) == 0x28de && path && SDL_strstr(path, "hidraw");
}

static bool shadowed(SDL_JoystickID id) {
  bool deck = false, other = false;
  for(int i = 0; i < 4; i++) {
    if(L.pads[i] == NULL) continue;
    if(SDL_GetGamepadID(L.pads[i]) == id) deck = deckItself(L.pads[i]);
    else if(!deckItself(L.pads[i])) other = true;
  }
  return deck && other;
}

static bool backButton(Uint8 b) {
  return b == SDL_GAMEPAD_BUTTON_LEFT_PADDLE1 || b == SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1
      || b == SDL_GAMEPAD_BUTTON_LEFT_PADDLE2 || b == SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2;
}

static int padDirection(void) {
  for(int i = 0; i < 4; i++) {
    if(L.pads[i] == NULL || shadowed(SDL_GetGamepadID(L.pads[i]))) continue;
    Sint16 y = SDL_GetGamepadAxis(L.pads[i], SDL_GAMEPAD_AXIS_LEFTY);
    Sint16 x = SDL_GetGamepadAxis(L.pads[i], SDL_GAMEPAD_AXIS_LEFTX);
    if(SDL_GetGamepadButton(L.pads[i], SDL_GAMEPAD_BUTTON_DPAD_UP) || y < -16000) return 1;
    if(SDL_GetGamepadButton(L.pads[i], SDL_GAMEPAD_BUTTON_DPAD_DOWN) || y > 16000) return 2;
    if(SDL_GetGamepadButton(L.pads[i], SDL_GAMEPAD_BUTTON_DPAD_LEFT) || x < -16000) return 3;
    if(SDL_GetGamepadButton(L.pads[i], SDL_GAMEPAD_BUTTON_DPAD_RIGHT) || x > 16000) return 4;
  }
  return 0;
}

static void pollPadRepeat(void) {
  int dir = padDirection();
  Uint64 now = SDL_GetTicks();
  if(L.heldDir < 0) { if(dir == 0) L.heldDir = 0; return; }  // released since the game
  if(dir != L.heldDir) {
    L.heldDir = dir;
    if(dir) { L.usingPad = true; direction(dir - 1); L.nextRepeat = now + 380; }
  } else if(dir && now >= L.nextRepeat) {
    direction(dir - 1);
    L.nextRepeat = now + (dir <= 2 ? 110 : 180);
  }
}

// A gamepad button as the names android_input.cpp uses (-1: none).
static int padButton(Uint8 b) {
  switch(b) {
    case SDL_GAMEPAD_BUTTON_SOUTH: return 0;
    case SDL_GAMEPAD_BUTTON_EAST: return 1;
    case SDL_GAMEPAD_BUTTON_WEST: return 2;
    case SDL_GAMEPAD_BUTTON_NORTH: return 3;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: return 4;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return 5;
    case SDL_GAMEPAD_BUTTON_LEFT_STICK: return 8;
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: return 9;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: return 10;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: return 11;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: return 12;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: return 13;
    case SDL_GAMEPAD_BUTTON_START: return 14;
    case SDL_GAMEPAD_BUTTON_BACK: return 15;
    case SDL_GAMEPAD_BUTTON_LEFT_PADDLE1: return 16;   // L4
    case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1: return 17;  // R4
    case SDL_GAMEPAD_BUTTON_LEFT_PADDLE2: return 18;   // L5
    case SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2: return 19;  // R5
    default: return -1;
  }
}

static void captured(int button) {
  int a = L.capturing;
  L.capturing = -1;
  if(a < 0 || button < 0) return;
  setButton(a, button);
  saveSettings();
  buildPage();
  ui_list_select_id(&L.list, R_ACTION + a);
}

static void pointer(float x, float y, bool right) {
  if(L.dialogOpen) return;
  if(right) { goBack(); return; }
  if(L.page == P_HOME) {
    for(int f = 0; f < H_COUNT; f++) if(ui_inside(L.homeRect[f], x, y)) { L.homeFocus = f; homeActivate(f); return; }
    return;
  }
  if(L.backRect.w > 0 && ui_inside(L.backRect, x, y)) { goBack(); return; }
  if(L.page == P_BRIGHTNESS && ui_inside(L.shotRect, x, y)) { stepShot(1); return; }
  bool back = false;
  int i = ui_list_hit(&L.list, x, y, &back);
  if(i >= 0) {
    L.list.sel = i;
    const UiRow* r = &L.list.rows[i];
    if(r->kind == UI_ROW_OPTION && r->value[0] && !(r->id >= R_MOD && r->id < R_MOD + MAX_MODS)) rowActivate(r->id, back ? -1 : 1, r->id == R_BRIGHTNESS && !back && false);
    else rowActivate(r->id, 1, true);
  }
}

static void hover(float x, float y) {
  if(L.page == P_HOME) {
    for(int f = 0; f < H_COUNT; f++) if(ui_inside(L.homeRect[f], x, y)) { L.homeFocus = f; L.homeFocusShown = true; return; }
    return;
  }
  int i = ui_list_hit(&L.list, x, y, NULL);
  if(i >= 0) L.list.sel = i;
}

int main(int argc, char** argv) {
  // Steam hides the Deck's own controls (SDL sees only its virtual gamepad), and with them the
  // back buttons, which the Controls page can give actions to: see shadowed. Before any SDL
  // call (SDL keeps its own copy of the environment), and from SDL's copy too.
  unsetenv("SDL_GAMECONTROLLER_IGNORE_DEVICES");
  unsetenv("SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT");
  SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "SDL_GAMECONTROLLER_IGNORE_DEVICES");
  SDL_UnsetEnvironmentVariable(SDL_GetEnvironment(), "SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT");
  SDL_SetAppMetadata("OpenMoHAA", MOHAA_VERSION, "io.github.cricastrocoli.openmohaa");
  SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "0");
  // Desktop Mode (KDE on Wayland): on Wayland itself, which tells the screen's scaling and real
  // size (through XWayland a scaled screen looks smaller: 1423x800 for 1920x1080 at 135%).
  if(SDL_getenv("WAYLAND_DISPLAY") && !SDL_getenv("GAMESCOPE_WAYLAND_DISPLAY"))
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland,x11");
  if(!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
    SDL_Log("OpenMoHAA: %s", SDL_GetError());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "OpenMoHAA", SDL_GetError(), NULL);
    return 1;
  }
  L.lock = SDL_CreateMutex();
  L.capturing = -1;
  L.removeArmed = -1;
  if(!gd_init()) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "OpenMoHAA", strerror(errno), NULL);
    return 1;
  }
  SDL_snprintf(L.settingsPath, sizeof(L.settingsPath), "%s/launcher.txt", gd_root());
  SDL_snprintf(L.gammaPath, sizeof(L.gammaPath), "%s/gamma.txt", gd_root());
  readScreen();
  testRun = SDL_getenv("MOHAA_SHOT") != NULL;
  // Game Mode runs everything under gamescope (Desktop Mode, even started from Steam, doesn't).
  L.gameMode = SDL_getenv("GAMESCOPE_WAYLAND_DISPLAY") || SDL_getenv("MOHAA_GAMEMODE") ||
               (SDL_getenv("XDG_CURRENT_DESKTOP") && strcmp(SDL_getenv("XDG_CURRENT_DESKTOP"), "gamescope") == 0);
  loadSettings();
  refreshInstalled();
  steamCheck();
  if(!testRun) shortcutCheck();
  updateStart(argc, argv);
  L.homeFocus = H_PLAY;

  Uint64 flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
  if(L.gameMode) flags |= SDL_WINDOW_FULLSCREEN;
  // MOHAA_SHOT=out.bmp draws into a picture with no window and quits (MOHAA_PAGE=n,
  // MOHAA_FOCUS=n, MOHAA_PAD=1, MOHAA_SIZE=WxH): for checking the layout without a display.
  SDL_Surface* shotSurface = NULL;
  const char* shotPath = SDL_getenv("MOHAA_SHOT");
  if(shotPath) {
    int sw = 1280, sh = 800;
    if(SDL_getenv("MOHAA_SIZE")) sscanf(SDL_getenv("MOHAA_SIZE"), "%dx%d", &sw, &sh);
    shotSurface = SDL_CreateSurface(sw, sh, SDL_PIXELFORMAT_XRGB8888);
    L.renderer = shotSurface ? SDL_CreateSoftwareRenderer(shotSurface) : NULL;
    if(L.renderer == NULL) return 1;
  } else if(!SDL_CreateWindowAndRenderer("OpenMoHAA", 1280, 800, flags, &L.window, &L.renderer)) {
    SDL_Log("OpenMoHAA: %s", SDL_GetError());
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "OpenMoHAA", SDL_GetError(), NULL);
    return 1;
  }
  if(L.window) SDL_SetWindowMinimumSize(L.window, 640, 400);
  SDL_SetRenderVSync(L.renderer, 1);
  SDL_SetRenderDrawBlendMode(L.renderer, SDL_BLENDMODE_BLEND);
  ui_init(L.renderer);
  loadBackground();
  if(!anyInstalled()) L.homeFocus = H_PLAY;

  if(shotPath && SDL_getenv("MOHAA_CREDITS")) {  // a picture of the credits screen
    showCredits();
    SDL_SaveBMP(shotSurface, shotPath);
    return 0;
  }
  if(SDL_getenv("MOHAA_PAGE")) showPage((Page) SDL_atoi(SDL_getenv("MOHAA_PAGE")));
  if(SDL_getenv("MOHAA_FOCUS")) {
    L.homeFocus = L.list.sel = SDL_atoi(SDL_getenv("MOHAA_FOCUS"));
    L.homeFocusShown = true;
  }
  if(SDL_getenv("MOHAA_PAD")) { L.usingPad = true; L.homeFocusShown = true; }
  // MOHAA_INSTALL=setup.exe / MOHAA_COPY=folder: install that way (with MOHAA_SHOT: the picture
  // is taken when it ends).
  if(SDL_getenv("MOHAA_INSTALL")) startInstall(SDL_getenv("MOHAA_INSTALL"));
  if(SDL_getenv("MOHAA_COPY")) startCopy(SDL_getenv("MOHAA_COPY"));
  bool installing = SDL_getenv("MOHAA_INSTALL") || SDL_getenv("MOHAA_COPY");
  int frames = 0;
  bool running = true;
  while(running) {
    SDL_Event e;
    while(SDL_PollEvent(&e)) {
      SDL_ConvertEventToRenderCoordinates(L.renderer, &e);
      if((e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && shadowed(e.gaxis.which))
         || ((e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_UP)
             && shadowed(e.gbutton.which) && !backButton(e.gbutton.button))) continue;
      switch(e.type) {
        case SDL_EVENT_QUIT: running = false; break;
        case SDL_EVENT_GAMEPAD_ADDED: openPad(e.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_REMOVED: closePad(e.gdevice.which); break;
        case SDL_EVENT_GAMEPAD_AXIS_MOTION:
          // Triggers for the button being chosen on the Controls page.
          if(L.capturing >= 0 && e.gaxis.value > 20000) {
            if(e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) captured(6);
            else if(e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) captured(7);
          }
          break;
        case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
          if(L.dialogOpen) break;
          L.usingPad = true;
          L.homeFocusShown = true;
          if(L.capturing >= 0) {
            int b = padButton(e.gbutton.button);
            if(b >= 0) captured(b);
            break;
          }
          switch(e.gbutton.button) {
            case SDL_GAMEPAD_BUTTON_SOUTH: choose(); break;
            case SDL_GAMEPAD_BUTTON_EAST: goBack(); break;
            case SDL_GAMEPAD_BUTTON_WEST: removeSelectedMod(); break;
            case SDL_GAMEPAD_BUTTON_START: if(L.page == P_HOME && anyInstalled()) play(); break;
            case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: shoulder(-1); break;
            case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: shoulder(1); break;
          }
          break;
        case SDL_EVENT_KEY_DOWN:
          if(L.dialogOpen) break;
          L.usingPad = false;
          L.keyboardUsed = true;
          if(L.capturing >= 0) { if(e.key.key == SDLK_ESCAPE) L.capturing = -1; break; }
          switch(e.key.key) {
            case SDLK_UP: direction(0); break;
            case SDLK_DOWN: direction(1); break;
            case SDLK_LEFT: direction(2); break;
            case SDLK_RIGHT: direction(3); break;
            case SDLK_TAB: direction((e.key.mod & SDL_KMOD_SHIFT) ? 0 : 1); break;
            case SDLK_PAGEUP: shoulder(-1); break;
            case SDLK_PAGEDOWN: shoulder(1); break;
            case SDLK_DELETE: removeSelectedMod(); break;
            case SDLK_RETURN: case SDLK_KP_ENTER: case SDLK_SPACE: L.homeFocusShown = true; choose(); break;
            case SDLK_ESCAPE: case SDLK_BACKSPACE: goBack(); break;
          }
          break;
        case SDL_EVENT_MOUSE_MOTION:
          if(L.touchDown) {
            float dy = e.motion.y - L.touchY;
            if(SDL_fabsf(dy) > dp(10)) L.touchDragged = true;
            if(L.touchDragged && L.page != P_HOME) { L.list.freeScroll = true; L.list.scroll = L.touchScroll - dy; }
            break;
          }
          if(e.motion.which != SDL_TOUCH_MOUSEID && (SDL_fabsf(e.motion.xrel) + SDL_fabsf(e.motion.yrel)) > 1) {
            L.usingPad = false;
            hover(e.motion.x, e.motion.y);
          }
          break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
          if(e.button.button == SDL_BUTTON_LEFT) {
            L.touchDown = true;
            L.touchDragged = false;
            L.touchY = e.button.y;
            L.touchScroll = L.list.scroll;
          } else if(e.button.button == SDL_BUTTON_RIGHT) {
            pointer(e.button.x, e.button.y, true);
          }
          break;
        case SDL_EVENT_MOUSE_BUTTON_UP:
          if(e.button.button == SDL_BUTTON_LEFT && L.touchDown) {
            L.touchDown = false;
            if(!L.touchDragged) { L.usingPad = false; pointer(e.button.x, e.button.y, false); }
          }
          break;
        case SDL_EVENT_MOUSE_WHEEL:
          if(L.page != P_HOME && L.page != P_BRIGHTNESS) ui_list_wheel(&L.list, -e.wheel.y * dp(40));
          break;
        case SDL_EVENT_DROP_FILE:
          // A dropped GOG installer or mod.
          if(e.drop.data) {
            if(SDL_strcasestr(e.drop.data, ".exe")) startInstall(e.drop.data);
            else if(SDL_strcasestr(e.drop.data, ".pk3")) { static char p[1][1024]; SDL_strlcpy(p[0], e.drop.data, 1024); L.modsGame = get("game", 0); importMods(p, 1); }
          }
          break;
      }
    }
    handlePicked();
    updatePoll();
    if(SDL_GetAtomicInt(&U.state) == UP_DOWNLOADING && L.page == P_UPDATE) buildPage();  // the progress
    if(SDL_GetAtomicInt(&U.state) == UP_FAILED) {
      SDL_SetAtomicInt(&U.state, UP_IDLE);
      note(false, S(S_update_failed));
      char page[200];
      SDL_snprintf(page, sizeof(page), "%s%s", UPDATE_PAGE, U.tag);
      openLink(page);
      if(L.page == P_UPDATE) buildPage();
    }
    if(SDL_GetAtomicInt(&U.state) == UP_READY) {
      // In place: start the new version (same process, so Steam still sees the game running).
      char msg[200];
      SDL_snprintf(msg, sizeof(msg), S(S_update_restarting), U.tag[0] == 'v' ? U.tag + 1 : U.tag);
      note(true, msg);
      present();
      SDL_Delay(800);
      saveSettings();
      for(int i = 0; i < 4; i++) if(L.pads[i]) SDL_CloseGamepad(L.pads[i]);
      ui_quit();
      SDL_Quit();
      unsetenv("MOHAA_UPDATE_START");  // (testing: once)
      execv(L.exe, U.argv);
      _exit(1);
    }
    GdJob j = gd_job();
    if(j.done) { L.jobWasRunning = false; jobFinished(); }
    if(!L.dialogOpen) pollPadRepeat();
    drawAll();
    if(shotPath && !installing && ++frames == 20) {
      SDL_FlushRenderer(L.renderer);
      SDL_SaveBMP(shotSurface, shotPath);
      running = false;
    }
    if(shotPath && installing && !gd_job().running && !L.jobWasRunning && ++frames > 5) {
      SDL_FlushRenderer(L.renderer);
      SDL_SaveBMP(shotSurface, shotPath);
      running = false;
    }
    SDL_RenderPresent(L.renderer);
    if(shotPath) SDL_Delay(30);
  }
  saveSettings();
  freeShots();
  for(int i = 0; i < 4; i++) if(L.pads[i]) SDL_CloseGamepad(L.pads[i]);
  ui_quit();
  if(shotSurface) SDL_DestroySurface(shotSurface);
  SDL_Quit();
  return 0;
}

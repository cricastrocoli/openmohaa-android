// The game's files on the Steam Deck (Linux), as GameData.java and GogInstaller.java on Android:
// where they go, what is there, installing them from the GOG installer or a game folder, mods,
// saved games and pictures from them.
//
// Everything lives under one folder, the root (~/.local/share/OpenMoHAA, or under
// $XDG_DATA_HOME): game/ holds each game's data folder (main, mainta, maintt), home/ the
// player's settings, saves and mods (home/main, home/mainta, home/maintt), the engine's
// fs_basepath and fs_homepath.
#ifndef MOHAA_GAMEDATA_H
#define MOHAA_GAMEDATA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define GD_GAMES 3
extern const char* const gd_folders[GD_GAMES];  // main, mainta, maintt

bool gd_init(void);  // makes the folders; false if the root can't be made
const char* gd_root(void);
const char* gd_game_dir(void);
const char* gd_home_dir(void);

// Which games are installed (their data folder has its first pak).
void gd_installed(bool have[GD_GAMES]);
uint64_t gd_size(const char* path);  // bytes under a folder

// GOG installers (setup_medal_of_honor*.exe) in Downloads, on the Desktop or in the home
// folder, newest first; and Medal of Honor folders installed elsewhere (Heroic, Lutris, Wine,
// ~/Games): a folder with main/pak0.pk3 in it. Returns how many (at most max).
int gd_find_installers(char out[][1024], int max);
int gd_find_folders(char out[][1024], int max);

// A job in the background (installing, copying): poll it each frame.
typedef struct {
  bool running;
  int percent;  // -1: no measure yet
  bool done;    // finished since the last gd_job_take
  bool good;
  char message[512];  // the result, or an error (the launcher's strings name the common ones)
  int error;          // GD_ERR_*
} GdJob;
enum { GD_OK, GD_ERR_NOFILES, GD_ERR_MISSING, GD_ERR_NOSPACE, GD_ERR_OTHER };
bool gd_start_gog(const char* setupExe, const char* innoextract);
bool gd_start_copy(const char* folder);
GdJob gd_job(void);
void gd_job_take(void);  // done -> false

// Mods: home/<game>/*.pk3 and groups (<mod>.modgroup naming their .pk3 files), ".off" when off.
typedef struct {
  char path[1024];
  char name[256];
  bool on;
  int groupSize;  // 0 for a single .pk3
} GdMod;
int gd_mods(int game, GdMod* out, int max);
bool gd_mod_set(const GdMod* m, bool on);
bool gd_mod_remove(const GdMod* m);
// Installs .pk3 files and .zip files (with .pk3 files, or game folders inside). Returns the
// number installed, -1 with nothing usable; why gets an error.
int gd_import_mods(const char* const* paths, int count, int game, char* why, size_t whySize);

// Saved games: imports .sav/.ssv/.tga files or a .zip of them (OpenMoHAA Android's export);
// r = {imported, already here, per game...}. False with nothing found.
bool gd_import_saves(const char* const* paths, int count, int game, int r[2 + GD_GAMES], char* why, size_t whySize);
int gd_export_saves(const char* zipPath, char* why, size_t whySize);  // saves written, -1 error
bool gd_has_saves(void);

// Pictures (RGBA, free with SDL_free): a random briefing picture from the player's own Allied
// Assault files, and the pictures saved with the game's saves (newest first, briefings left
// out) with their file times.
uint8_t* gd_briefing_picture(int* w, int* h);
int gd_save_pictures(int game, char out[][1024], int64_t* times, int max);
uint8_t* gd_load_tga(const char* path, int* w, int* h);

#endif

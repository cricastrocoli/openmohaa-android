// The game's files on the Steam Deck: see gamedata.h. Ported from the Android app's
// GameData.java and GogInstaller.java.

#define _GNU_SOURCE
#include "gamedata.h"

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include <SDL3/SDL.h>

#include "../third_party/miniz/miniz.h"
#include "../third_party/stb/stb_image.h"

const char* const gd_folders[GD_GAMES] = {"main", "mainta", "maintt"};
// A file each game's folder must have (compared without case).
static const char* const kRequired[GD_GAMES] = {"pak0.pk3", "pak1.pk3", "pak1.pk3"};

static char gRoot[1024], gGame[1100], gHome[1100];

const char* gd_root(void) { return gRoot; }
const char* gd_game_dir(void) { return gGame; }
const char* gd_home_dir(void) { return gHome; }

static bool isDir(const char* p) {
  struct stat st;
  return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static bool isFile(const char* p) {
  struct stat st;
  return stat(p, &st) == 0 && S_ISREG(st.st_mode);
}

static bool makeDirs(const char* path) {
  char p[1100];
  snprintf(p, sizeof(p), "%s", path);
  for(char* s = p + 1; *s; s++) {
    if(*s != '/') continue;
    *s = 0;
    mkdir(p, 0755);
    *s = '/';
  }
  return mkdir(p, 0755) == 0 || errno == EEXIST;
}

static bool endsWith(const char* s, const char* end) {
  size_t a = strlen(s), b = strlen(end);
  return a >= b && strcasecmp(s + a - b, end) == 0;
}

bool gd_init(void) {
  // OPENMOHAA_ROOT: another folder (for testing).
  const char* env = getenv("OPENMOHAA_ROOT");
  const char* data = getenv("XDG_DATA_HOME");
  const char* home = getenv("HOME");
  if(env && env[0]) snprintf(gRoot, sizeof(gRoot), "%s", env);
  else if(data && data[0] == '/') snprintf(gRoot, sizeof(gRoot), "%s/OpenMoHAA", data);
  else snprintf(gRoot, sizeof(gRoot), "%s/.local/share/OpenMoHAA", home ? home : "/tmp");
  snprintf(gGame, sizeof(gGame), "%s/game", gRoot);
  snprintf(gHome, sizeof(gHome), "%s/home", gRoot);
  bool ok = makeDirs(gGame) && makeDirs(gHome);
  for(int g = 0; g < GD_GAMES; g++) {
    char p[1200];
    snprintf(p, sizeof(p), "%s/%s", gHome, gd_folders[g]);
    makeDirs(p);
  }
  return ok;
}

// A child of dir named like name (without case): its path in out.
static bool findChild(const char* dir, const char* name, char* out, size_t size) {
  DIR* d = opendir(dir);
  if(d == NULL) return false;
  struct dirent* e;
  bool found = false;
  while(!found && (e = readdir(d))) {
    if(strcasecmp(e->d_name, name) == 0) {
      snprintf(out, size, "%s/%s", dir, e->d_name);
      found = true;
    }
  }
  closedir(d);
  return found;
}

void gd_installed(bool have[GD_GAMES]) {
  for(int g = 0; g < GD_GAMES; g++) {
    char dir[1200], pak[1300];
    snprintf(dir, sizeof(dir), "%s/%s", gGame, gd_folders[g]);
    have[g] = findChild(dir, kRequired[g], pak, sizeof(pak));
  }
}

uint64_t gd_size(const char* path) {
  struct stat st;
  if(lstat(path, &st) != 0) return 0;
  if(!S_ISDIR(st.st_mode)) return S_ISREG(st.st_mode) ? (uint64_t) st.st_size : 0;
  uint64_t total = 0;
  DIR* d = opendir(path);
  if(d == NULL) return 0;
  struct dirent* e;
  while((e = readdir(d))) {
    if(strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
    char p[2048];
    snprintf(p, sizeof(p), "%s/%s", path, e->d_name);
    total += gd_size(p);
  }
  closedir(d);
  return total;
}

static void deleteTree(const char* path) {
  struct stat st;
  if(lstat(path, &st) != 0) return;
  if(S_ISDIR(st.st_mode)) {
    DIR* d = opendir(path);
    if(d) {
      struct dirent* e;
      while((e = readdir(d))) {
        if(strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
        char p[2048];
        snprintf(p, sizeof(p), "%s/%s", path, e->d_name);
        deleteTree(p);
      }
      closedir(d);
    }
    rmdir(path);
  } else {
    unlink(path);
  }
}

static uint64_t freeSpace(const char* path) {
  struct statvfs s;
  if(statvfs(path, &s) != 0) return UINT64_MAX;
  return (uint64_t) s.f_bavail * s.f_frsize;
}

// ---- Finding the game ----------------------------------------------------------------------

typedef struct {
  char path[1024];
  int64_t time;
} Found;

static int newestFirst(const void* a, const void* b) {
  int64_t x = ((const Found*) a)->time, y = ((const Found*) b)->time;
  return x < y ? 1 : x > y ? -1 : 0;
}

int gd_find_installers(char out[][1024], int max) {
  const char* home = getenv("HOME");
  if(home == NULL) return 0;
  static const char* const places[] = {"Downloads", "Desktop", "", "Games"};
  Found found[32];
  int n = 0;
  for(size_t i = 0; i < SDL_arraysize(places); i++) {
    char dir[1100];
    snprintf(dir, sizeof(dir), "%s/%s", home, places[i]);
    DIR* d = opendir(dir);
    if(d == NULL) continue;
    struct dirent* e;
    while((e = readdir(d)) && n < (int) SDL_arraysize(found)) {
      // GOG's name: setup_medal_of_honor_allied_assault_war_chest_2.40_(…).exe
      if(strncasecmp(e->d_name, "setup_medal_of_honor", 20) != 0 || !endsWith(e->d_name, ".exe")) continue;
      snprintf(found[n].path, sizeof(found[n].path), "%s/%s", dir, e->d_name);
      struct stat st;
      if(stat(found[n].path, &st) != 0 || !S_ISREG(st.st_mode)) continue;
      found[n].time = st.st_mtime;
      n++;
    }
    closedir(d);
  }
  qsort(found, n, sizeof(Found), newestFirst);
  int count = 0;
  for(int i = 0; i < n && count < max; i++) snprintf(out[count++], 1024, "%s", found[i].path);
  return count;
}

// A Medal of Honor folder: main/ with pak0.pk3 in it, and not our own.
static bool isGameFolder(const char* dir) {
  char main[1200], pak[1300];
  if(!findChild(dir, "main", main, sizeof(main)) || !isDir(main)) return false;
  if(!findChild(main, "pak0.pk3", pak, sizeof(pak))) return false;
  return strncmp(dir, gRoot, strlen(gRoot)) != 0;
}

static void searchFolders(const char* dir, int depth, Found* found, int* n, int max) {
  if(*n >= max) return;
  if(isGameFolder(dir)) {
    struct stat st;
    snprintf(found[*n].path, sizeof(found[0].path), "%s", dir);
    found[*n].time = stat(dir, &st) == 0 ? st.st_mtime : 0;
    (*n)++;
    return;
  }
  if(depth <= 0) return;
  DIR* d = opendir(dir);
  if(d == NULL) return;
  struct dirent* e;
  int seen = 0;
  while((e = readdir(d)) && *n < max && seen++ < 400) {
    if(e->d_name[0] == '.') continue;
    if(e->d_type != DT_DIR && e->d_type != DT_UNKNOWN && e->d_type != DT_LNK) continue;
    char p[2048];
    snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
    if(!isDir(p)) continue;
    searchFolders(p, depth - 1, found, n, max);
  }
  closedir(d);
}

int gd_find_folders(char out[][1024], int max) {
  const char* home = getenv("HOME");
  if(home == NULL) return 0;
  Found found[16];
  int n = 0;
  // Heroic and Lutris install under ~/Games; Wine under ~/.wine; memory cards under /run/media.
  struct { const char* sub; int depth; } places[] = {
    {"Games", 3}, {".wine/drive_c", 4}, {".local/share/Steam/steamapps/compatdata", 6},
  };
  for(size_t i = 0; i < SDL_arraysize(places); i++) {
    char dir[1200];
    snprintf(dir, sizeof(dir), "%s/%s", home, places[i].sub);
    if(isDir(dir) && i < 2) searchFolders(dir, places[i].depth, found, &n, (int) SDL_arraysize(found));
  }
  searchFolders("/run/media", 4, found, &n, (int) SDL_arraysize(found));
  qsort(found, n, sizeof(Found), newestFirst);
  int count = 0;
  for(int i = 0; i < n && count < max; i++) snprintf(out[count++], 1024, "%s", found[i].path);
  return count;
}

// ---- Jobs ----------------------------------------------------------------------------------

static SDL_Mutex* jobLock;
static GdJob job;
static char jobArg[1024], jobTool[1024];

GdJob gd_job(void) {
  if(jobLock == NULL) return job;
  SDL_LockMutex(jobLock);
  GdJob j = job;
  SDL_UnlockMutex(jobLock);
  return j;
}

void gd_job_take(void) {
  if(jobLock) SDL_LockMutex(jobLock);
  job.done = false;
  if(jobLock) SDL_UnlockMutex(jobLock);
}

static void jobProgress(int percent) {
  SDL_LockMutex(jobLock);
  job.percent = percent;
  SDL_UnlockMutex(jobLock);
}

static void jobFinish(int error, const char* message) {
  SDL_LockMutex(jobLock);
  job.running = false;
  job.done = true;
  job.good = error == GD_OK;
  job.error = error;
  snprintf(job.message, sizeof(job.message), "%s", message ? message : "");
  SDL_UnlockMutex(jobLock);
}

static bool jobBegin(SDL_ThreadFunction fn, const char* arg, const char* tool) {
  if(jobLock == NULL) jobLock = SDL_CreateMutex();
  SDL_LockMutex(jobLock);
  if(job.running) {
    SDL_UnlockMutex(jobLock);
    return false;
  }
  memset(&job, 0, sizeof(job));
  job.running = true;
  job.percent = -1;
  SDL_UnlockMutex(jobLock);
  snprintf(jobArg, sizeof(jobArg), "%s", arg);
  snprintf(jobTool, sizeof(jobTool), "%s", tool ? tool : "");
  SDL_Thread* t = SDL_CreateThread(fn, "gamedata", NULL);
  if(t == NULL) {
    jobFinish(GD_ERR_OTHER, SDL_GetError());
    return false;
  }
  SDL_DetachThread(t);
  return true;
}

// Moves a folder's contents over another's (the same disk: renames, no copying).
static bool moveTree(const char* from, const char* to) {
  if(!isDir(to)) {
    char parent[1100];
    snprintf(parent, sizeof(parent), "%s", to);
    char* slash = strrchr(parent, '/');
    if(slash) { *slash = 0; makeDirs(parent); }
    if(rename(from, to) == 0) return true;
  }
  if(!makeDirs(to)) return false;
  DIR* d = opendir(from);
  if(d == NULL) return false;
  bool ok = true;
  struct dirent* e;
  while((e = readdir(d))) {
    if(strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
    char a[2048], b[2048];
    snprintf(a, sizeof(a), "%s/%s", from, e->d_name);
    snprintf(b, sizeof(b), "%s/%s", to, e->d_name);
    if(isDir(a)) ok = moveTree(a, b) && ok;
    else { unlink(b); ok = rename(a, b) == 0 && ok; }
  }
  closedir(d);
  return ok;
}

// A folder somewhere under dir named name (without case), breadth first.
static bool findBelow(const char* dir, const char* name, int depth, char* out, size_t size) {
  if(findChild(dir, name, out, size) && isDir(out)) return true;
  if(depth <= 0) return false;
  DIR* d = opendir(dir);
  if(d == NULL) return false;
  struct dirent* e;
  bool found = false;
  while(!found && (e = readdir(d))) {
    if(strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
    char p[2048];
    snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
    if(isDir(p)) found = findBelow(p, name, depth - 1, out, size);
  }
  closedir(d);
  return found;
}

// Runs a program with its output (stdout and stderr) read line by line into lines (the last
// ones, joined by '\n'); while it runs, tick is called about three times a second.
static int runProgram(char* const* argv, char* lines, size_t linesSize, void (*tick)(void)) {
  int pipefd[2];
  if(pipe(pipefd) != 0) return -1;
  pid_t pid = fork();
  if(pid < 0) { close(pipefd[0]); close(pipefd[1]); return -1; }
  if(pid == 0) {
    dup2(pipefd[1], 1);
    dup2(pipefd[1], 2);
    close(pipefd[0]);
    close(pipefd[1]);
    int null = open("/dev/null", O_RDONLY);
    if(null >= 0) dup2(null, 0);
    execv(argv[0], argv);
    _exit(127);
  }
  close(pipefd[1]);
  fcntl(pipefd[0], F_SETFL, O_NONBLOCK);
  if(lines) lines[0] = 0;
  char buf[4096];
  int status = -1;
  bool open_ = true;
  for(;;) {
    if(open_) {
      ssize_t r;
      while((r = read(pipefd[0], buf, sizeof(buf) - 1)) > 0) {
        buf[r] = 0;
        if(lines) {
          // Keep the end.
          size_t have = strlen(lines), add = (size_t) r;
          if(have + add >= linesSize) {
            size_t drop = have + add - linesSize + 1;
            if(drop > have) drop = have;
            memmove(lines, lines + drop, have - drop + 1);
          }
          strncat(lines, buf, linesSize - strlen(lines) - 1);
        }
      }
      if(r == 0) open_ = false;
    }
    pid_t w = waitpid(pid, &status, WNOHANG);
    if(w == pid) break;
    if(tick) tick();
    SDL_Delay(300);
  }
  // What was still in the pipe.
  ssize_t r;
  while(open_ && (r = read(pipefd[0], buf, sizeof(buf) - 1)) > 0) {
    buf[r] = 0;
    if(lines && strlen(lines) + r < linesSize) strcat(lines, buf);
  }
  close(pipefd[0]);
  return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

static char gogOut[1200];
static uint64_t gogTotal;

static void gogTick(void) {
  uint64_t done = gd_size(gogOut);
  if(gogTotal > 0) jobProgress((int) SDL_min(99, done * 100 / gogTotal));
}

// The last meaningful words innoextract said.
static int gogFailure(const char* out, char* msg, size_t size) {
  msg[0] = 0;
  const char* p = out;
  int error = GD_ERR_OTHER;
  while(*p) {
    const char* nl = strchr(p, '\n');
    size_t n = nl ? (size_t) (nl - p) : strlen(p);
    char line[600];
    snprintf(line, sizeof(line), "%.*s", (int) SDL_min(n, sizeof(line) - 1), p);
    char* t = line;
    while(*t == ' ') t++;
    if(*t && strncmp(t, "- ", 2) != 0) {
      if(strcasestr(t, ".bin") && (strcasestr(t, "not found") || strcasestr(t, "could not open") || strcasestr(t, "missing")))
        error = GD_ERR_MISSING;
      snprintf(msg, size, "%s", t);
    }
    p += n;
    if(*p) p++;
  }
  return error;
}

static int SDLCALL gogThread(void* unused) {
  (void) unused;
  char setup[1024], tool[1024];
  snprintf(setup, sizeof(setup), "%s", jobArg);
  snprintf(tool, sizeof(tool), "%s", jobTool);
  static char out[16384];
  // What there is to take out, and its size.
  char* list[] = {tool, "--list-sizes", "-s", "-I", "main", "-I", "mainta", "-I", "maintt", setup, NULL};
  int rc = runProgram(list, out, sizeof(out), NULL);
  char msg[600];
  if(rc != 0) {
    int err = gogFailure(out, msg, sizeof(msg));
    jobFinish(err, msg[0] ? msg : "innoextract");
    return 0;
  }
  uint64_t total = 0;
  int files = 0;
  for(char* p = out; *p; ) {
    char* nl = strchr(p, '\n');
    if(nl) *nl = 0;
    char* end;
    unsigned long long v = strtoull(p, &end, 10);
    if(end != p && *end == ' ') { total += v; files++; }
    p = nl ? nl + 1 : p + strlen(p);
  }
  if(files == 0) { jobFinish(GD_ERR_NOFILES, ""); return 0; }
  if(freeSpace(gGame) < total + (64ull << 20)) {
    snprintf(msg, sizeof(msg), "%.1f GB", total / 1e9);
    jobFinish(GD_ERR_NOSPACE, msg);
    return 0;
  }
  // Take it out into a folder of its own (names in lowercase: the engine looks files up by
  // their lowercase names on Linux), watching how much is written.
  snprintf(gogOut, sizeof(gogOut), "%s/.gog-import", gGame);
  deleteTree(gogOut);
  makeDirs(gogOut);
  gogTotal = total;
  char* extract[] = {tool, "-e", "-L", "-p", "0", "-c", "0", "-d", gogOut, "-I", "main", "-I", "mainta", "-I", "maintt", setup, NULL};
  rc = runProgram(extract, out, sizeof(out), gogTick);
  if(rc != 0) {
    int err = gogFailure(out, msg, sizeof(msg));
    deleteTree(gogOut);
    jobFinish(err, msg[0] ? msg : "innoextract");
    return 0;
  }
  int moved = 0;
  for(int g = 0; g < GD_GAMES; g++) {
    char from[2048], to[1200];
    if(!findBelow(gogOut, gd_folders[g], 3, from, sizeof(from))) continue;
    snprintf(to, sizeof(to), "%s/%s", gGame, gd_folders[g]);
    if(moveTree(from, to)) moved++;
  }
  deleteTree(gogOut);
  jobFinish(moved ? GD_OK : GD_ERR_NOFILES, "");
  return 0;
}

bool gd_start_gog(const char* setupExe, const char* innoextract) {
  return jobBegin(gogThread, setupExe, innoextract);
}

// Copying a game folder: its data folders, names in lowercase.
static uint64_t copyTotal, copyDone;

static bool copyFile(const char* from, const char* to) {
  FILE* in = fopen(from, "rb");
  if(in == NULL) return false;
  FILE* out = fopen(to, "wb");
  if(out == NULL) { fclose(in); return false; }
  static char buf[1 << 20];
  size_t n;
  bool ok = true;
  while((n = fread(buf, 1, sizeof(buf), in)) > 0) {
    if(fwrite(buf, 1, n, out) != n) { ok = false; break; }
    copyDone += n;
    if(copyTotal) jobProgress((int) SDL_min(99, copyDone * 100 / copyTotal));
  }
  fclose(in);
  if(fclose(out) != 0) ok = false;
  return ok;
}

static void lower(char* s) { for(; *s; s++) *s = (char) tolower((unsigned char) *s); }

static bool copyTree(const char* from, const char* to) {
  if(!makeDirs(to)) return false;
  DIR* d = opendir(from);
  if(d == NULL) return false;
  bool ok = true;
  struct dirent* e;
  while(ok && (e = readdir(d))) {
    if(strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) continue;
    char a[2048], name[512], b[2600];
    snprintf(a, sizeof(a), "%s/%s", from, e->d_name);
    snprintf(name, sizeof(name), "%s", e->d_name);
    lower(name);
    snprintf(b, sizeof(b), "%s/%s", to, name);
    if(isDir(a)) ok = copyTree(a, b);
    else if(isFile(a)) ok = copyFile(a, b);
  }
  closedir(d);
  return ok;
}

static int SDLCALL copyThread(void* unused) {
  (void) unused;
  char src[1024];
  snprintf(src, sizeof(src), "%s", jobArg);
  char from[GD_GAMES][2048];
  bool have[GD_GAMES];
  copyTotal = copyDone = 0;
  int count = 0;
  for(int g = 0; g < GD_GAMES; g++) {
    have[g] = findBelow(src, gd_folders[g], 2, from[g], sizeof(from[g]));
    if(have[g]) { copyTotal += gd_size(from[g]); count++; }
  }
  if(count == 0) { jobFinish(GD_ERR_NOFILES, ""); return 0; }
  if(freeSpace(gGame) < copyTotal + (64ull << 20)) {
    char msg[64];
    snprintf(msg, sizeof(msg), "%.1f GB", copyTotal / 1e9);
    jobFinish(GD_ERR_NOSPACE, msg);
    return 0;
  }
  for(int g = 0; g < GD_GAMES; g++) {
    if(!have[g]) continue;
    char to[1200];
    snprintf(to, sizeof(to), "%s/%s", gGame, gd_folders[g]);
    if(!copyTree(from[g], to)) {
      jobFinish(GD_ERR_OTHER, strerror(errno));
      return 0;
    }
  }
  jobFinish(GD_OK, "");
  return 0;
}

bool gd_start_copy(const char* folder) { return jobBegin(copyThread, folder, NULL); }

// ---- Mods ----------------------------------------------------------------------------------

#define OFF ".off"
#define GROUP ".modgroup"

static void modsDir(int game, char* out, size_t size) { snprintf(out, size, "%s/%s", gHome, gd_folders[game]); }

static bool isGroup(const char* name) { return endsWith(name, GROUP) || endsWith(name, GROUP OFF); }

// A group's .pk3 names, one per line in the file.
static int groupMembers(const char* path, char names[][256], int max) {
  char* text = SDL_LoadFile(path, NULL);
  if(text == NULL) return 0;
  int n = 0;
  for(char* line = strtok(text, "\r\n"); line && n < max; line = strtok(NULL, "\r\n")) {
    while(*line == ' ' || *line == '\t') line++;
    if(*line && !strchr(line, '/')) snprintf(names[n++], 256, "%s", line);
  }
  SDL_free(text);
  return n;
}

static void modName(const char* file, char* out, size_t size) {
  snprintf(out, size, "%s", file);
  if(endsWith(out, OFF)) out[strlen(out) - strlen(OFF)] = 0;
  if(endsWith(out, GROUP)) out[strlen(out) - strlen(GROUP)] = 0;
}

static int byName(const void* a, const void* b) { return strcasecmp(((const GdMod*) a)->name, ((const GdMod*) b)->name); }

int gd_mods(int game, GdMod* out, int max) {
  char dir[1200];
  modsDir(game, dir, sizeof(dir));
  DIR* d = opendir(dir);
  if(d == NULL) return 0;
  static char grouped[256][256];
  int ngrouped = 0, n = 0;
  struct dirent* e;
  while((e = readdir(d)) && n < max) {
    if(!isGroup(e->d_name)) continue;
    GdMod* m = &out[n++];
    snprintf(m->path, sizeof(m->path), "%s/%s", dir, e->d_name);
    modName(e->d_name, m->name, sizeof(m->name));
    m->on = !endsWith(e->d_name, OFF);
    static char names[64][256];
    m->groupSize = groupMembers(m->path, names, 64);
    for(int i = 0; i < m->groupSize && ngrouped < 256; i++) snprintf(grouped[ngrouped++], 256, "%s", names[i]);
  }
  rewinddir(d);
  while((e = readdir(d)) && n < max) {
    if(!endsWith(e->d_name, ".pk3") && !endsWith(e->d_name, ".pk3" OFF)) continue;
    char name[256];
    modName(e->d_name, name, sizeof(name));
    bool inGroup = false;
    for(int i = 0; i < ngrouped && !inGroup; i++) inGroup = strcasecmp(grouped[i], name) == 0;
    if(inGroup) continue;
    GdMod* m = &out[n++];
    snprintf(m->path, sizeof(m->path), "%s/%s", dir, e->d_name);
    snprintf(m->name, sizeof(m->name), "%s", name);
    m->on = !endsWith(e->d_name, OFF);
    m->groupSize = 0;
  }
  closedir(d);
  qsort(out, n, sizeof(GdMod), byName);
  return n;
}

// Whether a .pk3 is listed by a group other than this one (NULL: by any), or by one that is on.
// Versions up to 2.5.1 let two mods share a file of the same name.
static bool inOtherGroup(const char* dir, const char* pk3, const char* group, bool onlyOn) {
  DIR* d = opendir(dir);
  if(d == NULL) return false;
  bool found = false;
  struct dirent* e;
  while(!found && (e = readdir(d))) {
    if(!isGroup(e->d_name) || (onlyOn && endsWith(e->d_name, OFF))) continue;
    char name[256], path[1600];
    modName(e->d_name, name, sizeof(name));
    if(group && strcasecmp(name, group) == 0) continue;
    snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
    static char names[64][256];
    int n = groupMembers(path, names, 64);
    for(int i = 0; i < n && !found; i++) found = strcasecmp(names[i], pk3) == 0;
  }
  closedir(d);
  return found;
}

// The name a mod's .pk3 goes in under: its own, or "name~2.pk3" (~3...) when that one is another
// mod's, which must be neither overwritten nor removed with this one. The engine reads "~2" after
// the plain name, so the mod installed last still wins. Installing the same mod again updates its
// files: a group's by the names it had (before), a single .pk3 by its name.
static void storedName(const char* dir, const char* name, const char* group, char before[][256], int nbefore,
                       char* out, size_t size) {
  int stem = (int) strlen(name) - 4;
  for(int i = 0; group && i < nbefore; i++) {
    const char* m = before[i];
    int l = (int) strlen(m) - 4, k = l;  // m without ".pk3", then without "~2" too
    while(k > 0 && isdigit((unsigned char) m[k - 1])) k--;
    bool numbered = k < l && k > 0 && m[k - 1] == '~' && k - 1 == stem && strncasecmp(m, name, stem) == 0;
    if((strcasecmp(m, name) == 0 || numbered) && !inOtherGroup(dir, m, group, false)) {
      snprintf(out, size, "%s", m);
      return;
    }
  }
  bool found = false;
  for(int n = 1; n < 100 || !found; n++) {
    char s[600], a[1900], b[1900];
    if(n == 1) snprintf(s, sizeof(s), "%s", name);
    else snprintf(s, sizeof(s), "%.*s~%d.pk3", stem, name, n);
    if(inOtherGroup(dir, s, NULL, false)) continue;
    snprintf(a, sizeof(a), "%s/%s", dir, s);
    snprintf(b, sizeof(b), "%s/%s" OFF, dir, s);
    bool there = isFile(a) || isFile(b);
    if(there ? group != NULL : found) continue;
    snprintf(out, size, "%s", s);
    if(there) return;  // this same mod, being updated
    found = true;
  }
}

// A reinstalled mod is on: the copy that was off goes.
static void dropOff(const char* path) {
  char p[1700];
  snprintf(p, sizeof(p), "%s" OFF, path);
  unlink(p);
}

// "dir/name" or "dir/name.off".
static bool switchFile(const char* dir, const char* name, bool on) {
  char a[1600], b[1600];
  snprintf(a, sizeof(a), "%s/%s%s", dir, name, on ? OFF : "");
  snprintf(b, sizeof(b), "%s/%s%s", dir, name, on ? "" : OFF);
  if(!isFile(a)) return isFile(b);
  return rename(a, b) == 0;
}

bool gd_mod_set(const GdMod* m, bool on) {
  if(m->on == on) return true;
  char dir[1100];
  snprintf(dir, sizeof(dir), "%s", m->path);
  char* slash = strrchr(dir, '/');
  if(slash == NULL) return false;
  *slash = 0;
  bool ok = true;
  const char* file = slash + 1;
  if(isGroup(file)) {
    static char names[64][256];
    int n = groupMembers(m->path, names, 64);
    for(int i = 0; i < n; i++) {
      if(!on && inOtherGroup(dir, names[i], m->name, true)) continue;
      ok = switchFile(dir, names[i], on) && ok;
    }
  }
  char base[512];
  snprintf(base, sizeof(base), "%s", file);
  if(endsWith(base, OFF)) base[strlen(base) - strlen(OFF)] = 0;
  return switchFile(dir, base, on) && ok;
}

bool gd_mod_remove(const GdMod* m) {
  char dir[1100];
  snprintf(dir, sizeof(dir), "%s", m->path);
  char* slash = strrchr(dir, '/');
  if(slash == NULL) return false;
  *slash = 0;
  if(isGroup(slash + 1)) {
    static char names[64][256];
    int n = groupMembers(m->path, names, 64);
    for(int i = 0; i < n; i++) {
      if(inOtherGroup(dir, names[i], m->name, false)) continue;
      char p[1600];
      snprintf(p, sizeof(p), "%s/%s", dir, names[i]);
      unlink(p);
      snprintf(p, sizeof(p), "%s/%s" OFF, dir, names[i]);
      unlink(p);
    }
  }
  return unlink(m->path) == 0;
}

// Top-level folders of the game's data: a zip whose files sit under one of these (at its
// root or below some folder of its own) is a mod made of loose files.
static const char* const kAssetDirs[] = {"global", "textures", "sound", "music", "maps", "models",
  "ui", "scripts", "fonts", "gfx", "ubersound", "env", "video", "anims", "static", "sprites",
  "effects", "skins", "players"};

// Where a file in a mod zip belongs: its game and its path inside the game's data (false: none).
static bool placeInMod(const char* entry, int game, int* outGame, char* out, size_t size) {
  char path[1024];
  snprintf(path, sizeof(path), "%s", entry);
  for(char* p = path; *p; p++) if(*p == '\\') *p = '/';
  char* seg[64];
  int n = 0;
  for(char* s = strtok(path, "/"); s && n < 64; s = strtok(NULL, "/")) seg[n++] = s;
  for(int pass = 0; pass < 2; pass++) {
    for(int i = 0; i < n - 1; i++) {
      bool hit = false;
      int g = game;
      if(pass == 0) {
        for(int k = 0; k < GD_GAMES; k++) if(strcasecmp(seg[i], gd_folders[k]) == 0) { hit = true; g = k; }
      } else {
        for(size_t k = 0; k < SDL_arraysize(kAssetDirs); k++) if(strcasecmp(seg[i], kAssetDirs[k]) == 0) hit = true;
      }
      if(!hit) continue;
      out[0] = 0;
      for(int j = pass == 0 ? i + 1 : i; j < n; j++) {
        if(out[0]) strncat(out, "/", size - strlen(out) - 1);
        strncat(out, seg[j], size - strlen(out) - 1);
      }
      *outGame = g;
      return out[0] != 0;
    }
  }
  return false;
}

static const char* baseName(const char* p) {
  const char* s = strrchr(p, '/');
  return s ? s + 1 : p;
}

static bool copyPlain(const char* from, const char* to) {
  uint64_t t = copyTotal;
  copyTotal = 0;
  bool ok = copyFile(from, to);
  copyTotal = t;
  return ok;
}

static int importModZip(const char* path, int game, char* why, size_t whySize) {
  mz_zip_archive zip;
  memset(&zip, 0, sizeof(zip));
  if(!mz_zip_reader_init_file(&zip, path, 0)) {
    snprintf(why, whySize, "%s", mz_zip_get_error_string(mz_zip_get_last_error(&zip)));
    return 0;
  }
  int files = (int) mz_zip_reader_get_num_files(&zip);
  int count = 0;
  bool loose = false;
  char base[512];
  snprintf(base, sizeof(base), "%s", baseName(path));
  base[strlen(base) - 4] = 0;  // without .zip
  // The .pk3 files inside go in as they are (several from one zip are a group: listed, switched
  // and removed together).
  static char inside[GD_GAMES][64][256], stored[GD_GAMES][64][256], before[GD_GAMES][64][256];
  int insideCount[GD_GAMES] = {0}, beforeCount[GD_GAMES] = {0};
  bool group[GD_GAMES] = {false}, done[GD_GAMES] = {false};
  for(int i = 0; i < files; i++) {
    mz_zip_archive_file_stat st;
    if(!mz_zip_reader_file_stat(&zip, i, &st) || st.m_is_directory) continue;
    char rest[1024];
    int g = game, pg;
    bool placed = placeInMod(st.m_filename, game, &pg, rest, sizeof(rest));
    if(!endsWith(st.m_filename, ".pk3")) { loose = loose || placed; continue; }
    if(placed) g = pg;
    int k = 0;
    while(k < insideCount[g] && strcasecmp(inside[g][k], baseName(st.m_filename)) != 0) k++;
    if(k == insideCount[g] && k < 64) snprintf(inside[g][insideCount[g]++], 256, "%s", baseName(st.m_filename));
  }
  for(int g = 0; g < GD_GAMES; g++) {
    if(insideCount[g] == 0) continue;
    char dir[1200], on[1800], off[1800];
    modsDir(g, dir, sizeof(dir));
    makeDirs(dir);
    snprintf(on, sizeof(on), "%s/%s" GROUP, dir, base);
    snprintf(off, sizeof(off), "%s/%s" GROUP OFF, dir, base);
    group[g] = insideCount[g] > 1 || isFile(on) || isFile(off);
    beforeCount[g] = groupMembers(isFile(on) ? on : off, before[g], 64);
    for(int k = 0; k < insideCount[g]; k++)
      storedName(dir, inside[g][k], group[g] ? base : NULL, before[g], beforeCount[g], stored[g][k], 256);
  }
  for(int i = 0; i < files; i++) {
    mz_zip_archive_file_stat st;
    if(!mz_zip_reader_file_stat(&zip, i, &st) || st.m_is_directory || !endsWith(st.m_filename, ".pk3")) continue;
    char rest[1024];
    int g = game, pg;
    if(placeInMod(st.m_filename, game, &pg, rest, sizeof(rest))) g = pg;
    int k = 0;
    while(k < insideCount[g] && strcasecmp(inside[g][k], baseName(st.m_filename)) != 0) k++;
    if(k == insideCount[g]) continue;
    char dir[1200], to[1600], part[1700];
    modsDir(g, dir, sizeof(dir));
    snprintf(to, sizeof(to), "%s/%s", dir, stored[g][k]);
    snprintf(part, sizeof(part), "%s.part", to);
    if(mz_zip_reader_extract_to_file(&zip, i, part, 0) && rename(part, to) == 0) {
      dropOff(to);
      done[g] = true;
    } else {
      unlink(part);
    }
  }
  for(int g = 0; g < GD_GAMES; g++) {
    if(!done[g]) continue;
    count++;
    if(!group[g]) continue;
    char dir[1200], p[1800];
    modsDir(g, dir, sizeof(dir));
    snprintf(p, sizeof(p), "%s/%s" GROUP, dir, base);
    FILE* f = fopen(p, "w");
    if(f) {
      for(int k = 0; k < insideCount[g]; k++) fprintf(f, "%s\n", stored[g][k]);
      fclose(f);
      dropOff(p);
    }
  }
  if(count == 0 && loose) {
    // No .pk3 inside: its game files packed into one, per game ("zz_" sorts it after the
    // game's own paks, so it wins).
    mz_zip_archive out[GD_GAMES];
    bool started[GD_GAMES] = {false};
    char outPath[GD_GAMES][1600];
    for(int i = 0; i < files; i++) {
      mz_zip_archive_file_stat st;
      if(!mz_zip_reader_file_stat(&zip, i, &st) || st.m_is_directory) continue;
      char rest[1024];
      int g;
      if(!placeInMod(st.m_filename, game, &g, rest, sizeof(rest))) continue;
      if(!started[g]) {
        char dir[1200];
        modsDir(g, dir, sizeof(dir));
        makeDirs(dir);
        char name[600], to[600];
        snprintf(name, sizeof(name), "%s.pk3", base);
        storedName(dir, name, NULL, NULL, 0, to, sizeof(to));
        snprintf(outPath[g], sizeof(outPath[g]), "%s/%s", dir, to);
        memset(&out[g], 0, sizeof(out[g]));
        if(!mz_zip_writer_init_file(&out[g], outPath[g], 0)) continue;
        started[g] = true;
      }
      size_t size = 0;
      void* data = mz_zip_reader_extract_to_heap(&zip, i, &size, 0);
      if(data) {
        mz_zip_writer_add_mem(&out[g], rest, data, size, MZ_DEFAULT_COMPRESSION);
        mz_free(data);
      }
    }
    for(int g = 0; g < GD_GAMES; g++) {
      if(!started[g]) continue;
      mz_zip_writer_finalize_archive(&out[g]);
      mz_zip_writer_end(&out[g]);
      dropOff(outPath[g]);
      count++;
    }
  }
  mz_zip_reader_end(&zip);
  return count;
}

int gd_import_mods(const char* const* paths, int count, int game, char* why, size_t whySize) {
  int n = 0;
  why[0] = 0;
  for(int i = 0; i < count; i++) {
    if(endsWith(paths[i], ".pk3")) {
      char dir[1200], to[1600], name[600];
      modsDir(game, dir, sizeof(dir));
      makeDirs(dir);
      storedName(dir, baseName(paths[i]), NULL, NULL, 0, name, sizeof(name));
      snprintf(to, sizeof(to), "%s/%s", dir, name);
      if(copyPlain(paths[i], to)) { dropOff(to); n++; }
    } else if(endsWith(paths[i], ".zip")) {
      n += importModZip(paths[i], game, why, whySize);
    }
  }
  return n == 0 ? -1 : n;
}

// ---- Saves ---------------------------------------------------------------------------------

#define SAVE_FOLDER "save/omconfig"

static bool isSaveFile(const char* name) { return endsWith(name, ".sav") || endsWith(name, ".ssv") || endsWith(name, ".tga"); }

static void saveDir(int game, char* out, size_t size) { snprintf(out, size, "%s/%s/" SAVE_FOLDER, gHome, gd_folders[game]); }

static bool sameFile(const char* a, const char* b) {
  size_t na = 0, nb = 0;
  void* x = SDL_LoadFile(a, &na);
  void* y = x ? SDL_LoadFile(b, &nb) : NULL;
  bool same = x && y && na == nb && memcmp(x, y, na) == 0;
  SDL_free(x);
  SDL_free(y);
  return same;
}

static bool alreadyHere(const char* dir, const char* here, const char* sav) {
  if(isFile(here) && sameFile(here, sav)) return true;
  struct stat ss;
  if(stat(sav, &ss) != 0) return false;
  DIR* d = opendir(dir);
  if(d == NULL) return false;
  bool found = false;
  struct dirent* e;
  while(!found && (e = readdir(d))) {
    if(!endsWith(e->d_name, ".sav")) continue;
    char p[1600];
    snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
    struct stat st;
    if(stat(p, &st) == 0 && st.st_size == ss.st_size) found = sameFile(p, sav);
  }
  closedir(d);
  return found;
}

// The next free name for a saved game: its map's name and the next number not taken here.
static void freeName(const char* dir, const char* base, char* out, size_t size) {
  char map[256];
  snprintf(map, sizeof(map), "%s", base);
  size_t l = strlen(map);
  if(l > 4 && isdigit((unsigned char) map[l - 1]) && isdigit((unsigned char) map[l - 2]) && isdigit((unsigned char) map[l - 3])
     && isdigit((unsigned char) map[l - 4]))
    map[l - 4] = 0;
  for(int n = 0; n < 10000; n++) {
    char a[1600], b[1600];
    snprintf(out, size, "%s%04d", map, n);
    snprintf(a, sizeof(a), "%s/%s.sav", dir, out);
    snprintf(b, sizeof(b), "%s/%s.ssv", dir, out);
    if(!isFile(a) && !isFile(b)) return;
  }
  snprintf(out, size, "%s_%ld", base, (long) time(NULL));
}

// A saved game's summary (.ssv) names the game it belongs to, which is what the game's Load
// menu loads: renamed, that name follows (savegamestruct_t: saveName, 64 bytes at 140).
static void renameInSummary(const char* ssv, const char* name) {
  FILE* f = fopen(ssv, "r+b");
  if(f == NULL) return;
  fseek(f, 0, SEEK_END);
  if(ftell(f) >= 204) {
    char field[64] = {0};
    snprintf(field, sizeof(field), "%s", name);
    fseek(f, 140, SEEK_SET);
    fwrite(field, 1, 64, f);
  }
  fclose(f);
}

static void scratchPath(const char* tmp, int game, const char* name, char* out, size_t size) {
  char dir[1300];
  snprintf(dir, sizeof(dir), "%s/%s", tmp, gd_folders[game]);
  makeDirs(dir);
  snprintf(out, size, "%s/%s", dir, name);
}

static int byString(const void* a, const void* b) { return strcmp(*(char* const*) a, *(char* const*) b); }

bool gd_import_saves(const char* const* paths, int count, int game, int r[2 + GD_GAMES], char* why, size_t whySize) {
  memset(r, 0, sizeof(int) * (2 + GD_GAMES));
  why[0] = 0;
  char tmp[1200];
  snprintf(tmp, sizeof(tmp), "%s/.saves-import", gRoot);
  deleteTree(tmp);
  makeDirs(tmp);
  for(int i = 0; i < count; i++) {
    const char* name = baseName(paths[i]);
    if(isSaveFile(name)) {
      char to[1600];
      scratchPath(tmp, game, name, to, sizeof(to));
      copyPlain(paths[i], to);
    } else if(endsWith(name, ".zip")) {
      mz_zip_archive zip;
      memset(&zip, 0, sizeof(zip));
      if(!mz_zip_reader_init_file(&zip, paths[i], 0)) {
        snprintf(why, whySize, "%s", mz_zip_get_error_string(mz_zip_get_last_error(&zip)));
        continue;
      }
      int files = (int) mz_zip_reader_get_num_files(&zip);
      for(int k = 0; k < files; k++) {
        mz_zip_archive_file_stat st;
        if(!mz_zip_reader_file_stat(&zip, k, &st) || st.m_is_directory) continue;
        char en[1024];
        snprintf(en, sizeof(en), "%s", st.m_filename);
        for(char* p = en; *p; p++) if(*p == '\\') *p = '/';
        const char* file = baseName(en);
        if(!isSaveFile(file)) continue;
        int g = game;
        char segs[1024];
        snprintf(segs, sizeof(segs), "%s", en);
        for(char* s = strtok(segs, "/"); s; s = strtok(NULL, "/"))
          for(int f = 0; f < GD_GAMES; f++) if(strcasecmp(s, gd_folders[f]) == 0) g = f;
        char to[1600];
        scratchPath(tmp, g, file, to, sizeof(to));
        mz_zip_reader_extract_to_file(&zip, k, to, 0);
      }
      mz_zip_reader_end(&zip);
    }
  }
  for(int g = 0; g < GD_GAMES; g++) {
    char sdir[1300];
    snprintf(sdir, sizeof(sdir), "%s/%s", tmp, gd_folders[g]);
    DIR* d = opendir(sdir);
    if(d == NULL) continue;
    char* names[4096];
    int n = 0;
    struct dirent* e;
    while((e = readdir(d)) && n < 4096) if(endsWith(e->d_name, ".sav")) names[n++] = SDL_strdup(e->d_name);
    closedir(d);
    qsort(names, n, sizeof(char*), byString);
    char dir[1300];
    saveDir(g, dir, sizeof(dir));
    makeDirs(dir);
    for(int i = 0; i < n; i++) {
      char base[256], sav[1600], here[1600];
      snprintf(base, sizeof(base), "%s", names[i]);
      base[strlen(base) - 4] = 0;
      snprintf(sav, sizeof(sav), "%s/%s", sdir, names[i]);
      snprintf(here, sizeof(here), "%s/%s.sav", dir, base);
      if(alreadyHere(dir, here, sav)) { r[1]++; continue; }
      char to[256];
      snprintf(to, sizeof(to), "%s", base);
      char ssvHere[1600];
      snprintf(ssvHere, sizeof(ssvHere), "%s/%s.ssv", dir, base);
      if(isFile(here) || isFile(ssvHere)) freeName(dir, base, to, sizeof(to));
      static const char* const exts[] = {"sav", "ssv", "tga"};
      for(int k = 0; k < 3; k++) {
        char from[1700], dest[1700];
        snprintf(from, sizeof(from), "%s/%s.%s", sdir, base, exts[k]);
        if(!isFile(from)) continue;
        if(k == 1 && strcmp(to, base) != 0) renameInSummary(from, to);
        snprintf(dest, sizeof(dest), "%s/%s.%s", dir, to, exts[k]);
        copyPlain(from, dest);
      }
      r[0]++;
      r[2 + g]++;
    }
    for(int i = 0; i < n; i++) SDL_free(names[i]);
  }
  deleteTree(tmp);
  return r[0] + r[1] > 0;
}

int gd_export_saves(const char* zipPath, char* why, size_t whySize) {
  mz_zip_archive zip;
  memset(&zip, 0, sizeof(zip));
  if(!mz_zip_writer_init_file(&zip, zipPath, 0)) {
    snprintf(why, whySize, "%s", strerror(errno));
    return -1;
  }
  int count = 0;
  for(int g = 0; g < GD_GAMES; g++) {
    char dir[1300];
    saveDir(g, dir, sizeof(dir));
    DIR* d = opendir(dir);
    if(d == NULL) continue;
    struct dirent* e;
    while((e = readdir(d))) {
      if(!isSaveFile(e->d_name)) continue;
      char p[1700], name[600];
      snprintf(p, sizeof(p), "%s/%s", dir, e->d_name);
      snprintf(name, sizeof(name), "%s/" SAVE_FOLDER "/%s", gd_folders[g], e->d_name);
      if(mz_zip_writer_add_file(&zip, name, p, NULL, 0, MZ_DEFAULT_COMPRESSION) && endsWith(e->d_name, ".sav")) count++;
    }
    closedir(d);
  }
  bool ok = mz_zip_writer_finalize_archive(&zip);
  mz_zip_writer_end(&zip);
  if(!ok) { snprintf(why, whySize, "zip"); return -1; }
  return count;
}

bool gd_has_saves(void) {
  for(int g = 0; g < GD_GAMES; g++) {
    char dir[1300];
    saveDir(g, dir, sizeof(dir));
    DIR* d = opendir(dir);
    if(d == NULL) continue;
    struct dirent* e;
    bool any = false;
    while(!any && (e = readdir(d))) any = endsWith(e->d_name, ".sav");
    closedir(d);
    if(any) return true;
  }
  return false;
}

// ---- Pictures ------------------------------------------------------------------------------

uint8_t* gd_load_tga(const char* path, int* w, int* h) {
  int n;
  return stbi_load(path, w, h, &n, 4);
}

uint8_t* gd_briefing_picture(int* w, int* h) {
  char main[1200], pak[1400];
  snprintf(main, sizeof(main), "%s/main", gGame);
  if(!findChild(main, "pak1.pk3", pak, sizeof(pak))) return NULL;
  mz_zip_archive zip;
  memset(&zip, 0, sizeof(zip));
  if(!mz_zip_reader_init_file(&zip, pak, 0)) return NULL;
  int files = (int) mz_zip_reader_get_num_files(&zip);
  int pics[256], n = 0;
  for(int i = 0; i < files && n < 256; i++) {
    mz_zip_archive_file_stat st;
    if(!mz_zip_reader_file_stat(&zip, i, &st)) continue;
    char p[512];
    snprintf(p, sizeof(p), "%s", st.m_filename);
    lower(p);
    if(strncmp(p, "textures/mohmenu/briefing/", 26) == 0 && endsWith(p, ".tga")) pics[n++] = i;
  }
  uint8_t* px = NULL;
  if(n > 0) {
    size_t size = 0;
    void* data = mz_zip_reader_extract_to_heap(&zip, pics[SDL_rand(n)], &size, 0);
    if(data) {
      int comp;
      uint8_t* img = stbi_load_from_memory(data, (int) size, w, h, &comp, 4);
      mz_free(data);
      if(img) {
        px = SDL_malloc((size_t) *w * *h * 4);
        if(px) memcpy(px, img, (size_t) *w * *h * 4);
        stbi_image_free(img);
      }
    }
  }
  mz_zip_reader_end(&zip);
  return px;
}

int gd_save_pictures(int game, char out[][1024], int64_t* times, int max) {
  char dir[1300];
  saveDir(game, dir, sizeof(dir));
  DIR* d = opendir(dir);
  if(d == NULL) return 0;
  static Found found[512];
  int n = 0;
  struct dirent* e;
  while((e = readdir(d)) && n < 512) {
    if(!endsWith(e->d_name, ".tga") || strncasecmp(e->d_name, "briefing", 8) == 0) continue;
    snprintf(found[n].path, sizeof(found[n].path), "%s/%s", dir, e->d_name);
    struct stat st;
    if(stat(found[n].path, &st) != 0 || st.st_size <= 18) continue;
    found[n].time = st.st_mtime;
    n++;
  }
  closedir(d);
  qsort(found, n, sizeof(Found), newestFirst);
  int count = 0;
  for(int i = 0; i < n && count < max; i++) {
    snprintf(out[count], 1024, "%s", found[i].path);
    times[count++] = found[i].time;
  }
  return count;
}

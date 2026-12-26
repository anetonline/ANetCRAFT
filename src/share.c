/* ANetCRAFT -- the shared world.  See share.h. */
#if !defined(_WIN32) && !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE 1
#endif
#include "share.h"
#include "sim.h"
#include "files.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#include <windows.h>
#include <process.h>
#define getpid _getpid
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#define WORLD_FILE "data/worlds/together.sav"
#define WORLD_NAME "*the world of the BBS"
#define GONE_AFTER 12                   /* seconds without a sign of life */

static Shared *s_map, *s_alone;
static int s_depth, s_now;
static char s_file[100], s_who[36], s_name[36];
static void live_name(char *b, size_t n) { snprintf(b, n, "data/worlds/together-%lx.live", (unsigned long)sizeof(Shared)); }     /* another version: another file */

#ifdef _WIN32
static HANDLE s_f = INVALID_HANDLE_VALUE, s_m;
static int map_open(void)
{
    char b[80];
    live_name(b, sizeof b);
    s_f = CreateFileA(b, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (s_f == INVALID_HANDLE_VALUE) return 0;
    s_m = CreateFileMappingA(s_f, NULL, PAGE_READWRITE, 0, (DWORD)sizeof(Shared), NULL);
    s_map = s_m ? (Shared *)MapViewOfFile(s_m, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(Shared)) : NULL;
    if (!s_map) { if (s_m) CloseHandle(s_m); CloseHandle(s_f); s_f = INVALID_HANDLE_VALUE; return 0; }
    return 1;
}
static void map_close(void) { UnmapViewOfFile(s_map); CloseHandle(s_m); CloseHandle(s_f); s_map = NULL; s_f = INVALID_HANDLE_VALUE; }
static void take(void) { OVERLAPPED o; memset(&o, 0, sizeof o); o.Offset = 0x7ffffff0; LockFileEx(s_f, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &o); }
static void give(void) { OVERLAPPED o; memset(&o, 0, sizeof o); o.Offset = 0x7ffffff0; UnlockFileEx(s_f, 0, 1, 0, &o); }
#else
static int s_f = -1;
static int map_open(void)
{
    char b[80];
    struct stat st;
    void *p;
    live_name(b, sizeof b);
    if ((s_f = open(b, O_RDWR | O_CREAT, 0664)) < 0) return 0;
    if (fstat(s_f, &st) || (st.st_size < (off_t)sizeof(Shared) && ftruncate(s_f, (off_t)sizeof(Shared)))) { close(s_f); s_f = -1; return 0; }
    p = mmap(NULL, sizeof(Shared), PROT_READ | PROT_WRITE, MAP_SHARED, s_f, 0);
    if (p == MAP_FAILED) { close(s_f); s_f = -1; return 0; }
    s_map = p;
    return 1;
}
static void map_close(void) { munmap(s_map, sizeof(Shared)); close(s_f); s_map = NULL; s_f = -1; }
static void take(void) { while (flock(s_f, LOCK_EX) != 0 && s_f >= 0) usleep(1000); }
static void give(void) { flock(s_f, LOCK_UN); }
#endif
void share_lock(void) { if (s_map && s_depth++ == 0) take(); }
void share_unlock(void) { if (s_map && --s_depth == 0) give(); }

static int now(void) { return (int)(time(NULL) & 0x7fffffff); }
int share_here(int i) { return s_map->seat[i].on && s_now - s_map->seat[i].beat <= 2; }
static int sweep(void)                   /* the nodes that vanished; how many are here */
{
    int i, n = 0, t = now();
    for (i = 0; i < MAX_HERE; i++) if (s_map->seat[i].on) { if (abs(t - s_map->seat[i].beat) > GONE_AFTER) s_map->seat[i].on = 0; else n++; }
    return n;
}
static int seat(void)
{
    int i;
    for (i = 0; i < MAX_HERE; i++) if (!s_map->seat[i].on) {
        Seat *s = &s_map->seat[i];
        memset(s, 0, sizeof *s);
        s->on = (int)getpid(); s->beat = now(); s->p = G.p;
        snprintf(s->name, sizeof s->name, "%s", s_name);
        return i;
    }
    return -1;
}
static void use_map(int on)
{
    if (on) { s_alone = g_sh; g_sh = s_map; g_world = &s_map->w; } else { g_sh = s_alone; g_world = &s_alone->w; }
}

int share_join(const char *name, const char *who)
{
    unsigned h = 2166136261u;
    const char *c;
    char hello[80];
    int i, how = JOIN_OK, lately = 0;
    if (!map_open()) return JOIN_FAILED;
    snprintf(s_name, sizeof s_name, "%.35s", name); snprintf(s_who, sizeof s_who, "%.35s", who);
    for (c = s_who; *c; c++) h = (h ^ (unsigned char)*c) * 16777619u;
    snprintf(s_file, sizeof s_file, "data/worlds/%08x-together.sav", h);
    share_lock();
    use_map(1);
    s_now = now();
    for (i = 0; i < MAX_HERE; i++) if (s_map->seat[i].on && s_now - s_map->seat[i].beat < 45) lately = 1;     /* a crash, or a line that stood still: the world in memory is the newest */
    i = sweep();
    if (i == 0 && !(s_map->ready && lately)) {           /* nobody: the saved world, or a new one */
        FILE *f = fopen(WORLD_FILE, "rb");
        if (f) fclose(f);
        if (!f || !load_game(WORLD_FILE, WORLD_NAME, PART_WORLD)) {
            if (f) replace_file(WORLD_FILE, WORLD_FILE ".bad");      /* kept for the sysop */
            game_new((unsigned)time(NULL) ^ (unsigned)getpid() << 16, 0);
#ifdef AC_TESTING
            if (getenv("AC_SEED")) game_new((unsigned)atoi(getenv("AC_SEED")), 0);
#endif
        }
        memset(s_map->seat, 0, sizeof s_map->seat);
        s_map->evn = s_map->chatn = 0; s_map->ready = 1;
    } else {
        for (i = 0; i < MAX_HERE; i++) if (s_map->seat[i].on && !strcmp(s_map->seat[i].name, s_name)) how = JOIN_TWICE;
    }
    if (how == JOIN_OK) {
        memset(&G, 0, sizeof G);
        if (!load_game(s_file, s_who, PART_PLAYER)) game_start(0);
        i = seat();
        if (i < 0) how = JOIN_FULL;
        else {
            G.together = 1; G.me = i;
            snprintf(hello, sizeof hello, "* %s comes into the world.", s_name);
            chat_send(hello);
            G.evn = s_map->evn; G.chatn = s_map->chatn;
        }
    }
    share_unlock();
    if (how != JOIN_OK) { use_map(0); map_close(); }
    return how;
}

int share_beat(void)
{
    Seat *s = &s_map->seat[G.me];
    int i, t = s_now = now();
    if (s->on != (int)getpid()) {        /* the line stood still so long that the others gave us up */
        for (i = 0; i < MAX_HERE; i++) if (s_map->seat[i].on == (int)getpid()) break;
        if (i == MAX_HERE) i = seat();
        if (i < 0) return 0;
        G.me = i; s = &s_map->seat[i];
        G.evn = s_map->evn; G.chatn = s_map->chatn;
    }
    if (t != s->beat) sweep();
    s->beat = t; s->p = G.p;
    for (i = 0; i < G.me; i++) if (share_here(i)) return 0;
    return 1;
}

int share_save(void)
{
    int i, ok;
    if (!s_map) return 1;
    share_lock();
    ok = save_game(s_file, s_who, PART_PLAYER);
    for (i = 0; i < G.me && !share_here(i); i++) ;
    if (i == G.me) ok &= save_game(WORLD_FILE, WORLD_NAME, PART_WORLD);
    share_unlock();
    return ok;
}

void share_leave(void)
{
    char bye[80];
    int i;
    if (!s_map) return;
    while (s_depth > 0) share_unlock();  /* the line dropped in the middle of something */
    share_lock();
    save_game(s_file, s_who, PART_PLAYER);
    if (s_map->seat[G.me].on == (int)getpid()) s_map->seat[G.me].on = 0;
    s_now = now(); sweep();
    for (i = 0; i < MAX_HERE && !share_here(i); i++) ;
    if (i == MAX_HERE) save_game(WORLD_FILE, WORLD_NAME, PART_WORLD);      /* the last one out */
    snprintf(bye, sizeof bye, "* %s leaves.", s_name);
    chat_send(bye);
    share_unlock();
    use_map(0); map_close();
    G.together = 0;
}

int share_who(char names[][36], int max)
{
    int i, n = 0;
    if (s_map || !map_open()) return 0;
    share_lock();
    sweep();
    for (i = 0; i < MAX_HERE && n < max; i++) if (s_map->seat[i].on) { memcpy(names[n], s_map->seat[i].name, 36); names[n++][35] = 0; }
    share_unlock();
    map_close();
    return n;
}

/* ANetCRAFT -- a game of digging, building and staying alive, for BBSes.
 * by StingRay - A-Net Online BBS
 *
 * Entry point: OpenDoors set-up, the menu, keys, and the game's clock. */
#include "OpenDoor.h"
#include "term.h"
#include "seat.h"
#include "sim.h"
#include "view.h"
#include "ui.h"
#include "caps.h"
#include "prefs.h"
#include "files.h"
#include "version.h"
#include "share.h"
#include "scores.h"
#include "ibbs.h"
#include "snd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#include <process.h>
#include <io.h>
#define getpid _getpid
#define strcasecmp _stricmp
#else
#include <strings.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include "exepath.h"
#endif


#define MENU_IDLE_MS (5 * 60 * 1000)
#define PLAY_IDLE_MS (15 * 60 * 1000)
static char g_player[36] = "Player";
static char g_path[80];                 /* the world being played alone; empty: none */

/* ------------------------------------------------------------------ */
/*  DOOR32.SYS fix-ups                         */
/* ------------------------------------------------------------------ */
/* 1. A negative handle (written by some BBSes for "use stdio") becomes a
 *    local/stdio session: lines 1-2 become 0 / 0.
 * 2. On Windows, comm type 0 still carries a baud rate, which makes
 *    OpenDoors try a serial port; line 3 becomes 0.
 * 3. OpenDoors keeps only 59 characters of the drop file's path, so a
 *    longer one was "Unable to read door information (drop) file": it gets
 *    a copy with a short name.
 * A real handle is never touched; OpenDoors gets a copy, not the BBS's file. */
static char g_fixed_drop[128];
#ifndef _WIN32
static char g_drop_dir[64];
#endif

/* the private copy goes as soon as OpenDoors has read it, and on any exit */
static void drop_cleanup(void)
{
    if (g_fixed_drop[0]) { remove(g_fixed_drop); g_fixed_drop[0] = 0; }
#ifndef _WIN32
    if (g_drop_dir[0]) { rmdir(g_drop_dir); g_drop_dir[0] = 0; }
#endif
}

/* Only a file named *door32.sys is ever rewritten: a DOOR.SYS starts with
   "COM0:", which also reads as 0, and turning it into a DOOR32.SYS copy
   made the door quit at once (errorlevel 3) on Windows. */
static int is_door32(const char *path)
{
    size_t n = strlen(path);
    return n >= 10 && strcasecmp(path + n - 10, "door32.sys") == 0;
}

static void fix_drop_file(int argc, char *argv[])
{
    int i;
    for (i = 1; i < argc - 1; i++) {
        if (strcasecmp(argv[i], "-D") == 0 || strcasecmp(argv[i], "-DROPFILE") == 0) {
            FILE *in = fopen(argv[i + 1], "r"), *out;
            char line[256], l1[64] = "", l2[64] = "", l3[64] = "";
            int n = 0, neg, local_win = 0, no_speed, ok;
            int too_long = strlen(argv[i + 1]) >= sizeof od_control.info_path;
            if (!in) return;
            if (!is_door32(argv[i + 1])) { fclose(in); return; }
            if (!fgets(l1, sizeof l1, in) || !fgets(l2, sizeof l2, in)) { fclose(in); return; }
            if (!fgets(l3, sizeof l3, in)) l3[0] = 0;
            neg = atoi(l2) < 0;
            /* a caller on a socket whose speed is 0: OpenDoors would take that for
             * a local session, and the caller would see nothing */
            no_speed = atoi(l1) == 2 && atoi(l2) > 0 && atoi(l3) == 0;
#ifdef _WIN32
            local_win = neg || atoi(l1) == 0;
#endif
            if (!neg && !local_win && !too_long && !no_speed) { fclose(in); return; }
            rewind(in);
#ifdef _WIN32
            snprintf(g_fixed_drop, sizeof g_fixed_drop, "od%ddoor32.sys", (int)getpid());
            out = fopen(g_fixed_drop, "w");
#else
            /* a private folder and a file that must not exist yet: nothing
             * another account put in /tmp can be followed or read */
            strcpy(g_drop_dir, "/tmp/anetcraft-drop-XXXXXX");
            if (!mkdtemp(g_drop_dir)) { fclose(in); g_drop_dir[0] = 0; return; }
            snprintf(g_fixed_drop, sizeof g_fixed_drop, "%s/door32.sys", g_drop_dir);
            {
                int fd = open(g_fixed_drop, O_WRONLY | O_CREAT | O_EXCL, 0600);
                out = fd < 0 ? NULL : fdopen(fd, "w");
                if (fd >= 0 && !out) close(fd);
            }
#endif
            atexit(drop_cleanup);
            if (!out) { fclose(in); drop_cleanup(); return; }
            while (fgets(line, sizeof line, in)) {
                n++;
                if (n <= 2) fputs(neg ? "0\n" : line, out);
                else if (n == 3 && local_win) fputs("0\n", out);
                else if (n == 3 && no_speed) fputs("38400\n", out);
                else fputs(line, out);
            }
            ok = !ferror(in) && !ferror(out);
            fclose(in);
            if (fclose(out)) ok = 0;
            if (!ok) { drop_cleanup(); return; }
            argv[i + 1] = g_fixed_drop;
            return;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  Start in the door's own folder                                     */
/* ------------------------------------------------------------------ */
/* Every file the door keeps (data/, hub/sync.json) is relative to the
 * working directory.  Synchronet starts a door in its own folder, but Mystic
 * and some others start it in the BBS's folder.  Unless the working folder
 * already holds the door's files (data/worlds, hub/sync.json) or its
 * program, move to the program's folder, first making the drop-file path
 * (and OpenDoors' DOORDROP_INI / BBSDEV_DRP) absolute so they still point at
 * the right files. */
static int exists(const char *p)
{
#ifdef _WIN32
    return _access(p, 0) == 0;
#else
    return access(p, F_OK) == 0;
#endif
}

static char g_abs_path[3][1100];

static const char *absolute(const char *path, int slot)
{
#ifdef _WIN32
    if (!_fullpath(g_abs_path[slot], path, sizeof g_abs_path[slot])) return path;
    return g_abs_path[slot];
#else
    char cwd[512];
    if (path[0] == '/' || !getcwd(cwd, sizeof cwd) || strlen(cwd) + strlen(path) + 2 > sizeof g_abs_path[slot]) return path;
    snprintf(g_abs_path[slot], sizeof g_abs_path[slot], "%s/%s", cwd, path);
    return g_abs_path[slot];
#endif
}

static void absolute_env(const char *var, int slot)
{
    const char *v = getenv(var);
    if (!v || !*v) return;
    v = absolute(v, slot);
#ifdef _WIN32
    {
        static char kv[2][1200];
        snprintf(kv[slot - 1], sizeof kv[0], "%s=%s", var, v);
        _putenv(kv[slot - 1]);
    }
#else
    setenv(var, v, 1);
#endif
}

static void go_home(int argc, char *argv[])
{
    char exe[1024], *slash;
    int i;
    if (exists("hub/sync.json") || exists("data/worlds")) return;
#ifdef _WIN32
    {
        DWORD n = GetModuleFileNameA(NULL, exe, sizeof exe);
        if (n == 0 || n >= sizeof exe) return;
        slash = strrchr(exe, '\\');
        if (!slash) slash = strrchr(exe, '/');
    }
#else
    {
        ssize_t n = ac_exe_path(exe, sizeof exe);
        if (n <= 0) return;
        exe[n] = 0;
        slash = strrchr(exe, '/');
    }
#endif
    if (!slash || exists(slash + 1)) return;           /* already in the program's folder */
    slash[slash == exe ? 1 : 0] = 0;
    for (i = 1; i < argc - 1; i++)
        if (strcasecmp(argv[i], "-D") == 0 || strcasecmp(argv[i], "-DROPFILE") == 0) { argv[i + 1] = (char *)absolute(argv[i + 1], 0); break; }
    absolute_env("DOORDROP_INI", 1);
    absolute_env("BBSDEV_DRP", 2);
#ifdef _WIN32
    if (_chdir(exe) != 0) return;
#else
    if (chdir(exe) != 0) return;
#endif
}


/* ------------------------------------------------------------------ */
/*  Worlds: one to survive in and one to build in, for each player     */
/* ------------------------------------------------------------------ */
static void world_path(int creative, char *out, size_t n)
{
    unsigned h = 2166136261u;
    const char *c;
    for (c = g_player; *c; c++) h = (h ^ (unsigned char)(*c >= 'A' && *c <= 'Z' ? *c + 32 : *c)) * 16777619u;
    snprintf(out, n, "data/worlds/%08x-%s.sav", h, creative ? "build" : "survive");
}
static const char *who(void)            /* the name in the save, however it was typed this time */
{
    static char s[36];
    int i;
    for (i = 0; g_player[i] && i < 35; i++) s[i] = (char)(g_player[i] >= 'A' && g_player[i] <= 'Z' ? g_player[i] + 32 : g_player[i]);
    s[i] = 0;
    return s;
}
static int s_lost;
static int keep_world(void)
{
    if (G.together) return share_save();
    if (!g_path[0]) return 1;
    if (!seat_mine()) { s_lost = 1; return 1; }             /* a newer session has this world: leave it be */
    make_dir("data"); make_dir("data/worlds");
    return save_game(g_path, who(), PART_PLAYER | PART_WORLD);
}
/* Leaving a world: it's saved, and what you did in it may be your best. */
static int s_rank, s_better;
static int leave_world(void)
{
    Score s;
    int i, ok = 1, together = G.together;
    if (!together && !g_path[0]) return 1;
    memset(&s, 0, sizeof s);
    s.score = score(); s.days = G.p.played / DAY_TICKS + 1; s.kills = G.kills; s.won = G.done >> DONE_WON & 1; s.together = together;
    for (i = 0; i < DONE_COUNT; i++) s.goals += G.done >> i & 1;
    snprintf(s.name, sizeof s.name, "%s", g_player);
    if (together) share_leave(); else ok = keep_world();
    g_path[0] = 0;
    s_rank = s_better = 0;
    if (!s_lost && !G.p.creative && s.score > 0) {
        s_rank = scores_add(&s, &s_better);
        if (s_better) ibbs_queue(g_player, s.score, IBBS_BOARD);
    }
    return ok;
}

/* ------------------------------------------------------------------ */
/*  Playing                                                            */
/* ------------------------------------------------------------------ */
enum { T_LEFT, T_RIGHT, T_UP, T_DOWN, T_DIG, T_COUNT };
static uint64_t s_until[T_COUNT];       /* a terminal that only says "pressed": how long to believe it */
static int s_hold;
static void tap(int what, uint64_t now, int other)
{
    /* long enough to reach the first repeat of a key held down, once it has
     * started repeating; a single tap is one block's worth */
    s_until[what] = now + (what == T_DIG ? 650 : s_until[what] > now ? 180 : what == T_UP ? 120 : 210);
    if (other >= 0) s_until[other] = 0;
}
static void next_display(void)
{
    g_prefs.colors = caps_next_color(g_prefs.colors);
    caps_set_color(g_prefs.colors);
    prefs_save(g_player);
    scr_invalidate();
    view_reset();
    say("Display: %s", caps_display_name());
}

static void toggle_sound(void) { g_snd.sound = g_prefs.sound = !g_prefs.sound; prefs_save(g_player); snd_apply(); }
static void toggle_music(void) { g_snd.music = g_prefs.music = !g_prefs.music; prefs_save(g_player); snd_apply(); }
static void ui_talk(void)
{
    char text[60], line[80];
    if (!ui_line("Say:", text, 44)) return;
    snprintf(line, sizeof line, "%.16s: %s", g_player, text);
    share_lock(); chat_send(line); share_unlock();
}

static void move_cursor(int dx, int dy)
{
    int x = G.p.cx + dx, y = G.p.cy + dy;
    if (x * x + (y - 0) * (y - 0) > 27) return;
    G.p.cx = x; G.p.cy = y;
}

static int play_keys(Input *in, uint64_t now)      /* 0: back to the menu */
{
    static uint64_t arrow_at;
    int k, talk = 0;
    memset(in, 0, sizeof *in);
    while ((k = term_key(0)) != KEY_NONE) {
        if (k >= '1' && k <= '9') { G.p.sel = k - '1'; continue; }
        switch (k) {
        case KEY_UP: move_cursor(0, -1); arrow_at = now + 260; break;
        case KEY_DOWN: move_cursor(0, 1); arrow_at = now + 260; break;
        case KEY_LEFT: move_cursor(-1, 0); arrow_at = now + 260; break;
        case KEY_RIGHT: move_cursor(1, 0); arrow_at = now + 260; break;
        case 'A': tap(T_LEFT, now, T_RIGHT); break;
        case 'D': tap(T_RIGHT, now, T_LEFT); break;
        case 'W': case ' ': tap(T_UP, now, T_DOWN); break;
        case 'S': tap(T_DOWN, now, T_UP); break;
        case 'F': case 'X': tap(T_DIG, now, -1); break;
        case 'P': case KEY_ENTER: in->place = 1; break;
        case 'E': in->use = 1; break;
        case 'V': next_display(); break;
        case 'M': toggle_music(); say("Music: %s", !snd_music_ok() ? "none on this terminal" : g_prefs.music ? "on" : "off"); break;
        case 'N': toggle_sound(); say("Sound: %s", !snd_kind() ? "none on this terminal" : g_prefs.sound ? "on" : "off"); break;
        case 'T':
            if (!G.together) { say("There's nobody here to talk to."); break; }
            talk = 1; /* fall through */
        case 'I': case 'C': case 'G': case 'H': case '?': case 'Q': case KEY_ESC: {
            int stay = 1;
            term_hold_stop();
            view_draw();
            if (talk) ui_talk(); else if (k == 'I') ui_pack(); else if (k == 'C') ui_craft(); else if (k == 'G') ui_goals(); else if (k == 'H' || k == '?') ui_help();
            else stay = !ui_yes("LEAVE THE WORLD?", "It's saved, and waits for you.");
            view_reset();
            s_hold = term_hold_start();
            memset(s_until, 0, sizeof s_until);
            memset(in, 0, sizeof *in);
            return stay;
        }
        }
    }
    if (s_hold) {
        float st = term_stick();
        in->left = term_down(30) || st < -0.3f; in->right = term_down(32) || st > 0.3f;
        in->up = term_down(17) || term_down(57) || term_down(304); in->down = term_down(31);
        in->dig = term_down(33) || term_down(45) || term_down(305);
        if (now > arrow_at && (term_down(103) || term_down(108) || term_down(105) || term_down(106))) {
            move_cursor(term_down(106) - term_down(105), term_down(108) - term_down(103));
            arrow_at = now + 90;
        }
        for (k = 0; k < T_COUNT; k++) if (k == T_UP && s_until[k] > now) in->up = 1;      /* a quick press is never missed */
    } else {
        in->left = s_until[T_LEFT] > now; in->right = s_until[T_RIGHT] > now; in->up = s_until[T_UP] > now; in->down = s_until[T_DOWN] > now;
        in->dig = s_until[T_DIG] > now;
    }
    return 1;
}

static void on_sound(int id, float x, float y)
{
    static uint64_t last[SFX_COUNT];
    float dx = (x - G.p.x) / 20, dy = (y - G.p.y) / 12, d = dx * dx + dy * dy;
    uint64_t now = term_now();
    if (id < 0 || id >= SFX_COUNT) return;
    if (id == SFX_BOOM && caps_hd_on()) view_hd_boom(x, y);
    if (d > (id == SFX_BOOM || id == SFX_ROAR ? 6.0f : 1.4f) || now - last[id] < 70) return;      /* too far, or just heard */
    last[id] = now;
    snd_at(id, (int)(100 / (1 + 2.5f * d)));
}

/* What fits where the player is.  A place has to last a few seconds before the
 * music follows, or the mouth of a cave would keep starting it over. */
static void pick_music(void)
{
    static int want, since;
    float t = day_part(SH.tick);
    int x = (int)G.p.x, y = (int)G.p.y - 1, m;
    if (SEEN.guardian == 1 && abs(x - W.lair_x) < 30 && abs(y - W.lair_y) < 16) m = MUS_GUARDIAN;
    else if (y > WH * 5 / 8) m = MUS_DEPTHS;
    else if (y > W.top[x < 0 ? 0 : x >= WW ? WW - 1 : x] + 5) m = MUS_CAVES;
    else m = t > 0.5f && t < 0.97f ? MUS_NIGHT : MUS_DAY;
    if (m != want) { want = m; since = (int)G.tick; }
    if (m == MUS_GUARDIAN || (int)G.tick - since > 60 || G.tick < 20) snd_music(m);
}

static uint64_t s_next;                 /* when the next tick is due */
static int s_won;
static void behind(void)                /* the shared world doesn't wait for a window to close */
{
    static const Input none;
    int n;
    for (n = 0; term_now() >= s_next && n < 4; n++) { s_next += TICK_MS; game_tick(&none); }
    if (term_now() > s_next + 500) s_next = term_now();
}
static void window_open(void) { term_hold_stop(); view_draw(); }
static void window_closed(void)
{
    view_reset();
    s_hold = term_hold_start(); memset(s_until, 0, sizeof s_until);
    if (!G.together) s_next = term_now();                    /* a window was open: that time didn't pass */
}
#ifdef AC_TESTING
static void test_setup(void)
{
    if (getenv("AC_TICK")) SH.tick = atoi(getenv("AC_TICK"));
    if (getenv("AC_AT")) { float ax = 0, ay = 0; if (sscanf(getenv("AC_AT"), "%f,%f", &ax, &ay) == 2) { G.p.x = ax; G.p.y = ay; } }
    if (getenv("AC_LAIR")) { G.p.x = (float)W.lair_x - 12; G.p.y = (float)W.lair_y + 0.9f; }
    if (getenv("AC_HP")) G.p.hp = atoi(getenv("AC_HP"));
    if (getenv("AC_KIT")) { const char *c = getenv("AC_KIT"); int id, n, used; while (sscanf(c, "%d*%d%n", &id, &n, &used) == 2) { inv_add(id, n); c += used; if (*c == ',') c++; } }
}
#endif

static void play(void)
{
    uint64_t now, saved = term_now(), last_key = saved, looked = saved;
    Input in;
    sim_sound = on_sound; sim_broke = view_broke;
    ui_idle = G.together ? behind : NULL;
    s_won = G.done >> DONE_WON & 1;
    term_pace_reset();
    s_hold = term_hold_start();
    memset(s_until, 0, sizeof s_until);
    view_center();
    scr_clear(ATTR(GRAY, BLACK));
    s_next = term_now();
    while (term_online()) {
        int opened, n;
        now = term_now();
        if (!play_keys(&in, now)) break;
        if (in.left || in.right || in.up || in.down || in.dig || in.place || in.use) last_key = now;
        if (now - last_key > PLAY_IDLE_MS) break;            /* asleep at the keys: the world is saved */
        if (!G.together && term_now() - now > 300) s_next = term_now();
        for (n = 0; term_now() >= s_next && n < 4; n++) {
            s_next += TICK_MS;
#ifdef AC_TESTING
            if (getenv("AC_WEAK")) { int i; for (i = 0; i < MAX_MOB; i++) if (SH.mob[i].kind == M_GUARDIAN && SH.mob[i].hp > 20) SH.mob[i].hp = 20; }
#endif
            opened = game_tick(&in);
            in.place = in.use = 0;
            if (opened != USE_NOTHING) {
                window_open();
                if (opened == USE_CRAFT) ui_craft(); else ui_chest(G.p.mx, G.p.my);
                window_closed();
                break;
            }
        }
        if (!s_won && (G.done >> DONE_WON & 1)) {
            s_won = 1;
            snd_music(MUS_NONE); snd_sfx(SFX_WIN);
            window_open(); ui_victory(); window_closed();
            keep_world();
        }
        if (term_now() > s_next + 500) s_next = term_now();
        snd_poll(); pick_music();
        if (term_pace_ready(TICK_MS)) { view_draw(); scr_flush(); term_pace_sent(); }
        if (!G.together && term_now() - looked > 3000) { looked = term_now(); if (!seat_mine()) { s_lost = 1; break; } }
        if (term_now() - saved > 60000) { if (!keep_world()) say("The world could not be saved! Tell the sysop."); saved = term_now(); }
        now = term_now();
        if (now < s_next) term_sleep((int)(s_next - now));
    }
    term_hold_stop();
    ui_idle = NULL;
    leave_world();
}

/* ------------------------------------------------------------------ */
/*  The best survivors                                                 */
/* ------------------------------------------------------------------ */
static void show_scores(int mark)
{
    int page = 0;
    for (;;) {
        int pages = ibbs_enabled() ? 2 : 1, i, k, n;
        if (caps_hd_on()) scr_invalidate();
        scr_clear(ATTR(GRAY, BLACK));
        scr_fill(1, 1, 80, 1, ' ', ATTR(WHITE, GREEN));
        scr_put(3, 1, page ? "BEST SURVIVORS OF ALL THE BBSES" : "BEST SURVIVORS", ATTR(WHITE, GREEN));
        if (!page) {
            Score list[SCORES_MAX];
            n = scores_load(list);
            scr_put(3, 3, " #  PLAYER                       SCORE  DAYS  MONSTERS  GOALS   DATE", ATTR(DGRAY, BLACK));
            if (!n) scr_center(11, "Nobody yet. The first tree is waiting.", ATTR(GRAY, BLACK));
            for (i = 0; i < n && i < 18; i++) {
                uint8_t a = i + 1 == mark ? ATTR(WHITE, GREEN) : i == 0 ? ATTR(YELLOW, BLACK) : i < 3 ? ATTR(WHITE, BLACK) : ATTR(GRAY, BLACK);
                scr_printf(3, 4 + i, a, "%2d  %-24.24s %9ld %5d  %8d  %2d/%d%s  %-10s", i + 1, list[i].name, list[i].score, list[i].days, list[i].kills, list[i].goals, DONE_COUNT, list[i].won ? "*" : " ", list[i].date);
            }
            if (n) scr_put(3, 23, "* beat the Guardian", ATTR(DGRAY, BLACK));
        } else {
            IbbsRow rows[18];
            long age;
            n = ibbs_board(IBBS_BOARD, rows, 18, &age);
            scr_put(3, 3, " #  PLAYER                    BBS                            SCORE", ATTR(DGRAY, BLACK));
            if (!n) scr_center(11, "No scores yet: they're fetched when the door starts and ends.", ATTR(GRAY, BLACK));
            for (i = 0; i < n; i++) scr_printf(3, 4 + i, i == 0 ? ATTR(YELLOW, BLACK) : i < 3 ? ATTR(WHITE, BLACK) : ATTR(GRAY, BLACK), "%2d  %-24.24s  %-24.24s %10ld", i + 1, rows[i].player, rows[i].bbs, rows[i].score);
            if (age >= 0) scr_printf(3, 23, ATTR(DGRAY, BLACK), "Fetched %ld minute%s ago.", age / 60, age / 60 == 1 ? "" : "s");
        }
        scr_center(24, pages > 1 ? "Left / Right: this BBS, all the BBSes   any other key: back" : "Any key: back", ATTR(DGRAY, BLACK));
        scr_flush();
        k = ui_wait_key(MENU_IDLE_MS);
        if (pages > 1 && (k == KEY_LEFT || k == KEY_RIGHT || k == ' ')) { page = !page; mark = 0; snd_sfx(SFX_SELECT); }
        else return;
    }
}

/* ------------------------------------------------------------------ */
/*  The menu                                                           */
/* ------------------------------------------------------------------ */
static void backdrop(void)               /* a strip of ground under the sky, made of the game's own blocks */
{
    int x, y, i, j;
    static const unsigned char LAYER[7] = { B_GRASS, B_DIRT, B_DIRT, B_STONE, B_STONE, B_STONE, B_STONE };
    scr_clear(ATTR(GRAY, BLACK));
    for (y = 1; y <= 24; y++) for (x = 1; x <= 80; x++) {
        if (term_256()) { int d = y * 5; scr_putc2(x, y, 0xDF, TC(24 + d, 60 + d, 130 + d / 2), TC(26 + d, 63 + d, 131 + d / 2)); }
    }
    for (y = 18; y <= 24; y++) for (x = 0; x < 40; x++) {
        int id = LAYER[y - 18];
        unsigned h = (unsigned)(x * 7919 + y * 104729) * 2654435761u >> 24;
        if (y > 20 && h < 14) id = h < 5 ? B_DIAMOND_ORE : h < 9 ? B_GOLD_ORE : B_IRON_ORE; else if (y > 20 && h < 34) id = B_COAL_ORE;
        for (i = 0; i < 2; i++) {
            const Block *b = &BLOCK[id];
            j = id == B_GRASS ? 0 : (int)(h >> 1) & 1;
            if (term_256()) scr_putc2(x * 2 + 1 + i, y, 0xDF, TC(b->rgb[(j + i) & (id >= B_COAL_ORE)][0], b->rgb[(j + i) & (id >= B_COAL_ORE)][1], b->rgb[(j + i) & (id >= B_COAL_ORE)][2]), TC(b->rgb[1 - ((j + i) & (id >= B_COAL_ORE))][0], b->rgb[1 - ((j + i) & (id >= B_COAL_ORE))][1], b->rgb[1 - ((j + i) & (id >= B_COAL_ORE))][2]));
            else scr_putc(x * 2 + 1 + i, y, b->ch[i], b->attr);
        }
    }
}
static void logo(void)                   /* built of the game's blocks: grass on dirt on stone */
{
    static const char *const ART[5] = {
        " ##  #  # #### ###  ### ###   ##  #### ###",
        "#  # ## # #     #  #    #  # #  # #     # ",
        "#### # ## ###   #  #    ###  #### ###   # ",
        "#  # #  # #     #  #    # #  #  # #     # ",
        "#  # #  # ####  #   ### #  # #  # #     # " };
    static const unsigned char START[10] = { 0, 5, 10, 15, 19, 24, 29, 34, 39, 43 }, OF[5] = { B_GRASS, B_DIRT, B_DIRT, B_STONE, B_STONE };
    int n, x, y, i, at = 3;
    for (n = 0; n < 9; at += (START[n + 1] - START[n] - 1) * 2 + 1, n++) for (y = 0; y < 5; y++) for (x = START[n]; x < START[n + 1] - 1; x++) {
        const Block *b = &BLOCK[OF[y]];
        if (ART[y][x] != '#') continue;
        for (i = 0; i < 2; i++) {
            const unsigned char *u = b->rgb[y ? (x + i) & 1 : 0], *d = b->rgb[y ? (x + i + 1) & 1 : 1];
            if (term_256()) scr_putc2(at + (x - START[n]) * 2 + i, y + 3, 0xDF, TC(u[0], u[1], u[2]), TC(d[0], d[1], d[2]));
            else scr_putc(at + (x - START[n]) * 2 + i, y + 3, b->ch[i], b->attr);
        }
    }
}

static void notice(const char *title, const char *text)
{
    int w = (int)strlen(text) + 6, x = (80 - w) / 2 + 1;
    scr_fill(x, 10, w, 5, ' ', ATTR(WHITE, BLUE));
    scr_put(x + 3, 11, title, ATTR(YELLOW, BLUE));
    scr_put(x + 3, 13, text, ATTR(WHITE, BLUE));
    scr_flush();
    ui_wait_key(MENU_IDLE_MS);
}

enum { L_SURVIVE, L_BUILD, L_TOGETHER, L_SCORES, L_NEW, L_HELP, L_SOUND, L_MUSIC, L_DISPLAY, L_QUIT, L_COUNT };
static void lobby(void)
{
    static const char HOT[L_COUNT] = { 'S', 'B', 'T', 'R', 'N', 'H', 'F', 'M', 'V', 'Q' };
    int sel = 0, k, i, pick;
    for (;;) {
        char path[80], t[L_COUNT][60], names[MAX_HERE][36];
        int have[2], here = share_who(names, MAX_HERE);
        FILE *f;
        snd_music(MUS_TITLE);
        for (i = 0; i < 2; i++) { world_path(i, path, sizeof path); f = fopen(path, "rb"); have[i] = f != NULL; if (f) fclose(f); }
        if (caps_hd_on()) { scr_clear(ATTR(GRAY, BLACK)); scr_invalidate(); scr_hole(1, 1, SCR_W, SCR_H); caps_draw_title(); }
        else { backdrop(); logo(); }
        strcpy(t[L_SURVIVE], have[0] ? "Survival: go on" : "Survival: a new world");
        strcpy(t[L_BUILD], have[1] ? "Creative: go on" : "Creative: a new world");
        if (here == 1) snprintf(t[L_TOGETHER], sizeof t[0], "Play together: %.16s is in", names[0]);
        else if (here) snprintf(t[L_TOGETHER], sizeof t[0], "Play together: %d are in", here);
        else strcpy(t[L_TOGETHER], "Play together: nobody in yet");
        strcpy(t[L_SCORES], "Best survivors");
        strcpy(t[L_NEW], "Start a world over");
        strcpy(t[L_HELP], "How to play");
        snprintf(t[L_SOUND], sizeof t[0], "Sound: %s", !snd_kind() ? "none on this terminal" : g_prefs.sound ? "on" : "off");
        snprintf(t[L_MUSIC], sizeof t[0], "Music: %s", !snd_music_ok() ? "none on this terminal" : g_prefs.music ? "on" : "off");
        snprintf(t[L_DISPLAY], sizeof t[0], "Display: %s", caps_display_name());
        strcpy(t[L_QUIT], "Leave");
        scr_fill(21, 9, 40, L_COUNT + 2, ' ', ATTR(GRAY, BLACK));
        for (i = 0; i < L_COUNT; i++) {
            scr_fill(23, 10 + i, 36, 1, ' ', i == sel ? ATTR(BLACK, GREEN) : ATTR(GRAY, BLACK));
            scr_putc(24, 10 + i, (unsigned char)HOT[i], i == sel ? ATTR(WHITE, GREEN) : ATTR(YELLOW, BLACK));
            scr_printf(27, 10 + i, i == sel ? ATTR(WHITE, GREEN) : ATTR(GRAY, BLACK), "%.31s", t[i]);
        }
        scr_printf(caps_hd_on() ? 17 : 2, caps_hd_on() ? 24 : 1, ATTR(WHITE, BLACK), " ANetCRAFT v%s  by StingRay - A-Net Online BBS ", ANETCRAFT_VERSION);
        scr_flush();
        k = ui_wait_key(MENU_IDLE_MS);
        pick = -1;
        if (k == KEY_NONE) return;
        if (k == KEY_UP) sel = (sel + L_COUNT - 1) % L_COUNT;
        else if (k == KEY_DOWN) sel = (sel + 1) % L_COUNT;
        else if (k == KEY_ENTER || k == ' ') pick = sel;
        else if (k == KEY_ESC) pick = L_QUIT;
        else for (i = 0; i < L_COUNT; i++) if (k == HOT[i]) pick = i;
        snd_sfx(SFX_SELECT);
        if (pick < 0) continue;
        sel = pick;
        if (pick == L_QUIT) return;
        if (pick == L_HELP) ui_help();
        else if (pick == L_SCORES) show_scores(0);
        else if (pick == L_DISPLAY) next_display();
        else if (pick == L_SOUND) toggle_sound();
        else if (pick == L_MUSIC) toggle_music();
        else {
            int creative = pick == L_BUILD, fresh = 0;
            if (pick == L_TOGETHER) {
                int how = share_join(g_player, who());
                s_lost = 0;
                if (how != JOIN_OK) {
                    notice("NOT THIS TIME", how == JOIN_FULL ? "The world is full: eight are in it already." : how == JOIN_TWICE ? "You're already in there, on another node." : "The shared world can't be opened. Tell the sysop.");
                    continue;
                }
#ifdef AC_TESTING
                share_lock(); test_setup(); share_unlock();
#endif
                play();
                if (s_better && s_rank && term_online()) show_scores(s_rank);
                continue;
            }
            if (pick == L_NEW) {
                if (!have[0] && !have[1]) continue;
                creative = !have[0] || (have[1] && !ui_yes("WHICH WORLD?", "Start over in Survival? (No: Creative)"));
                if (!ui_yes("ARE YOU SURE?", creative ? "Your Creative world will be gone." : "Your Survival world will be gone.")) continue;
                fresh = 1;
            }
            world_path(creative, path, sizeof path);
            seat_take(path); s_lost = 0;
            if (fresh || !have[creative] || !load_game(path, who(), PART_PLAYER | PART_WORLD)) {
                char bad[100];
                if (have[creative] && !fresh) {          /* it's there but can't be read: keep it for the sysop */
                    snprintf(bad, sizeof bad, "%s.bad", path);
                    replace_file(path, bad);
                }
                game_new((unsigned)time(NULL) ^ (unsigned)getpid() << 16, creative);
#ifdef AC_TESTING
                if (getenv("AC_SEED")) game_new((unsigned)atoi(getenv("AC_SEED")), creative);
                test_setup();
#endif
            }
            G.together = 0;
            snprintf(g_path, sizeof g_path, "%s", path);
            play();
            if (s_lost && term_online()) notice("ON ANOTHER NODE", "You came in again and went on with this world there.");
            if (s_better && s_rank && term_online()) show_scores(s_rank);
        }
        if (!term_online()) return;
    }
}

/* OpenDoors calls this on every exit, a dropped line and an expired time
 * limit included: the world is kept. */
static void before_exit(void)
{
    leave_world();
    ibbs_spawn_sync();
    snd_stop();
    term_hold_stop();
    caps_stop();
    term_shutdown();
}

int main(int argc, char *argv[])
{
    if (argc == 2 && (!strcmp(argv[1], "--version") || !strcmp(argv[1], "-V"))) { printf("ANetCRAFT v%s\n", ANETCRAFT_VERSION); return 0; }
    go_home(argc, argv);
#ifndef _WIN32
    signal(SIGPIPE, SIG_IGN);           /* a hang-up reads as lost carrier, it doesn't kill the door */
#endif
    make_dir("data"); make_dir("data/worlds");
    {
        int rc = ibbs_cli(argc, argv);  /* --enroll / --sync / --interbbs-test */
        if (rc >= 0) return rc;
    }
    fix_drop_file(argc, argv);
    od_parse_cmd_line(argc, argv);
    od_control.od_disable |= DIS_NAME_PROMPT | DIS_BPS_SETTING;
    snprintf(od_control.od_prog_name, sizeof od_control.od_prog_name, "ANetCRAFT");
    od_init();
    drop_cleanup();
    od_control.od_page_pausing = FALSE;
    od_control.od_inactivity = 0;       /* our own idle timers */
    od_set_statusline(STATUS_NONE);
    od_control.od_before_exit = before_exit;
    if (od_control.user_handle[0]) snprintf(g_player, sizeof g_player, "%s", od_control.user_handle);
    else if (od_control.user_name[0]) snprintf(g_player, sizeof g_player, "%s", od_control.user_name);
    prefs_load(g_player);
    ibbs_spawn_sync();
    term_init();
    caps_detect();
    caps_start();
    caps_set_color(g_prefs.colors);
    g_snd.sound = g_prefs.sound; g_snd.music = g_prefs.music;
    snd_start();
    lobby();
    od_exit(0, FALSE);
    return 0;
}

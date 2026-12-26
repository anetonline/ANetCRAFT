/* ANetCRAFT Door -- C/OpenDoors rewrite, main tick loop.
 *
 * Phase 0 proved the real-time non-blocking tick loop pattern itself
 * (see the git history / plan for that story -- every other OpenDoors
 * door in this environment is turn-based/blocking-input, this one
 * genuinely isn't). Phase 1 added world generation + the 16-color
 * diff renderer. This phase adds a real player: physics (gravity/
 * collision/swim/fly), mining/placing via an arrow-key-selected cursor
 * target, and a hotbar.
 */
#include "../include/anetcraft.h"
#include "../include/world.h"
#include "../include/render.h"
#include "../include/input.h"
#include "../include/player.h"
#include "../include/mining.h"
#include "../include/ui.h"
#include "../include/mob.h"
#include "../include/progress.h"
#include "../include/save.h"
#include "../include/mp.h"
#include "OpenDoor.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define TICK_MS 80  /* 12.5 Hz -- matches the original C# game's TICK_MS */
#define VIEW_W  78  /* leaves a 1-col margin on an 80-col terminal */
#define VIEW_H  20  /* rows 2..21; row 1 = status, rows 22-24 reserved for later phases' UI */

/* CRLF-safe output chokepoint -- od_disp_str()/od_printf() never
   translate a bare '\n' to '\r\n' (confirmed against OpenDoors' own
   source, not assumed), which staircases text on a real telnet/SSH
   terminal even though it looks fine through a cooked-mode local PTY.
   Tracks the last character sent across calls and inserts '\r' before
   any '\n' not already preceded by one -- same fix already proven in
   RDQ3's common.c dout(), not reinvented here. */
static char g_dout_last_char = 0;

void ac_dout(const char *s) {
    char buf[4096];
    size_t bi = 0;
    const char *p;
    if (!s) return;
    for (p = s; *p; ++p) {
        char c = *p;
        if (c == '\n' && g_dout_last_char != '\r') {
            if (bi + 1 >= sizeof(buf)) { buf[bi] = 0; od_disp_str(buf); bi = 0; }
            buf[bi++] = '\r';
        }
        if (bi + 1 >= sizeof(buf)) { buf[bi] = 0; od_disp_str(buf); bi = 0; }
        buf[bi++] = c;
        g_dout_last_char = c;
    }
    if (bi) { buf[bi] = 0; od_disp_str(buf); }
}

void ac_doutf(const char *fmt, ...) {
    char buf[4096];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    ac_dout(buf);
}

static void clear_screen(void) {
    /* Real bug found live (2026-09-25, screenshot: the whole lobby
       screen painted solid blue after confirming a quit from a
       multiplayer host session). \x1b[2J (erase entire screen) fills
       with whatever SGR background is CURRENTLY active -- it doesn't
       reset anything itself. This is the shared "get to a blank slate"
       primitive used everywhere in the game (lobby, quit messages, the
       mode-transition clear elsewhere), so a caller that reaches it
       right after something left a color active (the MP host/guest
       tag, in the reported case) got a colored screen instead of a
       cleared one. \x1b[0m first makes every caller correct regardless
       of what SGR state preceded it. */
    ac_dout("\x1b[0m\x1b[2J\x1b[H");
}

static char g_message[80];

static void set_message(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(g_message, sizeof(g_message), fmt, ap);
    va_end(ap);
}

static void draw_status(unsigned long tick, const AcPlayer *p) {
    double dt = ac_day_t(tick);
    const char *daypart = (dt < 0.15) ? "Dawn" : (dt < 0.5) ? "Day" :
                          (dt < 0.65) ? "Dusk" : "Night";
    /* Real gap found live (screenshot from a real 80-col terminal):
       the previous format string measured out to 84 characters at
       worst case (long item name + "Night" + a 6-digit tick), 4 over
       an 80-col line -- the overflow auto-wrapped onto row 2, leaving
       a stray blue-background cell in the corner of the world
       viewport. My own PTY tests never caught this because they only
       diffed plain-text character grids, never actual column widths
       or colors. This format tops out at 77 chars even at worst case
       (verified: HP 20/Hunger 20/"Diamond Sword" -- the longest item
       name/"Night"/a 6-digit tick). */
    ac_doutf("\x1b[1;1H\x1b[0;1;37;44m\x1b[2K ANetCRAFT | HP %2d Hunger %2d | Holding: %-14.14s | %-5s | Tick %6lu ",
              p->hp, p->hunger, ac_item_name(ac_player_held(p)), daypart, tick);
    /* %-77.77s both pads short messages AND caps long ones -- a plain
       %-77s only pads (a message somehow over 77 chars would still
       overflow onto row 23, the same bug class as above). */
    ac_doutf("\x1b[22;1H\x1b[0;1;33;40m\x1b[2K %-77.77s", g_message);
    ac_doutf("\x1b[23;1H\x1b[0;37;40m\x1b[2K WASD=move  Space=jump  Arrows=target  F=mine  P=place  1-9=hotbar  Q=quit");
}

/* Bundles the live game state into an AcSaveState and writes it --
 * the live locals (world/player/mobs/tick/progress) stay the game
 * loop's own separate variables the whole time; this is the only
 * place they get copied together, right at the moment of saving. */
static int save_now(const char *path, unsigned long tick, const AcWorld *w,
                     const AcPlayer *p, const AcMob mobs[MAX_MOBS],
                     const AcProgress *pr) {
    AcSaveState st;
    st.tick = tick;
    st.world = *w;
    st.player = *p;
    memcpy(st.mobs, mobs, sizeof(st.mobs));
    st.progress = *pr;
    return ac_save_game(path, &st);
}

/* Guest side of local multiplayer -- deliberately a separate, self-
 * contained loop rather than woven into the single-player/host loop
 * below. A guest never touches world generation, mob simulation,
 * physics, mining, or save/load at all -- it only sends input intent
 * and renders whatever the host broadcasts (see mp.h's own module
 * comment for why: fully host-authoritative, no client-side
 * prediction/reconciliation to get wrong). Keeping this in its own
 * function means the well-tested single-player path below never has
 * to branch around guest-only special cases. */
static void run_guest_loop(AcDoor *door, AcRenderer *rend, const char *save_dir) {
    char host_path[AC_SAVE_PATH_MAX], guest_path[AC_SAVE_PATH_MAX];
    AcMpHostState hs;
    int have_host = 0;
    int cursor_dx = 1, cursor_dy = 0;
    int quit = 0;
    unsigned long local_tick = 0;

    ac_mp_paths(save_dir, host_path, guest_path);
    memset(&hs, 0, sizeof(hs));

    clear_screen();
    ac_dout("Waiting for a host to join...\r\n"
             "(the host must be running ANetCRAFT with -mp host in this same saves dir)\r\n");

    while (!quit) {
        if (!od_carrier() && !door->local) break;

        AcMpGuestInput in;
        memset(&in, 0, sizeof(in));
        snprintf(in.guest_name, sizeof(in.guest_name), "%s", door->user_name);

        {
            AcKeyEvent evs[16];
            int n = ac_input_poll(evs, 16);
            int e;
            for (e = 0; e < n; e++) {
                if (evs[e].kind == AC_KEY_UP) cursor_dy--;
                else if (evs[e].kind == AC_KEY_DOWN) cursor_dy++;
                else if (evs[e].kind == AC_KEY_LEFT) cursor_dx--;
                else if (evs[e].kind == AC_KEY_RIGHT) cursor_dx++;
                else if (evs[e].kind == AC_KEY_CHAR) {
                    char c = evs[e].ch;
                    /* Same protection as the host/single-player loop
                       (real gap reported live, 2026-09-25) -- W is
                       jump here too, so the same mistyped-Q risk
                       applies. Guest holds no state of its own to
                       lose (the host owns persistence), so this is a
                       simple inline Y/N rather than the full
                       AcUiState overlay machinery the host loop uses. */
                    if (c == 'q' || c == 'Q') {
                        ac_doutf("\x1b[23;1H\x1b[0;1;37;41m\x1b[2K Leave multiplayer? Y/N ");
                        for (;;) {
                            AcKeyEvent cevs[4];
                            int cn, ce, answered = 0;
                            if (!od_carrier() && !door->local) { quit = 1; answered = 1; break; }
                            cn = ac_input_poll(cevs, 4);
                            for (ce = 0; ce < cn; ce++) {
                                if (cevs[ce].kind == AC_KEY_CHAR &&
                                    (cevs[ce].ch == 'y' || cevs[ce].ch == 'Y')) {
                                    quit = 1; answered = 1; break;
                                }
                                if ((cevs[ce].kind == AC_KEY_CHAR &&
                                     (cevs[ce].ch == 'n' || cevs[ce].ch == 'N')) ||
                                    cevs[ce].kind == AC_KEY_ESCAPE) {
                                    answered = 1; break;
                                }
                            }
                            if (answered) break;
                            od_sleep(TICK_MS);
                        }
                        ac_doutf("\x1b[23;1H\x1b[0;37;40m\x1b[2K WASD=move  Arrows=target  F=mine  P=place  Q=quit  (guest -- host runs the simulation)");
                    }
                    else if (c == 'a' || c == 'A') in.move_left = 1;
                    else if (c == 'd' || c == 'D') in.move_right = 1;
                    else if (c == 'w' || c == 'W' || c == ' ') in.jump_up = 1;
                    else if (c == 's' || c == 'S') in.down = 1;
                    else if (c == 'f' || c == 'F') in.want_mine = 1;
                    else if (c == 'p' || c == 'P') in.want_place = 1;
                    else if (c >= '1' && c <= '9') in.hot_sel = c - '1';
                }
            }
        }
        if (quit) break;
        in.cursor_dx = cursor_dx;
        in.cursor_dy = cursor_dy;
        ac_mp_write_guest_input(guest_path, &in);

        have_host = ac_mp_read_host_state(host_path, &hs);

        local_tick++;
        if (!have_host) {
            ac_doutf("\x1b[1;1H\x1b[0;1;37;44m\x1b[2K ANetCRAFT (guest)  |  no host connection  |  tick %-6lu ", local_tick);
        } else {
            int cam_x = (int)hs.guest_player.x - VIEW_W / 2;
            int cam_y = (int)hs.guest_player.y - VIEW_H / 2;
            if (cam_x < 0) cam_x = 0;
            if (cam_x > WORLD_W - VIEW_W) cam_x = WORLD_W - VIEW_W;
            if (cam_y < 0) cam_y = 0;
            if (cam_y > WORLD_H - VIEW_H) cam_y = WORLD_H - VIEW_H;

            ac_draw_world_view(rend, &hs.world, cam_x, cam_y);

            /* Both players -- host in one color, guest (this client) in another. */
            {
                const AcPlayer *me = &hs.guest_player, *other = &hs.host_player;
                int i;
                for (i = 0; i < 2; i++) {
                    const AcPlayer *pl = i == 0 ? me : other;
                    short bodyfg = i == 0 ? 31 : 34; /* red=me, blue=host */
                    int col = ac_player_bx(pl) - cam_x;
                    int feet = ac_player_by(pl) - cam_y;
                    if (col < 0 || col >= VIEW_W) continue;
                    if (feet >= 0 && feet < VIEW_H) ac_renderer_set(rend, col, feet, '\xDB', bodyfg, -1, 1);
                    if (feet - 1 >= 0 && feet - 1 < VIEW_H) ac_renderer_set(rend, col, feet - 1, '@', 33, -1, 1);
                }
            }
            {
                int mi;
                for (mi = 0; mi < MAX_MOBS; mi++) {
                    const AcMob *mb = &hs.mobs[mi];
                    if (!mb->active || mb->dead) continue;
                    const AcMobSpec *spec = &AC_MOB_SPEC[mb->type];
                    int mcol = (int)mb->x - cam_x, mrow = (int)mb->y - cam_y;
                    if (mcol < 0 || mcol >= VIEW_W) continue;
                    if (mrow >= 0 && mrow < VIEW_H)
                        ac_renderer_set(rend, mcol, mrow, spec->body_ch, spec->body_fg, -1, spec->body_bold);
                    if (mrow - 1 >= 0 && mrow - 1 < VIEW_H)
                        ac_renderer_set(rend, mcol, mrow - 1, spec->head_ch, spec->head_fg, -1, spec->head_bold);
                }
            }
            ac_renderer_flush(rend, 2);
            /* Same overflow class fixed in the host-side draw_status()
               -- worst case here landed at exactly 80 chars (zero
               margin) AND host_name has no length cap at all (a real
               BBS username can run up to 63 chars, not just the
               14-char field width assumed here), so a longer name
               would have genuinely overflowed onto row 2. %-14.14s
               caps it. */
            ac_doutf("\x1b[1;1H\x1b[0;1;37;44m\x1b[2K ANetCRAFT (guest) | HP %2d Hunger %2d | Host: %-14.14s | Tick %6lu ",
                      hs.guest_player.hp, hs.guest_player.hunger, hs.host_name, local_tick);
            ac_doutf("\x1b[23;1H\x1b[0;37;40m\x1b[2K WASD=move  Arrows=target  F=mine  P=place  Q=quit  (guest -- host runs the simulation)");
        }

        od_sleep(TICK_MS);
    }

    clear_screen();
    ac_dout("Left multiplayer.\r\n");
}

/* Real gap found live (Jerry's own testing): the game used to jump
 * straight into a Survival new-game with no way to choose Creative
 * short of a sysop-configured `-creative` command-line flag on the
 * door entry -- not something a player can pick for themselves, and
 * not how the original C# game worked either (it had a real
 * RunLobby() screen). This is that screen's replacement: New Game
 * (Survival/Creative) or Continue an existing save, shown every
 * session unless -creative is passed (kept as a power-user override
 * for quick sysop testing, per the original CLI convention). */
typedef enum {
    LOBBY_NEW_SURVIVAL,
    LOBBY_NEW_CREATIVE,
    LOBBY_CONTINUE,
    /* Real gap found live (Jerry's own testing, after the lobby above
       had already shipped): multiplayer was only ever reachable via
       -mp host/-mp guest command-line flags -- nothing in the lobby
       itself offered it, so a player launching the door normally had
       no way to find it at all. LOBBY_MP_HOST always starts a fresh
       survival world as host (the dominant real use case -- two
       people starting a shared game together); hosting FROM a
       continued save or in creative mode is still reachable via the
       CLI flags, kept as the power-user path rather than cluttering
       this menu with every combination. LOBBY_MP_JOIN is handled
       identically to -mp guest -- it never touches single-player
       world gen/save/load at all (see run_guest_loop's own comment). */
    LOBBY_MP_HOST,
    LOBBY_MP_JOIN,
    LOBBY_QUIT
} AcLobbyChoice;

/* Draws a horizontal double-line border segment (CP437 0xC9/0xCD/0xBB
 * for the top row, 0xC8/0xCD/0xBC for the bottom) at (row, col),
 * `inner` characters of 0xCD between the two corner glyphs. Kept as
 * its own helper since it's the one piece genuinely awkward to inline
 * -- everything else in the lobby is a single ac_doutf() call. */
static void lobby_border(int row, int col, int inner, char left, char right) {
    char buf[96];
    int n = 0, i;
    n += snprintf(buf + n, sizeof(buf) - (size_t)n, "\x1b[%d;%dH\x1b[0;32m%c", row, col, left);
    for (i = 0; i < inner && n < (int)sizeof(buf) - 4; i++) buf[n++] = '\xCD';
    buf[n] = 0;
    ac_dout(buf);
    ac_doutf("%c\x1b[0m", right);
}

static AcLobbyChoice run_lobby(AcDoor *door, int has_save, unsigned long saved_tick,
                                int saved_creative) {
    AcLobbyChoice choice = LOBBY_QUIT;
    int done = 0;
    const int bw = 52, lx = (80 - 52) / 2 + 1; /* box width + centered left edge, matching the original's own layout */
    int row;

    clear_screen();

    /* Title box -- same double-line-border + centered-title shape the
       original C# game's own RunLobby() used, redone in 16-color SGR
       and CP437 box-drawing bytes instead of 24-bit truecolor (per
       the confirmed color-mode decision for this whole rewrite). */
    /* Padding widths computed precisely as (bw-2 inner width) minus
       each line's real visible character count -- verified with a
       throwaway length calc, not eyeballed (an off-by-2 in the title
       line slipped through an eyeballed guess on the first pass). */
    lobby_border(3, lx, bw - 2, '\xC9', '\xBB');
    ac_doutf("\x1b[4;%dH\x1b[0;32m\xBA\x1b[1;33m  \xDB ANetCRAFT \xDB\x1b[0;32m%*s\xBA\x1b[0m", lx, 35, "");
    ac_doutf("\x1b[5;%dH\x1b[0;32m\xBA\x1b[1;32m  A BBS Minecraft Adventure\x1b[0;32m%*s\xBA\x1b[0m", lx, 23, "");
    ac_doutf("\x1b[6;%dH\x1b[0;32m\xBA%*s\xBA\x1b[0m", lx, bw - 2, "");
    lobby_border(7, lx, bw - 2, '\xC8', '\xBC');

    /* Single-spaced (not double, like the original pass) now that there
       are 5 action lines instead of 3 -- keeps "Choice:" comfortably
       inside a standard 80x24 screen instead of running off the bottom.
       Verified against the actual row math below, not eyeballed. */
    row = 9;
    if (has_save) {
        double day = (double)saved_tick / (double)DAY_TICK + 1.0;
        ac_doutf("\x1b[%d;%dH\x1b[1;36m1\x1b[0;37m) Continue  \x1b[0;1;30m[%s, Day %d]\x1b[0m",
                  row, lx + 2, saved_creative ? "Creative" : "Survival", (int)day);
        row += 1;
    }
    ac_doutf("\x1b[%d;%dH\x1b[1;32m2\x1b[0;37m) New Game -- Survival\x1b[0m", row, lx + 2); row += 1;
    ac_doutf("\x1b[%d;%dH\x1b[1;33m3\x1b[0;37m) New Game -- Creative\x1b[0m", row, lx + 2); row += 1;
    ac_doutf("\x1b[%d;%dH\x1b[1;36mH\x1b[0;37m) Host Multiplayer\x1b[0m", row, lx + 2); row += 1;
    ac_doutf("\x1b[%d;%dH\x1b[1;36mJ\x1b[0;37m) Join Multiplayer\x1b[0m", row, lx + 2); row += 2;
    ac_doutf("\x1b[%d;%dH\x1b[1;31mQ\x1b[0;37m) Quit\x1b[0m", row, lx + 2); row += 2;
    if (has_save) {
        ac_doutf("\x1b[%d;%dH\x1b[0;1;30mStarting a new game overwrites your save on your next save/quit.\x1b[0m", row, lx + 2);
        row++;
    }
    ac_doutf("\x1b[%d;%dH\x1b[0;1;30mSurvival/Creative: play solo. Host/Join: play together --\x1b[0m", row, lx + 2); row++;
    ac_doutf("\x1b[%d;%dH\x1b[0;1;30mHost starts a fresh shared world; Join connects to it.\x1b[0m", row, lx + 2); row += 2;
    ac_doutf("\x1b[%d;%dH\x1b[0;37mChoice: \x1b[0m", row, lx + 2);

    while (!done) {
        if (!od_carrier() && !door->local) { choice = LOBBY_QUIT; break; }

        AcKeyEvent evs[8];
        int n = ac_input_poll(evs, 8);
        int e;
        for (e = 0; e < n; e++) {
            if (evs[e].kind != AC_KEY_CHAR) continue;
            char c = evs[e].ch;
            if (c == '1' && has_save) { choice = LOBBY_CONTINUE; done = 1; }
            else if (c == '2') { choice = LOBBY_NEW_SURVIVAL; done = 1; }
            else if (c == '3') { choice = LOBBY_NEW_CREATIVE; done = 1; }
            else if (c == 'h' || c == 'H') { choice = LOBBY_MP_HOST; done = 1; }
            else if (c == 'j' || c == 'J') { choice = LOBBY_MP_JOIN; done = 1; }
            else if (c == 'q' || c == 'Q') { choice = LOBBY_QUIT; done = 1; }
            if (done) break;
        }
        if (!done) od_sleep(TICK_MS);
    }
    return choice;
}

int main(int argc, char **argv) {
    AcDoor door;
    AcWorld world;
    AcRenderer rend;
    AcPlayer player;
    AcUiState ui;
    AcMob mobs[MAX_MOBS];
    AcProgress progress;
    unsigned long tick = 0;
    int quit = 0;
    int carrier_lost = 0;
    /* Real gap reported live (2026-09-25): a confirmed quit used to end
       the door session outright -- the only way back to a fresh game
       was reconnecting entirely. first_round==1 is the ONLY time CLI
       -mp host/-creative are honored (matching their existing
       "power-user override for THIS launch" convention, not "force
       every future lobby round too") -- everything else about a
       lobby-loop iteration (mp_mode, guest_connected, guest_player) is
       reset before subsequent rounds so a returning player sees a
       clean single-player-by-default menu. */
    int first_round = 1;
    int cursor_dx = 1, cursor_dy = 0;
    int i;
    int spawn_x, spawn_y;
    char save_path[AC_SAVE_PATH_MAX];
    const char *save_dir = "saves";
    int mp_mode = 0; /* 0=none, 1=host, 2=guest */
    char mp_host_path[AC_SAVE_PATH_MAX], mp_guest_path[AC_SAVE_PATH_MAX];
    AcPlayer guest_player;
    int guest_connected = 0;

    if (!ac_door_init(&door, argc, argv)) {
        od_exit(1, FALSE);
        return 1;
    }

    od_clear_keybuffer();
    srand((unsigned int)time(NULL));

    if (!ac_renderer_init(&rend, VIEW_W, VIEW_H)) {
        ac_dout("Out of memory allocating the view buffer.\r\n");
        ac_door_close(&door);
        od_exit(1, FALSE);
        return 1;
    }

    for (i = 1; i < argc - 1; i++)
        if (strcmp(argv[i], "--saves") == 0) save_dir = argv[i + 1];
    ac_save_path(save_dir, door.user_name, save_path);

    for (i = 1; i < argc - 1; i++)
        if (strcmp(argv[i], "-mp") == 0) {
            if (strcmp(argv[i + 1], "host") == 0) mp_mode = 1;
            else if (strcmp(argv[i + 1], "guest") == 0) mp_mode = 2;
        }
    if (mp_mode == 2) {
        /* Guest is a fully separate, self-contained loop (see
           run_guest_loop's own comment for why) -- it never touches
           single-player world gen/save/load at all. */
        run_guest_loop(&door, &rend, save_dir);
        ac_renderer_free(&rend);
        ac_door_close(&door);
        od_exit(0, FALSE);
        return 0;
    }
    if (mp_mode == 1) ac_mp_paths(save_dir, mp_host_path, mp_guest_path);
    memset(&guest_player, 0, sizeof(guest_player));

    for (;;) {
        AcLobbyChoice choice;

        if (!first_round) {
            mp_mode = 0;
            guest_connected = 0;
            memset(&guest_player, 0, sizeof(guest_player));
        }

        {
            AcSaveState loaded;
            int has_save = ac_load_game(save_path, &loaded);
            int cli_creative = 0;

            if (first_round)
                for (i = 1; i < argc; i++)
                    if (strcmp(argv[i], "-creative") == 0) cli_creative = 1;

            /* -creative skips the lobby entirely -- power-user override
               for quick sysop testing, matching the original CLI
               convention, and (like -mp host) only ever applies to this
               first launch, not to a lobby round reached by returning
               from a session. Everyone else sees the real menu (the gap
               Jerry found: there was no way to choose Creative from
               inside the game at all before this). */
            choice = cli_creative ? LOBBY_NEW_CREATIVE :
                     run_lobby(&door, has_save, loaded.tick, loaded.player.creative);

            if (choice == LOBBY_QUIT) {
                clear_screen();
                break;
            }

            if (choice == LOBBY_MP_JOIN) {
                /* Same handling as the CLI -mp guest path above -- a
                   fully separate, self-contained loop that never
                   touches single-player world gen/save/load. Loops
                   back to this same lobby afterward instead of exiting
                   the door session, same as the host/single-player
                   path below. */
                run_guest_loop(&door, &rend, save_dir);
                first_round = 0;
                continue;
            }

            if (choice == LOBBY_MP_HOST) {
                /* Mirrors what the CLI -mp host path already set up
                   before the lobby ran (top of main(), above) -- done
                   here too so picking "Host Multiplayer" from the menu
                   works without needing the CLI flag at all. */
                mp_mode = 1;
                ac_mp_paths(save_dir, mp_host_path, mp_guest_path);
            }

            if (choice == LOBBY_CONTINUE && has_save) {
                tick = loaded.tick;
                world = loaded.world;
                player = loaded.player;
                /* Real gap found live (Jerry's own testing led to a re-
                   review of this whole block): a stray unconditional
                   memset(mobs,...) used to run AFTER this load, wiping
                   every mob a save had just restored -- mobs never
                   actually survived a save/load round-trip in practice.
                   The earlier save/load PTY test only checked inventory
                   persistence, not mobs, so this slipped through. */
                memcpy(mobs, loaded.mobs, sizeof(mobs));
                progress = loaded.progress;
            } else {
                /* New game (or no save existed/it didn't validate --
                   missing/corrupt/from an incompatible build -- falling
                   back the same way the original load-failure path did). */
                int fixed_seed = -1;
                for (i = 1; i < argc - 1; i++)
                    if (strcmp(argv[i], "-seed") == 0) fixed_seed = atoi(argv[i + 1]);
                ac_world_generate(&world, fixed_seed);
                spawn_x = WORLD_W / 2;
                spawn_y = world.heights[spawn_x] - 2;
                ac_player_init(&player, (double)spawn_x, (double)spawn_y);
                memset(mobs, 0, sizeof(mobs));
                ac_progress_init(&progress);
                player.creative = (choice == LOBBY_NEW_CREATIVE);
            }
        }
        spawn_x = WORLD_W / 2;
        spawn_y = world.heights[spawn_x] - 2;

    ac_ui_init(&ui);
    set_message("Welcome to ANetCRAFT! Mine some wood to get started.");
    clear_screen();
    quit = 0;

    while (!quit) {
        if (!od_carrier() && !door.local) {
            ac_dout("\r\n\x1b[31m[carrier lost -- exiting]\x1b[0m\r\n");
            carrier_lost = 1;
            break;
        }

        int move_left = 0, move_right = 0, jump_up = 0, down = 0, want_mine = 0, want_place = 0;
        AcUiMode mode_before = ui.mode;

        {
            AcKeyEvent evs[16];
            int n = ac_input_poll(evs, 16);
            int e;
            for (e = 0; e < n; e++) {
                if (ui.mode != UI_GAME) {
                    const char *msg = ac_ui_handle_key(&ui, &player, &world, evs[e]);
                    if (msg) set_message("%s", msg);
                    continue;
                }
                if (evs[e].kind == AC_KEY_UP) {
                    cursor_dy--;
                } else if (evs[e].kind == AC_KEY_DOWN) {
                    cursor_dy++;
                } else if (evs[e].kind == AC_KEY_LEFT) {
                    cursor_dx--;
                } else if (evs[e].kind == AC_KEY_RIGHT) {
                    cursor_dx++;
                } else if (evs[e].kind == AC_KEY_CHAR) {
                    char c = evs[e].ch;
                    if (c == 'q' || c == 'Q') { ui.mode = UI_CONFIRM_QUIT; }
                    else if (c == 'a' || c == 'A') move_left = 1;
                    else if (c == 'd' || c == 'D') move_right = 1;
                    else if (c == 'w' || c == 'W' || c == ' ') jump_up = 1;
                    else if (c == 's' || c == 'S') down = 1;
                    else if (c == 'f' || c == 'F') want_mine = 1;
                    else if (c == 'p' || c == 'P') want_place = 1;
                    else if (c == 'e' || c == 'E') {
                        set_message(ac_eat_held(&player) ? "Ate %s." : "Nothing to eat.",
                                    ac_item_name(ac_player_held(&player)));
                    }
                    else if (c == 'i' || c == 'I') { ui.mode = UI_INVENTORY; ui.cursor = player.hot_sel; }
                    else if (c == 'c' || c == 'C') { ui.mode = UI_CRAFTING; ui.cursor = 0; }
                    else if (c == '?') { ui.mode = UI_HELP; ui.help_page = 0; }
                    else if (c >= '1' && c <= '9') player.hot_sel = c - '1';
                }
            }
            if (ui.confirmed_quit) {
                /* main() owns `quit` (it has to drive the save-on-quit
                   path below), so this is the handoff from
                   ac_ui_handle_key() -- see UI_CONFIRM_QUIT there. */
                quit = 1;
                ui.mode = UI_GAME;
                ui.confirmed_quit = 0;
            }
            if (cursor_dx * cursor_dx + cursor_dy * cursor_dy > player.reach * player.reach) {
                /* clamp the cursor back onto the reach circle rather
                   than just refusing the move, so it doesn't feel
                   stuck at the boundary */
                cursor_dx = (cursor_dx > player.reach) ? player.reach :
                            (cursor_dx < -player.reach) ? -player.reach : cursor_dx;
                cursor_dy = (cursor_dy > player.reach) ? player.reach :
                            (cursor_dy < -player.reach) ? -player.reach : cursor_dy;
            }
        }

        if (mode_before != ui.mode) {
            /* Entering or leaving an overlay -- clear the viewport area
               once so stale content from the other mode doesn't bleed
               through underneath the new one.

               Real bug found live (2026-09-25, screenshot from a real
               SyncTerm session while hosting multiplayer): \x1b[2K
               (erase in line) fills with whatever SGR background is
               CURRENTLY ACTIVE, not necessarily a neutral one -- it
               doesn't reset anything itself. The MP host/guest tag
               write below sets a blue background and (until the fix
               right there) never reset it afterward, so the very next
               mode-transition clear -- opening the new quit-confirm
               dialog, in the reported case -- inherited that blue and
               painted the whole overlay area with it instead of
               actually clearing it. \x1b[0m first makes this clear
               correct regardless of whatever SGR state preceded it,
               not just once the one known culprit is fixed. */
            int r;
            for (r = 2; r <= 21; r++) ac_doutf("\x1b[%d;1H\x1b[0m\x1b[2K", r);
            ac_renderer_full_redraw(&rend);
        }

        if (ui.mode == UI_GAME) {
            ac_player_physics(&player, &world, move_left, move_right, jump_up, down);

            int tx = ac_player_bx(&player) + cursor_dx;
            int ty = ac_player_by(&player) + cursor_dy;

            if (want_mine) {
                /* F on a cursor cell occupied by a living mob attacks
                   it instead of mining -- matches the original's
                   single "F" action serving both mine and attack. */
                int mi, hit_mob = -1;
                for (mi = 0; mi < MAX_MOBS; mi++) {
                    AcMob *mb = &mobs[mi];
                    if (!mb->active || mb->dead) continue;
                    int mbx = (int)mb->x, mby = (int)mb->y;
                    if (mbx == tx && (mby == ty || mby - 1 == ty)) { hit_mob = mi; break; }
                }
                if (hit_mob >= 0) {
                    int dmg = 4 + ac_sword_damage(ac_player_held(&player));
                    int died = ac_mob_take_damage(&mobs[hit_mob], dmg);
                    if (died) {
                        const AcMobSpec *spec = &AC_MOB_SPEC[mobs[hit_mob].type];
                        const char *win_msg = (mobs[hit_mob].type == MOB_GUARDIAN)
                                              ? ac_progress_note_guardian_defeated(&progress) : NULL;
                        ac_progress_note_kill(&progress, mobs[hit_mob].type);
                        if (spec->drop_id) {
                            int over = ac_player_add(&player, spec->drop_id, spec->drop_n);
                            set_message("Killed the %s! Got %s x%d%s", spec->name,
                                        ac_item_name(spec->drop_id), spec->drop_n,
                                        over ? " (some lost, inventory full)" : "");
                        } else {
                            set_message("Killed the %s!", spec->name);
                        }
                        if (win_msg) set_message("%s", win_msg); /* overrides -- takes priority */
                    } else {
                        set_message("Hit the %s.", AC_MOB_SPEC[mobs[hit_mob].type].name);
                    }
                } else {
                    int target_block = ac_world_get(&world, tx, ty);
                    AcMineResult r = ac_mine_tick(&player, &world, tx, ty);
                    if (r.broke && r.drop_id) {
                        const char *disc = ac_progress_note_ore(&progress, target_block);
                        if (r.overflow)
                            set_message("Got %s, but inventory full -- %d lost!",
                                        ac_item_name(r.drop_id), r.overflow);
                        else
                            set_message("Got %s x%d", ac_item_name(r.drop_id), r.drop_n);
                        if (disc) set_message("%s", disc); /* overrides -- first-discovery takes priority */
                    }
                }
            }
            if (want_place) {
                if (ac_place_block(&player, &world, tx, ty)) {
                    set_message("Placed %s", ac_item_name(ac_world_get(&world, tx, ty)));
                } else {
                    set_message("Can't place there.");
                }
            }

            /* Hunger drains slowly; starvation can bring hp all the
               way to 0 now (real death/respawn, below) -- unlike the
               original, which stopped just above 0 forever. */
            if (tick % 100 == 0 && player.hunger > 0) player.hunger--;
            if (player.hunger == 0 && player.hp > 0 && tick % 20 == 0) player.hp--;

            ac_mob_manager_tick(mobs, &world, &player, tick);
            {
                int mi;
                for (mi = 0; mi < MAX_MOBS; mi++) {
                    if (!mobs[mi].active || mobs[mi].dead) continue;
                    int dmg = ac_mob_ai_tick(&mobs[mi], &world, &player, tick);
                    if (dmg > 0 && player.hp > 0) {
                        player.hp -= dmg;
                        if (player.hp < 0) player.hp = 0;
                        set_message("The %s hit you!", AC_MOB_SPEC[mobs[mi].type].name);
                    }
                }
            }

            /* Real death/respawn (confirmed decision: full respawn at
               world spawn, HP/hunger restored, no item loss). */
            if (player.hp <= 0) {
                player.x = (double)spawn_x;
                player.y = (double)spawn_y;
                player.vx = 0.0; player.vy = 0.0;
                player.hp = PLAYER_MAX_HP;
                player.hunger = PLAYER_MAX_HUNGER;
                set_message("You died! Respawned at your starting point.");
            }

            /* Level progression + capstone guardian. */
            {
                const char *lvl_msg = ac_progress_check_level(&progress, ac_player_by(&player));
                if (lvl_msg) set_message("%s", lvl_msg);

                if (ac_progress_guardian_pending(&progress) &&
                    ac_level_for_y(ac_player_by(&player)) == AC_NUM_LEVELS - 1 &&
                    ac_player_count(&player, ITEM_DIAMOND_PICK) > 0 &&
                    ac_player_count(&player, ITEM_DIAMOND_SWORD) > 0) {
                    int slot = -1, mi;
                    for (mi = 0; mi < MAX_MOBS; mi++) if (!mobs[mi].active || mobs[mi].dead) { slot = mi; break; }
                    if (slot >= 0) {
                        ac_mob_spawn(&mobs[slot], MOB_GUARDIAN, player.x + (player.facing > 0 ? 6.0 : -6.0), player.y);
                        ac_progress_mark_guardian_spawned(&progress);
                        set_message("The Guardian stirs in the depths...");
                    }
                }
            }

            /* Host side of local multiplayer: read the guest's latest
               input intent and simulate their actions through the
               exact same functions used for the host's own player
               (physics/mining/placing) -- host-authoritative, no
               separate guest code path to keep in sync. Guest
               simulation only runs while the host itself is in normal
               play (not browsing a menu), same scope limitation as
               everything else in this block. */
            if (mp_mode == 1) {
                AcMpGuestInput gin;
                if (ac_mp_read_guest_input(mp_guest_path, &gin)) {
                    if (!guest_connected) {
                        guest_connected = 1;
                        ac_player_init(&guest_player, player.x + (player.facing > 0 ? -2.0 : 2.0), player.y);
                        set_message("%s joined the game!", gin.guest_name);
                    }
                    ac_player_physics(&guest_player, &world, gin.move_left, gin.move_right,
                                       gin.jump_up, gin.down);
                    if (gin.hot_sel >= 0 && gin.hot_sel < HOTBAR_N) guest_player.hot_sel = gin.hot_sel;
                    {
                        int gtx = ac_player_bx(&guest_player) + gin.cursor_dx;
                        int gty = ac_player_by(&guest_player) + gin.cursor_dy;
                        if (gin.want_mine) {
                            AcMineResult gr = ac_mine_tick(&guest_player, &world, gtx, gty);
                            if (gr.broke && gr.drop_id) ac_progress_note_ore(&progress, ac_world_get(&world, gtx, gty));
                        }
                        if (gin.want_place) ac_place_block(&guest_player, &world, gtx, gty);
                    }
                } else if (guest_connected) {
                    guest_connected = 0;
                    set_message("Guest disconnected.");
                }

                {
                    AcMpHostState hs;
                    memset(&hs, 0, sizeof(hs));
                    hs.tick = tick;
                    snprintf(hs.host_name, sizeof(hs.host_name), "%s", door.user_name);
                    hs.guest_connected = guest_connected;
                    hs.world = world;
                    memcpy(hs.mobs, mobs, sizeof(hs.mobs));
                    hs.host_player = player;
                    hs.guest_player = guest_player;
                    ac_mp_write_host_state(mp_host_path, &hs);
                }
            }
        }

        /* Autosave, and save-on-quit -- matches the original's ~60s
           autosave cadence (750 ticks * 80ms). Periodic autosave stays
           scoped to UI_GAME (unchanged); a confirmed quit must always
           save regardless of ui.mode -- by the time Y is pressed,
           ui.mode is UI_CONFIRM_QUIT (or was already reset to UI_GAME
           just above), never guaranteed to be UI_GAME at this exact
           point, so it can't share that same guard. */
        if ((tick % 750 == 0 && ui.mode == UI_GAME) || quit)
            save_now(save_path, tick, &world, &player, mobs, &progress);

        tick++;

        if (ui.mode != UI_GAME) {
            ac_ui_draw(&ui, &player, &world);
        } else {
            int cam_x = ac_player_bx(&player) - VIEW_W / 2;
            int cam_y = ac_player_by(&player) - VIEW_H / 2;
            if (cam_x < 0) cam_x = 0;
            if (cam_x > WORLD_W - VIEW_W) cam_x = WORLD_W - VIEW_W;
            if (cam_y < 0) cam_y = 0;
            if (cam_y > WORLD_H - VIEW_H) cam_y = WORLD_H - VIEW_H;

            ac_draw_world_view(&rend, &world, cam_x, cam_y);

            /* Player glyph: head + body, 2 rows tall, over the world. */
            {
                int pcol = ac_player_bx(&player) - cam_x;
                int prow_feet = ac_player_by(&player) - cam_y;
                if (pcol >= 0 && pcol < VIEW_W) {
                    /* Both glyphs deliberately stay in CP437's printable
                       range (0x20-0xFF) -- 0x01 (the classic DOS
                       "smiley") looked fine on a raw SyncTerm-style
                       CP437 console but rendered as an invisible
                       control character on a modern PTY/xterm during
                       testing, since 0x00-0x1F is the C0 control range
                       almost everywhere outside classic DOS consoles. */
                    if (prow_feet >= 0 && prow_feet < VIEW_H)
                        ac_renderer_set(&rend, pcol, prow_feet, '\xDB', 31, -1, 1); /* body: bright red block */
                    if (prow_feet - 1 >= 0 && prow_feet - 1 < VIEW_H)
                        ac_renderer_set(&rend, pcol, prow_feet - 1, '@', 33, -1, 1); /* head */
                }
            }

            /* Mobs, drawn over terrain but under the cursor highlight. */
            {
                int mi;
                for (mi = 0; mi < MAX_MOBS; mi++) {
                    AcMob *mb = &mobs[mi];
                    if (!mb->active || mb->dead) continue;
                    const AcMobSpec *spec = &AC_MOB_SPEC[mb->type];
                    int mcol = (int)mb->x - cam_x;
                    int mrow_feet = (int)mb->y - cam_y;
                    if (mcol < 0 || mcol >= VIEW_W) continue;
                    if (mrow_feet >= 0 && mrow_feet < VIEW_H)
                        ac_renderer_set(&rend, mcol, mrow_feet, spec->body_ch,
                                         spec->body_fg, -1, spec->body_bold);
                    if (mrow_feet - 1 >= 0 && mrow_feet - 1 < VIEW_H)
                        ac_renderer_set(&rend, mcol, mrow_feet - 1, spec->head_ch,
                                         spec->head_fg, -1, spec->head_bold);
                }
            }

            /* The connected guest, if any -- shown to the host too. */
            if (mp_mode == 1 && guest_connected) {
                int gcol = ac_player_bx(&guest_player) - cam_x;
                int grow_feet = ac_player_by(&guest_player) - cam_y;
                if (gcol >= 0 && gcol < VIEW_W) {
                    if (grow_feet >= 0 && grow_feet < VIEW_H)
                        ac_renderer_set(&rend, gcol, grow_feet, '\xDB', 34, -1, 1); /* blue = guest */
                    if (grow_feet - 1 >= 0 && grow_feet - 1 < VIEW_H)
                        ac_renderer_set(&rend, gcol, grow_feet - 1, '@', 33, -1, 1);
                }
            }

            /* Mine/place cursor target, drawn last so it's always visible. */
            {
                int ccol = ac_player_bx(&player) + cursor_dx - cam_x;
                int crow = ac_player_by(&player) + cursor_dy - cam_y;
                if (ccol >= 0 && ccol < VIEW_W && crow >= 0 && crow < VIEW_H) {
                    int id = ac_world_get(&world, ac_player_bx(&player) + cursor_dx,
                                                   ac_player_by(&player) + cursor_dy);
                    char ch = (id > BLK_AIR && id < AC_NUM_BLOCKS) ? AC_BLK[id].ch : ' ';
                    ac_renderer_set(&rend, ccol, crow, ch ? ch : ' ', 30, 43, 0); /* highlighted on brown */
                }
            }

            ac_renderer_flush(&rend, 2);
        }

        draw_status(tick, &player);
        if (mp_mode == 1)
            /* Root cause of the blue-leak bug fixed above: this never
               reset its own blue background, so it stayed the
               terminal's "current" SGR state until the next thing that
               happened to set its own -- for whatever silently relied
               on a neutral default in between, that was blue instead. */
            ac_doutf("\x1b[1;74H\x1b[0;1;37;44m%s\x1b[0m", guest_connected ? "[MP]" : "[mp]");

        od_sleep(TICK_MS);
    }

    first_round = 0;
    if (carrier_lost) break;
    /* Otherwise this was a confirmed in-game quit (UI_CONFIRM_QUIT,
       already saved above by the tick loop's own save-on-quit path) --
       loop back to the lobby rather than ending the door session. */
    }

    ac_renderer_free(&rend);
    clear_screen();
    ac_dout("Thanks for playing ANetCRAFT (Phase 2).\r\n");
    ac_door_close(&door);
    od_exit(0, FALSE);
    return 0;
}

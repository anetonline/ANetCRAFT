/* Several players in the shared world at once, playing at random; some are
 * killed outright, some come and go.   together PLAYERS TICKS  (in an empty folder)
 * together one N TICKS: just player N, to start several by hand (Windows). */
#include "../src/sim.h"
#include "../src/share.h"
#include "../src/files.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifndef _WIN32
#include <signal.h>
#include <sys/wait.h>
#endif
static int heard;
static void on_sound(int id, float x, float y) { (void)id; (void)x; (void)y; heard++; }
static int player(int n, long ticks)
{
    char name[20]; long t; int i, saw = 0, held;
    Input in = { 0 };
    snprintf(name, sizeof name, "player%d", n);
    sim_sound = on_sound;
    srand((unsigned)n * 77 + 5);
    i = share_join(name, name); if (i != JOIN_OK) { printf("%s: join gave %d\n", name, i); return 1; }
    for (t = 0; t < ticks; t++) {
        if (rand() % 25 == 0) { in.left = rand() % 3 == 0; in.right = rand() % 3 == 0; in.up = rand() % 3 == 0; in.down = rand() % 5 == 0; in.dig = rand() % 2; G.p.cx = rand() % 7 - 3; G.p.cy = rand() % 7 - 3; G.p.sel = rand() % 9; }
        in.place = rand() % 40 == 0; in.use = rand() % 60 == 0;
        if (rand() % 200 == 0) inv_add(rand() % 2 ? rand() % (B_COUNT - 1) + 1 : I_FIRST + rand() % (I_END - I_FIRST), 1 + rand() % 5);
        if (rand() % 3000 == 0) { G.p.x = (float)(WW / 2 + rand() % 60 - 30); G.p.y = (float)(10 + rand() % 140); }
        if (rand() % 9000 == 0) { G.p.x = W.lair_x; G.p.y = W.lair_y; }
        if (rand() % 900 == 0) { share_lock(); chat_send(name); share_unlock(); }
        game_tick(&in);
        assert(G.p.hp >= 0 && G.p.hp <= MAX_HP && isfinite(G.p.x) && isfinite(G.p.y));
        share_lock();
        for (i = held = 0; i < MAX_MOB; i++) if (SH.mob[i].kind >= 0) { assert(SH.mob[i].kind < M_KINDS && isfinite(SH.mob[i].x)); held += SH.mob[i].kind == M_GUARDIAN; }
        assert(held <= 1); assert(!strcmp(SH.seat[G.me].name, name));
        share_unlock();
        for (i = 0; i < MAX_HERE; i++) saw |= SEEN.who[i].on << i;
        if (t % 2000 == 1999) { assert(share_save()); }
        if (t % 5000 == 4999 && n % 2) { int k = G.kills, id = G.p.s[0].id; unsigned d = G.done; share_leave(); usleep(20000); assert(share_join(name, name) == JOIN_OK); assert(G.kills == k && G.p.s[0].id == id && G.done == d); }
        usleep(150);
    }
    printf("%s: seat %d, saw seats %02x, heard %d, kills %d deaths %d, day %d, my clock %ld ticks, shared %d\n", name, G.me, saw, heard, G.kills, G.deaths, SH.tick / DAY_TICKS + 1, G.tick, SH.tick);
    share_leave();
    return 0;
}
int main(int argc, char **argv)
{
    if (argc > 3 && !strcmp(argv[1], "one")) { make_dir("data"); make_dir("data/worlds"); return player(atoi(argv[2]), atol(argv[3])); }
#ifndef _WIN32
    {
    int n = argc > 1 ? atoi(argv[1]) : 4, i, bad = 0, st; long t = argc > 2 ? atol(argv[2]) : 10000; pid_t kid[20], victim; char names[8][36];
    make_dir("data"); make_dir("data/worlds");
    if (!(victim = fork())) { player(99, 100000000); _exit(0); }
    usleep(300000);
    for (i = 0; i < n; i++) if (!(kid[i] = fork())) { i = player(i, t); fflush(stdout); exit(i); }
    sleep(1); printf("%d in at the start\n", share_who(names, 8));
    kill(victim, SIGKILL); waitpid(victim, NULL, 0);
    for (i = 0; i < n; i++) { waitpid(kid[i], &st, 0); if (st) { bad++; printf("player%d ended with %x\n", i, st); } }
    sleep(13); i = share_who(names, 8); printf("%d in at the end; %d failed\n", i, bad);
    if (share_join("player0", "player0")) return 1;
    printf("the world came back: tick %d, kills %d\n", SH.tick, G.kills); share_leave();
    return bad || i;
    }
#else
    puts("on Windows: together one N TICKS"); return 2;
#endif
}

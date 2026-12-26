/* Plays the rules at random for many days, checks them, and draws a map.
 * soak SEED TICKS [map.ppm] */
#include "../src/sim.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void map(const char *f)
{
    FILE *o = fopen(f, "wb"); int x, y;
    fprintf(o, "P6 %d %d 255\n", WW * 2, WH * 2);
    for (y = 0; y < WH * 2; y++) for (x = 0; x < WW * 2; x++) {
        int id = blk(x / 2, y / 2); const unsigned char *c = BLOCK[id].rgb[(x + y) & 1];
        unsigned char sky[3] = { 130, 180, 240 }, cave[3] = { 30, 20, 20 };
        if (id == B_AIR) c = world_is_cave(x / 2, y / 2) ? cave : sky;
        fwrite(c, 1, 3, o);
    }
    fclose(o);
}
int main(int argc, char **argv)
{
    unsigned seed = argc > 1 ? (unsigned)atoi(argv[1]) : 1; long n = argc > 2 ? atol(argv[2]) : 20000, t; int i, x, y, count[B_COUNT] = { 0 }, seen[M_KINDS] = { 0 }, creative = seed % 5 == 0;
    Input in = { 0 };
    game_new(seed, creative);
    if (argc > 3) map(argv[3]);
    for (y = 0; y < WH; y++) for (x = 0; x < WW; x++) count[blk(x, y)]++;
    printf("seed %u: coal %d iron %d gold %d diamond %d lava %d water %d chests %d logs %d; start %d,%d biome %d\n", seed, count[B_COAL_ORE], count[B_IRON_ORE], count[B_GOLD_ORE], count[B_DIAMOND_ORE], count[B_LAVA], count[B_WATER], count[B_CHEST], count[B_LOG], (int)G.p.x, (int)G.p.y, W.biome[(int)G.p.x]);
    srand(seed);
    for (t = 0; t < n; t++) {
        if (rand() % 25 == 0) { in.left = rand() % 3 == 0; in.right = rand() % 3 == 0; in.up = rand() % 3 == 0; in.down = rand() % 5 == 0; in.dig = rand() % 2; G.p.cx = rand() % 7 - 3; G.p.cy = rand() % 7 - 3; G.p.sel = rand() % 9; }
        in.place = rand() % 40 == 0; in.use = rand() % 60 == 0;
        if (rand() % 200 == 0) { int id = rand() % 2 ? rand() % (B_COUNT - 1) + 1 : I_FIRST + rand() % (I_END - I_FIRST); inv_add(id, 1 + rand() % 5); }
        if (rand() % 100 == 0) craft(rand() % RECIPES);
        if (rand() % 6000 == 0) { G.p.x = (float)(rand() % WW) + 0.5f; G.p.y = (float)(10 + rand() % 140); }
        if (rand() % 9000 == 0) { G.p.x = W.lair_x; G.p.y = W.lair_y; }
        game_tick(&in);
        assert(G.p.x >= 0 && G.p.x <= WW && G.p.y >= 0 && G.p.y <= WH && isfinite(G.p.vx) && G.p.hp >= 0 && G.p.hp <= MAX_HP && G.p.food >= 0 && G.p.food <= MAX_FOOD);
        for (i = 0; i < SLOTS; i++) assert((G.p.s[i].id == 0) == (G.p.s[i].n == 0) && G.p.s[i].n <= 64);
        for (i = 0; i < MAX_MOB; i++) if (SH.mob[i].kind >= 0) { seen[SH.mob[i].kind]++; assert(isfinite(SH.mob[i].x) && isfinite(SH.mob[i].y)); }
        if (t % 5000 == 4999) {
            static World w0; static Game g0; w0 = W; g0 = G; int t0 = SH.tick;
            if (!save_game("soak.sav", "tester", 3)) { puts("save failed"); return 1; }
            if (load_game("soak.sav", "somebody else", 3)) { puts("another's save was taken"); return 1; }
            if (!load_game("soak.sav", "tester", 3)) { puts("load failed"); return 1; }
            assert(!memcmp(w0.b, W.b, sizeof W.b) && !memcmp(w0.chest, W.chest, sizeof W.chest) && !memcmp(g0.p.s, G.p.s, sizeof G.p.s) && t0 == SH.tick && g0.done == G.done);
        }
    }
    printf("  day %d deaths %d kills %d done %x score %d guardian %d; mob-ticks", SH.tick / DAY_TICKS + 1, G.deaths, G.kills, G.done, score(), SH.guardian);
    for (i = 0; i < M_KINDS; i++) printf(" %s %d", MOB[i].name, seen[i]);
    puts(""); remove("soak.sav");
    return 0;
}

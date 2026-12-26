/* Can the game be finished?  Every item must be obtainable from empty hands,
 * and each thing you can do must work through the real keys' path. */
#include "../src/sim.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad;
static void ok(int c, const char *what) { printf("%s  %s\n", c ? "ok  " : "FAIL", what); if (!c) bad++; }
static void ticks(Input in, int n) { while (n--) { game_tick(&in); in.place = in.use = 0; } }
static const Input NONE, DIG = { .dig = 1 }, PLACE = { .place = 1 }, USE = { .use = 1 };
static void hand(int id, int n) { memset(G.p.s, 0, sizeof G.p.s); G.p.sel = 0; G.p.s[0].id = (unsigned char)id; G.p.s[0].n = (unsigned char)n; }
static int room(void)                   /* a lit, closed room of stone with the player in it */
{
    int x, y, i; game_new(5, 0);
    for (i = 0; i < MAX_MOB; i++) SH.mob[i].kind = -1;
    for (y = 60; y < 72; y++) for (x = 300; x < 330; x++) blk_set(x, y, y == 60 || y == 71 || x == 300 || x == 329 ? B_STONE : B_AIR);
    for (x = 303; x < 329; x += 4) { blk_set(x, 62, B_TORCH); blk_set(x + 2, 67, B_TORCH); }
    G.p.x = 310.5f; G.p.y = 71; G.p.face = 1; G.p.cx = 1; G.p.cy = 1; ticks(NONE, 5); return 1;
}
int main(void)
{
    static int have[256]; int i, j, k, more = 1, x, y, seed;
    static const int SEEN[] = { I_APPLE, B_SAPLING, I_SEEDS, I_WHEAT, I_MEAT, B_WOOL, I_BONE, I_STRING, I_POWDER, I_ARROW, I_WATER_BUCKET, I_LAVA_BUCKET, I_TROPHY };
    static const int NATURAL[] = { B_GRASS, B_DIRT, B_STONE, B_LOG, B_SAND, B_GRAVEL, B_COAL_ORE, B_IRON_ORE, B_GOLD_ORE, B_DIAMOND_ORE, B_OBSIDIAN, B_FLOWER, B_CACTUS, B_MUSHROOM, B_CRYSTAL };
    while (more) {
        more = 0;
        for (i = 0; i < (int)(sizeof NATURAL / sizeof *NATURAL); i++) for (k = 0; k < 256; k++) if (k == 0 || have[k]) { int g; mine_seconds(k, NATURAL[i], &g); j = BLOCK[NATURAL[i]].drop; if (g && j && !have[j]) { have[j] = 1; more = 1; } }
        for (i = 0; i < (int)(sizeof SEEN / sizeof *SEEN); i++) if ((SEEN[i] != I_WATER_BUCKET && SEEN[i] != I_LAVA_BUCKET) || have[I_BUCKET]) if (!have[SEEN[i]]) { have[SEEN[i]] = 1; more = 1; }
        for (i = 0; i < RECIPES; i++) if (!have[RECIPE[i].out]) {
            int can = RECIPE[i].station == ST_NONE || have[RECIPE[i].station == ST_TABLE ? B_TABLE : B_FURNACE];
            for (j = 0; j < 3 && RECIPE[i].in[j].id; j++) if (!have[RECIPE[i].in[j].id]) can = 0;
            if (can) { have[RECIPE[i].out] = 1; more = 1; }
        }
    }
    for (i = 1; i < I_END; i++) if ((i < B_COUNT || i >= I_FIRST) && !have[i]) printf("      can't be had: %s\n", item_name(i));
    ok(have[I_PICK_DIAMOND] && have[I_SWORD_DIAMOND] && have[I_ARMOR_DIAMOND] && have[I_BOW] && have[B_BED] && have[I_BREAD] && have[B_CHEST], "best gear can be made from nothing");
    for (seed = 1, k = 1; seed <= 40; seed++) {          /* every world has what it takes */
        int n[B_COUNT] = { 0 }; game_new((unsigned)seed, 0);
        for (y = 0; y < WH; y++) for (x = 0; x < WW; x++) n[blk(x, y)]++;
        if (n[B_LOG] < 40 || n[B_COAL_ORE] < 100 || n[B_IRON_ORE] < 100 || n[B_DIAMOND_ORE] < 20 || n[B_SAND] < 5 || W.lair_x < 20) { k = 0; printf("      seed %d is short: logs %d sand %d\n", seed, n[B_LOG], n[B_SAND]); }
        ticks(NONE, 40); if (G.p.hp < 20) { k = 0; printf("      seed %d hurts at the start\n", seed); }
    }
    ok(k, "40 worlds: wood, ores, a lair, a safe start");
    room(); hand(B_BED, 1); ticks(PLACE, 1); ok(blk(311, 70) == B_BED, "place a bed"); SH.tick = DAY_TICKS * 7 / 10; ticks(USE, 1); ok(SH.tick >= DAY_TICKS && (G.done & 1u << DONE_BED), "sleep through the night"); ok((int)G.p.spawn_x == 311, "wake there after dying");
    room(); hand(B_CHEST, 1); ticks(PLACE, 1); { Input u = USE; ok(blk(311, 70) == B_CHEST && game_tick(&u) == USE_CHEST, "place and open a chest"); }
    room(); hand(B_DOOR, 1); ticks(PLACE, 1); ok(blk(311, 69) == B_DOOR && blk(311, 70) == B_DOOR, "hang a door"); ticks(USE, 1); { Input r = { .right = 1 }; ticks(r, 30); } ok(G.p.x > 312, "open it and walk through");
    room(); for (x = 301; x < 329; x++) blk_set(x, 71, B_DIRT); G.p.cy = 2; hand(I_HOE, 1); ticks(PLACE, 1); ok(blk(311, 71) == B_FARMLAND, "hoe a field"); hand(I_SEEDS, 3); ticks(PLACE, 1); ok(blk(311, 70) == B_WHEAT, "plant wheat");
    for (i = 0; i < 40000 && W.aux[70][311] < 7; i++) { G.p.hp = 20; G.p.food = 20; ticks(NONE, 1); } printf("      ripe after %d s\n", i / 20); G.p.cy = 1; ticks(DIG, 10); ok(inv_count(I_WHEAT) > 0, "harvest it");
    hand(I_BREAD, 2); G.p.food = 5; ticks(USE, 1); ok(G.p.food > 5, "eat bread"); G.p.hp = 5; G.p.food = 20; ticks(NONE, 300); ok(G.p.hp > 5, "heal when fed");
    room(); blk_set(311, 70, B_WATER); hand(I_BUCKET, 1); ticks(PLACE, 1); ok(G.p.s[0].id == I_WATER_BUCKET && blk(311, 70) == B_AIR, "fill a bucket"); ticks(PLACE, 1); ok(blk(311, 70) == B_WATER, "pour it out");
    room(); blk_set(310, 70, B_LADDER); blk_set(310, 69, B_LADDER); blk_set(310, 68, B_LADDER); blk_set(310, 67, B_LADDER); { Input u = { .up = 1 }; ticks(u, 30); } ok(G.p.y < 69, "climb a ladder");
    room(); for (x = 304; x < 326; x += 21) blk_set(x, 70, B_DIRT), blk_set(x, 71, B_GRASS); hand(B_SAPLING, 1); blk_set(311, 71, B_DIRT); ticks(PLACE, 1); for (i = 0; i < 90000 && blk(311, 70) == B_SAPLING; i++) { G.p.hp = 20; G.p.food = 20; ticks(NONE, 1); } ok(blk(311, 70) == B_LOG, "a sapling grows into a tree"); printf("      after %d s\n", i / 20);
    room(); hand(I_BOW, 1); G.p.s[1].id = I_ARROW; G.p.s[1].n = 30; G.p.cx = 4; G.p.cy = 0; memset(&SH.mob[0], 0, sizeof SH.mob[0]); SH.mob[0].kind = M_COW; SH.mob[0].hp = 10; SH.mob[0].x = 317; SH.mob[0].y = 71; ticks(DIG, 60); ok(inv_count(I_ARROW) < 30 && SH.mob[0].hp != 10, "shoot a bow");
    for (k = 0; k < 2; k++) {                            /* the end, with iron and with diamond: how long, how dangerous */
        int t, wins = 0, deaths = 0, sum = 0;
        for (seed = 1; seed <= 20; seed++) {
            game_new((unsigned)seed, 0); srand((unsigned)seed); hand(k ? I_SWORD_DIAMOND : I_SWORD_IRON, 1); G.p.s[1].id = I_STEAK; G.p.s[1].n = 20; G.p.armor = k ? I_ARMOR_DIAMOND : I_ARMOR_IRON; G.p.x = (float)W.lair_x - 12; G.p.y = (float)W.lair_y + 0.9f;
            for (t = 0; t < 20 * 180 && SH.guardian != 2 && !G.over; t++) {
                Input in = DIG; for (i = 0; i < MAX_MOB && SH.mob[i].kind != M_GUARDIAN; i++) ;
                if (i < MAX_MOB) { float d = SH.mob[i].x - G.p.x; int back = t % 60 < 24; in.right = (d > 0) ^ back; in.left = !in.right; in.up = t % 45 == 0; }
                game_tick(&in);
            }
            wins += SH.guardian == 2; deaths += G.over > 0; sum += t; if (SH.guardian == 2 && !(G.done & 1u << DONE_WON)) bad++;
        }
        printf("      Guardian with %s: %d wins, %d deaths in 20, %d s on average\n", k ? "diamond" : "iron", wins, deaths, sum / 400); if (k) ok(wins > 0, "the Guardian can be beaten");
    }
    printf("%d failed\n", bad); return bad != 0;
}

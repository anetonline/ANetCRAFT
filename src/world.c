/* ANetCRAFT -- the world.  See world.h. */
#include "world.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static World s_own;
World *g_world = &s_own;
int (*world_mine)(int x, int y);
static unsigned s_dice = 1;
unsigned rnd32(void) { s_dice ^= s_dice << 13; s_dice ^= s_dice >> 17; s_dice ^= s_dice << 5; return s_dice; }
int rnd(int lo, int hi) { return hi <= lo ? lo : lo + (int)((rnd32() >> 4) % (unsigned)(hi - lo + 1)); }

int blk(int x, int y) { return y >= WH ? B_BEDROCK : inside(x, y) ? W.b[y][x] : B_AIR; }
/* A tree's own trunk (aux 1) stands behind you: walk past it.  A log somebody placed is a wall. */
int blk_solid(int x, int y) { return x < 0 || x >= WW || y >= WH || (y >= 0 && (BLOCK[W.b[y][x]].flags & BF_SOLID) && !(W.b[y][x] == B_LOG && W.aux[y][x])); }
int blk_opaque(int x, int y) { int id = blk(x, y); return (BLOCK[id].flags & BF_OPAQUE) && !(id == B_LOG && W.aux[y][x]); }
void blk_set(int x, int y, int id) { if (inside(x, y)) { W.b[y][x] = (unsigned char)id; W.aux[y][x] = 0; } }
int world_is_cave(int x, int y) { return inside(x, y) && y >= W.top[x]; }

Chest *chest_at(int x, int y, int make)
{
    int i;
    for (i = 0; i < MAX_CHEST; i++) if (W.chest[i].x == x && W.chest[i].y == y) return &W.chest[i];
    if (make) for (i = 0; i < MAX_CHEST; i++) if (W.chest[i].x < 0) {
        memset(&W.chest[i], 0, sizeof W.chest[i]);
        W.chest[i].x = (short)x; W.chest[i].y = (short)y;
        return &W.chest[i];
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/*  Making it                                                          */
/* ------------------------------------------------------------------ */
static float h2(int x, int y, unsigned salt)
{
    unsigned h = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (W.seed ^ salt) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xFFFFFF) / 16777216.0f;
}
static float smooth(float t) { return t * t * (3 - 2 * t); }
static float noise2(float x, float y, unsigned salt)
{
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = smooth(x - (float)ix), fy = smooth(y - (float)iy);
    float a = h2(ix, iy, salt), b = h2(ix + 1, iy, salt), c = h2(ix, iy + 1, salt), d = h2(ix + 1, iy + 1, salt);
    return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}

static void vein(int ore, int count, int y0, int y1, int size)
{
    while (count--) {
        float x = (float)rnd(0, WW - 1), y = (float)rnd(y0, y1);
        int i;
        for (i = 0; i < size; i++) {
            if (blk((int)x, (int)y) == B_STONE) blk_set((int)x, (int)y, ore);
            if (rnd(0, 1)) x += (float)rnd(-1, 1); else y += (float)rnd(-1, 1);
        }
    }
}

static void tree(int x, int ground)
{
    int h = rnd(4, 7), i, j, snow = W.biome[x] == BIO_SNOW;
    for (i = 1; i <= h; i++) if (blk(x, ground - i) != B_AIR) return;
    for (j = -3; j <= 1; j++) {
        int w = snow ? (j + 4) / 2 : j <= -2 ? 1 : 2;
        for (i = -w; i <= w; i++) if (blk(x + i, ground - h + j) == B_AIR && !(j == 1 && abs(i) == 2 && rnd(0, 1))) blk_set(x + i, ground - h + j, B_LEAVES);
    }
    for (i = 1; i <= h; i++) { blk_set(x, ground - i, B_LOG); W.aux[ground - i][x] = 1; }
    if (blk(x, ground) == B_GRASS || blk(x, ground) == B_SNOW) blk_set(x, ground, B_DIRT);
}

static void loot(Chest *c, int deep)
{
    static const struct { unsigned char id, lo, hi, deep, odds; } L[] = {
        { B_TORCH, 4, 12, 0, 70 }, { I_BREAD, 1, 4, 0, 50 }, { I_IRON, 1, 5, 0, 45 }, { I_COAL, 3, 10, 0, 50 }, { I_ARROW, 6, 20, 0, 40 },
        { I_STRING, 2, 5, 0, 30 }, { I_SEEDS, 2, 6, 0, 25 }, { I_GOLD, 1, 4, 1, 40 }, { I_DIAMOND, 1, 2, 2, 45 }, { I_BOW, 1, 1, 1, 20 },
        { I_STEAK, 1, 4, 1, 40 }, { I_SWORD_IRON, 1, 1, 1, 15 }, { I_BUCKET, 1, 1, 0, 15 } };
    unsigned i;
    int k = 0;
    if (!c) return;
    for (i = 0; i < sizeof L / sizeof L[0]; i++) if (L[i].deep <= deep && rnd(1, 100) <= L[i].odds) {
        c->s[k].id = L[i].id; c->s[k++].n = (unsigned char)rnd(L[i].lo, L[i].hi);
    }
}

static void lair(void)
{
    int x, y, cx = rnd(WW / 5, WW * 4 / 5), cy = 146;
    if (abs(cx - WW / 2) < 60) cx += cx < WW / 2 ? -60 : 60;
    for (y = cy - 9; y <= cy + 6; y++) for (x = cx - 20; x <= cx + 20; x++) {
        int edge = y < cy - 7 || y > cy + 4 || abs(x - cx) > 18;
        blk_set(x, y, edge ? B_OBSIDIAN : B_AIR);
    }
    for (x = cx - 18; x <= cx + 18; x++) blk_set(x, cy + 5, B_BRICK);
    for (x = -14; x <= 14; x += 7) if (x) {                       /* pillars, with crystals on them */
        for (y = 1; y <= 4; y++) blk_set(cx + x, cy + y, y == 1 ? B_CRYSTAL : B_BRICK);
        blk_set(cx + x, cy - 7, B_CRYSTAL);
    }
    for (y = cy + 1; y <= cy + 4; y++) { blk_set(cx - 19, y, B_AIR); blk_set(cx - 20, y, B_AIR); blk_set(cx + 19, y, B_AIR); blk_set(cx + 20, y, B_AIR); }
    W.lair_x = (short)cx; W.lair_y = (short)(cy + 4);
}

void world_make(unsigned seed)
{
    int x, y, i;
    memset(&W, 0, sizeof W);
    W.seed = seed ? seed : 1;
    s_dice = W.seed * 2654435761u | 1u;
    for (i = 0; i < MAX_CHEST; i++) W.chest[i].x = -1;

    for (x = 0; x < WW; x++) {
        float fx = (float)x, h = 45, mid = fabsf(fx - WW / 2) / 40;
        float t = noise2(fx / 90, 0, 11), m = noise2(fx / 70, 0, 12);
        h += (noise2(fx / 46, 0, 1) - 0.5f) * 22 + (noise2(fx / 17, 0, 2) - 0.5f) * 8 + (noise2(fx / 5, 0, 3) - 0.5f) * 2;
        if (m > 0.62f) h -= (m - 0.62f) * 60;                    /* mountains */
        if (mid < 1) h = h * mid + 44 * (1 - mid);               /* level, dry ground where everyone starts */
        W.top[x] = (unsigned char)(h < 14 ? 14 : h > 66 ? 66 : h);
        W.biome[x] = (unsigned char)(mid < 1.2f ? BIO_PLAINS : t < 0.3f ? BIO_DESERT : t < 0.5f ? BIO_PLAINS : t < 0.72f ? BIO_FOREST : BIO_SNOW);
    }
    for (x = 0; x < WW; x++) {
        int top = W.top[x], bio = W.biome[x], beach = top >= SEA - 1;
        int skin = bio == BIO_DESERT || beach ? B_SAND : bio == BIO_SNOW ? B_SNOW : B_GRASS, deep = 4 + (int)(noise2((float)x / 6, 9, 4) * 3);
        for (y = top; y < WH; y++) {
            int id = B_STONE;
            if (y == top) id = skin;
            else if (y < top + deep) id = skin == B_SAND ? (y > top + 3 ? B_SANDSTONE : B_SAND) : B_DIRT;
            if (y >= WH - 2 || (y == WH - 3 && h2(x, y, 5) < 0.5f)) id = B_BEDROCK;
            W.b[y][x] = (unsigned char)id;
        }
    }
    /* caves: two winding bands of noise, and hollows further down */
    for (y = 20; y < WH - 4; y++) for (x = 0; x < WW; x++) {
        float d = (float)(y - W.top[x]), fx = (float)x, fy = (float)y;
        float a = fabsf(noise2(fx / 22, fy / 11, 21) - 0.5f), b = fabsf(noise2(fx / 30 + 7, fy / 15, 22) - 0.5f), c = noise2(fx / 14, fy / 9, 23);
        float wide = d < 7 ? 0.012f : 0.035f + d * 0.0002f;
        if (d < 0 || (W.top[x] >= SEA - 2 && d < 8)) continue;
        if (a < wide || (d > 14 && b < wide * 0.8f) || (d > 22 && c > 0.80f - d * 0.0006f)) if (W.b[y][x] != B_BEDROCK) W.b[y][x] = B_AIR;
    }
    vein(B_DIRT, 90, 50, 120, 16);
    vein(B_GRAVEL, 80, 50, 140, 14);
    vein(B_COAL_ORE, 300, 48, 130, 9);
    vein(B_IRON_ORE, 230, 58, 150, 7);
    vein(B_GOLD_ORE, 90, 92, 154, 6);
    vein(B_DIAMOND_ORE, 60, 116, 155, 5);
    vein(B_CRYSTAL, 70, 100, 150, 3);
    for (x = 0; x < WW; x++) for (y = SEA; y < W.top[x]; y++) blk_set(x, y, y == SEA && W.biome[x] == BIO_SNOW ? B_ICE : B_WATER);
    for (y = LAVA_Y; y < WH; y++) for (x = 0; x < WW; x++) if (W.b[y][x] == B_AIR) W.b[y][x] = B_LAVA;
    lair();
    for (x = 3; x < WW - 3; x++) {                                /* what grows */
        int top = W.top[x], bio = W.biome[x], id = blk(x, top), r = rnd(0, 99);
        if (blk(x, top - 1) != B_AIR) continue;
        if (id == B_GRASS || id == B_SNOW) {
            if (r < (bio == BIO_FOREST ? 26 : bio == BIO_SNOW ? 12 : 8)) { if (abs(x - WW / 2) > 3) { tree(x, top); x += 2; } }
            else if (id == B_GRASS && r < 55) blk_set(x, top - 1, r < 48 ? B_TALL_GRASS : B_FLOWER);
        } else if (id == B_SAND && bio == BIO_DESERT && r < 9) for (i = rnd(1, 3); i > 0; i--) blk_set(x, top - i, B_CACTUS);
    }
    for (i = 0; i < 4000; i++) {                                  /* in the caves: mushrooms, springs, forgotten chests */
        x = rnd(2, WW - 3); y = rnd(56, LAVA_Y - 2);
        if (blk(x, y) != B_AIR || y < W.top[x] + 6 || abs(x - W.lair_x) < 22) continue;
        if (blk_solid(x, y + 1) && i < 260) blk_set(x, y, B_MUSHROOM);
        else if (blk_solid(x, y + 1) && i < 1000 && i > 640) { blk_set(x, y, B_CHEST); loot(chest_at(x, y, 1), y > 110 ? 2 : y > 84 ? 1 : 0); }
        else if (i > 3900 && blk_solid(x, y - 1)) blk_set(x, y, y > 115 ? B_LAVA : B_WATER);
    }
    s_dice ^= 0x5bd1e995u;
    if (!s_dice) s_dice = 1;
}

/* ------------------------------------------------------------------ */
/*  Light                                                              */
/* ------------------------------------------------------------------ */
/* A box around the player.  Air passes light on one weaker, water two, rock
 * four: rock is lit a little way in, which shows the shape of a cave. */
#define LW 88
#define LH 64
static unsigned char s_sky[LH][LW], s_glow[LH][LW];
static int s_lx, s_ly, s_day = 15;
int world_lamp;                         /* the light the player gives off */

static void spread(unsigned char m[LH][LW])
{
    static int bucket[16][LW * LH * 2];
    int n[16] = { 0 }, x, y, l, k;
    for (y = 0; y < LH; y++) for (x = 0; x < LW; x++) if (m[y][x]) bucket[m[y][x]][n[m[y][x]]++] = y * LW + x;
    for (l = 15; l > 1; l--) for (k = 0; k < n[l]; k++) {
        static const int DX[4] = { 1, -1, 0, 0 }, DY[4] = { 0, 0, 1, -1 };
        int c = bucket[l][k], d, cx = c % LW, cy = c / LW;
        if (m[cy][cx] != l) continue;
        for (d = 0; d < 4; d++) {
            int nx = cx + DX[d], ny = cy + DY[d], f, left;
            if (nx < 0 || ny < 0 || nx >= LW || ny >= LH) continue;
            f = blk(s_lx + nx, s_ly + ny);
            left = l - (blk_opaque(s_lx + nx, s_ly + ny) ? 3 : f == B_WATER || f == B_LEAVES ? 2 : 1);
            if (left > m[ny][nx]) {
                m[ny][nx] = (unsigned char)left;
                if (n[left] < LW * LH * 2) bucket[left][n[left]++] = ny * LW + nx;
            }
        }
    }
}

void light_update(int cx, int cy, int day)
{
    int x, y;
    s_lx = cx - LW / 2; s_ly = cy - LH / 2; s_day = day;
    memset(s_sky, 0, sizeof s_sky); memset(s_glow, 0, sizeof s_glow);
    for (x = 0; x < LW; x++) {
        int wx = s_lx + x, sun = 15;
        for (y = 0; y < s_ly + LH; y++) {
            int id = wx < 0 || wx >= WW ? B_AIR : blk(wx, y);
            if (sun > 0) sun -= id != B_AIR && blk_opaque(wx, y) ? 15 : id == B_WATER || id == B_LEAVES || id == B_ICE ? 1 : 0;
            if (y >= s_ly && sun > 0) s_sky[y - s_ly][x] = (unsigned char)sun;
            if (y >= s_ly) s_glow[y - s_ly][x] = BLOCK[id].glow;
        }
    }
    if (s_glow[LH / 2][LW / 2] < world_lamp) s_glow[LH / 2][LW / 2] = (unsigned char)world_lamp;
    spread(s_sky); spread(s_glow);
}
static int in_box(int x, int y) { return x >= s_lx && x < s_lx + LW && y >= s_ly && y < s_ly + LH; }
int sky_at(int x, int y) { return in_box(x, y) ? s_sky[y - s_ly][x - s_lx] : 0; }
int light_at(int x, int y)
{
    int s, g;
    if (!in_box(x, y)) return 0;
    s = (s_sky[y - s_ly][x - s_lx] * s_day + 7) / 15; g = s_glow[y - s_ly][x - s_lx];
    return s > g ? s : g;
}
float day_part(long tick) { return (float)(tick % DAY_TICKS) / DAY_TICKS; }
int sun_level(long tick)
{
    float t = day_part(tick);
    if (t < 0.05f) return 9 + (int)(t / 0.05f * 6);
    if (t < 0.5f) return 15;
    if (t < 0.6f) return 15 - (int)((t - 0.5f) / 0.1f * 11);
    if (t < 0.93f) return 4;
    return 4 + (int)((t - 0.93f) / 0.07f * 5);
}

/* ------------------------------------------------------------------ */
/*  Things that move by themselves                                     */
/* ------------------------------------------------------------------ */
static int washable(int id) { return id == B_AIR || id == B_TORCH || (BLOCK[id].flags & BF_PLANT); }

static void run_fluid(int x, int y, int kind)
{
    int lv = W.aux[y][x], reach = kind == B_WATER ? 7 : 4, i, other = kind == B_WATER ? B_LAVA : B_WATER, below = blk(x, y + 1);
    static const int DX[4] = { 1, -1, 0, 0 }, DY[4] = { 0, 0, 1, -1 };
    if (lv) {                                        /* running: only while something feeds it */
        int fed = blk(x, y - 1) == kind;
        if (!fed) for (i = -1; i <= 1; i += 2) if (blk(x + i, y) == kind && W.aux[y][x + i] < lv && inside(x + i, y)) fed = 1;
        if (!fed) { blk_set(x, y, B_AIR); return; }
    }
    if (kind == B_LAVA) for (i = 0; i < 4; i++) if (blk(x + DX[i], y + DY[i]) == other) { blk_set(x, y, lv ? B_COBBLE : B_OBSIDIAN); return; }
    if (y + 1 < WH && washable(below)) { blk_set(x, y + 1, kind); W.aux[y + 1][x] = 1; return; }
    if (below == kind) { if (lv) return; }           /* it falls on rather than spreading */
    if (lv < reach) for (i = -1; i <= 1; i += 2) if (inside(x + i, y)) {
        int n = blk(x + i, y);
        if (washable(n) || (n == kind && W.aux[y][x + i] > lv + 1)) { blk_set(x + i, y, kind); W.aux[y][x + i] = (unsigned char)(lv + 1); }
    }
}

static void grow(int x, int y)
{
    int id = blk(x, y), above = blk(x, y - 1);
    switch (id) {
    case B_WHEAT:
        if (blk(x, y + 1) != B_FARMLAND) blk_set(x, y, B_AIR);
        else if (W.aux[y][x] < 7) W.aux[y][x]++;
        break;
    case B_SAPLING: if (++W.aux[y][x] > 6) { blk_set(x, y, B_AIR); tree(x, y + 1); if (blk(x, y) != B_LOG) blk_set(x, y, B_SAPLING); } break;
    case B_DIRT:
        if ((above == B_AIR || (BLOCK[above].flags & BF_PLANT)) && sky_at(x, y - 1) > 9) {
            int i, j;
            for (i = -1; i <= 1; i++) for (j = -1; j <= 1; j++) { int n = blk(x + i, y + j); if (n == B_GRASS || n == B_SNOW) { blk_set(x, y, n); return; } }
        }
        break;
    case B_GRASS: case B_SNOW: if (blk_opaque(x, y - 1)) blk_set(x, y, B_DIRT); break;
    case B_LEAVES: {                                 /* cut from its tree, it withers */
        int i, j;
        for (i = -4; i <= 4; i++) for (j = -3; j <= 4; j++) if (blk(x + i, y + j) == B_LOG) return;
        blk_set(x, y, B_AIR);
        break;
    }
    }
}

void world_tick(int cx, int cy, long tick)
{
    int x, y, i, x0 = cx - 34, x1 = cx + 34, y0 = cy - 26, y1 = cy + 26;
    if (x0 < 0) x0 = 0;
    if (x1 >= WW) x1 = WW - 1;
    if (y0 < 0) y0 = 0;
    if (y1 >= WH) y1 = WH - 1;
    if (tick % 4 == 0) for (y = y1; y >= y0; y--) for (i = x0; i <= x1; i++) {
        int id;
        x = tick % 8 ? i : x1 - (i - x0);            /* both ways in turn, or water leans to one side */
        id = W.b[y][x];
        if (id == B_AIR || (world_mine && !world_mine(x, y))) continue;
        if (id == B_WATER || (id == B_LAVA && tick % 16 == 0)) run_fluid(x, y, id);
        else if (BLOCK[id].flags & BF_FALLS) {
            int under = blk(x, y + 1);
            if (!(BLOCK[under].flags & BF_SOLID) && y + 1 < WH) { blk_set(x, y, B_AIR); blk_set(x, y + 1, id); }
        } else if ((BLOCK[id].flags & BF_PLANT) && !blk_solid(x, y + 1)) blk_set(x, y, B_AIR);
    }
    for (i = 0; i < 5; i++) { x = rnd(x0, x1); y = rnd(y0, y1); if (inside(x, y) && (!world_mine || world_mine(x, y))) grow(x, y); }
}

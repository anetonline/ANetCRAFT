#include "../include/world.h"
#include "../include/blockdefs.h"
#include <math.h>
#include <string.h>
#include <time.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* xorshift32 -- a small deterministic sequential PRNG, filling the
 * role of C#'s `System.Random rng` used throughout World.cs's Gen()
 * for cave/ore/tree/water placement. Not bit-exact with System.Random
 * (unnecessary -- this is a fresh rewrite with its own save format,
 * not a save-compatible port of the C# game). */
typedef struct { unsigned int state; } AcRng;

static void rng_seed(AcRng *r, unsigned int seed) { r->state = seed ? seed : 1u; }

static unsigned int rng_next(AcRng *r) {
    unsigned int x = r->state;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    r->state = x;
    return x;
}

static double rng_double(AcRng *r) { /* [0,1) */
    return (double)(rng_next(r) & 0xFFFFFFu) / (double)0x1000000u;
}

static int rng_range(AcRng *r, int lo, int hi) { /* [lo,hi) */
    if (hi <= lo) return lo;
    return lo + (int)(rng_next(r) % (unsigned int)(hi - lo));
}

/* Deterministic hash of (seed + ix), used by ac_height()'s noise --
 * fills the role of the C# Noise() closure's `new Random(Seed+ix)
 * .NextDouble()`: an independent, smoothly-interpolatable [0,1) value
 * purely as a function of an integer, not of sequential RNG state. */
static double hash01(int seed, int ix) {
    unsigned int h = (unsigned int)(seed + ix);
    h ^= h << 13; h ^= h >> 17; h ^= h << 5;
    h *= 2654435761u;
    h ^= h >> 16;
    return (double)(h & 0xFFFFFFu) / (double)0x1000000u;
}

static double noise(int seed, double x) {
    int ix = (int)floor(x);
    double t = x - ix;
    t = t * t * (3.0 - 2.0 * t); /* smoothstep */
    double r0 = hash01(seed, ix);
    double r1 = hash01(seed, ix + 1);
    return r0 * (1.0 - t) + r1 * t;
}

static int ac_height(int seed, int x) {
    double nx = (double)x / WORLD_W;
    double h = WORLD_SURFACE;
    h += (noise(seed, nx * 3.0)  - 0.5) * 10.0;
    h += (noise(seed, nx * 10.0) - 0.5) * 4.0;
    h += (noise(seed, nx * 30.0) - 0.5) * 2.0;
    int hi = (int)h;
    if (hi < 8) hi = 8;
    if (hi > WORLD_H - 12) hi = WORLD_H - 12;
    return hi;
}

static int idx(int x, int y) { return y * WORLD_W + x; }

int ac_world_get(const AcWorld *w, int x, int y) {
    if (y >= WORLD_H) return BLK_BEDROCK;
    if (x < 0 || x >= WORLD_W || y < 0) return BLK_AIR;
    return w->data[idx(x, y)];
}

void ac_world_set(AcWorld *w, int x, int y, int block_id) {
    if (x >= 0 && x < WORLD_W && y >= 0 && y < WORLD_H) {
        w->data[idx(x, y)] = (unsigned char)block_id;
        w->dmg[idx(x, y)] = 0;
    }
}

int ac_world_solid(const AcWorld *w, int x, int y) {
    return ac_block_solid(ac_world_get(w, x, y));
}

int ac_world_damage(const AcWorld *w, int x, int y) {
    if (x < 0 || x >= WORLD_W || y < 0 || y >= WORLD_H) return 0;
    return w->dmg[idx(x, y)];
}

void ac_world_set_damage(AcWorld *w, int x, int y, int dmg) {
    if (x >= 0 && x < WORLD_W && y >= 0 && y < WORLD_H)
        w->dmg[idx(x, y)] = (unsigned char)dmg;
}

static void ore_vein(AcWorld *w, AcRng *rng, int ore, int veins,
                      int min_y, int max_y, int sz) {
    int v, i;
    for (v = 0; v < veins; v++) {
        int ox = rng_range(rng, 0, WORLD_W - 1);
        int oy = rng_range(rng, min_y, max_y);
        for (i = 0; i < sz; i++) {
            int nx = ox + rng_range(rng, -2, 3);
            int ny = oy + rng_range(rng, -2, 3);
            if (ac_world_get(w, nx, ny) == BLK_STONE)
                ac_world_set(w, nx, ny, ore);
        }
    }
}

void ac_world_generate(AcWorld *w, int seed) {
    AcRng rng;
    int x, y, c, wx;

    memset(w, 0, sizeof(*w));
    w->seed = (seed >= 0) ? seed : (int)(time(NULL) & 0xFFFFFF);
    rng_seed(&rng, (unsigned int)w->seed);

    for (x = 0; x < WORLD_W; x++)
        w->heights[x] = ac_height(w->seed, x);

    /* Base terrain: bedrock floor, stone body, dirt band, grass top. */
    for (x = 0; x < WORLD_W; x++) {
        int s = w->heights[x];
        for (y = WORLD_H - 3; y < WORLD_H; y++) ac_world_set(w, x, y, BLK_BEDROCK);
        for (y = s + 4; y < WORLD_H - 3; y++)   ac_world_set(w, x, y, BLK_STONE);
        for (y = s + 1; y < s + 4; y++)         ac_world_set(w, x, y, BLK_DIRT);
        ac_world_set(w, x, s, BLK_GRASS);
    }

    /* Sand patches. */
    for (x = 0; x < WORLD_W; x++) {
        if (rng_double(&rng) < 0.04) {
            int s = w->heights[x];
            for (y = s; y < s + 3; y++) {
                int b = ac_world_get(w, x, y);
                if (b == BLK_GRASS || b == BLK_DIRT) ac_world_set(w, x, y, BLK_SAND);
            }
        }
    }

    /* Ore veins. */
    ore_vein(w, &rng, BLK_COAL_ORE, 45, WORLD_SURFACE + 4,  WORLD_H - 10, 7);
    ore_vein(w, &rng, BLK_IRON_ORE, 28, WORLD_SURFACE + 8,  WORLD_H - 8,  5);
    ore_vein(w, &rng, BLK_GOLD_ORE, 12, WORLD_SURFACE + 14, WORLD_H - 6,  3);
    ore_vein(w, &rng, BLK_DIA_ORE,   6, WORLD_SURFACE + 20, WORLD_H - 4,  2);

    /* Caves. */
    for (c = 0; c < 35; c++) {
        int cx = rng_range(&rng, 10, WORLD_W - 10);
        int cy = rng_range(&rng, WORLD_SURFACE + 4, WORLD_H - 10);
        double ang = rng_double(&rng) * (2.0 * M_PI);
        int r = rng_range(&rng, 2, 5);
        int steps = rng_range(&rng, 12, 50);
        int i, dx, dy;
        for (i = 0; i < steps; i++) {
            for (dy = -r; dy <= r; dy++) {
                for (dx = -r; dx <= r; dx++) {
                    if (dx * dx + dy * dy <= r * r) {
                        int bx = cx + dx + (int)(cos(ang) * i);
                        int by = cy + dy + (int)(sin(ang) * i * 0.5);
                        int b = ac_world_get(w, bx, by);
                        if (b != BLK_AIR && b != BLK_BEDROCK)
                            ac_world_set(w, bx, by, BLK_AIR);
                    }
                }
            }
            ang += (rng_double(&rng) - 0.5) * 0.8;
        }
    }

    /* Trees. */
    {
        int tx = 4;
        while (tx < WORLD_W - 5) {
            int s = w->heights[tx];
            if (ac_world_get(w, tx, s) == BLK_GRASS && rng_double(&rng) < 0.6) {
                int th = rng_range(&rng, 4, 8);
                int ty, dx, dy;
                for (ty = s - th; ty < s; ty++) ac_world_set(w, tx, ty, BLK_LOG);
                for (dy = -2; dy < 2; dy++)
                    for (dx = -2; dx < 3; dx++)
                        if ((dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy) <= 3 &&
                            ac_world_get(w, tx + dx, s - th + dy) == BLK_AIR)
                            ac_world_set(w, tx + dx, s - th + dy, BLK_LEAVES);
                ac_world_set(w, tx, s, BLK_DIRT);
            }
            tx += rng_range(&rng, 6, 14);
        }
    }

    /* Water pools. */
    for (wx = 15; wx < WORLD_W - 15; wx += rng_range(&rng, 20, 45)) {
        int s = w->heights[wx];
        int wd = rng_range(&rng, 5, 10);
        int dp = rng_range(&rng, 3, 5);
        int px, py;
        for (px = wx - wd / 2; px < wx + wd / 2; px++) {
            if (px < 0 || px >= WORLD_W) continue;
            for (py = s + 1; py < s + dp; py++) {
                int b = ac_world_get(w, px, py);
                if (b == BLK_GRASS || b == BLK_DIRT) ac_world_set(w, px, py, BLK_AIR);
            }
            if (ac_world_get(w, px, s) == BLK_GRASS) ac_world_set(w, px, s, BLK_WATER);
        }
    }
}

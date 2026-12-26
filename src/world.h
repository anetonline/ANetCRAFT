/* ANetCRAFT -- the world: making it, light, and everything that moves in it
 * by itself (water, lava, falling sand, plants). */
#ifndef AC_WORLD_H
#define AC_WORLD_H
#include "items.h"
#define WW 640
#define WH 160
#define SEA 50                          /* lakes fill up to here */
#define LAVA_Y 134                      /* deep caves are flooded with lava below this */
#define DAY_TICKS 14400                 /* 12 minutes at 20 a second */

#define MAX_CHEST 200
#define CHEST_SLOTS 18
typedef struct { unsigned char id, n; } Slot;
typedef struct { short x, y; Slot s[CHEST_SLOTS]; } Chest;      /* x < 0: free */

typedef struct {
    unsigned seed;
    unsigned char b[WH][WW], aux[WH][WW];   /* aux: how far a fluid has run (0 a spring), a plant's age */
    unsigned char top[WW], biome[WW];       /* where the ground was when the world was made */
    Chest chest[MAX_CHEST];
    short lair_x, lair_y;                   /* the middle of the Guardian's hall */
} World;
enum { BIO_PLAINS, BIO_FOREST, BIO_DESERT, BIO_SNOW };
extern World *g_world;                 /* our own, or the one shared by all nodes */
#define W (*g_world)
extern int (*world_mine)(int x, int y); /* is this block mine to look after?  NULL: all of them */

void world_make(unsigned seed);
static inline int inside(int x, int y) { return x >= 0 && x < WW && y >= 0 && y < WH; }
int  blk(int x, int y);
int  blk_solid(int x, int y);
int  blk_opaque(int x, int y);
extern int world_lamp;
void blk_set(int x, int y, int id);
int  world_is_cave(int x, int y);       /* below the ground's first surface: rock behind it, not sky */
Chest *chest_at(int x, int y, int make);

/* Light, 0-15, worked out for the part of the world around the player. */
void light_update(int cx, int cy, int daylight);
int  light_at(int x, int y);
int  sky_at(int x, int y);              /* the sky's part alone, as if it were noon */
int  sun_level(long tick);               /* 4 (night) .. 15 */
float day_part(long tick);              /* 0 sunrise, .5 sunset, 1 the next sunrise */

void world_tick(int cx, int cy, long tick);
unsigned rnd32(void);
int  rnd(int lo, int hi);
#endif

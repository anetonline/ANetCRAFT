/* Mobs -- ported from the C# Mob.cs + the mob-related slice of
 * ANetCraftGame.cs (spawning, AI, day/night gating, combat). Colors
 * redesigned for 16-color SGR; glyphs reuse the SAME CP437 byte values
 * the original chose (0x99/0x81/0xF8/0xD8/0xD7/0xF0, written as \xNN
 * escapes in mob.c per this project's own CP437-string-literal-trap
 * convention -- never type the literal glyph into source) since those
 * are all already in the safe 0x80-0xFF printable range -- only the
 * earlier 0x00-0x1F control-range picks (torch/ore/player-head)
 * needed fixing, not these. AI/physics tuning constants are a fresh
 * implementation, not a byte-exact port -- same latitude already
 * applied to world-gen and player physics (see those modules' own
 * comments). */
#ifndef ANETCRAFT_MOB_H
#define ANETCRAFT_MOB_H

#include "world.h"
#include "player.h"

typedef enum {
    MOB_COW = 0,
    MOB_ZOMBIE,
    MOB_CREEPER,
    MOB_SKELETON,
    MOB_GUARDIAN, /* one-time capstone encounter -- see progress.h */
    MOB_TYPE_COUNT
} AcMobType;

typedef struct {
    const char *name;
    char head_ch, body_ch;
    short head_fg, body_fg;
    unsigned char head_bold, body_bold;
    int hp;
    int dmg;
    double speed;
    int drop_id, drop_n;
    int passive;
} AcMobSpec;

extern const AcMobSpec AC_MOB_SPEC[MOB_TYPE_COUNT];

#define MAX_MOBS 20
#define DAY_TICK 500  /* ticks per full day/night cycle -- matches the original */

typedef struct {
    AcMobType type;
    double x, y, vx, vy;
    int hp;
    int on_ground;
    int facing;
    int ai_tick;
    int dmg_cd;
    int fuse;
    int dead;
    int active; /* 0 = free slot in the mobs array */
} AcMob;

/* 0.0 = midday, wraps through evening/night/dawn back to 0.0 -- the
 * original's own DayT(), purely cosmetic except for gating hostile
 * spawns (>= 0.5 = night). */
double ac_day_t(unsigned long tick);

void ac_mob_spawn(AcMob *m, AcMobType type, double x, double y);
void ac_mob_physics(AcMob *m, const AcWorld *w);

/* Runs one tick of AI for a single mob against the world/player.
 * Returns damage dealt to the player this tick (0 if none) -- a
 * creeper mid-explosion also mutates the world (clears a small area)
 * and marks itself dead; the caller applies the returned damage to
 * the player's hp itself (keeps this module from needing to know
 * about respawn/death handling, which lands in a later phase). */
int ac_mob_ai_tick(AcMob *m, AcWorld *w, const AcPlayer *p, unsigned long tick);

/* Returns 1 if this hit killed the mob. */
int ac_mob_take_damage(AcMob *m, int dmg);

/* Manages the fixed-size mobs[] array: initial cow population on a
 * fresh world, periodic hostile spawns at night (capped at MAX_MOBS,
 * placed away from the player), and compacting dead mobs out. Call
 * once per tick. */
void ac_mob_manager_tick(AcMob mobs[MAX_MOBS], AcWorld *w, const AcPlayer *p,
                          unsigned long tick);

#endif /* ANETCRAFT_MOB_H */

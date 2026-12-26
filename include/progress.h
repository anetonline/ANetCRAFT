/* Level/progression system -- new in this rewrite (the original C#
 * game had no win condition at all; see the rewrite plan's confirmed
 * "full staged story mode with depth-tiered levels" decision).
 *
 * Four depth-tiered levels, gated by the world's existing vertical
 * layout (no new world-gen needed):
 *   0 Surface       y <  30
 *   1 Shallow caves  30 <= y < 50
 *   2 Deep caves     50 <= y < 70
 *   3 The Depths     y >= 70
 * A "Level Reached" banner fires the first time the player crosses
 * each threshold. Milestones (ore tiers mined, mob types defeated)
 * are tracked underneath as a checklist. Reaching The Depths with a
 * diamond pick and diamond sword ever crafted spawns a one-time
 * capstone guardian; defeating it wins the game.
 */
#ifndef ANETCRAFT_PROGRESS_H
#define ANETCRAFT_PROGRESS_H

#include "mob.h"

#define AC_NUM_LEVELS 4

typedef struct {
    unsigned char level_reached[AC_NUM_LEVELS];
    unsigned char ore_mined[4];   /* coal, iron, gold, diamond -- indexed 0-3 */
    unsigned char mob_killed[MOB_TYPE_COUNT];
    unsigned char guardian_spawned;
    unsigned char guardian_defeated;
    unsigned char game_won;
} AcProgress;

extern const char *const AC_LEVEL_NAMES[AC_NUM_LEVELS];

void ac_progress_init(AcProgress *pr);

/* Returns the level index (0-3) for a given world y coordinate. */
int ac_level_for_y(int y);

/* Call once per tick with the player's current y. Returns a "Level
 * Reached" banner string (static buffer, valid until the next call)
 * the first time a new level is crossed, or NULL otherwise. */
const char *ac_progress_check_level(AcProgress *pr, int player_y);

/* Call when an ore block is mined (id one of BLK_COAL_ORE.. BLK_DIA_ORE).
 * Returns a "first time" discovery message, or NULL if already logged. */
const char *ac_progress_note_ore(AcProgress *pr, int block_id);

/* Call when a mob dies. Returns a "first kill" message, or NULL. */
const char *ac_progress_note_kill(AcProgress *pr, AcMobType type);

/* Whether the capstone guardian should spawn now: player is in The
 * Depths, has mined a diamond, and holds a diamond pick + diamond
 * sword somewhere in inventory (checked by the caller, which has the
 * AcPlayer) -- this function only tracks whether it's already been
 * spawned/defeated so the caller knows whether to bother checking. */
int ac_progress_guardian_pending(const AcProgress *pr);
void ac_progress_mark_guardian_spawned(AcProgress *pr);

/* Returns the win banner text on the tick the guardian is defeated
 * (game_won transitions 0->1), NULL every other tick. */
const char *ac_progress_note_guardian_defeated(AcProgress *pr);

#endif /* ANETCRAFT_PROGRESS_H */

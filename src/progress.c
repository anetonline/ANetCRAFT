#include "../include/progress.h"
#include "../include/blockdefs.h"
#include <string.h>
#include <stdio.h>

const char *const AC_LEVEL_NAMES[AC_NUM_LEVELS] = {
    "Surface", "Shallow Caves", "Deep Caves", "The Depths"
};

void ac_progress_init(AcProgress *pr) {
    memset(pr, 0, sizeof(*pr));
}

int ac_level_for_y(int y) {
    if (y < 30) return 0;
    if (y < 50) return 1;
    if (y < 70) return 2;
    return 3;
}

static char g_msg[96];

const char *ac_progress_check_level(AcProgress *pr, int player_y) {
    int lvl = ac_level_for_y(player_y);
    if (pr->level_reached[lvl]) return NULL;
    pr->level_reached[lvl] = 1;
    snprintf(g_msg, sizeof(g_msg), "=== Level Reached: %s ===", AC_LEVEL_NAMES[lvl]);
    return g_msg;
}

const char *ac_progress_note_ore(AcProgress *pr, int block_id) {
    int idx;
    switch (block_id) {
        case BLK_COAL_ORE: idx = 0; break;
        case BLK_IRON_ORE: idx = 1; break;
        case BLK_GOLD_ORE: idx = 2; break;
        case BLK_DIA_ORE:  idx = 3; break;
        default: return NULL;
    }
    if (pr->ore_mined[idx]) return NULL;
    pr->ore_mined[idx] = 1;
    snprintf(g_msg, sizeof(g_msg), "First discovery: %s!", ac_item_name(AC_BLK[block_id].drop));
    return g_msg;
}

const char *ac_progress_note_kill(AcProgress *pr, AcMobType type) {
    if (type < 0 || type >= MOB_TYPE_COUNT) return NULL;
    if (pr->mob_killed[type]) return NULL;
    pr->mob_killed[type] = 1;
    /* The guardian's own defeat gets the real win banner from
       ac_progress_note_guardian_defeated() instead (called separately
       by main.c) -- this generic "first kill" note still fires for it
       too, which is fine, just a smaller aside before the big banner. */
    snprintf(g_msg, sizeof(g_msg), "First kill: %s!", AC_MOB_SPEC[type].name);
    return g_msg;
}

int ac_progress_guardian_pending(const AcProgress *pr) {
    return !pr->guardian_spawned && !pr->game_won;
}

void ac_progress_mark_guardian_spawned(AcProgress *pr) {
    pr->guardian_spawned = 1;
}

const char *ac_progress_note_guardian_defeated(AcProgress *pr) {
    if (pr->game_won) return NULL;
    pr->guardian_defeated = 1;
    pr->game_won = 1;
    return "*** You have conquered ANetCRAFT! The Guardian falls. ***";
}

/* Mine/place/craft/eat -- ported from ANetCraftGame.cs's mining/
 * placing/crafting/eating block. Real gap closed while porting: the
 * original silently discarded whatever ac_player_add() couldn't fit
 * (inventory full) at every call site -- this module reports it via
 * AcMineResult.overflow so the caller (ui.c, later phase) can actually
 * tell the player their inventory is full instead of items vanishing
 * with no feedback. */
#ifndef ANETCRAFT_MINING_H
#define ANETCRAFT_MINING_H

#include "player.h"
#include "blockdefs.h"

typedef struct {
    int broke;     /* 1 if the block broke on this tick */
    int drop_id;   /* item granted (0 = none), valid when broke */
    int drop_n;    /* count granted */
    int overflow;  /* count that didn't fit in the inventory and was lost */
} AcMineResult;

/* Accumulates one tick of mining progress against world cell (tx,ty)
 * using whatever the player currently has selected. Creative mode
 * instant-breaks. Returns broke=0 every tick except the one that
 * actually breaks the block. */
AcMineResult ac_mine_tick(AcPlayer *p, AcWorld *w, int tx, int ty);

/* Resets accumulated damage at (tx,ty) -- call when the player's
 * mining target cell changes, so switching targets doesn't keep
 * partial progress on the old cell (matches the original's per-cell
 * damage semantics; abandoning a cell doesn't erase its damage
 * record, but starting a DIFFERENT cell shouldn't inherit it either --
 * ac_world_set() already clears damage on a successful break). */

int ac_place_block(AcPlayer *p, AcWorld *w, int tx, int ty);

/* 9x7 box scan for a nearby crafting table (BLK_CRAFT_TBL), centered
 * on the player's feet. */
int ac_near_bench(const AcWorld *w, int px, int py);

/* Returns 1 on success (ingredients consumed, result added -- overflow
 * reported via *overflow_out if non-NULL). 0 if ingredients are
 * missing or a bench is required and none is nearby. */
int ac_craft(AcPlayer *p, const AcWorld *w, int recipe_idx, int *overflow_out);

/* Eats the currently-held hotbar item if it's food; returns 1 on
 * success (1 consumed, hunger restored, capped at PLAYER_MAX_HUNGER). */
int ac_eat_held(AcPlayer *p);

#endif /* ANETCRAFT_MINING_H */

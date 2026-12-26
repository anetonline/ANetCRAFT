/* Player -- ported from the C# Player.cs (position/velocity/hp/hunger/
 * hotbar+grid inventory), plus physics (gravity/collision/swim/fly),
 * ported from ANetCraftGame.cs's physics block. Exact physics tuning
 * constants (gravity/jump/friction magnitudes) are a fresh, from-
 * scratch implementation, not a byte-exact port -- same "fresh
 * rewrite" latitude already applied to World's PRNG (see the rewrite
 * plan); the shape (gravity+AABB collision+auto-step+swim+fly-still-
 * collides) matches the original exactly.
 */
#ifndef ANETCRAFT_PLAYER_H
#define ANETCRAFT_PLAYER_H

#include "world.h"

#define HOTBAR_N 9
#define INV_ROWS 3
#define INV_COLS 9
#define PLAYER_MAX_HP 20
#define PLAYER_MAX_HUNGER 20

typedef struct {
    int id;
    int count;
} AcSlot;

typedef struct {
    double x, y;
    double vx, vy;
    int on_ground;
    int in_water;
    int hp;
    int hunger;
    int facing;    /* 1 or -1 */
    int hot_sel;   /* 0..HOTBAR_N-1 */
    int reach;
    int creative;
    int dead;      /* set for one tick when HP hits 0, before respawn (Phase 5) */

    AcSlot hot[HOTBAR_N];
    AcSlot inv[INV_ROWS][INV_COLS];
} AcPlayer;

void ac_player_init(AcPlayer *p, double x, double y);
int  ac_player_bx(const AcPlayer *p); /* block-coordinate feet position */
int  ac_player_by(const AcPlayer *p);
int  ac_player_held(const AcPlayer *p); /* item id in the selected hotbar slot */

int  ac_player_count(const AcPlayer *p, int id);
/* Returns leftover NOT added (0 = everything fit). Callers must check
 * this -- the original C# game silently discarded the leftover at
 * every call site, a real gap this rewrite closes by actually using
 * the return value (see mining.c). */
int  ac_player_add(AcPlayer *p, int id, int n);
int  ac_player_remove(AcPlayer *p, int id, int n); /* 1 on success */

/* Advances position/velocity by one tick against the world's collision
 * geometry. Creative mode still collides with solid blocks (per the
 * original's own behavior) -- only gravity/jump/move-impulse differ. */
void ac_player_physics(AcPlayer *p, const AcWorld *w,
                        int move_left, int move_right, int jump_or_up, int down);

#endif /* ANETCRAFT_PLAYER_H */

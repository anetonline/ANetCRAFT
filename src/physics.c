/* Gravity/collision/swim/fly physics -- see player.h's module comment
 * for the "fresh implementation, not byte-exact port" note. Player
 * occupies a 2-tall, 1-wide cell pair (feet at floor(y), head at
 * floor(y)-1) -- matches the original's own "AABB-ish 1-cell"
 * collision shape (block-grid collision, not sub-cell sweep).
 */
#include "../include/player.h"
#include "../include/blockdefs.h"
#include <math.h>

#define MOVE_SPEED   0.35
#define FRICTION     0.55  /* vx *= FRICTION each tick with no horizontal input */
#define GRAVITY      0.35
#define MAX_FALL     1.2
#define JUMP_IMPULSE (-1.1)
#define SWIM_GRAVITY 0.08
#define MAX_SWIM     0.45
#define SWIM_UP      (-0.35)
#define FLY_SPEED    0.5

static int solid_at(const AcWorld *w, int x, int y) { return ac_world_solid(w, x, y); }

void ac_player_physics(AcPlayer *p, const AcWorld *w,
                        int move_left, int move_right, int jump_or_up, int down) {
    int feet_y = ac_player_by(p);
    int bx = ac_player_bx(p);

    p->in_water = (ac_world_get(w, bx, feet_y) == BLK_WATER);

    /* Horizontal input */
    if (move_left && !move_right) { p->vx = -MOVE_SPEED; p->facing = -1; }
    else if (move_right && !move_left) { p->vx = MOVE_SPEED; p->facing = 1; }
    else p->vx *= FRICTION;

    /* Vertical: creative fly > swim > normal gravity */
    if (p->creative) {
        if (jump_or_up) p->vy = -FLY_SPEED;
        else if (down) p->vy = FLY_SPEED;
        else p->vy = 0;
    } else if (p->in_water) {
        p->vy += SWIM_GRAVITY;
        if (jump_or_up) p->vy = SWIM_UP;
        if (p->vy > MAX_SWIM) p->vy = MAX_SWIM;
        if (p->vy < -MAX_SWIM) p->vy = -MAX_SWIM;
    } else {
        p->vy += GRAVITY;
        if (p->vy > MAX_FALL) p->vy = MAX_FALL;
        if (p->on_ground && jump_or_up) p->vy = JUMP_IMPULSE;
    }

    /* --- Horizontal move + collision (with 1-block auto-step) --- */
    {
        double new_x = p->x + p->vx;
        int lead = (p->vx > 0) ? (int)floor(new_x + 0.4) : (int)floor(new_x - 0.4);
        int head_y = feet_y - 1;

        if (p->vx != 0.0 && (solid_at(w, lead, feet_y) || solid_at(w, lead, head_y))) {
            /* Blocked -- try a 1-block step-up: the two cells above
               the obstruction (at head height and one above that)
               must both be open. */
            if (!solid_at(w, lead, head_y) && !solid_at(w, lead, head_y - 1) &&
                !solid_at(w, lead, feet_y - 1)) {
                p->y -= 1.0;
                p->x = new_x;
            } else {
                p->vx = 0.0;
            }
        } else {
            p->x = new_x;
        }
        if (p->x < 0.0) p->x = 0.0;
        if (p->x > (double)(WORLD_W - 1)) p->x = (double)(WORLD_W - 1);
    }

    /* --- Vertical move + collision --- */
    {
        double new_y = p->y + p->vy;
        bx = ac_player_bx(p); /* x may have changed above */

        if (p->vy > 0.0) { /* falling */
            int below = (int)floor(new_y);
            if (solid_at(w, bx, below)) {
                p->y = (double)below - 0.001; /* land on top of the block */
                p->vy = 0.0;
                p->on_ground = 1;
            } else {
                p->y = new_y;
                p->on_ground = 0;
            }
        } else if (p->vy < 0.0) { /* rising */
            int above = (int)floor(new_y - 1.0); /* head cell at new position */
            if (solid_at(w, bx, above)) {
                p->vy = 0.0;
                /* don't move -- head bonked the ceiling */
            } else {
                p->y = new_y;
                p->on_ground = 0;
            }
        } else {
            p->on_ground = solid_at(w, bx, (int)floor(p->y) + 1);
        }
        if (p->y < 0.0) p->y = 0.0;
        if (p->y > (double)(WORLD_H - 1)) p->y = (double)(WORLD_H - 1);
    }
}

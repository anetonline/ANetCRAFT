#include "../include/mining.h"
#include <stdlib.h>
#include <math.h>

#define BASE_MINE_RATE 1.0f /* bare-hands hardness-progress per tick */

AcMineResult ac_mine_tick(AcPlayer *p, AcWorld *w, int tx, int ty) {
    AcMineResult res;
    res.broke = 0; res.drop_id = 0; res.drop_n = 0; res.overflow = 0;

    int id = ac_world_get(w, tx, ty);
    if (id <= BLK_AIR || id >= AC_NUM_BLOCKS) return res;
    const AcBlockDef *b = &AC_BLK[id];
    /* Bedrock-class (hard=999) has no entry in ac_tool_speed() for any
       tool, so it always falls through to BASE_MINE_RATE below --
       technically finite but ~80 seconds even with a diamond pick,
       matching the original's own numbers rather than a hard block. */

    if (p->creative) {
        ac_world_set_damage(w, tx, ty, 0);
        res.broke = 1;
    } else {
        int held = ac_player_held(p);
        float speed = ac_tool_speed(held, id);
        if (speed <= 0.0f) speed = BASE_MINE_RATE;
        int dmg = ac_world_damage(w, tx, ty) + (int)(speed * 10.0f);
        /* Damage stored as hardness*10 fixed-point so sub-1.0 speed
           deltas (e.g. a 2.5x tool) still make real progress every
           tick instead of truncating to 0. */
        if (dmg >= b->hard * 10) {
            res.broke = 1;
        } else {
            ac_world_set_damage(w, tx, ty, dmg);
        }
    }

    if (res.broke) {
        int drop_id = b->drop;
        int drop_n = drop_id ? 1 : 0;

        /* 15% apple-from-leaves bonus (matches the original). */
        if (id == BLK_LEAVES && (rand() % 100) < 15) {
            int over = ac_player_add(p, ITEM_APPLE, 1);
            res.overflow += over;
        }

        ac_world_set(w, tx, ty, BLK_AIR);

        if (drop_id) {
            int over = ac_player_add(p, drop_id, drop_n);
            res.drop_id = drop_id;
            res.drop_n = drop_n;
            res.overflow += over;
        }
    }

    return res;
}

int ac_place_block(AcPlayer *p, AcWorld *w, int tx, int ty) {
    int held = ac_player_held(p);
    if (held == 0 || held >= AC_NUM_BLOCKS) return 0; /* not a placeable block */
    if (ac_world_get(w, tx, ty) != BLK_AIR) return 0;
    /* can't place on your own occupied tile(s) */
    if (tx == ac_player_bx(p) && (ty == ac_player_by(p) || ty == ac_player_by(p) - 1))
        return 0;
    int dx = tx - ac_player_bx(p);
    int dy = ty - ac_player_by(p);
    if (dx * dx + dy * dy > p->reach * p->reach) return 0;

    if (!ac_player_remove(p, held, 1)) return 0;
    ac_world_set(w, tx, ty, held);
    return 1;
}

int ac_near_bench(const AcWorld *w, int px, int py) {
    int dx, dy;
    for (dy = -3; dy <= 3; dy++)
        for (dx = -4; dx <= 4; dx++)
            if (ac_world_get(w, px + dx, py + dy) == BLK_CRAFT_TBL)
                return 1;
    return 0;
}

int ac_craft(AcPlayer *p, const AcWorld *w, int recipe_idx, int *overflow_out) {
    if (overflow_out) *overflow_out = 0;
    if (recipe_idx < 0 || recipe_idx >= AC_NUM_RECIPES) return 0;
    const AcRecipe *r = &AC_RECIPES[recipe_idx];

    if (r->bench && !ac_near_bench(w, ac_player_bx(p), ac_player_by(p))) return 0;

    int i;
    for (i = 0; i < r->n_ingr; i++)
        if (ac_player_count(p, r->ingr[i].id) < r->ingr[i].need) return 0;

    for (i = 0; i < r->n_ingr; i++)
        ac_player_remove(p, r->ingr[i].id, r->ingr[i].need);

    int over = ac_player_add(p, r->result, r->count);
    if (overflow_out) *overflow_out = over;
    return 1;
}

int ac_eat_held(AcPlayer *p) {
    int held = ac_player_held(p);
    int heal = ac_food_heal(held);
    if (heal <= 0) return 0;
    if (p->hunger >= PLAYER_MAX_HUNGER) return 0;
    if (!ac_player_remove(p, held, 1)) return 0;
    p->hunger += heal;
    if (p->hunger > PLAYER_MAX_HUNGER) p->hunger = PLAYER_MAX_HUNGER;
    return 1;
}

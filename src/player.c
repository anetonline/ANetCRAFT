#include "../include/player.h"
#include <string.h>
#include <math.h>

void ac_player_init(AcPlayer *p, double x, double y) {
    memset(p, 0, sizeof(*p));
    p->x = x; p->y = y;
    p->hp = PLAYER_MAX_HP;
    p->hunger = PLAYER_MAX_HUNGER;
    p->facing = 1;
    p->reach = 5;
}

int ac_player_bx(const AcPlayer *p) { return (int)floor(p->x); }
int ac_player_by(const AcPlayer *p) { return (int)floor(p->y); }

int ac_player_held(const AcPlayer *p) { return p->hot[p->hot_sel].id; }

/* Iterates every slot (hotbar then inventory grid) -- mirrors the C#
 * AllSlots() enumerator's order, which matters for ac_player_add()'s
 * "fill hotbar first" behavior. */
static AcSlot *slot_at(AcPlayer *p, int i) {
    if (i < HOTBAR_N) return &p->hot[i];
    i -= HOTBAR_N;
    return &p->inv[i / INV_COLS][i % INV_COLS];
}
#define TOTAL_SLOTS (HOTBAR_N + INV_ROWS * INV_COLS)

int ac_player_count(const AcPlayer *p, int id) {
    int i, n = 0;
    for (i = 0; i < TOTAL_SLOTS; i++) {
        const AcSlot *s = slot_at((AcPlayer *)p, i);
        if (s->id == id) n += s->count;
    }
    return n;
}

int ac_player_add(AcPlayer *p, int id, int n) {
    int i;
    for (i = 0; i < TOTAL_SLOTS && n > 0; i++) {
        AcSlot *s = slot_at(p, i);
        if (s->id == id && s->count < 64) {
            int g = (n < 64 - s->count) ? n : (64 - s->count);
            s->count += g; n -= g;
        }
    }
    for (i = 0; i < TOTAL_SLOTS && n > 0; i++) {
        AcSlot *s = slot_at(p, i);
        if (s->id == 0) {
            int g = (n < 64) ? n : 64;
            s->id = id; s->count = g; n -= g;
        }
    }
    return n; /* leftover -- caller must handle (see mining.c) */
}

int ac_player_remove(AcPlayer *p, int id, int n) {
    int i;
    if (ac_player_count(p, id) < n) return 0;
    for (i = 0; i < TOTAL_SLOTS && n > 0; i++) {
        AcSlot *s = slot_at(p, i);
        if (s->id == id) {
            int t = (n < s->count) ? n : s->count;
            s->count -= t; n -= t;
            if (s->count == 0) s->id = 0;
        }
    }
    return 1;
}

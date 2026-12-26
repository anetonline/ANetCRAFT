#include "../include/mob.h"
#include "../include/blockdefs.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* name, head_ch, body_ch, head_fg, body_fg, head_bold, body_bold,
   hp, dmg, speed, drop_id, drop_n, passive */
const AcMobSpec AC_MOB_SPEC[MOB_TYPE_COUNT] = {
    { "cow",      '\x99', '\xF0', 33, 33, 1, 0, 10, 0, 0.10, ITEM_MEAT, 2, 1 },
    { "zombie",   '\x81', '\xD8', 32, 32, 1, 0, 20, 2, 0.14, 0,         0, 0 },
    { "creeper",  '\x99', '\xB2', 32, 32, 0, 0, 20, 0, 0.12, 0,         0, 0 },
    { "skeleton", '\xF8', '\xD7', 37, 37, 1, 0, 15, 2, 0.13, ITEM_BONE, 2, 0 },
    /* Capstone guardian -- one-time-only, spawned by progress.c once
       the player reaches The Depths with a diamond pick + sword ever
       crafted. Deliberately tougher than every other mob (this is the
       game's actual "boss fight"). Drops a diamond so a guardian kill
       always leaves something to show for it even if the player
       already had one. */
    { "guardian",  '\xEA', '\xEB', 35, 35, 1, 0, 100, 8, 0.16, ITEM_DIAMOND, 3, 0 },
};

double ac_day_t(unsigned long tick) {
    return (double)(tick % DAY_TICK) / (double)DAY_TICK;
}

void ac_mob_spawn(AcMob *m, AcMobType type, double x, double y) {
    memset(m, 0, sizeof(*m));
    m->type = type;
    m->x = x; m->y = y;
    m->hp = AC_MOB_SPEC[type].hp;
    m->facing = 1;
    m->active = 1;
}

static int mob_solid(const AcWorld *w, int x, int y) { return ac_world_solid(w, x, y); }

#define MOB_GRAVITY 0.35
#define MOB_MAX_FALL 1.2

void ac_mob_physics(AcMob *m, const AcWorld *w) {
    if (!m->active || m->dead) return;

    int feet_y = (int)floor(m->y);

    m->vy += MOB_GRAVITY;
    if (m->vy > MOB_MAX_FALL) m->vy = MOB_MAX_FALL;

    /* Horizontal -- no auto-step (mobs have no pathfinding, matching
       the original; they simply stop at a 1-block obstacle instead of
       stepping over it). */
    {
        double new_x = m->x + m->vx;
        int lead = (m->vx > 0) ? (int)floor(new_x + 0.4) : (int)floor(new_x - 0.4);
        if (m->vx != 0.0 && (mob_solid(w, lead, feet_y) || mob_solid(w, lead, feet_y - 1))) {
            m->vx = 0.0;
        } else {
            m->x = new_x;
        }
        if (m->x < 0.0) m->x = 0.0;
        if (m->x > (double)(WORLD_W - 1)) m->x = (double)(WORLD_W - 1);
    }

    /* Vertical */
    {
        double new_y = m->y + m->vy;
        int bx = (int)floor(m->x);
        if (m->vy > 0.0) {
            int below = (int)floor(new_y);
            if (mob_solid(w, bx, below)) {
                m->y = (double)below - 0.001;
                m->vy = 0.0;
                m->on_ground = 1;
            } else {
                m->y = new_y;
                m->on_ground = 0;
            }
        } else {
            m->y = new_y;
        }
        if (m->y > (double)(WORLD_H - 1)) m->y = (double)(WORLD_H - 1);
    }
}

#define AGGRO_RANGE 12.0
#define CONTACT_RANGE_SQ 2.0
#define DMG_COOLDOWN_TICKS 20
#define CREEPER_TRIGGER_RANGE 2.0
#define CREEPER_FUSE_TICKS 30
#define SKELETON_KITE_RANGE 6.0

int ac_mob_ai_tick(AcMob *m, AcWorld *w, const AcPlayer *p, unsigned long tick) {
    if (!m->active || m->dead) return 0;
    const AcMobSpec *spec = &AC_MOB_SPEC[m->type];

    double dx = p->x - m->x;
    double dy = p->y - m->y;
    double dist_sq = dx * dx + dy * dy;

    if (spec->passive) {
        /* Wander: every ~40 ticks, maybe pick a new small random
           horizontal drift; otherwise keep going the same way. */
        if ((tick + (unsigned long)(uintptr_t)m) % 40 == 0) {
            int r = rand() % 3; /* 0=left, 1=idle, 2=right */
            m->vx = (r == 0) ? -spec->speed : (r == 2) ? spec->speed : 0.0;
            if (m->vx != 0.0) m->facing = (m->vx > 0) ? 1 : -1;
        }
        return 0;
    }

    if (m->type == MOB_CREEPER) {
        if (dist_sq <= CREEPER_TRIGGER_RANGE * CREEPER_TRIGGER_RANGE) {
            m->vx = 0.0; /* stops to arm, matching real Minecraft */
            m->fuse++;
            if (m->fuse >= CREEPER_FUSE_TICKS) {
                /* Explode: clear a 7x5 area, damage the player if
                   still in range, self-delete. */
                int cx = (int)floor(m->x), cy = (int)floor(m->y);
                int ex, ey;
                for (ey = cy - 2; ey <= cy + 2; ey++)
                    for (ex = cx - 3; ex <= cx + 3; ex++)
                        if (ac_world_get(w, ex, ey) != BLK_BEDROCK)
                            ac_world_set(w, ex, ey, BLK_AIR);
                m->dead = 1;
                if (dist_sq <= 16.0) return 10; /* 4-tile blast radius */
                return 0;
            }
        } else {
            m->fuse = 0; /* defused -- player backed off in time */
        }
        return 0;
    }

    /* zombie / skeleton: chase within aggro range */
    if (dist_sq <= AGGRO_RANGE * AGGRO_RANGE) {
        double want_dx = dx;
        if (m->type == MOB_SKELETON && fabs(dx) < SKELETON_KITE_RANGE && fabs(dy) < 3.0) {
            want_dx = -dx; /* back off -- ranged-attacker kiting */
        }
        if (fabs(want_dx) > 0.3) {
            m->vx = (want_dx > 0) ? spec->speed : -spec->speed;
            m->facing = (want_dx > 0) ? 1 : -1;
        } else {
            m->vx = 0.0;
        }
    } else {
        m->vx = 0.0;
    }

    if (m->dmg_cd > 0) m->dmg_cd--;
    if (dist_sq <= CONTACT_RANGE_SQ && m->dmg_cd == 0 && spec->dmg > 0) {
        m->dmg_cd = DMG_COOLDOWN_TICKS;
        return spec->dmg;
    }
    return 0;
}

int ac_mob_take_damage(AcMob *m, int dmg) {
    if (!m->active || m->dead) return 0;
    m->hp -= dmg;
    if (m->hp <= 0) { m->dead = 1; return 1; }
    return 0;
}

static int count_active(AcMob mobs[MAX_MOBS]) {
    int i, n = 0;
    for (i = 0; i < MAX_MOBS; i++) if (mobs[i].active && !mobs[i].dead) n++;
    return n;
}

static int find_free_slot(AcMob mobs[MAX_MOBS]) {
    int i;
    for (i = 0; i < MAX_MOBS; i++) if (!mobs[i].active || mobs[i].dead) return i;
    return -1;
}

#define HOSTILE_SPAWN_INTERVAL 150
#define MIN_SPAWN_DIST 15.0
#define SPAWN_ATTEMPTS 15

static void try_spawn(AcMob mobs[MAX_MOBS], const AcWorld *w, const AcPlayer *p, AcMobType type) {
    int slot = find_free_slot(mobs);
    int attempt;
    if (slot < 0) return;
    for (attempt = 0; attempt < SPAWN_ATTEMPTS; attempt++) {
        int sx = rand() % WORLD_W;
        double dx = (double)sx - p->x;
        if (dx * dx < MIN_SPAWN_DIST * MIN_SPAWN_DIST) continue;
        int sy = w->heights[sx] - 1; /* just above the surface */
        if (ac_world_solid(w, sx, sy)) continue;
        ac_mob_spawn(&mobs[slot], type, (double)sx, (double)sy);
        return;
    }
    /* couldn't find a spot in SPAWN_ATTEMPTS tries -- give up silently
       this tick, matching the original */
}

void ac_mob_manager_tick(AcMob mobs[MAX_MOBS], AcWorld *w, const AcPlayer *p, unsigned long tick) {
    /* Process-lifetime static -- fine for a single-world-per-process
       game today. Revisit when save/load (Phase 5) can reload a world
       with mobs already populated: this flag would need to move into
       the save data (or just key off count_active(mobs) > 0) so a
       loaded save doesn't get a second free batch of cows. */
    static int cows_seeded = 0;
    int i;

    if (!cows_seeded) {
        for (i = 0; i < 6; i++) try_spawn(mobs, w, p, MOB_COW);
        cows_seeded = 1;
    }

    if (tick % HOSTILE_SPAWN_INTERVAL == 0 && ac_day_t(tick) >= 0.5 &&
        count_active(mobs) < MAX_MOBS) {
        AcMobType t = (AcMobType)(MOB_ZOMBIE + rand() % 3); /* zombie/creeper/skeleton */
        try_spawn(mobs, w, p, t);
    }

    for (i = 0; i < MAX_MOBS; i++) {
        if (mobs[i].active && !mobs[i].dead) {
            ac_mob_physics(&mobs[i], w);
        }
    }
}

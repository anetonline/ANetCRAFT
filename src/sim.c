/* ANetCRAFT -- the rules.  See sim.h. */
#include "sim.h"
#include "share.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Game G;
char g_msg[80];
int g_msg_t;
void (*sim_sound)(int id, float x, float y);
void (*sim_broke)(int block, float x, float y);
static Shared s_own;
Shared *g_sh = &s_own;
Seen SEEN;
static void emit(int kind, float x, float y, int a)      /* everybody hears of it */
{
    if (kind == EV_BROKE) { if (sim_broke) sim_broke(a, x, y); } else if (sim_sound) sim_sound(kind, x, y);
    if (G.together) { Event e = { kind, G.me, a, x, y }; SH.ev[SH.evn++ % MAX_EVENT] = e; }
}
static void snd(int id, float x, float y) { emit(id, x, y, 0); }
int item_material(int id) { int t = BLOCK[id].tool; return t == TOOL_PICK || id == B_BEDROCK || id == B_GLASS ? 2 : t == TOOL_AXE && id != B_LEAVES ? 1 : 0; }

/* Playing together, each creature, arrow and block is looked after by the
 * process of the player nearest to it.  Everything happens under the lock. */
static int nearest_is_me(float x, float y)
{
    int i;
    float d;
    if (!G.together) return 1;
    d = fabsf(G.p.x - x) + fabsf(G.p.y - y);
    for (i = 0; i < MAX_HERE; i++) if (i != G.me && share_here(i)) {
        float e = fabsf(SH.seat[i].p.x - x) + fabsf(SH.seat[i].p.y - y);
        if (e < d || (e == d && i < G.me)) return 0;
    }
    return 1;
}
static int cell_is_mine(int x, int y) { return nearest_is_me((float)x + 0.5f, (float)y + 0.5f); }
void say(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt); vsnprintf(g_msg, sizeof g_msg, fmt, ap); va_end(ap);
    g_msg_t = 100;
}
#define DT 0.05f
#define GRAVITY 28.0f

const MobKind MOB[M_KINDS] = {
    [M_COW]      = { "cow", 10, 0, 0, I_MEAT, 2, 1.4f, 0.9f, 1.3f },
    [M_SHEEP]    = { "sheep", 8, 0, 0, B_WOOL, 1, 1.4f, 0.9f, 1.2f },
    [M_ZOMBIE]   = { "zombie", 20, 3, 1, 0, 0, 2.5f, 0.6f, 1.8f },
    [M_SKELETON] = { "skeleton", 16, 3, 1, I_BONE, 1, 2.6f, 0.6f, 1.8f },
    [M_CREEPER]  = { "creeper", 18, 0, 1, I_POWDER, 1, 2.6f, 0.6f, 1.6f },
    [M_SPIDER]   = { "spider", 14, 2, 1, I_STRING, 2, 3.4f, 1.1f, 0.8f },
    [M_GUARDIAN] = { "Guardian", 300, 5, 1, I_TROPHY, 1, 3.0f, 1.6f, 2.8f },
};
const char *const LEVEL_NAME[4] = { "Surface", "Shallow Caves", "Deep Caves", "The Depths" };
const char *const DONE_NAME[DONE_COUNT] = {
    "Into the Shallow Caves", "Into the Deep Caves", "Into the Depths", "First coal", "First iron", "First gold", "First diamond",
    "Lived through a night", "Baked your own bread", "Put on armor", "Slept in a bed",
    "Beat a zombie", "Beat a skeleton", "Beat a creeper", "Beat a spider", "BEAT THE GUARDIAN" };
const int DONE_POINTS[DONE_COUNT] = { 100, 250, 500, 25, 75, 200, 500, 100, 75, 150, 75, 50, 75, 100, 50, 5000 };

static void done(int what)
{
    if (G.done & (1u << what)) return;
    G.done |= 1u << what;
    say("*** %s!  +%d points ***", DONE_NAME[what], DONE_POINTS[what]);
    snd(SFX_DONE, G.p.x, G.p.y);
}
int score(void)
{
    int i, n = G.kills * 10 + G.p.played / DAY_TICKS * 50;
    for (i = 0; i < DONE_COUNT; i++) if (G.done & (1u << i)) n += DONE_POINTS[i];
    return n;
}
int level_of(int y) { return y < 66 ? 0 : y < 92 ? 1 : y < 118 ? 2 : 3; }

/* ------------------------------------------------------------------ */
/*  Things carried                                                     */
/* ------------------------------------------------------------------ */
int inv_count(int id) { int i, n = 0; for (i = 0; i < SLOTS; i++) if (G.p.s[i].id == id) n += G.p.s[i].n; return n; }
int inv_add(int id, int n)
{
    int pass, i, most = item_stack(id);
    for (pass = 0; pass < 2; pass++) for (i = 0; i < SLOTS && n > 0; i++) {
        Slot *s = &G.p.s[i];
        int k;
        if (pass == 0 ? (s->id != id || s->n >= most) : s->id != 0) continue;
        k = most - s->n < n ? most - s->n : n;
        s->id = (unsigned char)id; s->n = (unsigned char)(s->n + k); n -= k;
    }
    return n;
}
int inv_take(int id, int n)
{
    int i;
    if (inv_count(id) < n) return 0;
    for (i = SLOTS - 1; i >= 0 && n > 0; i--) if (G.p.s[i].id == id) {
        int k = G.p.s[i].n < n ? G.p.s[i].n : n;
        G.p.s[i].n = (unsigned char)(G.p.s[i].n - k); n -= k;
        if (!G.p.s[i].n) G.p.s[i].id = 0;
    }
    return 1;
}
static void use_up(void)                 /* one of what's in the hand */
{
    Slot *s = &G.p.s[G.p.sel];
    if (G.p.creative) return;
    if (s->n > 0 && --s->n == 0) s->id = 0;
}
static void gain(int id, int n)
{
    int left = inv_add(id, n);
    if (left < n) { say("+%d %s", n - left, item_name(id)); snd(SFX_GOT, G.p.x, G.p.y); }
    if (left) say("Your pack is full: %s left behind.", item_name(id));
    if (id == I_COAL) done(DONE_COAL);
    if (id == I_IRON) done(DONE_IRON);
    if (id == I_GOLD) done(DONE_GOLD);
    if (id == I_DIAMOND) done(DONE_DIAMOND);
    if (id == I_BREAD) done(DONE_FARM);
}
int station_near(int station)
{
    int x, y, want = station == ST_TABLE ? B_TABLE : B_FURNACE, px = (int)floorf(G.p.x), py = (int)floorf(G.p.y - 0.1f);
    if (station == ST_NONE || G.p.creative) return 1;
    for (y = py - 4; y <= py + 3; y++) for (x = px - 5; x <= px + 5; x++) if (blk(x, y) == want) return 1;
    return 0;
}
int can_craft(int r)
{
    int i;
    if (!station_near(RECIPE[r].station)) return 0;
    if (G.p.creative) return 1;
    for (i = 0; i < 3 && RECIPE[r].in[i].id; i++) if (inv_count(RECIPE[r].in[i].id) < RECIPE[r].in[i].n) return 0;
    return 1;
}
int craft(int r)
{
    Slot before[SLOTS];
    int i;
    if (!can_craft(r)) return 0;
    memcpy(before, G.p.s, sizeof before);
    if (!G.p.creative) for (i = 0; i < 3 && RECIPE[r].in[i].id; i++) inv_take(RECIPE[r].in[i].id, RECIPE[r].in[i].n);
    if (inv_add(RECIPE[r].out, RECIPE[r].n)) { memcpy(G.p.s, before, sizeof before); say("No room in your pack for that."); return 0; }
    memcpy(before, G.p.s, sizeof before);
    inv_take(RECIPE[r].out, RECIPE[r].n); gain(RECIPE[r].out, RECIPE[r].n);      /* for the message and the firsts */
    memcpy(G.p.s, before, sizeof before);
    snd(SFX_CRAFT, G.p.x, G.p.y);
    say("Made %d %s.", RECIPE[r].n, item_name(RECIPE[r].out));
    return 1;
}

/* ------------------------------------------------------------------ */
/*  Bodies                                                             */
/* ------------------------------------------------------------------ */
static int hits(float x, float y, float w, float h)      /* does a body there touch anything solid? */
{
    int bx, by, x0 = (int)floorf(x - w / 2), x1 = (int)floorf(x + w / 2 - 0.001f), y0 = (int)floorf(y - h), y1 = (int)floorf(y - 0.001f);
    for (by = y0; by <= y1; by++) for (bx = x0; bx <= x1; bx++) if (blk_solid(bx, by)) return 1;
    return 0;
}
static int touches(float x, float y, float w, float h, int flag, int id)
{
    int bx, by, x0 = (int)floorf(x - w / 2), x1 = (int)floorf(x + w / 2 - 0.001f), y0 = (int)floorf(y - h), y1 = (int)floorf(y - 0.001f);
    for (by = y0; by <= y1; by++) for (bx = x0; bx <= x1; bx++) if (id ? blk(bx, by) == id : (BLOCK[blk(bx, by)].flags & flag) != 0) return 1;
    return 0;
}
/* Moves a body, a small step at a time so that nothing is passed through.
 * step: may climb onto a block one high.  Returns 1 when a wall stopped it. */
static int move(float *x, float *y, float *vx, float *vy, float w, float h, int *ground, int step)
{
    float dx = *vx * DT, dy = *vy * DT;
    int n = (int)(fmaxf(fabsf(dx), fabsf(dy)) / 0.2f) + 1, i, wall = 0;
    dx /= (float)n; dy /= (float)n;
    for (i = 0; i < n; i++) {
        if (dx != 0) {
            if (!hits(*x + dx, *y, w, h)) *x += dx;
            else if (step && *ground && !hits(*x + dx, floorf(*y - 0.01f), w, h) && !hits(*x, floorf(*y - 0.01f), w, h)) { *x += dx; *y = floorf(*y - 0.01f); }
            else { dx = 0; *vx = 0; wall = 1; }
        }
        if (dy != 0) {
            if (!hits(*x, *y + dy, w, h)) *y += dy;
            else { if (dy > 0) *y = ceilf(*y - 0.001f); dy = 0; *vy = 0; }
        }
    }
    *ground = hits(*x, *y + 0.05f, w, h);
    return wall;
}

/* ------------------------------------------------------------------ */
/*  Hurting and being hurt                                             */
/* ------------------------------------------------------------------ */
static void die(const char *how)
{
    Player *p = &G.p;
    int i;
    say("%s", how);
    snd(SFX_DIE, p->x, p->y);
    G.deaths++;
    G.over = 60;
    p->hp = 0;
    for (i = 0; i < MAX_MOB; i++) if (SH.mob[i].kind >= 0 && MOB[SH.mob[i].kind].hostile && SH.mob[i].kind != M_GUARDIAN && nearest_is_me(SH.mob[i].x, SH.mob[i].y)) SH.mob[i].kind = -1;
}
static void hurt(int n, int armored, const char *how)
{
    Player *p = &G.p;
    if (p->creative || G.over || n <= 0) return;
    if (armored) { n = (n * (100 - item_armor(p->armor)) + 50) / 100; if (n < 1) n = 1; }
    p->hp -= n; p->hurt = 8;
    snd(SFX_HURT, p->x, p->y);
    if (p->hp <= 0) die(how);
}
static int in_hall(int others)           /* is anybody in the Guardian's hall? */
{
    int i;
    if (!others && abs((int)G.p.x - W.lair_x) < 15 && abs((int)G.p.y - 1 - W.lair_y) < 8) return 1;
    for (i = 0; G.together && i < MAX_HERE; i++) if (i != G.me && SH.seat[i].on && SH.seat[i].p.hp > 0 && abs((int)SH.seat[i].p.x - W.lair_x) < 25 && abs((int)SH.seat[i].p.y - W.lair_y) < 12) return 1;
    return 0;
}
static void respawn(void)
{
    Player *p = &G.p;
    int x = (int)p->spawn_x, y = (int)p->spawn_y;
    while (y > 2 && hits((float)x + 0.5f, (float)y, 0.6f, 1.8f)) y--;
    p->x = (float)x + 0.5f; p->y = (float)y; p->vx = p->vy = p->fell = 0;
    p->hp = MAX_HP; p->food = MAX_FOOD; p->air = 300; p->hurt = 0;
    if (SH.guardian == 1 && !in_hall(1)) { int i; for (i = 0; i < MAX_MOB; i++) if (SH.mob[i].kind == M_GUARDIAN) SH.mob[i].kind = -1; SH.guardian = 0; }
    say("You wake where you last slept. You kept everything you carried.");
}
static void reward(int kind)             /* for beating one */
{
    const MobKind *k = &MOB[kind];
    static const int FIRST[M_KINDS] = { -1, -1, DONE_KILL_ZOMBIE, DONE_KILL_SKELETON, DONE_KILL_CREEPER, DONE_KILL_SPIDER, DONE_WON };
    G.kills += k->hostile;
    if (k->drop) gain(k->drop, k->drop_n);
    if (kind == M_SHEEP) gain(I_MEAT, 1);
    if (kind == M_SKELETON) gain(I_ARROW, rnd(1, 4));
    if (kind == M_ZOMBIE && rnd(0, 9) == 0) gain(I_IRON, 1);
    if (kind == M_GUARDIAN) gain(I_DIAMOND, 10);
    if (FIRST[kind] >= 0) done(FIRST[kind]);
}
static void mob_down(Mob *m, int by)     /* by: the seat of who did it */
{
    int kind = m->kind, i;
    m->kind = -1;
    if (kind == M_GUARDIAN) {            /* everyone who stood there has beaten it */
        SH.guardian = 2; SH.beaten_at = SH.tick;
        for (i = 0; G.together && i < MAX_HERE; i++) if (i != by && i != G.me && SH.seat[i].on && fabsf(SH.seat[i].p.x - m->x) < 45 && fabsf(SH.seat[i].p.y - m->y) < 20) SH.seat[i].award[kind]++;
        if (G.together && by != G.me && fabsf(G.p.x - m->x) < 45) reward(kind);
    }
    if (G.together && by != G.me && by >= 0 && by < MAX_HERE) SH.seat[by].award[kind]++;
    else reward(kind);
}
static void hit_mob(Mob *m, int n, float from, int by)
{
    m->hp -= n; m->hurt = 6; if (m->kind != M_GUARDIAN) m->think = 0;
    snd(SFX_HIT, m->x, m->y);
    if (m->kind != M_GUARDIAN) { m->vx = m->x > from ? 7.0f : -7.0f; m->vy = -5; }
    if (!MOB[m->kind].hostile) { m->think = 60; m->face = m->x > from ? 1 : -1; }
    if (m->hp <= 0) mob_down(m, by);
}
static void blast(float x, float y, int power)      /* what it does to me */
{
    float d = hypotf(G.p.x - x, G.p.y - 0.9f - y);
    if (d < 5.5f) hurt((int)((float)power * (1 - d / 6)), 1, "You were blown up.");
}
static void boom(float x, float y, float r, int power)
{
    int bx, by;
    emit(SFX_BOOM, x, y, power);
    for (by = (int)(y - r); by <= (int)(y + r); by++) for (bx = (int)(x - r); bx <= (int)(x + r); bx++) {
        int id = blk(bx, by);
        if (hypotf((float)bx + 0.5f - x, (float)by + 0.5f - y) > r || BLOCK[id].hard < 0 || id == B_OBSIDIAN || id == B_CHEST || id == B_AIR) continue;
        blk_set(bx, by, B_AIR);
    }
    blast(x, y, power);
}
static void shoot(float x, float y, float vx, float vy, int by)
{
    int i;
    for (i = 0; i < MAX_ARROW; i++) if (!SH.arrow[i].on) {
        Arrow a = { 1, by, 0, x, y, vx, vy };
        SH.arrow[i] = a;
        snd(SFX_BOW, x, y);
        return;
    }
}
static void arrows(void)
{
    int i, k, n;
    for (i = 0; i < MAX_ARROW; i++) {
        Arrow *a = &SH.arrow[i];
        if (!a->on || !nearest_is_me(a->x, a->y)) continue;
        if (++a->t > 100) { a->on = 0; continue; }
        a->vy += 12 * DT;
        for (n = 0; n < 4 && a->on; n++) {
            a->x += a->vx * DT / 4; a->y += a->vy * DT / 4;
            if (blk_solid((int)floorf(a->x), (int)floorf(a->y))) { a->on = 0; break; }
            if (a->by) { for (k = 0; k < MAX_MOB; k++) {
                Mob *m = &SH.mob[k];
                if (m->kind >= 0 && fabsf(a->x - m->x) < MOB[m->kind].w / 2 + 0.2f && a->y < m->y && a->y > m->y - MOB[m->kind].h) { hit_mob(m, 7, a->x - a->vx, a->by - 1); a->on = 0; break; }
            } }
            else if (fabsf(a->x - G.p.x) < 0.5f && a->y < G.p.y && a->y > G.p.y - 1.8f) { hurt(3, 1, "You were shot."); a->on = 0; }
        }
    }
}

/* ------------------------------------------------------------------ */
/*  Creatures                                                          */
/* ------------------------------------------------------------------ */
static Mob *spawn(int kind, float x, float y)
{
    int i;
    for (i = 0; i < MAX_MOB; i++) if (SH.mob[i].kind < 0) {
        Mob *m = &SH.mob[i];
        memset(m, 0, sizeof *m);
        m->kind = kind; m->hp = MOB[kind].hp; m->x = x; m->y = y; m->face = rnd(0, 1) ? 1 : -1;
        return m;
    }
    return NULL;
}
static int sees(const Mob *m)            /* a clear line from its eyes to the player's */
{
    float x = m->x, y = m->y - MOB[m->kind].h + 0.3f, dx = G.p.x - x, dy = G.p.y - 1.5f - y;
    int i, n = (int)(hypotf(dx, dy) * 2) + 1;
    for (i = 1; i < n; i++) if (blk_opaque((int)floorf(x + dx * (float)i / (float)n), (int)floorf(y + dy * (float)i / (float)n))) return 0;
    return 1;
}
static void populate(void)
{
    int i, wild = 0, tame = 0, tries, day = sun_level(SH.tick);
    for (i = 0; i < MAX_MOB; i++) if (SH.mob[i].kind >= 0) {
        Mob *m = &SH.mob[i];
        float d = fabsf(m->x - G.p.x) + fabsf(m->y - G.p.y);
        if (m->kind == M_GUARDIAN || !nearest_is_me(m->x, m->y)) continue;
        if (d > 70 || (MOB[m->kind].hostile && d > 34 && rnd(0, 200) == 0)) { m->kind = -1; continue; }
        if (MOB[m->kind].hostile) wild++; else tame++;
    }
    if (G.tick % 20) return;
    for (tries = 0; tries < 6; tries++) {
        int x = (int)G.p.x + (rnd(0, 1) ? 1 : -1) * rnd(16, 32), y = (int)G.p.y + rnd(-14, 14), ground;
        for (ground = y; ground < y + 10 && !blk_solid(x, ground); ground++) ;
        if (!cell_is_mine(x, ground) || !inside(x, ground) || !blk_solid(x, ground) || hits((float)x + 0.5f, (float)ground, 1, 2) || blk(x, ground - 1) == B_WATER || blk(x, ground - 1) == B_LAVA) continue;
        if (light_at(x, ground - 1) <= 6 && wild < (G.p.creative ? 0 : 9 + level_of((int)G.p.y) * 2) && abs(x - (int)W.lair_x) > 24) {
            int r = rnd(0, 99);
            spawn(r < 38 ? M_ZOMBIE : r < 62 ? M_SKELETON : r < 82 ? M_SPIDER : M_CREEPER, (float)x + 0.5f, (float)ground);
            return;
        }
        if ((blk(x, ground) == B_GRASS || blk(x, ground) == B_SNOW) && day > 10 && tame < 6 && rnd(0, 3) == 0) { spawn(rnd(0, 1) ? M_COW : M_SHEEP, (float)x + 0.5f, (float)ground); return; }
    }
}
static void guardian(Mob *m, float dx, float dist)
{
    m->think++;
    m->face = dx > 0 ? 1 : -1;
    if (m->think % 90 < 55) m->vx = (float)m->face * MOB[M_GUARDIAN].speed * (m->hp < 120 ? 1.4f : 1);
    else if (m->think % 90 == 60 || (m->hp < 120 && m->think % 90 == 75)) {        /* a fan of bolts */
        int i;
        for (i = -1; i <= 1; i++) shoot(m->x + (float)m->face, m->y - 2, (float)m->face * 13, (G.p.y - 1 - m->y + 2) / (dist > 1 ? dist : 1) * 11 + (float)i * 3 - dist * 0.28f, 0);
    }
    if (m->ground && m->think % 130 == 0) { m->vy = -13; snd(SFX_ROAR, m->x, m->y); }
}
static void mobs(void)
{
    int i, day = sun_level(SH.tick);
    for (i = 0; i < MAX_MOB; i++) {
        Mob *m = &SH.mob[i];
        const MobKind *k;
        float dx, dy, dist;
        int was, wall, wet;
        if (m->kind < 0 || !nearest_is_me(m->x, m->y)) continue;
        k = &MOB[m->kind];
        if (rnd(0, 420) == 0 && fabsf(m->x - G.p.x) < 18) { static const short VOICE[M_KINDS] = { SFX_COW, SFX_SHEEP, SFX_ZOMBIE, SFX_SKELETON, 0, SFX_SPIDER, 0 }; if (VOICE[m->kind]) snd(VOICE[m->kind], m->x, m->y); }
        dx = G.p.x - m->x; dy = G.p.y - m->y; dist = hypotf(dx, dy);
        if (m->hurt > 0) m->hurt--;
        if (m->cool > 0) m->cool--;
        if (m->hurt > 2) ;                             /* knocked back */
        else if (m->kind == M_GUARDIAN) guardian(m, dx, dist);
        else if (!k->hostile || G.p.creative || G.over || dist > 18 || (!sees(m) && dist > 5)) {     /* wandering */
            if (--m->think <= 0) { m->think = rnd(30, 120); m->face = rnd(0, 1) ? 1 : -1; m->step = rnd(0, 2) == 0; }
            m->vx = m->step || (!k->hostile && m->hp < k->hp && m->think > 0) ? (float)m->face * k->speed * (m->hp < k->hp && !k->hostile ? 1.8f : 0.6f) : 0;
            m->fuse = m->fuse > 0 ? m->fuse - 1 : 0;
        } else {
            int dir = dx > 0 ? 1 : -1;
            m->face = dir;
            m->vx = (float)dir * k->speed;
            if (fabsf(dx) < 0.3f) m->vx = 0;
            if (m->kind == M_SKELETON) {
                if (dist < 5) m->vx = -m->vx; else if (dist < 11 && sees(m)) m->vx = 0;
                if (dist < 14 && !m->cool && sees(m)) {
                    float t = dist / 15;
                    m->cool = 45;
                    shoot(m->x + (float)dir * 0.5f, m->y - 1.4f, dx / t, dy / t - 6 * t, 0);
                }
            } else if (m->kind == M_CREEPER) {
                if (dist < 2.6f || (m->fuse && dist < 4)) {
                    m->vx = 0;
                    if (m->fuse++ == 0) snd(SFX_FUSE, m->x, m->y);
                    if (m->fuse > 30) { float x = m->x, y = m->y; m->kind = -1; boom(x, y - 0.8f, 3, 16); continue; }
                } else m->fuse = m->fuse > 0 ? m->fuse - 1 : 0;
            } else if (m->kind == M_SPIDER && m->ground && dist < 5 && dist > 2 && rnd(0, 20) == 0) { m->vy = -7; m->vx *= 2; }
        }
        if (k->dmg && !m->cool && m->kind != M_SKELETON && fabsf(dx) < k->w / 2 + 0.6f && G.p.y > m->y - k->h - 0.2f && G.p.y - 1.8f < m->y) {
            char how[60];
            m->cool = m->kind == M_GUARDIAN ? 32 : 20;
            snprintf(how, sizeof how, "The %s got you.", k->name);
            hurt(k->dmg, 1, how);
            if (!G.p.creative) { G.p.vx = dx > 0 ? 7.0f : -7.0f; G.p.vy = -4; }
        }
        wet = touches(m->x, m->y, k->w, k->h, 0, B_WATER);
        m->vy += (wet ? 8 : GRAVITY) * DT;
        if (wet) { m->vy = m->vy > -1 ? m->vy - 0.9f : m->vy; m->vx *= 0.6f; }
        if (m->vy > 22) m->vy = 22;
        was = m->ground;
        wall = move(&m->x, &m->y, &m->vx, &m->vy, k->w, k->h, &m->ground, m->kind != M_COW && m->kind != M_SHEEP);
        if (wall && m->kind == M_GUARDIAN) {            /* nothing but obsidian holds it */
            int bx = (int)floorf(m->x + (float)m->face * (k->w / 2 + 0.3f)), by;
            for (by = (int)floorf(m->y - k->h); by <= (int)floorf(m->y - 0.1f); by++) if (blk_solid(bx, by) && blk(bx, by) != B_OBSIDIAN && blk(bx, by) != B_BEDROCK && blk(bx, by) != B_CHEST) { blk_set(bx, by, B_AIR); snd(SFX_SMASH, m->x, m->y); }
        } else if (wall) {
            if (m->kind == M_SPIDER && dist < 18) m->vy = -4;                   /* up the wall */
            else if (was) { m->vy = -9; if (!rnd(0, 3)) m->face = -m->face; }
        }
        if (touches(m->x, m->y, k->w, k->h, 0, B_LAVA) && G.tick % 10 == 0 && m->kind != M_GUARDIAN && (m->hp -= 4) <= 0) { m->kind = -1; continue; }
        if ((m->kind == M_ZOMBIE || m->kind == M_SKELETON) && day > 12 && sky_at((int)m->x, (int)(m->y - 1.5f)) > 13 && G.tick % 20 == 0) {   /* the sun burns them */
            m->hurt = 4;
            if ((m->hp -= 3) <= 0) m->kind = -1;
        }
    }
}

/* ------------------------------------------------------------------ */
/*  The player                                                         */
/* ------------------------------------------------------------------ */
void cursor_block(int *x, int *y) { *x = (int)floorf(G.p.x) + G.p.cx; *y = (int)floorf(G.p.y - 1.5f) + G.p.cy; }

static void walk(const Input *in)
{
    Player *p = &G.p;
    int feet = blk((int)floorf(p->x), (int)floorf(p->y - 0.1f)), head = blk((int)floorf(p->x), (int)floorf(p->y - 1.6f)), was = p->ground;
    int wet = touches(p->x, p->y, 0.6f, 1.4f, 0, B_WATER), hot = touches(p->x, p->y, 0.6f, 1.8f, 0, B_LAVA);
    int climb = (BLOCK[feet].flags | BLOCK[blk((int)floorf(p->x), (int)floorf(p->y - 1))].flags) & BF_CLIMB;
    float want = (float)(in->right - in->left) * (wet || hot ? 2.8f : p->creative ? 7.0f : 4.6f);
    if (in->left != in->right) { int f = in->right ? 1 : -1; if (f != p->face) { p->face = f; p->cx = -p->cx; } }
    p->vx += (want - p->vx) * (p->ground || p->creative ? 0.7f : 0.3f);
    if (fabsf(p->vx) < 0.05f) p->vx = 0;
    if (p->creative) p->vy = (float)(in->down - in->up) * 7;
    else if (climb) { p->vy = (float)(in->down - in->up) * 3.4f; p->fell = 0; }
    else if (wet || hot) {
        p->vy += 7 * DT; if (p->vy > 2.6f) p->vy = 2.6f;
        if (in->up) p->vy = head == B_WATER || head == B_LAVA ? -3.4f : -5.5f;
        if (in->down) p->vy = 3.4f;
        if (p->fell > 3) snd(SFX_SPLASH, p->x, p->y);
        p->fell = 0;
    } else {
        p->vy += GRAVITY * DT; if (p->vy > 26) p->vy = 26;
        if (in->up && p->ground) { p->vy = -9.2f; snd(SFX_JUMP, p->x, p->y); }
    }
    if (p->vy > 0 && !p->creative) p->fell += p->vy * DT; else if (p->vy < 0) p->fell = 0;
    move(&p->x, &p->y, &p->vx, &p->vy, 0.6f, 1.8f, &p->ground, !in->down);
    if (p->x < 0.5f) p->x = 0.5f;
    if (p->x > WW - 0.5f) p->x = WW - 0.5f;
    if (p->y < 2) p->y = 2;
    if (p->ground) { if (!was && p->fell > 4) hurt((int)(p->fell - 3), 0, "You fell too far."); p->fell = 0; }
    p->step = p->ground && fabsf(p->vx) > 0.5f ? p->step + 1 : 0;
    if (hot && G.tick % 10 == 0) hurt(4, 1, "You swam in lava.");
    if (touches(p->x, p->y + 0.1f, 0.9f, 1.9f, 0, B_CACTUS) && G.tick % 10 == 0) hurt(1, 1, "You hugged a cactus.");
    if (head == B_WATER && !p->creative) { if (--p->air < 0 && G.tick % 20 == 0) hurt(2, 0, "You drowned."); } else p->air = p->air < 290 ? p->air + 10 : 300;
}

static void body(void)                   /* hunger and healing */
{
    Player *p = &G.p;
    if (p->creative) { p->hp = MAX_HP; p->food = MAX_FOOD; return; }
    if (G.tick % 700 == 0 && p->food > 0) p->food--;
    if ((p->step || p->mined > 0) && G.tick % 1000 == 0 && p->food > 0) p->food--;
    if (p->food >= 12 && p->hp < MAX_HP && G.tick % 60 == 0) p->hp++;
    if (p->food == 0 && G.tick % 80 == 0 && p->hp > 1) hurt(1, 0, "You starved.");
    if (p->food == 0 && G.tick % 200 == 0) say("You're starving. Find something to eat!");
}

static void dig(void)
{
    Player *p = &G.p;
    int x, y, i, id, gives, held = p->s[p->sel].id;
    float cx, cy;
    cursor_block(&x, &y);
    cx = (float)x + 0.5f; cy = (float)y + 0.5f;
    if (p->cooldown == 0 && held != I_BOW) for (i = 0; i < MAX_MOB; i++) {        /* whatever is at the cursor, or right in front */
        Mob *m = &SH.mob[i];
        const MobKind *k;
        if (m->kind < 0) continue;
        k = &MOB[m->kind];
        if ((fabsf(cx - m->x) < k->w / 2 + 0.6f && cy > m->y - k->h - 0.4f && cy < m->y + 0.4f)
            || (fabsf(m->x - p->x) < k->w / 2 + 1.9f && (m->x - p->x) * (float)p->face > -0.3f && fabsf(m->y - k->h / 2 - p->y + 0.9f) < 1.6f)) {
            p->cooldown = 8; p->mined = 0;
            hit_mob(m, item_damage(held), p->x, G.me);
            return;
        }
    }
    if (p->cooldown) return;
    if (held == I_BOW) {
        float d = hypotf(cx - p->x, cy - p->y + 1.4f);
        if (d < 0.3f) return;
        if (!p->creative && !inv_take(I_ARROW, 1)) { say("You're out of arrows."); p->cooldown = 20; return; }
        shoot(p->x, p->y - 1.4f, (cx - p->x) / d * 20, (cy - p->y + 1.4f) / d * 20 - 1, G.me + 1);
        p->cooldown = 14;
        return;
    }
    id = blk(x, y);
    if (!inside(x, y) || id == B_AIR || id == B_WATER || id == B_LAVA) { p->mined = 0; return; }
    if (hypotf(cx - p->x, cy - p->y + 1.0f) > REACH + 1) return;
    if (x != p->mx || y != p->my) { p->mx = x; p->my = y; p->mined = 0; }
    p->need = p->creative ? 0.12f : mine_seconds(held, id, &gives);
    if (p->need < 0) { say("%s can't be broken.", BLOCK[id].name); p->mined = 0; return; }
    p->mined += DT;
    if ((int)(p->mined / 0.25f) != (int)((p->mined - DT) / 0.25f)) snd(SFX_DIG_SOFT + item_material(id), cx, cy);
    if (p->mined < p->need) return;
    p->mined = 0;
    if (id == B_CHEST) {
        Chest *c = chest_at(x, y, 0);
        for (i = 0; c && i < CHEST_SLOTS; i++) if (c->s[i].id) { say("Empty the chest first."); return; }
        if (c) c->x = -1;
    }
    {
        int age = W.aux[y][x], drop = BLOCK[id].drop, n = 1;
        blk_set(x, y, B_AIR);
        if (id == B_LOG && age) for (i = y - 1; blk(x, i) == B_LOG && W.aux[i][x]; i--, n++) blk_set(x, i, B_AIR);      /* the trunk above comes down with it */
        snd(SFX_BREAK_SOFT + item_material(id), cx, cy);
        emit(EV_BROKE, cx, cy, id);
        if (id == B_DOOR || id == B_DOOR_OPEN) { if (blk(x, y - 1) == id) blk_set(x, y - 1, B_AIR); else if (blk(x, y + 1) == id) blk_set(x, y + 1, B_AIR); }
        if (p->creative) return;
        if (!gives) { say("It crumbled: %s takes a better pickaxe.", BLOCK[id].name); return; }
        if (id == B_LEAVES) { int r = rnd(0, 99); drop = r < 8 ? I_APPLE : r < 20 ? B_SAPLING : 0; }
        if (id == B_TALL_GRASS) drop = rnd(0, 2) == 0 ? I_SEEDS : 0;
        if (id == B_WHEAT && age >= 7) { gain(I_SEEDS, rnd(1, 2)); drop = I_WHEAT; n = rnd(1, 2); }
        if (id == B_DIAMOND_ORE || id == B_COAL_ORE) n = rnd(0, 4) == 0 ? 2 : 1;
        if (id == B_GRAVEL && rnd(0, 7) == 0) { drop = I_ARROW; n = 2; }
        if (drop) gain(drop, n);
    }
}

static void place(void)
{
    Player *p = &G.p;
    int x, y, held = p->s[p->sel].id, there, i;
    cursor_block(&x, &y);
    there = blk(x, y);
    if (!inside(x, y)) return;
    if (held == I_BUCKET) {
        if ((there == B_WATER || there == B_LAVA) && W.aux[y][x] == 0) { blk_set(x, y, B_AIR); if (!p->creative) p->s[p->sel].id = there == B_WATER ? I_WATER_BUCKET : I_LAVA_BUCKET; snd(SFX_SPLASH, p->x, p->y); }
        else say("Fill it at a spring or a lake.");
        return;
    }
    if (held == I_WATER_BUCKET || held == I_LAVA_BUCKET) {
        if (there != B_AIR && !(BLOCK[there].flags & (BF_PLANT | BF_FLUID))) return;
        blk_set(x, y, held == I_WATER_BUCKET ? B_WATER : B_LAVA);
        if (!p->creative) p->s[p->sel].id = I_BUCKET;
        snd(SFX_SPLASH, p->x, p->y);
        return;
    }
    if (held == I_HOE) { if ((there == B_DIRT || there == B_GRASS) && blk(x, y - 1) == B_AIR) { blk_set(x, y, B_FARMLAND); snd(SFX_PLACE, p->x, p->y); } else say("Hoe grass or dirt with nothing on it."); return; }
    if (held == I_SEEDS) {
        if (there == B_FARMLAND && blk(x, y - 1) == B_AIR) y--;
        if (blk(x, y) == B_AIR && blk(x, y + 1) == B_FARMLAND) { blk_set(x, y, B_WHEAT); use_up(); snd(SFX_PLACE, p->x, p->y); } else say("Seeds go on farmland: use a hoe first.");
        return;
    }
    if (!item_is_block(held)) { say(held ? "You can't place that." : "Your hand is empty."); return; }
    if (there != B_AIR && !(BLOCK[there].flags & (BF_PLANT | BF_FLUID))) return;
    if ((held == B_SAPLING || held == B_FLOWER || held == B_TALL_GRASS) && blk(x, y + 1) != B_GRASS && blk(x, y + 1) != B_DIRT && blk(x, y + 1) != B_SNOW) { say("That grows on grass or dirt."); return; }
    if (held == B_BED && !blk_solid(x, y + 1)) { say("A bed needs a floor."); return; }
    if (held == B_DOOR && (blk(x, y - 1) != B_AIR || !blk_solid(x, y + 1))) { say("A door needs a floor, and two blocks of height."); return; }
    if (held == B_MUSHROOM && !blk_solid(x, y + 1)) return;
    for (i = -1; i <= 1; i += 2) if (blk(x + i, y) != B_AIR || blk(x, y + i) != B_AIR) break;
    if (i > 1 && !world_is_cave(x, y) && !p->creative) { say("It needs something to hold on to."); return; }
    if (BLOCK[held].flags & BF_SOLID) {              /* not where somebody stands */
        float fx = (float)x, fy = (float)y;
        if (p->x + 0.3f > fx && p->x - 0.3f < fx + 1 && p->y > fy + 0.02f && p->y - 1.8f < fy + 1) {
            if (held == B_DOOR || fy + 1 < p->y - 0.1f || hits(p->x, fy, 0.6f, 1.8f)) return;
            p->y = fy;                               /* under your own feet: up you go */
        }
        for (i = 0; G.together && i < MAX_HERE; i++) if (i != G.me && SH.seat[i].on) { const Player *o = &SH.seat[i].p; if (o->x + 0.3f > fx && o->x - 0.3f < fx + 1 && o->y > fy + 0.02f && o->y - 1.8f < fy + 1) return; }
        for (i = 0; i < MAX_MOB; i++) if (SH.mob[i].kind >= 0) { const Mob *m = &SH.mob[i]; const MobKind *k = &MOB[m->kind]; if (m->x + k->w / 2 > fx && m->x - k->w / 2 < fx + 1 && m->y > fy + 0.02f && m->y - k->h < fy + 1) return; }
    }
    blk_set(x, y, held);
    if (held == B_DOOR) blk_set(x, y - 1, B_DOOR);
    if (held == B_CHEST && !chest_at(x, y, 1)) { blk_set(x, y, B_AIR); say("This world has all the chests it can hold."); return; }
    use_up();
    snd(SFX_PLACE, (float)x, (float)y);
}

static int use(void)
{
    Player *p = &G.p;
    int x, y, id, held = p->s[p->sel].id, tries;
    cursor_block(&x, &y);
    for (tries = 0; tries < 4; tries++) {            /* the cursor's block, or the one in front of you */
        id = blk(x, y);
        if (BLOCK[id].flags & BF_USE) break;
        x = (int)floorf(p->x) + (tries == 2 ? 0 : p->face); y = (int)floorf(p->y - 0.1f) - (tries == 1);
    }
    if (tries < 4) switch (id) {
    case B_TABLE: case B_FURNACE: return USE_CRAFT;
    case B_CHEST: p->mx = x; p->my = y; p->mined = 0; return USE_CHEST;
    case B_DOOR: case B_DOOR_OPEN: {
        int to = id == B_DOOR ? B_DOOR_OPEN : B_DOOR, y0 = blk(x, y - 1) == id ? y - 1 : y;
        if (to == B_DOOR && fabsf(p->x - (float)x - 0.5f) < 0.8f && fabsf(p->y - (float)y0 - 2) < 2) return USE_NOTHING;
        blk_set(x, y0, to); if (blk(x, y0 + 1) == id) blk_set(x, y0 + 1, to);
        snd(SFX_DOOR, p->x, p->y);
        return USE_NOTHING;
    }
    case B_BED: {
        float t = day_part(SH.tick);
        int i;
        p->spawn_x = (float)x; p->spawn_y = (float)y;
        if (t < 0.52f) { say("You'll wake here from now on. You can sleep when it's dark."); return USE_NOTHING; }
        for (i = 0; i < MAX_MOB; i++) if (SH.mob[i].kind >= 0 && MOB[SH.mob[i].kind].hostile && hypotf(SH.mob[i].x - p->x, SH.mob[i].y - p->y) < 8) { say("You can't sleep with monsters about."); return USE_NOTHING; }
        if (G.together) {                /* the night passes once everybody sleeps */
            int up = 0;
            p->slept = SH.tick / DAY_TICKS + 1; p->hp = MAX_HP; done(DONE_BED);
            for (i = 0; i < MAX_HERE; i++) if (i != G.me && SH.seat[i].on && SH.seat[i].p.slept != p->slept) up++;
            if (up) { say("You rest. Morning comes early when everyone sleeps: %d still up.", up); return USE_NOTHING; }
        }
        i = DAY_TICKS - SH.tick % DAY_TICKS + 1; SH.tick += i; p->played += i; G.day = SH.tick / DAY_TICKS;
        p->hp = MAX_HP; p->food = p->food > 4 ? p->food - 3 : p->food;
        say("Good morning! Day %d.", SH.tick / DAY_TICKS + 1);
        done(DONE_BED);
        return USE_NOTHING;
    }
    }
    if (item_food(held)) {
        if (p->food >= MAX_FOOD) { say("You're not hungry."); return USE_NOTHING; }
        p->food += item_food(held); if (p->food > MAX_FOOD) p->food = MAX_FOOD;
        say("You eat the %s.", item_name(held));
        use_up(); snd(SFX_EAT, p->x, p->y);
    } else if (item_armor(held)) {
        int old = p->armor;
        p->armor = held; p->s[p->sel].id = (unsigned char)old; p->s[p->sel].n = old ? 1 : 0;
        say("You put on the %s.", item_name(p->armor));
        done(DONE_ARMOR);
    } else say("Nothing here to use, and that's not something to eat.");
    return USE_NOTHING;
}

/* ------------------------------------------------------------------ */
void game_start(int creative)
{
    int i, x = WW / 2;
    memset(&G.p, 0, sizeof G.p);
    G.kills = G.deaths = G.over = 0; G.done = 0;
    G.tick = SH.tick; G.day = SH.tick / DAY_TICKS;
    G.p.creative = creative; G.p.face = 1; G.p.cx = 1; G.p.cy = 1; G.p.air = 300;
    G.p.hp = MAX_HP; G.p.food = MAX_FOOD;
    G.p.x = (float)x + 0.5f; G.p.y = (float)W.top[x];
    while (G.p.y > 2 && hits(G.p.x, G.p.y, 0.6f, 1.8f)) G.p.y--;      /* somebody built there */
    G.p.spawn_x = (float)x; G.p.spawn_y = G.p.y;
    if (creative) {
        static const unsigned char KIT[HOTBAR] = { B_PLANKS, B_BRICK, B_COBBLE, B_GLASS, B_TORCH, B_LADDER, B_DOOR, B_LOG, B_CRYSTAL };
        for (i = 0; i < HOTBAR; i++) { G.p.s[i].id = KIT[i]; G.p.s[i].n = 64; }
    }
    say(creative ? "Fly with W and S, build with P. Nothing runs out." : "Welcome! Dig into a tree with F to get your first wood.");
}
void game_new(unsigned seed, int creative)
{
    int i;
    memset(&G, 0, sizeof G);
    SH.tick = DAY_TICKS / 11; SH.guardian = 0; SH.evn = SH.chatn = 0;
    memset(SH.arrow, 0, sizeof SH.arrow); memset(SH.seat, 0, sizeof SH.seat);
    world_make(seed);
    for (i = 0; i < MAX_MOB; i++) SH.mob[i].kind = -1;
    game_start(creative);
}

static void hear(void)                   /* what the others did since the last tick */
{
    int i;
    if (SH.evn - G.evn > MAX_EVENT || SH.evn < G.evn) G.evn = SH.evn - (SH.evn > MAX_EVENT ? MAX_EVENT : SH.evn);
    for (; G.evn < SH.evn; G.evn++) {
        const Event *e = &SH.ev[G.evn % MAX_EVENT];
        if (e->from == G.me) continue;
        if (e->kind == EV_BROKE) { if (sim_broke && e->a > 0 && e->a < B_COUNT) sim_broke(e->a, e->x, e->y); }
        else if (sim_sound && e->kind >= 0 && e->kind < SFX_COUNT) sim_sound(e->kind, e->x, e->y);
        if (e->kind == SFX_BOOM && e->a) blast(e->x, e->y, e->a);
    }
    if (SH.chatn - G.chatn > MAX_CHAT || SH.chatn < G.chatn) G.chatn = SH.chatn;
    if (G.chatn < SH.chatn && g_msg_t < 50) { say("%.78s", SH.chat[G.chatn++ % MAX_CHAT]); g_msg_t = 160; if (sim_sound) sim_sound(SFX_CHAT, G.p.x, G.p.y); }
    for (i = 0; i < M_KINDS; i++) while (SH.seat[G.me].award[i] > 0) { SH.seat[G.me].award[i]--; reward(i); }
}
void chat_send(const char *text) { snprintf(SH.chat[SH.chatn++ % MAX_CHAT], sizeof SH.chat[0], "%s", text); }

int game_tick(const Input *in)
{
    Player *p = &G.p;
    int opened = USE_NOTHING, lv, px, py, i;
    share_lock();
    px = (int)floorf(p->x); py = (int)floorf(p->y - 1);
    G.tick++; p->played++;
    if (!G.together || share_beat()) SH.tick++;      /* one of us keeps the clock */
    if (g_msg_t > 0) g_msg_t--;
    if (p->hurt > 0) p->hurt--;
    if (p->cooldown > 0) p->cooldown--;
    if (G.together) hear();
    world_mine = G.together ? cell_is_mine : NULL;
    world_lamp = p->s[p->sel].id && item_is_block(p->s[p->sel].id) && BLOCK[p->s[p->sel].id].glow > 5 ? 12 : 5;      /* a torch in the hand lights the way */
    if (G.tick % 2 == 0) light_update(px, py, sun_level(SH.tick));
    world_tick(px, py, G.tick);
    if (G.over) { if (--G.over == 0) respawn(); }
    else {
        walk(in);
        body();
        if (in->dig) dig(); else p->mined = 0;
        if (in->place) place();
        if (in->use) opened = use();
        lv = level_of((int)p->y);
        if (lv > 0) done(DONE_LEVEL2 + lv - 1);
        if (SH.tick / DAY_TICKS != G.day) { if (SH.tick / DAY_TICKS > G.day && p->played > DAY_TICKS / 2 && !p->creative) done(DONE_NIGHT); G.day = SH.tick / DAY_TICKS; }
        if (G.together && SH.guardian == 2 && SH.tick - SH.beaten_at > DAY_TICKS && !in_hall(0) && !in_hall(1)) SH.guardian = 0;     /* it rises again, for those who haven't met it */
        if (SH.guardian == 0 && !p->creative && abs(px - W.lair_x) < 15 && abs(py - W.lair_y) < 8) {
            if (spawn(M_GUARDIAN, (float)W.lair_x + 0.5f, (float)W.lair_y + 0.99f)) { SH.guardian = 1; say("THE GUARDIAN WAKES!"); snd(SFX_ROAR, p->x, p->y); }
        }
    }
    populate(); mobs(); arrows();
    memcpy(SEEN.mob, SH.mob, sizeof SEEN.mob); memcpy(SEEN.arrow, SH.arrow, sizeof SEEN.arrow);
    SEEN.guardian = SH.guardian;
    for (i = 0; i < MAX_HERE; i++) {
        SEEN.who[i].on = G.together && i != G.me && SH.seat[i].on;
        if (SEEN.who[i].on) { SEEN.who[i].p = SH.seat[i].p; memcpy(SEEN.who[i].name, SH.seat[i].name, sizeof SEEN.who[i].name); SEEN.who[i].name[35] = 0; }
    }
    share_unlock();
    return opened;
}

/* ------------------------------------------------------------------ */
/*  Saves: the same bytes on every system, runs of equal blocks packed */
/* ------------------------------------------------------------------ */
#include "files.h"
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif
#define SAVE_MAGIC 0x33464341u           /* "ACF3" */
typedef struct { FILE *f; int writing, bad; } IO;
static void io4(IO *io, int *v)
{
    unsigned char b[4];
    unsigned u = (unsigned)*v;
    if (io->bad) return;
    if (io->writing) { b[0] = (unsigned char)u; b[1] = (unsigned char)(u >> 8); b[2] = (unsigned char)(u >> 16); b[3] = (unsigned char)(u >> 24); if (fwrite(b, 1, 4, io->f) != 4) io->bad = 1; }
    else if (fread(b, 1, 4, io->f) != 4) io->bad = 1;
    else *v = (int)(b[0] | (unsigned)b[1] << 8 | (unsigned)b[2] << 16 | (unsigned)b[3] << 24);
}
static void iof(IO *io, float *v) { int k = (int)(*v * 1000); io4(io, &k); *v = (float)k / 1000; }
static void iob(IO *io, unsigned char *v) { int k = *v; if (io->bad) return; if (io->writing) { if (putc(k, io->f) == EOF) io->bad = 1; } else if ((k = getc(io->f)) == EOF) io->bad = 1; else *v = (unsigned char)k; }
static void io_run(IO *io, unsigned char *p, int n)
{
    int i = 0;
    while (i < n && !io->bad) {
        unsigned char len = 0, v = p[i];
        if (io->writing) while (i + len < n && len < 255 && p[i + len] == v) len++;
        iob(io, &len); iob(io, &v);
        if (io->bad || !len || i + len > n) { io->bad = 1; return; }
        if (!io->writing) memset(p + i, v, len);
        i += len;
    }
}
static void io_slots(IO *io, Slot *s, int n)
{
    int i;
    for (i = 0; i < n; i++) {
        iob(io, &s[i].id); iob(io, &s[i].n);
        if (!s[i].n || !((s[i].id > 0 && s[i].id < B_COUNT) || (s[i].id >= I_FIRST && s[i].id < I_END))) s[i].id = s[i].n = 0;
    }
}
#define SAVE_OLD   0x32464341u           /* "ACF2", from the first test version: 40 creatures, no time played */
static void io_all(IO *io, const char *who, int parts)
{
    int v = (int)SAVE_MAGIC, i, t = SH.tick, seed = (int)W.seed, done_ = (int)G.done, x, y, guard = SH.guardian, mobs = MAX_MOB;
    char name[36] = "";
    Player *p = &G.p;
    io4(io, &v); if (v != (int)SAVE_MAGIC && v != (int)SAVE_OLD) { io->bad = 1; return; }
    if (v == (int)SAVE_OLD) mobs = 40;
    snprintf(name, sizeof name, "%s", who);
    for (i = 0; i < 36; i++) iob(io, (unsigned char *)&name[i]);
    name[35] = 0;
    if (io->bad || strncmp(name, who, 35)) { io->bad = 1; return; }
    io4(io, &t); io4(io, &seed); io4(io, &done_); io4(io, &G.kills); io4(io, &G.deaths); io4(io, &guard);
    if (!io->writing) {
        if (parts & PART_WORLD) { SH.tick = t; W.seed = (unsigned)seed; SH.guardian = guard; }
        else if (W.seed != (unsigned)seed) { io->bad = 1; return; }          /* the world was made anew since */
        G.done = (unsigned)done_;
    }
    if (parts & PART_PLAYER) {
        iof(io, &p->x); iof(io, &p->y); iof(io, &p->spawn_x); iof(io, &p->spawn_y);
        io4(io, &p->hp); io4(io, &p->food); io4(io, &p->armor); io4(io, &p->creative); io4(io, &p->sel); io4(io, &p->face);
        io_slots(io, p->s, SLOTS);
        if (mobs == MAX_MOB) io4(io, &p->played); else p->played = t;
    }
    if (parts & PART_WORLD) {
        io_run(io, W.b[0], WW * WH); io_run(io, W.aux[0], WW * WH); io_run(io, W.top, WW); io_run(io, W.biome, WW);
        x = W.lair_x; y = W.lair_y; io4(io, &x); io4(io, &y); W.lair_x = (short)x; W.lair_y = (short)y;
        for (i = 0; i < MAX_CHEST && !io->bad; i++) { x = W.chest[i].x; y = W.chest[i].y; io4(io, &x); io4(io, &y); W.chest[i].x = (short)x; W.chest[i].y = (short)y; if (x >= 0) io_slots(io, W.chest[i].s, CHEST_SLOTS); }
        for (i = 0; i < mobs && !io->bad; i++) { Mob *m = &SH.mob[i]; io4(io, &m->kind); if (m->kind >= 0) { iof(io, &m->x); iof(io, &m->y); io4(io, &m->hp); if (m->kind >= M_KINDS) { m->kind = -1; io->bad = 1; } } }
    }
    v = (int)SAVE_MAGIC; io4(io, &v); if (v != (int)SAVE_MAGIC && v != (int)SAVE_OLD) io->bad = 1;
}
int save_game(const char *path, const char *who, int parts)
{
    char tmp[300];
    IO io = { 0, 1, 0 };
    snprintf(tmp, sizeof tmp, "%s.%d.tmp", path, (int)getpid());
    if (!(io.f = fopen(tmp, "wb"))) return 0;
    io_all(&io, who, parts);
    if (fclose(io.f) || io.bad) { remove(tmp); return 0; }
    return replace_file(tmp, path);
}
int load_game(const char *path, const char *who, int parts)
{
    IO io = { 0, 0, 0 };
    int x, y, i;
    Player *p = &G.p;
    if (!(io.f = fopen(path, "rb"))) return 0;
    if (parts & PART_WORLD) {
        SH.evn = SH.chatn = 0;
        memset(SH.arrow, 0, sizeof SH.arrow); memset(SH.mob, 0, sizeof SH.mob); memset(&W, 0, sizeof W);
        for (i = 0; i < MAX_MOB; i++) SH.mob[i].kind = -1;
    }
    if (parts & PART_PLAYER) { memset(&G.p, 0, sizeof G.p); G.over = 0; }
    io_all(&io, who, parts);
    fclose(io.f);
    if (io.bad) return 0;
    if (parts & PART_WORLD) {
        for (y = 0; y < WH; y++) for (x = 0; x < WW; x++) if (W.b[y][x] >= B_COUNT) W.b[y][x] = B_AIR;
        for (x = i = 0; i < MAX_MOB; i++) if (SH.mob[i].kind == M_GUARDIAN) x = 1;
        if (SH.guardian == 1 && !x) SH.guardian = 0;
        SH.beaten_at = SH.tick;
    }
    if (parts & PART_PLAYER) {
        if (!(p->x >= 0 && p->x <= WW) || !(p->y >= 0 && p->y <= WH) || p->sel < 0 || p->sel >= HOTBAR) return 0;
        if (!item_armor(p->armor)) p->armor = 0;
        if (p->hp < 1 || p->hp > MAX_HP) p->hp = MAX_HP;
        if (p->food < 0 || p->food > MAX_FOOD) p->food = MAX_FOOD;
        p->face = p->face < 0 ? -1 : 1; p->cx = p->face; p->cy = 1; p->air = 300;
        for (i = 0; i < 40 && p->y > 2 && hits(p->x, p->y, 0.6f, 1.8f); i++) p->y = floorf(p->y) - 1;       /* built over while away */
        G.tick = SH.tick; G.day = SH.tick / DAY_TICKS;
        say("Welcome back! Day %d.", SH.tick / DAY_TICKS + 1);
    }
    return 1;
}

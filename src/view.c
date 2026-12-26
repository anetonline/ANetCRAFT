/* ANetCRAFT -- drawing the world.  See view.h. */
#include "view.h"
#include "sim.h"
#include "caps.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static int s_cx, s_cy;                  /* the block at the top left */
static void keep(int *cam, int at, int lo, int hi, int max, int jump)      /* the player stays between lo and hi */
{
    int want = at - *cam < lo ? at - lo : at - *cam > hi ? at - hi : *cam;
    if (jump || want > *cam + 6 || want < *cam - 6) *cam = jump ? at - (lo + hi) / 2 : want;
    else *cam += want > *cam ? (want - *cam + 1) / 2 : -((*cam - want + 1) / 2);
    if (*cam < 0) *cam = 0;
    if (*cam > max) *cam = max;
}
static void camera(int jump)
{
    keep(&s_cx, (int)floorf(G.p.x), 15, 24, WW - VIEW_W, jump);
    keep(&s_cy, (int)floorf(G.p.y - 1), 8, 13, WH - VIEW_H, jump);
}
static int s_hd_shown, s_hd_over;
void view_center(void) { camera(1); s_hd_shown = 0; }
void view_icon(int x, int y, int id, unsigned char attr) { if (caps_hd_on()) view_hd_icon(x, y, id); else scr_putc(x, y, item_char(id), attr); }
void view_reset(void) { s_hd_shown = 0; }
void view_broke(int id, float x, float y) { if (caps_hd_on()) view_hd_break(id, x, y); }

/* ------------------------------------------------------------------ */
/*  Pixels                                                             */
/* ------------------------------------------------------------------ */
#define PW (VIEW_W * 2)
#define PH (VIEW_H * 2)
static Color s_px[PH][PW];
static void dot(int x, int y, Color c) { if (x >= 0 && x < PW && y >= 0 && y < PH) s_px[y][x] = c; }
/* The nearest of 256 colors, but keeping the hue: plain nearest turns every
 * dark brown and green gray. */
static Color shade(int r, int g, int b)
{
    static short memo[4096];             /* by 4 bits of each; 0: not worked out yet */
    static const unsigned char L[6] = { 0, 95, 135, 175, 215, 255 };
    int k, i, best = 16;
    long least = 1L << 30;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    if (term_24bit()) return TC(r, g, b);
    k = (r >> 4) << 8 | (g >> 4) << 4 | b >> 4;
    if (memo[k]) return (Color)memo[k];
    r = (r & 0xF0) + 8; g = (g & 0xF0) + 8; b = (b & 0xF0) + 8;
    for (i = 16; i < 256; i++) {
        int R = i < 232 ? L[(i - 16) / 36] : 8 + (i - 232) * 10, G_ = i < 232 ? L[(i - 16) / 6 % 6] : R, B = i < 232 ? L[(i - 16) % 6] : R;
        int y = (r * 3 + g * 6 + b) / 10 - (R * 3 + G_ * 6 + B) / 10, u = (r - g) - (R - G_), v = (g - b) - (G_ - B);
        long d = 2L * y * y + 2L * u * u + 2L * v * v;
        if (r - g > 14 && g - b > 14 && (R <= G_ || G_ <= B)) d += 40L * (r - b) * (r - b) / 4;      /* brown is neither gray, olive nor pink */
        if (d < least) { least = d; best = i; }
    }
    memo[k] = (short)best;
    return (Color)best;
}
static Color lit(int r, int g, int b, int light)
{
    static const short K[16] = { 24, 38, 54, 72, 90, 108, 126, 144, 162, 178, 194, 208, 222, 234, 246, 256 };     /* of 256 */
    int k = K[light < 0 ? 0 : light > 15 ? 15 : light];
    return shade(r * k >> 8, g * k >> 8, b * k >> 8);
}
static unsigned hash(int a, int b) { unsigned h = (unsigned)a * 374761393u + (unsigned)b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }
static Color sky(int row)
{
    float t = day_part(SH.tick), d = (float)(sun_level(SH.tick) - 4) / 11, h = (float)row / PH, dusk = t > 0.47f && t < 0.62f ? 1 - fabsf(t - 0.545f) / 0.075f : t < 0.06f ? 1 - t / 0.06f : t > 0.95f ? (t - 0.95f) / 0.05f : 0;
    int r = (int)(10 + d * (90 + h * 70) + dusk * 130 * h), g = (int)(14 + d * (150 + h * 50) + dusk * 40 * h), b = (int)(38 + d * (205 + h * 5) - dusk * 60 * h);
    return shade(r, g, b < 0 ? 0 : b);
}
static Color behind(int x, int y, int row, int light)
{
    if (!world_is_cave(x, y)) return ((hash(x, y) & 127) == 3 && sun_level(SH.tick) < 8 && !(row & 1)) ? shade(150, 150, 170) : sky(row / 6 * 6);
    light |= 1;                         /* half the steps: much less to send while it scrolls */
    return y < W.top[x] + 5 ? lit(66, 48, 34, light) : lit(46, 46, 54, light);
}

static void block_pixels(int bx, int by)
{
    int x = s_cx + bx, y = s_cy + by, id = blk(x, y), light = light_at(x, y), i, j;
    const Block *b = &BLOCK[id];
    unsigned h = hash(x, y);
    for (j = 0; j < 2; j++) for (i = 0; i < 2; i++) {
        const unsigned char *c = b->rgb[0];
        int none = 0;
        switch (id) {
        case B_AIR: none = 1; break;
        case B_GRASS: case B_SNOW: c = b->rgb[j]; break;
        case B_COAL_ORE: case B_IRON_ORE: case B_GOLD_ORE: case B_DIAMOND_ORE: c = b->rgb[(i + j + (int)h) & 1]; break;
        case B_TORCH: none = i; c = b->rgb[j]; break;
        case B_FLOWER: case B_SAPLING: case B_MUSHROOM: none = i ^ (int)(h & 1); c = b->rgb[j]; break;
        case B_TALL_GRASS: none = j == 0 && (i ^ (int)(h & 1)); c = b->rgb[i]; break;
        case B_WHEAT: none = j == 0 && W.aux[y][x] < 4; c = W.aux[y][x] >= 7 ? b->rgb[0] : b->rgb[1]; break;
        case B_LADDER: none = j == 1 && i; c = b->rgb[j]; break;
        case B_DOOR_OPEN: none = i; c = b->rgb[0]; break;
        case B_BED: none = j == 0; c = b->rgb[i]; break;
        case B_WATER: case B_LAVA: none = j == 0 && W.aux[y][x] > 4 && blk(x, y - 1) != id; c = b->rgb[(int)((h >> 3) + (unsigned)(SH.tick / 24)) & 1]; break;
        case B_FURNACE: c = b->rgb[j && SH.tick / 8 % 3 ? 1 : 0]; break;
        case B_CHEST: case B_TABLE: case B_PLANKS: case B_BRICK: case B_SANDSTONE: c = b->rgb[j]; break;
        case B_LOG: case B_CACTUS: case B_GLASS: c = b->rgb[i]; break;
        default: c = b->rgb[h & 1]; break;
        }
        s_px[by * 2 + j][bx * 2 + i] = none ? behind(x, y, by * 2 + j, light) : lit(c[0], c[1], c[2], b->glow > light ? b->glow : light);
    }
}

/* Bodies, a letter to a pixel, from the soles up to the head; '.' is clear. */
typedef struct { const char *key; unsigned char rgb[6][3]; int w, h; const char *px; } Body;
static const Body BODY[M_KINDS + 1] = {
    [M_COW]      = { "bwp", { { 92, 62, 42 }, { 232, 226, 216 }, { 224, 160, 150 } }, 4, 3, "..bbbwbpb.b." },
    [M_SHEEP]    = { "wfl", { { 236, 236, 230 }, { 190, 160, 140 }, { 150, 130, 116 } }, 4, 3, "wwwfwwwfl.l." },
    [M_ZOMBIE]   = { "gsp", { { 96, 158, 80 }, { 44, 132, 140 }, { 62, 58, 128 } }, 2, 4, "ggsgsspp" },
    [M_SKELETON] = { "wgd", { { 224, 224, 220 }, { 164, 164, 162 }, { 110, 110, 110 } }, 2, 4, "wwgwggdd" },
    [M_CREEPER]  = { "gdk", { { 88, 192, 76 }, { 56, 140, 52 }, { 26, 46, 24 } }, 2, 3, "gkgddd" },
    [M_SPIDER]   = { "kr", { { 58, 46, 44 }, { 220, 40, 40 } }, 4, 2, "kkkrk.k." },
    [M_GUARDIAN] = { "pgkw", { { 136, 70, 190 }, { 236, 178, 64 }, { 52, 28, 76 }, { 250, 230, 255 } }, 4, 6, ".gg.pwwpppppkppk.pp.kk.k" },
    [M_KINDS]    = { "hfsp", { { 88, 56, 34 }, { 232, 184, 146 }, { 30, 160, 170 }, { 58, 66, 150 } }, 2, 4, "hhffsspp" },
};
static void body_pixels(int which, float x, float y, int face, int hurt, int white)
{
    const Body *b = &BODY[which];
    int i, j, light = light_at((int)floorf(x), (int)floorf(y - 0.9f)), px = (int)floorf((x - (float)s_cx) * 2 - (float)b->w / 2 + 0.5f), py = (int)floorf((y - (float)s_cy) * 2 + 0.5f) - b->h;
    if (light < 6) light = 6;                         /* a shape in the dark */
    for (j = 0; j < b->h; j++) for (i = 0; i < b->w; i++) {
        char c = b->px[j * b->w + (face > 0 ? i : b->w - 1 - i)];
        const unsigned char *k;
        if (c == '.') continue;
        k = b->rgb[strchr(b->key, c) - b->key];
        dot(px + i, py + j, white ? TC(255, 255, 255) : hurt ? lit((k[0] + 510) / 3, k[1] / 2, k[2] / 2, light) : lit(k[0], k[1], k[2], light));
    }
}

static void pixels(void)
{
    int x, y, i;
    for (y = 0; y < VIEW_H; y++) for (x = 0; x < VIEW_W; x++) block_pixels(x, y);
    for (i = 0; i < MAX_MOB; i++) if (SEEN.mob[i].kind >= 0) { const Mob *m = &SEEN.mob[i]; body_pixels(m->kind, m->x, m->y, m->face, m->hurt > 0, m->fuse > 0 && m->fuse / 4 % 2); }
    for (i = 0; i < MAX_HERE; i++) if (SEEN.who[i].on && SEEN.who[i].p.hp > 0) { const Player *o = &SEEN.who[i].p; body_pixels(M_KINDS, o->x, o->y, o->face, o->hurt > 0, 0); }
    if (!G.over) {
        static const Color SUIT[3] = { TC(206, 212, 220), TC(246, 208, 70), TC(104, 232, 226) };
        body_pixels(M_KINDS, G.p.x, G.p.y, G.p.face, G.p.hurt > 0, 0);
        if (G.p.armor && !G.p.hurt) { int px = (int)floorf((G.p.x - (float)s_cx) * 2 - 0.5f), py = (int)floorf((G.p.y - (float)s_cy) * 2 + 0.5f); dot(px, py - 2, SUIT[G.p.armor - I_ARMOR_IRON]); dot(px + 1, py - 2, SUIT[G.p.armor - I_ARMOR_IRON]); }
    }
    for (i = 0; i < MAX_ARROW; i++) if (SEEN.arrow[i].on) dot((int)((SEEN.arrow[i].x - (float)s_cx) * 2), (int)((SEEN.arrow[i].y - (float)s_cy) * 2), SEEN.arrow[i].by ? TC(255, 255, 255) : TC(255, 190, 120));
    for (y = 0; y < VIEW_H; y++) for (x = 0; x < PW; x++) {
        Color a = s_px[y * 2][x], b = s_px[y * 2 + 1][x];
        if (a == b) scr_putc2(x + 1, y + 1, ' ', a, a); else scr_putc2(x + 1, y + 1, 0xDF, a, b);
    }
}

/* ------------------------------------------------------------------ */
/*  Characters, for 16 colors                                          */
/* ------------------------------------------------------------------ */
static void letters(int col, float x, float y, const char *head, const char *body, uint8_t a)
{
    int bx = ((int)floorf(x) - s_cx) * 2 + 1, by = (int)floorf(y - 0.05f) - s_cy + 1, i;
    (void)col;
    for (i = 0; i < 2; i++) {
        if (bx + i < 1 || bx + i > PW) continue;
        if (by >= 1 && by <= VIEW_H) scr_putc(bx + i, by, (unsigned char)body[i], a);
        if (head && by - 1 >= 1 && by - 1 <= VIEW_H) scr_putc(bx + i, by - 1, (unsigned char)head[i], a);
    }
}
static void characters(void)
{
    static const struct { const char *head, *body; unsigned char attr; } LOOK[M_KINDS] = {
        { NULL, "m\xE5", ATTR(BROWN, BLACK) }, { NULL, "\xE5\xB0", ATTR(WHITE, BLACK) }, { "zZ", "/\\", ATTR(LGREEN, BLACK) }, { "%%", "||", ATTR(WHITE, BLACK) },
        { "\xE8\xE8", "\xBA\xBA", ATTR(GREEN, BLACK) }, { NULL, "xX", ATTR(LRED, BLACK) }, { "\xEA\xEA", "\xDB\xDB", ATTR(LMAGENTA, BLACK) } };
    int x, y, i, night = sun_level(SH.tick) < 8;
    for (y = 0; y < VIEW_H; y++) for (x = 0; x < VIEW_W; x++) {
        int wx = s_cx + x, wy = s_cy + y, id = blk(wx, wy), light = light_at(wx, wy), glow = BLOCK[id].glow;
        uint8_t a = BLOCK[id].attr;
        const unsigned char *c = BLOCK[id].ch;
        if (id == B_AIR || (light < 2 && !glow)) {
            int star = !world_is_cave(wx, wy) && night && (hash(wx, wy) & 63) == 5;
            scr_putc(x * 2 + 1, y + 1, star ? '.' : ' ', ATTR(DGRAY, BLACK)); scr_putc(x * 2 + 2, y + 1, ' ', ATTR(GRAY, BLACK));
            continue;
        }
        if (light < 6 && !glow) a = (a & 15) == DGRAY || (a & 7) == BLACK ? ATTR(DGRAY, BLACK) : (a >> 4) ? ATTR(a & 7, BLACK) : (a & 8) ? (uint8_t)(a & 7) : ATTR(DGRAY, BLACK);
        if (id == B_WHEAT && W.aux[wy][wx] < 7) a = ATTR(GREEN, BLACK);
        scr_putc(x * 2 + 1, y + 1, c[0], a); scr_putc(x * 2 + 2, y + 1, c[1], a);
    }
    for (i = 0; i < MAX_MOB; i++) if (SEEN.mob[i].kind >= 0) {
        const Mob *m = &SEEN.mob[i];
        letters(0, m->x, m->y, LOOK[m->kind].head, LOOK[m->kind].body, m->hurt ? ATTR(WHITE, RED) : m->fuse / 4 % 2 ? ATTR(BLACK, GRAY) : LOOK[m->kind].attr);
    }
    for (i = 0; i < MAX_HERE; i++) if (SEEN.who[i].on && SEEN.who[i].p.hp > 0) { const Player *o = &SEEN.who[i].p; letters(0, o->x, o->y, o->face > 0 ? "(\xF8" : "\xF8)", "][", o->hurt ? ATTR(WHITE, RED) : ATTR(LMAGENTA, BLACK)); }
    if (!G.over) letters(0, G.p.x, G.p.y, G.p.face > 0 ? "(\xF8" : "\xF8)", "][", G.p.hurt ? ATTR(WHITE, RED) : ATTR(LCYAN, BLACK));
    for (i = 0; i < MAX_ARROW; i++) if (SEEN.arrow[i].on) {
        int ax = (int)((SEEN.arrow[i].x - (float)s_cx) * 2) + 1, ay = (int)(SEEN.arrow[i].y - (float)s_cy) + 1;
        if (ax >= 1 && ax <= PW && ay >= 1 && ay <= VIEW_H) scr_putc(ax, ay, '-', ATTR(WHITE, BLACK));
    }
}

/* ------------------------------------------------------------------ */
static void cursor(void)
{
    int x, y, i;
    static const unsigned char CRACK[3] = { 0xB0, 0xB1, 0xB2 };
    cursor_block(&x, &y);
    x -= s_cx; y -= s_cy;
    if (x < 0 || y < 0 || x >= VIEW_W || y >= VIEW_H || G.over) return;
    for (i = 0; i < 2; i++) {
        int c = i ? ']' : '[';
        Color bg = term_256() ? s_px[y * 2 + 1][x * 2 + i] : (Color)BLACK;
        if (G.p.mined > 0 && G.p.need > 0) { int k = (int)(G.p.mined / G.p.need * 3); c = CRACK[k > 2 ? 2 : k]; }
        scr_putc2(x * 2 + 1 + i, y + 1, (unsigned char)c, term_256() ? TC(255, 236, 120) : (Color)YELLOW, bg);
    }
}

/* a name over everybody else's head; the top left of the view in half blocks */
static void names(float left, float top)
{
    int i, k;
    for (i = 0; i < MAX_HERE; i++) if (SEEN.who[i].on && SEEN.who[i].p.hp > 0) {
        const Player *o = &SEEN.who[i].p;
        int n = (int)strlen(SEEN.who[i].name), x, y = (int)floorf(o->y - top - 2.8f) + 1;
        if (n > 16) n = 16;
        x = (int)floorf((o->x - left) * 2) + 1 - n / 2;
        if (y < 1 || y > VIEW_H) continue;
        for (k = 0; k < n; k++) if (x + k >= 1 && x + k <= PW) scr_putc(x + k, y, (unsigned char)SEEN.who[i].name[k], ATTR(LCYAN, BLACK));
    }
}

static void meter(int x, const char *name, int v, int max, uint8_t a)
{
    int i;
    scr_put(x, 23, name, ATTR(GRAY, BLACK));
    x += (int)strlen(name) + 1;
    for (i = 0; i < 10; i++) scr_putc(x + i, 23, v * 10 >= (i + 1) * max ? 0xFE : v * 20 > i * 2 * max ? 0xF9 : 0xFA, v * 10 > i * max ? a : ATTR(DGRAY, BLACK));
}
static void lines(void)
{
    const Player *p = &G.p;
    float t = day_part(SH.tick);
    int i, boss = -1;
    scr_fill(1, 22, 80, 3, ' ', ATTR(GRAY, BLACK));
    for (i = 0; i < MAX_MOB; i++) if (SEEN.mob[i].kind == M_GUARDIAN) boss = SEEN.mob[i].hp;
    if (boss >= 0) {
        scr_put(2, 22, "THE GUARDIAN", ATTR(LMAGENTA, BLACK));
        for (i = 0; i < 60; i++) scr_putc(16 + i, 22, 0xDC, i * MOB[M_GUARDIAN].hp < boss * 60 ? ATTR(LMAGENTA, BLACK) : ATTR(DGRAY, BLACK));
    } else if (g_msg_t > 0) scr_put(2, 22, g_msg, g_msg[0] == '*' ? ATTR(YELLOW, BLACK) : ATTR(WHITE, BLACK));
    else scr_printf(2, 22, ATTR(DGRAY, BLACK), "%-24s H help  I pack  C craft  G goals  %sQ menu", item_name(p->s[p->sel].id), G.together ? "T talk  " : "");
    if (caps_hd_on()) {
        if (p->creative) scr_put(2, 23, "Creative: W up, S down", ATTR(LCYAN, BLACK));
        else { scr_hole(2, 23, 10, 1); scr_hole(13, 23, 10, 1); if (p->air < 290) scr_hole(24, 23, 10, 1); }
        if (p->armor) scr_put(38, 23, item_name(p->armor), ATTR(item_color(p->armor), BLACK));
    } else if (p->creative) scr_put(2, 23, "Creative: W up, S down", ATTR(LCYAN, BLACK));
    else {
        meter(2, "Health", p->hp, MAX_HP, ATTR(LRED, BLACK));
        meter(21, "Food", p->food, MAX_FOOD, ATTR(YELLOW, BLACK));
        if (p->air < 290) meter(38, "Air", p->air < 0 ? 0 : p->air, 300, ATTR(LCYAN, BLACK));
        else if (p->armor) scr_put(38, 23, item_name(p->armor), ATTR(item_color(p->armor), BLACK));
    }
    scr_printf(54, 23, ATTR(GRAY, BLACK), "%-13s Day %d %s", LEVEL_NAME[level_of((int)p->y)], SH.tick / DAY_TICKS + 1, t < 0.06f ? "Dawn" : t < 0.5f ? "" : t < 0.6f ? "Dusk" : "Night");
    for (i = 0; i < HOTBAR; i++) {
        const Slot *s = &p->s[i];
        int x = 2 + i * 8, on = i == p->sel, bg = on ? BLUE : BLACK;
        scr_fill(x, 24, 7, 1, ' ', ATTR(GRAY, bg));
        scr_printf(x, 24, ATTR(on ? YELLOW : DGRAY, bg), "%d", i + 1);
        if (caps_hd_on()) scr_hole(x + 2, 24, 2, 1);
        if (!s->id) continue;
        if (!caps_hd_on()) scr_putc(x + 2, 24, item_char(s->id), ATTR(item_color(s->id), bg));
        if (item_stack(s->id) > 1 && !p->creative) scr_printf(x + 4 + caps_hd_on(), 24, ATTR(on ? WHITE : GRAY, bg), "%d", s->n);
    }
}

void view_draw(void)
{
    camera(0);
    if (caps_hd_on()) {
        if (!s_hd_shown) { scr_clear(ATTR(GRAY, BLACK)); scr_invalidate(); view_hd_begin(); s_hd_shown = 1; }
        lines();
        scr_hole(1, 1, PW, VIEW_H);
        view_hd_draw();
        { float l, t; view_hd_corner(&l, &t); names(l, t); }
        if (G.over) { scr_hole(33, 10, 16, 3); scr_fill(33, 10, 16, 3, ' ', ATTR(WHITE, RED)); scr_put(37, 11, "YOU DIED", ATTR(YELLOW, RED)); s_hd_over = 1; }
        else if (s_hd_over) { s_hd_over = 0; s_hd_shown = 0; }
        return;
    }
    if (term_256()) pixels(); else characters();
    names((float)s_cx, (float)s_cy);
    cursor();
    if (G.over) {
        scr_fill(25, 9, 32, 5, ' ', ATTR(WHITE, RED));
        scr_box(25, 9, 32, 5, ATTR(WHITE, RED), NULL);
        scr_put(36, 11, "YOU DIED", ATTR(YELLOW, RED));
    }
    lines();
}

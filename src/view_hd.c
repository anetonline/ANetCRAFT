/* ANetCRAFT -- the world as a picture: SyncTERM 2.0 pixel graphics.
 *
 * The art is one sheet in the terminal's image buffer 1, with a mask that
 * cuts the shapes out (caps.c sends it, tools/make_art.py draws it).  Image
 * buffer 0 holds the world alone, without anybody in it.  A frame, all in
 * one synchronized update:
 *   1. buffer 0 pasted back, moved by what the camera moved
 *   2. the blocks that came into view, and those that changed
 *   3. the screen copied to buffer 0, if 1 or 2 changed it
 *   4. everything that moves
 * Pastes are terminal macros (DECDMAC) holding the command up to its
 * numbers, so a creature costs about 20 bytes. */
#include "caps.h"
#include "view.h"
#include "sim.h"
#include "hd.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define APC "\x1b_SyncTERM:"
#define ST  "\x1b\\"

static int TW, TH, FW, FH;              /* a block, and the field, in pixels */
static int s_x, s_y, s_valid;           /* the camera in world pixels; buffer 0 holds that picture */
static unsigned s_key[WH][WW];          /* what is painted there now; 0 nothing */

/* A frame is put together here first: one just like the last isn't sent. */
static char s_frame[200000], s_last[200000];
static size_t s_len;
/* A macro holds the first part of a command, and the rest follows it as text.
 * SyncTERM joins the two; RGTerm runs the macro by itself and would print the
 * rest on the screen.  So only SyncTERM gets macros, and for the others the
 * first part is kept here and sent each time. */
static char s_body[64][256];
static void spell_out(char *b, size_t n)
{
    char rest[256];
    int m = 0, at = 0;
    if (caps_macros() || sscanf(b, "\x1b[%d*z%n", &m, &at) != 1 || !at || m < 0 || m > 63) return;
    snprintf(rest, sizeof rest, "%s", b + at);
    snprintf(b, n, "%s%s", s_body[m], rest);
}
static void out(const char *fmt, ...)
{
    char b[520];
    size_t n;
    va_list ap;
    va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
    spell_out(b, sizeof b); n = strlen(b);
    if (n < sizeof b && s_len + n < sizeof s_frame) { memcpy(s_frame + s_len, b, n + 1); s_len += n; }
}
static unsigned hash(int a, int b) { unsigned h = (unsigned)a * 374761393u + (unsigned)b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return h ^ (h >> 16); }

/* ------------------------------------------------------------------ */
/*  Pastes                                                             */
/* ------------------------------------------------------------------ */
static signed char s_macro[HD_COUNT];   /* the terminal macro that pastes it; 0 none yet */
static int s_macros;
static void define_macro(int n, const char *body)
{
    if (!caps_macros()) { if (n >= 0 && n < 64) snprintf(s_body[n], sizeof s_body[n], "%s", body); return; }
    {
    char b[320];
    int o = snprintf(b, sizeof b, "\x1bP%d;0;1!z", n);
    for (; *body && o < (int)sizeof b - 4; body++) o += snprintf(b + o, sizeof b - (size_t)o, "%02x", (unsigned char)*body);
    snprintf(b + o, sizeof b - (size_t)o, ST);
    out("%s", b);
    }
}
/* w x h from (sx, sy) in a picture of the sheet, to (x, y) */
static void piece(int id, int sx, int sy, int w, int h, int x, int y, int masked)
{
    const HdRect *r = &g_hds->rect[id];
    if (w <= 0 || h <= 0) return;
    if (w == TW && h == TH) {            /* whole blocks: the size is in the macro */
        if (masked) out("\x1b[3*zSX=%d;SY=%d;MX=%d;MY=%d;DX=%d;DY=%d" ST, r->x + sx, r->y + sy, r->x + sx, r->y + sy, x, y);
        else out("\x1b[2*zSX=%d;SY=%d;DX=%d;DY=%d" ST, r->x + sx, r->y + sy, x, y);
    } else if (masked) out("\x1b[1*zSX=%d;SY=%d;SW=%d;SH=%d;MX=%d;MY=%d;DX=%d;DY=%d" ST, r->x + sx, r->y + sy, w, h, r->x + sx, r->y + sy, x, y);
    else out("\x1b[0*zSX=%d;SY=%d;SW=%d;SH=%d;DX=%d;DY=%d" ST, r->x + sx, r->y + sy, w, h, x, y);
}
/* a shape anywhere on the field, cut off at its edges */
static void put(int id, int x, int y)
{
    const HdRect *r = &g_hds->rect[id];
    int sx = x < 0 ? -x : 0, sy = y < 0 ? -y : 0, w = r->w - sx, h = r->h - sy;
    if (x + r->w > FW) w = FW - x - sx;
    if (y + r->h > FH) h = FH - y - sy;
    if (w <= 0 || h <= 0) return;
    if (w != r->w || h != r->h) { piece(id, sx, sy, w, h, x + sx, y + sy, 1); return; }
    if (!s_macro[id] && s_macros < 64) {
        char b[160];
        snprintf(b, sizeof b, APC "P;Paste;B=1;MBUF;SX=%d;SY=%d;SW=%d;SH=%d;MX=%d;MY=%d;DX=", r->x, r->y, w, h, r->x, r->y);
        define_macro(s_macros, b);
        s_macro[id] = (signed char)s_macros++;
    }
    if (s_macro[id]) out("\x1b[%d*z%d;DY=%d" ST, s_macro[id], x, y);
    else piece(id, 0, 0, w, h, x, y, 1);
}

/* ------------------------------------------------------------------ */
/*  What a block looks like                                            */
/* ------------------------------------------------------------------ */
typedef struct { int base, sx, sy, over, edge; } Look;     /* base: what fills it; over: a shape on that, -1 none */
enum { EDGE_T = 1, EDGE_B = 2, EDGE_L = 4, EDGE_R = 8 };
static int tile(int tl, int light) { return HD_TILES + tl * TL_LEVELS + (light < 1 ? 1 : light > TL_LEVELS ? TL_LEVELS : light) - 1; }
static int sky_now(void)
{
    float t = day_part(SH.tick);
    return t < 0.02f ? 1 : t < 0.045f ? 2 : t < 0.08f ? 3 : t < 0.47f ? 4 : t < 0.51f ? 3 : t < 0.55f ? 2 : t < 0.59f ? 1 : t < 0.96f ? 0 : 1;
}
static void behind(int x, int y, int l, Look *k)
{
    if (world_is_cave(x, y)) {
        if (l < 1) { k->base = HD_DARK; k->sx = x % 4; k->sy = y % 4; }
        else k->base = tile((y < W.top[x] + 5 ? TL_WALL_DIRT : TL_WALL_STONE) + (int)(hash(x, y) >> 9 & 1), l);
    } else {
        int s = sky_now(), b = y / 4;
        k->base = HD_SKY + s * HD_BANDS + (b < HD_BANDS ? b : HD_BANDS - 1); k->sx = x % 4; k->sy = b < HD_BANDS ? y % 4 : 3;
        if (s == 0) { if (hash(x, y) % 23 == 5) k->over = HD_STAR + (int)(hash(y, x) % 3); }
        else if (s > 1 && y > 3) {                       /* a cloud to each patch of sky, 20 wide and 9 high */
            int cx = x / 20, cy = y / 9, ox = x % 20 - (int)(hash(cx, cy) % 16), oy = y % 9 - (int)(hash(cy, cx) % 7);
            if (ox >= 0 && ox < 4 && oy >= 0 && oy < 2 && hash(cx + 7, cy) % 5 < 3) k->over = HD_CLOUD + (int)(hash(cx, cy + 9) & 1) * 16 + (s < 4) * 8 + oy * 4 + ox;
        }
    }
}
static int covers(int x, int y) { return y >= 0 && x >= 0 && x < WW && blk_opaque(x, y); }
static Look look(int x, int y)
{
    Look k = { 0, 0, 0, -1, 0 };
    int id = blk(x, y), l = (light_at(x, y) + (BLOCK[id].glow ? 15 : 0)) / 2, tl = -1, shape = 1, aux = W.aux[y][x], v = (int)(hash(x, y) >> 7);
    if (l > TL_LEVELS) l = TL_LEVELS;
    switch (id) {
    case B_AIR: break;
    case B_GRASS: tl = TL_GRASS + v % 2; shape = 0; break;
    case B_DIRT: tl = TL_DIRT + v % 2; shape = 0; break;
    case B_STONE: tl = TL_STONE + v % 2; shape = 0; break;
    case B_SNOW: tl = TL_SNOW + v % 2; shape = 0; break;
    case B_SAND: tl = TL_SAND + v % 2; shape = 0; break;
    case B_COBBLE: tl = TL_COBBLE; shape = 0; break;
    case B_PLANKS: tl = TL_PLANKS; shape = 0; break;
    case B_GRAVEL: tl = TL_GRAVEL; shape = 0; break;
    case B_COAL_ORE: tl = TL_COAL_ORE; shape = 0; break;
    case B_IRON_ORE: tl = TL_IRON_ORE; shape = 0; break;
    case B_GOLD_ORE: tl = TL_GOLD_ORE; shape = 0; break;
    case B_DIAMOND_ORE: tl = TL_DIAMOND_ORE; shape = 0; break;
    case B_TABLE: tl = TL_TABLE; shape = 0; break;
    case B_BEDROCK: tl = TL_BEDROCK; shape = 0; break;
    case B_FURNACE: tl = TL_FURNACE; shape = 0; break;
    case B_ICE: tl = TL_ICE; shape = 0; break;
    case B_FARMLAND: tl = TL_FARMLAND; shape = 0; break;
    case B_OBSIDIAN: tl = TL_OBSIDIAN; shape = 0; break;
    case B_BRICK: tl = TL_BRICK; shape = 0; break;
    case B_SANDSTONE: tl = TL_SANDSTONE; shape = 0; break;
    case B_WOOL: tl = TL_WOOL; shape = 0; break;
    case B_LOG: if (aux) tl = TL_TRUNK; else { tl = TL_LOG; shape = 0; } break;
    case B_WATER: case B_LAVA: {
        int top = blk(x, y - 1) != id, full = id == B_WATER ? TL_WATER : TL_LAVA;
        shape = top; tl = (!top ? full : aux > 4 ? (id == B_WATER ? TL_WATER_LOW : TL_LAVA_LOW) : (id == B_WATER ? TL_WATER_TOP : TL_LAVA_TOP)) + v % 2;
        break;
    }
    case B_LEAVES: tl = TL_LEAVES + v % 2; break;
    case B_TORCH: tl = TL_TORCH + v % 2; break;
    case B_GLASS: tl = TL_GLASS; break;
    case B_CHEST: tl = TL_CHEST; break;
    case B_LADDER: tl = TL_LADDER; break;
    case B_DOOR: tl = blk(x, y + 1) == B_DOOR ? TL_DOOR_TOP : TL_DOOR; break;
    case B_DOOR_OPEN: tl = TL_DOOR_OPEN; break;
    case B_BED: tl = TL_BED; break;
    case B_CACTUS: tl = TL_CACTUS; break;
    case B_TALL_GRASS: tl = TL_TALL_GRASS + v % 2; break;
    case B_FLOWER: tl = TL_FLOWER + v % 3; break;
    case B_WHEAT: tl = TL_WHEAT + (aux > 6 ? 3 : aux / 2 > 2 ? 2 : aux / 2); break;
    case B_SAPLING: tl = TL_SAPLING; break;
    case B_MUSHROOM: tl = TL_MUSHROOM; break;
    case B_CRYSTAL: tl = TL_CRYSTAL; break;
    }
    if (tl >= 0 && !shape) {
        if (l < 1) { k.base = HD_DARK; k.sx = x % 4; k.sy = y % 4; return k; }      /* all alike in the dark: you can't see ore there */
        k.base = tile(tl, l);
        if (id != B_WATER && id != B_LAVA)
            k.edge = (covers(x, y - 1) || id == B_GRASS || id == B_SNOW ? 0 : EDGE_T) | (covers(x, y + 1) ? 0 : EDGE_B) | (covers(x - 1, y) ? 0 : EDGE_L) | (covers(x + 1, y) ? 0 : EDGE_R);
        return k;
    }
    behind(x, y, l, &k);
    if (tl >= 0 && l > 0) k.over = tile(tl, l);
    return k;
}
static unsigned key_of(const Look *k) { return (unsigned)k->base + 1 + (unsigned)(k->over + 1) * 1303u + (unsigned)k->edge * (1303u * 1303u) + (unsigned)(k->sx + k->sy * 4) * (1303u * 1303u * 16u); }

/* ------------------------------------------------------------------ */
/*  The world                                                          */
/* ------------------------------------------------------------------ */
typedef struct { int x, y, w, h; } Box;                 /* screen pixels */
static Box meet(Box a, Box b)
{
    Box c;
    int r = a.x + a.w < b.x + b.w ? a.x + a.w : b.x + b.w, d = a.y + a.h < b.y + b.h ? a.y + a.h : b.y + b.h;
    c.x = a.x > b.x ? a.x : b.x; c.y = a.y > b.y ? a.y : b.y; c.w = r - c.x; c.h = d - c.y;
    return c;
}
#define COLS (VIEW_W + 2)
#define ROWS (VIEW_H + 2)
static Look s_look[ROWS][COLS];
static Box  s_todo[ROWS][COLS];         /* the part of the block to paint; w 0: none */

static void paint(int bx, int by, int nx, int ny)
{
    int i, j;
    /* the backgrounds: sky and darkness go as big pieces */
    for (j = 0; j < ny; j++) for (i = 0; i < nx; i++) {
        Look *k = &s_look[j][i];
        Box b = s_todo[j][i];
        int id = k->base, w = 1, h = 1, a, c, big = id >= HD_DARK && id < HD_CLOUD, sx, sy;
        static unsigned char gone[ROWS][COLS];
        if (i == 0 && j == 0) memset(gone, 0, sizeof gone);
        if (b.w <= 0 || gone[j][i]) continue;
        if (big) {
            #define SAME(q, p) (!gone[q][p] && s_todo[q][p].w > 0 && s_look[q][p].base == id)
            while (i + w < nx && k->sx + w < 4 && SAME(j, i + w) && s_todo[j][i + w].x == b.x + b.w && s_todo[j][i + w].y == b.y && s_todo[j][i + w].h == b.h) { b.w += s_todo[j][i + w].w; w++; }
            while (j + h < ny && k->sy + h < 4 && s_look[j + h][i].sy == k->sy + h) {
                int tw = 0;
                for (a = 0; a < w; a++) { if (!SAME(j + h, i + a) || s_todo[j + h][i + a].x != s_todo[j][i + a].x || s_todo[j + h][i + a].w != s_todo[j][i + a].w || s_todo[j + h][i + a].y != b.y + b.h || s_todo[j + h][i + a].h != s_todo[j + h][i].h) break; tw++; }
                if (tw < w) break;
                b.h += s_todo[j + h][i].h; h++;
            }
            for (c = 0; c < h; c++) for (a = 0; a < w; a++) gone[j + c][i + a] = 1;
        }
        sx = k->sx * TW + b.x - ((bx + i) * TW - s_x); sy = k->sy * TH + b.y - ((by + j) * TH - s_y);
        piece(id, sx, sy, b.w, b.h, b.x, b.y, 0);
    }
    for (j = 0; j < ny; j++) for (i = 0; i < nx; i++) {
        Look *k = &s_look[j][i];
        Box b = s_todo[j][i], e;
        int x = (bx + i) * TW - s_x, y = (by + j) * TH - s_y, ew = TW / 16, eh = TH / 16;
        if (b.w <= 0) continue;
        if (k->over >= 0) piece(k->over, b.x - x, b.y - y, b.w, b.h, b.x, b.y, 1);
        if (!k->edge) continue;
        if (ew < 1) ew = 1;
        if (eh < 1) eh = 1;
        #define EDGE(bit, X, Y, W_, H_) if (k->edge & bit) { Box q = { X, Y, W_, H_ }; e = meet(b, q); if (e.w > 0 && e.h > 0) piece(HD_DARK, 0, 0, e.w, e.h, e.x, e.y, 0); }
        EDGE(EDGE_T, x, y, TW, eh) EDGE(EDGE_B, x, y + TH - eh, TW, eh) EDGE(EDGE_L, x, y, ew, TH) EDGE(EDGE_R, x + TW - ew, y, ew, TH)
    }
}

static int world(int nx_, int ny_)      /* the camera goes to (nx_, ny_); 1: the picture changed */
{
    int dx = nx_ - s_x, dy = ny_ - s_y, all = !s_valid || abs(dx) >= FW || abs(dy) >= FH, i, j, bx, by, nx, ny, any = all, budget = 60;
    Box fresh[2] = { { 0, 0, 0, 0 }, { 0, 0, 0, 0 } }, screen = { 0, 0, 0, 0 };
    screen.w = FW; screen.h = FH;
    if (all) memset(s_key, 0, sizeof s_key);
    else {
        int w = FW - abs(dx), h = FH - abs(dy);
        out(APC "P;Paste;B=0;SX=%d;SY=%d;SW=%d;SH=%d;DX=%d;DY=%d" ST, dx > 0 ? dx : 0, dy > 0 ? dy : 0, w, h, dx < 0 ? -dx : 0, dy < 0 ? -dy : 0);
        if (dx) { fresh[0].x = dx > 0 ? w : 0; fresh[0].w = abs(dx); fresh[0].h = FH; any = 1; }
        if (dy) { fresh[1].y = dy > 0 ? h : 0; fresh[1].h = abs(dy); fresh[1].x = dx < 0 ? -dx : 0; fresh[1].w = w; any = 1; }
    }
    s_x = nx_; s_y = ny_; s_valid = 1;
    bx = s_x / TW; by = s_y / TH; nx = (s_x + FW - 1) / TW - bx + 1; ny = (s_y + FH - 1) / TH - by + 1;
    for (j = 0; j < ny; j++) for (i = 0; i < nx; i++) {
        int wx = bx + i, wy = by + j;
        Box t = { wx * TW - s_x, wy * TH - s_y, 0, 0 }, a, b;
        unsigned key;
        t.w = TW; t.h = TH; t = meet(t, screen);
        s_todo[j][i].w = 0;
        if (t.w <= 0 || t.h <= 0 || wx >= WW || wy >= WH) continue;
        s_look[j][i] = look(wx, wy);
        key = key_of(&s_look[j][i]);
        a = meet(t, fresh[0]); b = meet(t, fresh[1]);
        if (key != s_key[wy][wx]) {
            /* a dawn or a torch relights hundreds: a few to a frame, unless it's new here or right by the player */
            int near = abs(wx - (int)G.p.x) < 7 && abs(wy - (int)G.p.y) < 6, seen = s_key[wy][wx] && !((a.w > 0 && a.h > 0) || (b.w > 0 && b.h > 0));
            if (seen && !near && budget <= 0) continue;
            if (seen) budget--;
            s_todo[j][i] = t; s_key[wy][wx] = key; any = 1;
        } else if (a.w > 0 && a.h > 0) { s_todo[j][i] = b.w > 0 && b.h > 0 ? t : a; }
        else if (b.w > 0 && b.h > 0) s_todo[j][i] = b;
    }
    if (any) paint(bx, by, nx, ny);
    /* what left the view is forgotten: it's painted anew when it comes back */
    for (j = by - 3; j < by + ny + 3; j++) for (i = bx - 3; i < bx + nx + 3; i++)
        if (inside(i, j) && (i < bx || i >= bx + nx || j < by || j >= by + ny)) s_key[j][i] = 0;
    return any;
}

/* ------------------------------------------------------------------ */
/*  Crumbs and explosions                                              */
/* ------------------------------------------------------------------ */
static struct { float x, y, vx, vy; int t, sx, sy, tile; } s_bit[40];
static struct { float x, y; int t; } s_boom[4];
static long s_tick;
void view_hd_break(int id, float x, float y)
{
    int i, n = 0, tl;
    static const short OF[B_COUNT] = { 0, TL_DIRT, TL_DIRT, TL_STONE, TL_COBBLE, TL_LOG, TL_LEAVES, TL_PLANKS, TL_SAND, TL_GRAVEL, TL_COAL_ORE, TL_IRON_ORE, TL_GOLD_ORE, TL_DIAMOND_ORE, TL_WATER, TL_LAVA, TL_PLANKS, TL_TABLE, TL_BEDROCK, TL_ICE,
        TL_COBBLE, TL_PLANKS, TL_PLANKS, TL_PLANKS, TL_PLANKS, TL_WOOL, TL_SNOW, TL_ICE, TL_LEAVES, TL_LEAVES, TL_LEAVES, TL_DIRT, TL_LEAVES, TL_OBSIDIAN, TL_BRICK, TL_WOOL, TL_LEAVES, TL_WOOL, TL_ICE, TL_SANDSTONE };
    if (id <= 0 || id >= B_COUNT) return;
    tl = OF[id];
    for (i = 0; i < 40 && n < 8; i++) if (s_bit[i].t <= 0) {
        s_bit[i].x = x + (float)(rand() % 60 - 30) / 100; s_bit[i].y = y + (float)(rand() % 60 - 30) / 100;
        s_bit[i].vx = (float)(rand() % 60 - 30) / 10; s_bit[i].vy = -(float)(rand() % 50) / 10;
        s_bit[i].t = 9 + rand() % 6; s_bit[i].sx = rand() % 12; s_bit[i].sy = rand() % 12; s_bit[i].tile = tile(tl, 6); n++;
    }
}
void view_hd_boom(float x, float y) { int i; for (i = 0; i < 4; i++) if (s_boom[i].t <= 0) { s_boom[i].x = x; s_boom[i].y = y; s_boom[i].t = 12; return; } }

/* ------------------------------------------------------------------ */
/*  A frame                                                            */
/* ------------------------------------------------------------------ */
static int px(float x) { return (int)floorf(x * (float)TW + 0.5f) - s_x; }
static int py(float y) { return (int)floorf(y * (float)TH + 0.5f) - s_y; }
static int shade(float x, float y, int hurt) { int l = light_at((int)floorf(x), (int)floorf(y - 0.9f)); return hurt ? 3 : l < 6 ? 0 : l < 11 ? 1 : 2; }

void view_hd_begin(void)                 /* the whole screen again: a new game, or a window was over it */
{
    s_len = 0; s_last[0] = 0;
    TW = g_hds->cw * 2; TH = g_hds->ch; FW = VIEW_W * TW; FH = VIEW_H * TH;
    s_valid = 0; s_tick = G.tick;
    memset(s_macro, 0, sizeof s_macro);
    define_macro(0, APC "P;Paste;B=1;");
    define_macro(1, APC "P;Paste;B=1;MBUF;");
    { char b[80]; snprintf(b, sizeof b, APC "P;Paste;B=1;SW=%d;SH=%d;", TW, TH); define_macro(2, b); snprintf(b, sizeof b, APC "P;Paste;B=1;MBUF;SW=%d;SH=%d;", TW, TH); define_macro(3, b); }
    s_macros = 4;
    scr_hole(1, 1, VIEW_W * 2, VIEW_H);
}

static void chase(int *cam, float at, int size, int tile_, int slack, int max, int jump)
{
    int want = (int)(at * (float)tile_) - size / 2, d = want - *cam, step;
    if (jump) { *cam = want; d = 0; }
    if (d > slack) d -= slack; else if (d < -slack) d += slack; else d = 0;
    step = d / 4 / 4 * 4;                                  /* by quarter columns: fewer, fuller strips */
    if (!step && abs(d) >= 4) step = d > 0 ? 4 : -4;
    *cam += step;
    if (*cam < 0) *cam = 0;
    if (*cam > max) *cam = max;
    *cam -= *cam % 2;
}

void view_hd_corner(float *left, float *top) { *left = (float)s_x / (float)TW; *top = (float)s_y / (float)TH; }
static void hero(const Player *p)
{
    int swing = (p->mined > 0 && SH.tick / 3 % 2) ? 7 : p->mined > 0 || p->cooldown > 3 ? 6 : 0;
    int pose = swing ? swing : !p->ground && !p->creative ? 5 : fabsf(p->vx) > 0.5f && p->ground ? 1 + (int)(p->x * 2.2f) % 4 : 0;
    int armor = item_armor(p->armor) ? p->armor - I_ARMOR_IRON + 1 : 0, id = HD_HERO + (armor * 8 + pose) * 8 + (p->face < 0) * 4 + shade(p->x, p->y, p->hurt > 0), held = p->sel >= 0 && p->sel < HOTBAR ? p->s[p->sel].id : 0;
    put(id, px(p->x) - g_hds->rect[id].w / 2, py(p->y) - g_hds->rect[id].h);
    if (held) {
        int n = held < I_FIRST ? held - 1 : B_COUNT - 1 + held - I_FIRST, h = HD_HELD + n * 2 + (p->face < 0), hx = (pose == 6 ? 9 : pose == 7 ? 10 : 4) * TW / 16, hy = (pose == 6 ? 25 : pose == 7 ? 15 : 13) * TH / 16;
        put(h, px(p->x) + p->face * hx - g_hds->rect[h].w / 2, py(p->y) - hy - g_hds->rect[h].h / 2);
    }
}

void view_hd_draw(void)
{
    static int icon[HOTBAR], heart = -1, food, air;
    int i, x, y, camx = s_x, camy = s_y, changed, fresh = !s_valid;
    long steps = G.tick - s_tick;
    const Player *p = &G.p;
    if (!fresh) { s_len = 0; s_frame[0] = 0; }          /* else view_hd_begin() has begun it */
    chase(&camx, p->x, FW, TW, 3 * TW, WW * TW - FW, fresh);
    chase(&camy, p->y - 1, FH, TH, 2 * TH, WH * TH - FH, fresh);
    changed = world(camx, camy);
    if (changed) out(APC "P;Copy;B=0;W=%d;H=%d" ST, FW, FH);
    if (steps < 0 || steps > 10) steps = 10;
    s_tick = G.tick;

    cursor_block(&x, &y);
    if (!G.over) {
        if (p->mined > 0 && p->need > 0) { i = (int)(p->mined / p->need * 4); put(HD_CRACK + (i > 3 ? 3 : i), x * TW - s_x, y * TH - s_y); }
        put(HD_CURSOR, x * TW - s_x, y * TH - s_y);
    }
    for (i = 0; i < MAX_MOB; i++) if (SEEN.mob[i].kind >= 0) {
        const Mob *m = &SEEN.mob[i];
        int frame = fabsf(m->vx) > 0.2f && ((int)floorf(m->x * 1.6f) & 1), id = HD_MOB + m->kind * 16 + frame * 8 + (m->face < 0) * 4 + shade(m->x, m->y, m->hurt > 0);
        if (m->fuse > 0 && m->fuse / 4 % 2) id = HD_FUSE;
        put(id, px(m->x) - g_hds->rect[id].w / 2, py(m->y) - g_hds->rect[id].h);
    }
    for (i = 0; i < MAX_HERE; i++) if (SEEN.who[i].on && SEEN.who[i].p.hp > 0) hero(&SEEN.who[i].p);
    if (!G.over) hero(p);
    for (i = 0; i < MAX_ARROW; i++) if (SEEN.arrow[i].on) {
        const Arrow *a = &SEEN.arrow[i];
        int id = SEEN.guardian == 1 && !a->by ? HD_BOLT : HD_ARROW + (a->vx < 0) * 3 + (fabsf(a->vy) < fabsf(a->vx) * 0.35f ? 0 : a->vy > 0 ? 1 : 2);
        put(id, px(a->x) - g_hds->rect[id].w / 2, py(a->y) - g_hds->rect[id].h / 2);
    }
    for (i = 0; i < 40; i++) if (s_bit[i].t > 0) {
        float dt = (float)steps * 0.05f;
        int bx, by, w = TW / 5, h = TH / 5;
        s_bit[i].t -= (int)steps; s_bit[i].vy += 20 * dt; s_bit[i].x += s_bit[i].vx * dt; s_bit[i].y += s_bit[i].vy * dt;
        bx = px(s_bit[i].x); by = py(s_bit[i].y);
        if (bx >= 0 && by >= 0 && bx + w <= FW && by + h <= FH && h > 0) piece(s_bit[i].tile, s_bit[i].sx * TW / 16, s_bit[i].sy * TH / 16, w, h, bx, by, 0);
    }
    for (i = 0; i < 4; i++) if (s_boom[i].t > 0) {
        int id = HD_BOOM + (12 - s_boom[i].t) / 2;
        put(id, px(s_boom[i].x) - g_hds->rect[id].w / 2, py(s_boom[i].y) - g_hds->rect[id].h / 2);
        s_boom[i].t -= (int)steps;
    }

    /* under the picture: hearts, food, and what's on the hotbar */
    if (fresh) heart = -1;
    if (heart < 0) for (i = 0; i < HOTBAR; i++) icon[i] = -1;
    if (!p->creative) {
        int air_now = p->air < 290 ? (p->air < 0 ? 0 : p->air / 30 + 1) : -1;
        if (heart < 0) scr_hole(2, 23, 21, 1);
        if (heart != p->hp + 1) for (i = 0; i < 10; i++) piece(HD_HEART + (p->hp >= i * 2 + 2 ? 2 : p->hp > i * 2), 0, 0, TW / 2, TH, (1 + i) * TW / 2, 22 * TH, 0);
        if (heart < 0 || food != p->food) for (i = 0; i < 10; i++) piece(HD_FOOD + (p->food >= i * 2 + 2 ? 2 : p->food > i * 2), 0, 0, TW / 2, TH, (12 + i) * TW / 2, 22 * TH, 0);
        if (air_now >= 0 && (heart < 0 || air != air_now)) { scr_hole(24, 23, 10, 1); for (i = 0; i < 10; i++) piece(HD_AIR + (i < air_now), 0, 0, TW / 2, TH, (23 + i) * TW / 2, 22 * TH, 0); }
        food = p->food; air = air_now;
    }
    heart = p->hp + 1;
    for (i = 0; i < HOTBAR; i++) {
        int id = p->s[i].id, n = id < I_FIRST ? id : B_COUNT + id - I_FIRST;
        if (icon[i] == n) continue;
        icon[i] = n;
        scr_hole(4 + i * 8, 24, 2, 1);
        piece(HD_ICON + n, 0, 0, TW, TH, (3 + i * 8) * TW / 2, 23 * TH, 0);
    }
    if (changed || strcmp(s_frame, s_last)) { scr_pre(s_frame); memcpy(s_last, s_frame, s_len + 1); }
}

void view_hd_icon(int x, int y, int id)
{
    s_len = 0; s_last[0] = 0;
    scr_hole(x, y, 2, 1);
    piece(HD_ICON + (id < I_FIRST ? id : B_COUNT + id - I_FIRST), 0, 0, TW, TH, (x - 1) * TW / 2, (y - 1) * TH, 0);
    scr_pre(s_frame);
}

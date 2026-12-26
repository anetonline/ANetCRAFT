#include "../include/render.h"
#include "../include/blockdefs.h"
#include "../include/anetcraft.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

int ac_renderer_init(AcRenderer *r, int w, int h) {
    r->w = w; r->h = h;
    r->curr = (AcCell *)calloc((size_t)(w * h), sizeof(AcCell));
    r->prev = (AcCell *)calloc((size_t)(w * h), sizeof(AcCell));
    r->full_redraw = 1;
    if (!r->curr || !r->prev) {
        free(r->curr); free(r->prev);
        r->curr = r->prev = NULL;
        return 0;
    }
    return 1;
}

void ac_renderer_free(AcRenderer *r) {
    free(r->curr); free(r->prev);
    r->curr = r->prev = NULL;
}

void ac_renderer_full_redraw(AcRenderer *r) { r->full_redraw = 1; }

void ac_renderer_set(AcRenderer *r, int col, int row, char ch,
                      short fg, short bg, unsigned char bold) {
    int i = row * r->w + col;
    if (i < 0 || i >= r->w * r->h) return;
    r->curr[i].ch = ch;
    r->curr[i].fg = fg;
    r->curr[i].bg = bg;
    r->curr[i].bold = bold;
}

static int cell_eq(const AcCell *a, const AcCell *b) {
    return a->ch == b->ch && a->fg == b->fg && a->bg == b->bg && a->bold == b->bold;
}

void ac_renderer_flush(AcRenderer *r, int row_offset) {
    char out[65536];
    size_t oi = 0;
    short last_fg = -100, last_bg = -100;
    unsigned char last_bold = 255; /* sentinel: no color emitted yet */
    int i;

    if (!r->curr) return;

    for (i = 0; i < r->w * r->h; i++) {
        AcCell *c = &r->curr[i];
        AcCell *p = &r->prev[i];

        if (!r->full_redraw && cell_eq(c, p)) continue;

        int col = i % r->w + 1;
        int row = i / r->w + row_offset;
        int n = snprintf(out + oi, sizeof(out) - oi, "\x1b[%d;%dH", row, col);
        if (n > 0) oi += (size_t)n;

        if (c->fg != last_fg || c->bg != last_bg || c->bold != last_bold) {
            if (c->bg >= 0)
                n = snprintf(out + oi, sizeof(out) - oi, "\x1b[0;%s%d;%dm",
                             c->bold ? "1;" : "", c->fg, c->bg);
            else
                n = snprintf(out + oi, sizeof(out) - oi, "\x1b[0;%s%dm",
                             c->bold ? "1;" : "", c->fg);
            if (n > 0) oi += (size_t)n;
            last_fg = c->fg; last_bg = c->bg; last_bold = c->bold;
        }

        char ch = c->ch ? c->ch : ' ';
        if (oi + 1 < sizeof(out)) out[oi++] = ch;

        *p = *c;

        /* Flush the local buffer if we're getting close to full --
         * ac_dout()'s own internal buffer is 4096, this outer one is
         * much larger so a single frame rarely needs more than one
         * ac_dout() call, but a pathological full-redraw of a large
         * viewport could still exceed it. */
        if (oi > sizeof(out) - 256) {
            out[oi] = 0;
            ac_dout(out);
            oi = 0;
            last_fg = -100; last_bg = -100; last_bold = 255; /* re-sync after a mid-stream flush */
        }
    }

    if (oi) { out[oi] = 0; ac_dout(out); }
    r->full_redraw = 0;
}

void ac_draw_world_view(AcRenderer *r, const AcWorld *w, int cam_x, int cam_y) {
    int row, col;
    for (row = 0; row < r->h; row++) {
        int wy = cam_y + row;
        for (col = 0; col < r->w; col++) {
            int wx = cam_x + col;
            int id = ac_world_get(w, wx, wy);
            if (id < 0 || id >= AC_NUM_BLOCKS) id = BLK_AIR;
            const AcBlockDef *b = &AC_BLK[id];
            if (id == BLK_AIR) {
                ac_renderer_set(r, col, row, ' ', 37, -1, 0);
            } else {
                ac_renderer_set(r, col, row, b->ch, b->fg, b->bg, b->bold);
            }
        }
    }
}

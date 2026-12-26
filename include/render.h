/* Double-buffer ANSI renderer -- ported from the C# Renderer.cs, redone
 * for 16-color SGR instead of 24-bit truecolor. Tracks what's on
 * screen and only emits escape sequences for cells that changed,
 * minimising bandwidth over a real telnet/SSH connection. */
#ifndef ANETCRAFT_RENDER_H
#define ANETCRAFT_RENDER_H

#include "world.h"

typedef struct {
    char ch;
    short fg;   /* 30-37 */
    short bg;   /* 40-47, or -1 = no background change */
    unsigned char bold;
} AcCell;

typedef struct {
    int w, h;
    AcCell *curr;
    AcCell *prev;
    int full_redraw;
} AcRenderer;

int  ac_renderer_init(AcRenderer *r, int w, int h); /* 0 on alloc failure */
void ac_renderer_free(AcRenderer *r);
void ac_renderer_full_redraw(AcRenderer *r);
void ac_renderer_set(AcRenderer *r, int col, int row, char ch,
                      short fg, short bg, unsigned char bold);

/* Diff against the previous frame and write only changed cells via
 * ac_dout(). row_offset is added to every emitted row (so viewport
 * row 0 lands on whatever terminal row the caller wants -- e.g. row 2,
 * leaving row 1 for a status bar). */
void ac_renderer_flush(AcRenderer *r, int row_offset);

/* Populates the renderer from a world + camera top-left position --
 * the C rewrite's equivalent of ANetCraftGame.cs's DrawWorld(), but
 * kept in render.c (not main.c) since it's tightly coupled to
 * AcRenderer's cell format. Later phases layer the player glyph and
 * mobs on top by calling ac_renderer_set() again after this. */
void ac_draw_world_view(AcRenderer *r, const AcWorld *w, int cam_x, int cam_y);

#endif /* ANETCRAFT_RENDER_H */

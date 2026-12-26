/* ANetCRAFT -- drawing the world: half-block pixels in 24-bit and 256 colors,
 * characters in 16.  A block is two columns by one row, which is square. */
#ifndef AC_VIEW_H
#define AC_VIEW_H
#define VIEW_W 40                       /* blocks */
#define VIEW_H 21
void view_center(void);                 /* the camera jumps to the player (a new game) */
void view_draw(void);                   /* the world, and the three lines under it */
void view_reset(void);                  /* something was drawn over it: all of it again */
void view_broke(int id, float x, float y);      /* crumbs, in HD */
void view_icon(int x, int y, int id, unsigned char attr);      /* a thing at a cell of a window: its picture (two cells) or its character */
void view_hd_icon(int x, int y, int id);
void view_hd_begin(void);
void view_hd_draw(void);
void view_hd_corner(float *left, float *top);     /* where the camera is, in blocks */
void view_hd_break(int id, float x, float y);
void view_hd_boom(float x, float y);
#endif

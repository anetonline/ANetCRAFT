/* ANetCRAFT -- the screens over the game: pack, crafting, chests, help. */
#ifndef AC_UI_H
#define AC_UI_H
extern void (*ui_idle)(void);
int  ui_wait_key(int ms);
int  ui_line(const char *ask, char *out, int max);
int  ui_yes(const char *title, const char *line);
void ui_pack(void);
void ui_craft(void);
void ui_chest(int x, int y);
void ui_help(void);
void ui_goals(void);
void ui_victory(void);
#endif

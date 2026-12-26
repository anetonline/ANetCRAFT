/* ANetCRAFT Door -- C/OpenDoors rewrite of the original C#/.NET game.
   Phase 0: session bootstrap only. Grows one header block per rewrite
   phase (world/player/mob/blockdefs structs land in later phases). */
#ifndef ANETCRAFT_H
#define ANETCRAFT_H

#include <stdint.h>
#include <stddef.h>

#define AC_NAME_LEN 64
#define AC_BBS_NAME_LEN 64

/* Session info, populated from OpenDoors' own od_control after
   od_init() has parsed whatever dropfile (DOOR32.SYS/DOOR.SYS/etc) the
   BBS handed us -- see ac_door_init() in door_init.c. Same shape as
   RDQ3's own Door32 (rdq3.h) and ANetCHESS's equivalent -- proven
   pattern in this environment, not reinvented. All actual terminal I/O
   goes through the ac_dout()/ac_doutf() functions in this same file's
   .c counterpart (main.c), not through this struct directly. */
typedef struct {
    int local;
    int node;
    char user_name[AC_NAME_LEN];
    char bbs_name[AC_BBS_NAME_LEN];
    int cols;
    int rows;
    int sec_level;
    int baud;
} AcDoor;

/* door_init.c */
int  ac_door_init(AcDoor *d, int argc, char **argv);
void ac_door_close(AcDoor *d);

/* main.c -- CRLF-safe output chokepoint (od_disp_str()/od_printf()
   never translate a bare '\n' to '\r\n' -- see the door-game-release
   project convention; this tracks the last char sent and inserts '\r'
   before any '\n' not already preceded by one, same fix already
   proven in RDQ3's common.c dout()). */
void ac_dout(const char *s);
void ac_doutf(const char *fmt, ...);

#endif /* ANETCRAFT_H */

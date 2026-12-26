/* ANetCRAFT -- the rules: the player, creatures, arrows, crafting, saves.
 * Nothing here draws or reads keys.  20 ticks a second; positions are in
 * blocks, x to the middle of a body and y to the soles of its feet. */
#ifndef AC_SIM_H
#define AC_SIM_H
#include "world.h"
#include "sound_ids.h"
#define TICK_MS 50
#define HOTBAR 9
#define SLOTS 36                        /* the first nine are the hotbar */
#define MAX_HP 20
#define MAX_FOOD 20
#define REACH 5.2f

typedef struct {
    float x, y, vx, vy, fell;
    int face, ground, hp, food, air, armor, creative, sel;
    int hurt, cooldown, step;           /* ticks: red flash, until the next blow, walking (for its legs) */
    int cx, cy;                         /* the cursor, from the block its head is in */
    int mx, my; float mined, need;      /* the block being dug, and how far along */
    float spawn_x, spawn_y;
    int played, slept;                  /* ticks in this world; the night slept through last */
    Slot s[SLOTS];
} Player;
typedef struct { int left, right, up, down, dig, place, use; } Input;     /* use, place: once a press */

enum { M_COW, M_SHEEP, M_ZOMBIE, M_SKELETON, M_CREEPER, M_SPIDER, M_GUARDIAN, M_KINDS };
typedef struct {
    const char *name;
    int hp, dmg, hostile, drop, drop_n;
    float speed, w, h;
} MobKind;
extern const MobKind MOB[M_KINDS];
typedef struct { int kind, hp, face, ground, hurt, cool, fuse, think, step; float x, y, vx, vy; } Mob;   /* kind < 0: free */
typedef struct { int on, by, t; float x, y, vx, vy; } Arrow;     /* by: 1 + the seat of who shot it, 0 a monster */
#define MAX_MOB 64
#define MAX_ARROW 24

enum { DONE_LEVEL2, DONE_LEVEL3, DONE_LEVEL4, DONE_COAL, DONE_IRON, DONE_GOLD, DONE_DIAMOND, DONE_NIGHT, DONE_FARM, DONE_ARMOR, DONE_BED,
       DONE_KILL_ZOMBIE, DONE_KILL_SKELETON, DONE_KILL_CREEPER, DONE_KILL_SPIDER, DONE_WON, DONE_COUNT };
extern const char *const DONE_NAME[DONE_COUNT];
extern const int DONE_POINTS[DONE_COUNT];

/* What one world is made of.  Playing alone it's this process's own; playing
 * together it's a file mapped into the memory of every node (share.c). */
#define MAX_HERE 8
#define MAX_EVENT 64
#define MAX_CHAT 16
typedef struct { int on, beat; char name[36]; Player p; int award[M_KINDS]; } Seat;     /* beat: when it was last seen alive */
typedef struct { int kind, from, a; float x, y; } Event;       /* kind: SFX_*, or EV_BROKE; a: the block, or a blast's force */
#define EV_BROKE 1000
typedef struct {
    int ready, tick, guardian, beaten_at;     /* guardian: 0 asleep, 1 awake, 2 beaten */
    World w;
    Mob mob[MAX_MOB];
    Arrow arrow[MAX_ARROW];
    Seat seat[MAX_HERE];
    Event ev[MAX_EVENT];
    int evn, chatn;
    char chat[MAX_CHAT][80];
} Shared;
extern Shared *g_sh;
#define SH (*g_sh)

typedef struct {
    Player p;
    long tick;                          /* this process's own; the time of day is SH.tick */
    int kills, deaths;
    unsigned done;                      /* bits, DONE_* */
    int over;                           /* ticks left of the "you died" screen */
    int together, me;                   /* in the shared world, and which seat */
    int day, evn, chatn;
} Game;
extern Game G;
/* What the view draws: a copy, made at the end of a tick while nobody else writes. */
typedef struct { Mob mob[MAX_MOB]; Arrow arrow[MAX_ARROW]; struct { int on; char name[36]; Player p; } who[MAX_HERE]; int guardian; } Seen;
extern Seen SEEN;

extern void (*sim_sound)(int id, float x, float y);
extern void (*sim_broke)(int block, float x, float y);
extern char g_msg[80];                  /* the last thing said, and how long it stays */
extern int g_msg_t;
void say(const char *fmt, ...);

enum { USE_NOTHING, USE_CRAFT, USE_CHEST };     /* what the use key opened */
void game_new(unsigned seed, int creative);
int  game_tick(const Input *in);        /* USE_* */
void cursor_block(int *x, int *y);
int  inv_count(int id);
int  inv_add(int id, int n);            /* how many didn't fit */
int  inv_take(int id, int n);           /* all of them or none: 1 done */
int  can_craft(int recipe);
int  station_near(int station);
int  craft(int recipe);
int  score(void);
int  level_of(int y);                   /* 0 surface .. 3 the Depths */
extern const char *const LEVEL_NAME[4];

enum { PART_PLAYER = 1, PART_WORLD = 2 };
int  save_game(const char *path, const char *who, int parts);
int  load_game(const char *path, const char *who, int parts);
void game_start(int creative);          /* a new player in the world there is */
void chat_send(const char *text);
int  item_material(int block);          /* 0 soft, 1 wood, 2 stone: how it sounds */
#endif

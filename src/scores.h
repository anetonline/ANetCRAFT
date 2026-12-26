/* ANetCRAFT -- the best survivors, shared by every node. */
#ifndef AC_SCORES_H
#define AC_SCORES_H
#define SCORES_MAX 25
typedef struct { long score; int days, kills, goals, won, together; char date[16], name[36]; } Score;
int scores_load(Score *list);                       /* returns count, best first */
int scores_add(const Score *s, int *better);        /* returns the player's rank, 0 if not on the board */
#endif

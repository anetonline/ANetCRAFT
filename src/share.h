/* ANetCRAFT -- the world everybody on the BBS shares.
 *
 * It lives in a file mapped into memory by every node that is in it, and every
 * tick happens under a lock on that file.  The first one in loads it from
 * data/worlds/together.sav, the last one out saves it. */
#ifndef AC_SHARE_H
#define AC_SHARE_H
enum { JOIN_OK, JOIN_FULL, JOIN_TWICE, JOIN_FAILED };
int  share_join(const char *name, const char *who);      /* who: the name in the player's own save */
void share_leave(void);
int  share_save(void);                  /* now and then: this player, and (one of us) the world */
void share_lock(void);                  /* nothing at all when playing alone */
void share_unlock(void);
int  share_beat(void);                  /* I'm here (under the lock); 1: and I keep the clock */
int  share_here(int seat);              /* there, and its line isn't standing still */
int  share_who(char names[][36], int max);      /* who is in there now, without joining */
#endif

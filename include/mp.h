/* Local multiplayer -- file-polling shared state between two ANetCRAFT
 * processes on the same box, adapted from the original C# game's own
 * design (host-authoritative, guest actions replayed by host every
 * tick) and this project's general "two door processes share state
 * via files in the save dir" pattern (the same shape ANetCHESS's own
 * local multiplayer uses, though that one is turn-based async chess
 * and this one is continuous/real-time -- the file-IPC mechanism
 * carries over, the polling cadence and struct shapes don't).
 *
 * Deliberately scoped to exactly one host + one guest for this first
 * implementation (matching the original's own primary use case), and
 * no automatic host migration if the host disappears -- a guest whose
 * host goes stale is told plainly and dropped back to single-player,
 * rather than silently pretending failover is handled when it isn't.
 *
 * Binary struct dump over two fixed files in the shared save
 * directory (matching save.h's own convention, not JSON like the
 * original):
 *   mp_host.dat      -- written by the host every tick: world, mobs,
 *                        tick, host's own player, guest's player (as
 *                        simulated BY the host, since the host runs
 *                        physics/mining/combat for both).
 *   mp_guest_in.dat  -- written by the guest every tick: raw input
 *                        intent only (movement/action flags, cursor,
 *                        hotbar selection) -- the guest never mutates
 *                        world/player state directly, only requests
 *                        it, exactly like the original's "guest
 *                        actions replayed by host" model.
 */
#ifndef ANETCRAFT_MP_H
#define ANETCRAFT_MP_H

#include "anetcraft.h"
#include "world.h"
#include "player.h"
#include "mob.h"
#include "save.h" /* AC_SAVE_PATH_MAX -- mp files live in the same save dir */

#define AC_MP_STALE_SECONDS 6 /* matches the original's own host-heartbeat window */

typedef struct {
    unsigned int magic, version;
    long heartbeat_unix_time;
    unsigned long tick;
    char host_name[AC_NAME_LEN];
    char guest_name[AC_NAME_LEN];
    int guest_connected;
    AcWorld world;
    AcMob mobs[MAX_MOBS];
    AcPlayer host_player;
    AcPlayer guest_player;
} AcMpHostState;

typedef struct {
    unsigned int magic, version;
    long heartbeat_unix_time;
    char guest_name[AC_NAME_LEN];
    int move_left, move_right, jump_up, down, want_mine, want_place;
    int cursor_dx, cursor_dy;
    int hot_sel;
} AcMpGuestInput;

void ac_mp_paths(const char *save_dir, char *host_path, char *guest_path); /* each buffer >= AC_SAVE_PATH_MAX */

int ac_mp_write_host_state(const char *path, const AcMpHostState *s);
/* 1 on success with a fresh (non-stale) heartbeat, 0 otherwise -- the
 * caller should treat 0 as "no live host" whether that's because the
 * file is missing, corrupt, or just old. */
int ac_mp_read_host_state(const char *path, AcMpHostState *out);

int ac_mp_write_guest_input(const char *path, const AcMpGuestInput *s);
int ac_mp_read_guest_input(const char *path, AcMpGuestInput *out); /* same staleness contract */

#endif /* ANETCRAFT_MP_H */

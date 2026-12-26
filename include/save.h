/* Save/load -- binary struct dump, matching rdq3_opendoors/src/data.c's
 * convention (fwrite/fread whole records, zero external dependencies)
 * rather than the original C# game's System.Text.Json. Every struct
 * saved here (AcWorld/AcPlayer/AcMob/AcProgress) is flat POD with no
 * pointers, so a direct binary dump is safe within one build of this
 * program. A magic+version+size header guards against loading a save
 * from an incompatible build -- corrupts/mismatches fall back to a
 * fresh world (matching the original's own try/catch-and-regenerate
 * behavior) rather than misinterpreting stale bytes as valid state. */
#ifndef ANETCRAFT_SAVE_H
#define ANETCRAFT_SAVE_H

#include "world.h"
#include "player.h"
#include "mob.h"
#include "progress.h"

typedef struct {
    unsigned long tick;
    AcWorld world;
    AcPlayer player;
    AcMob mobs[MAX_MOBS];
    AcProgress progress;
} AcSaveState;

/* Builds the path <save_dir>/<username>.dat (username is sanitized:
 * only alnum/underscore/hyphen survive, everything else is dropped,
 * so a hostile/odd BBS username can never escape save_dir or collide
 * with a control file). Writes into out_path (must be at least
 * AC_SAVE_PATH_MAX bytes). */
#define AC_SAVE_PATH_MAX 512
void ac_save_path(const char *save_dir, const char *username, char *out_path);

/* 1 on success, 0 on any I/O failure. */
int ac_save_game(const char *path, const AcSaveState *s);

/* 1 on success (header validated, full read completed), 0 otherwise
 * (missing file, corrupt/foreign data, wrong build version) -- the
 * caller should fall back to a fresh world on 0, never partially
 * trust *out. */
int ac_load_game(const char *path, AcSaveState *out);

#endif /* ANETCRAFT_SAVE_H */

#include "../include/save.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

#define AC_SAVE_MAGIC   0x41435346u /* "ACSF" */
#define AC_SAVE_VERSION 1u

typedef struct {
    unsigned int magic;
    unsigned int version;
    unsigned long state_size; /* sizeof(AcSaveState) at save time -- guards
                                  against loading a save from a build with a
                                  different (incompatible) struct layout */
} AcSaveHeader;

void ac_save_path(const char *save_dir, const char *username, char *out_path) {
    char safe[128];
    size_t i, n = 0;
    for (i = 0; username[i] && n + 1 < sizeof(safe); i++) {
        char c = username[i];
        if (isalnum((unsigned char)c) || c == '_' || c == '-') safe[n++] = c;
    }
    if (n == 0) { safe[0] = 'p'; safe[1] = 'l'; safe[2] = 'a'; safe[3] = 'y'; safe[4] = 'e'; safe[5] = 'r'; n = 6; }
    safe[n] = 0;

    /* Best-effort directory creation -- if it already exists this is
       a harmless no-op; if creation genuinely fails, the fopen() in
       ac_save_game() below will fail too and that's reported normally. */
#ifdef _WIN32
    _mkdir(save_dir);
#else
    mkdir(save_dir, 0755);
#endif

    snprintf(out_path, AC_SAVE_PATH_MAX, "%s/%s.dat", save_dir, safe);
}

int ac_save_game(const char *path, const AcSaveState *s) {
    char tmp_path[AC_SAVE_PATH_MAX + 8];
    FILE *fp;
    AcSaveHeader hdr;

    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
    fp = fopen(tmp_path, "wb");
    if (!fp) return 0;

    hdr.magic = AC_SAVE_MAGIC;
    hdr.version = AC_SAVE_VERSION;
    hdr.state_size = (unsigned long)sizeof(*s);

    if (fwrite(&hdr, sizeof(hdr), 1, fp) != 1 ||
        fwrite(s, sizeof(*s), 1, fp) != 1) {
        fclose(fp);
        remove(tmp_path);
        return 0;
    }
    fclose(fp);

    /* Atomic-ish replace: rename over the real path only once the
       full write succeeded, so a crash/carrier-loss mid-write can
       never leave a half-written save as the ONLY copy. */
    remove(path);
    if (rename(tmp_path, path) != 0) {
        remove(tmp_path);
        return 0;
    }
    return 1;
}

int ac_load_game(const char *path, AcSaveState *out) {
    FILE *fp = fopen(path, "rb");
    AcSaveHeader hdr;

    if (!fp) return 0;
    if (fread(&hdr, sizeof(hdr), 1, fp) != 1) { fclose(fp); return 0; }
    if (hdr.magic != AC_SAVE_MAGIC || hdr.version != AC_SAVE_VERSION ||
        hdr.state_size != (unsigned long)sizeof(*out)) {
        fclose(fp);
        return 0;
    }
    if (fread(out, sizeof(*out), 1, fp) != 1) { fclose(fp); return 0; }
    fclose(fp);
    return 1;
}

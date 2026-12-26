#include "../include/mp.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

#define MP_MAGIC 0x414e4d50u /* "ANMP" */
#define MP_VERSION 1u

void ac_mp_paths(const char *save_dir, char *host_path, char *guest_path) {
    snprintf(host_path, AC_SAVE_PATH_MAX, "%s/mp_host.dat", save_dir);
    snprintf(guest_path, AC_SAVE_PATH_MAX, "%s/mp_guest_in.dat", save_dir);
}

/* Shared write-then-atomic-rename helper -- same reasoning as
 * save.c's ac_save_game(): a reader polling this file every ~80ms
 * must never observe a half-written struct. */
static int atomic_write(const char *path, const void *data, size_t n) {
    char tmp[AC_SAVE_PATH_MAX + 8];
    FILE *fp;
    snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    fp = fopen(tmp, "wb");
    if (!fp) return 0;
    if (fwrite(data, n, 1, fp) != 1) { fclose(fp); remove(tmp); return 0; }
    fclose(fp);
    remove(path);
    if (rename(tmp, path) != 0) { remove(tmp); return 0; }
    return 1;
}

int ac_mp_write_host_state(const char *path, const AcMpHostState *s) {
    AcMpHostState copy = *s;
    copy.magic = MP_MAGIC;
    copy.version = MP_VERSION;
    copy.heartbeat_unix_time = (long)time(NULL);
    return atomic_write(path, &copy, sizeof(copy));
}

int ac_mp_read_host_state(const char *path, AcMpHostState *out) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return 0;
    if (fread(out, sizeof(*out), 1, fp) != 1) { fclose(fp); return 0; }
    fclose(fp);
    if (out->magic != MP_MAGIC || out->version != MP_VERSION) return 0;
    if ((long)time(NULL) - out->heartbeat_unix_time > AC_MP_STALE_SECONDS) return 0;
    return 1;
}

int ac_mp_write_guest_input(const char *path, const AcMpGuestInput *s) {
    AcMpGuestInput copy = *s;
    copy.magic = MP_MAGIC;
    copy.version = MP_VERSION;
    copy.heartbeat_unix_time = (long)time(NULL);
    return atomic_write(path, &copy, sizeof(copy));
}

int ac_mp_read_guest_input(const char *path, AcMpGuestInput *out) {
    FILE *fp = fopen(path, "rb");
    if (!fp) return 0;
    if (fread(out, sizeof(*out), 1, fp) != 1) { fclose(fp); return 0; }
    fclose(fp);
    if (out->magic != MP_MAGIC || out->version != MP_VERSION) return 0;
    if ((long)time(NULL) - out->heartbeat_unix_time > AC_MP_STALE_SECONDS) return 0;
    return 1;
}

/* ANetCRAFT's session-init layer, built on OpenDoors. Adapted directly
   from rdq3_opendoors/src/door32.c, which was itself ported from
   ANetCHESS's src/main.c -- the same fix, already proven live over
   real telnet/SSH sessions against ANetBBS, Synchronet, and Mystic.
   Not new/experimental logic -- see the comments below for why each
   piece exists. */
#include "../include/anetcraft.h"
#include "OpenDoor.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <dirent.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <process.h> /* _getpid() */
#define strcasecmp _stricmp
#define getpid _getpid
#else
#include <strings.h> /* strcasecmp() */
#include <unistd.h>  /* getpid() */
#endif

/* Root cause (found live on ANetCHESS, confirmed against real
   Synchronet/ANetBBS dropfiles, not guessed): some DOOR32.SYS writers
   use Comm Type=2 with Handle=-1 as a "use stdio" sentinel a few
   FreePascal door kits understand, but OpenDoors does not -- ANY
   nonzero od_open_handle (negative included) routes it into
   ODComOpenFromExistingHandle() instead of the normal port-open path,
   and a fd of -1 treated as a real socket just silently fails forever
   (black screen, not a crash). No real OS handle/fd is ever negative,
   so rewriting a corrected copy of the dropfile (Comm Type/Handle
   forced to 0/0, everything else passed through) before od_init()
   ever sees it is the only clean fix -- see WriteFixedDoor32Sys(). */
static char g_fixed_dropfile_path[1024];

#define OD_TEMP_STALE_SECONDS 300

static int IsAllDigits(const char *s, size_t len) {
    size_t i;
    if (len == 0) return 0;
    for (i = 0; i < len; i++) {
        if (s[i] < '0' || s[i] > '9') return 0;
    }
    return 1;
}

/* Removes leftover od<pid><suffix> files a past session's hard exit
   (od_exit() on Windows skips atexit/cleanup code -- ExitProcess())
   left behind. Age-gated, not PID-liveness-gated -- simpler, and a
   genuinely active concurrent session's own file is always seconds
   old. */
static void sweep_stale_od_temp_files(const char *dir, const char *suffix) {
    DIR *d = opendir(dir);
    struct dirent *ent;
    size_t suffix_len = strlen(suffix);
    time_t now = time(NULL);

    if (!d) return;

    while ((ent = readdir(d)) != NULL) {
        const char *name = ent->d_name;
        size_t len = strlen(name);
        char full_path[1280];
        struct stat st;

        if (len <= 2 + suffix_len) continue;
        if (name[0] != 'o' || name[1] != 'd') continue;
        if (strcmp(name + len - suffix_len, suffix) != 0) continue;
        if (!IsAllDigits(name + 2, len - 2 - suffix_len)) continue;

        snprintf(full_path, sizeof(full_path), "%s/%s", dir, name);
        if (stat(full_path, &st) == 0 &&
            (now - st.st_mtime) > OD_TEMP_STALE_SECONDS) {
            remove(full_path);
        }
    }
    closedir(d);
}

static int HasNegativeHandle(const char *path) {
    FILE *f = fopen(path, "r");
    char line1[64], line2[64];
    int ok;
    if (!f) return 0;
    ok = (fgets(line1, sizeof(line1), f) != NULL) &&
         (fgets(line2, sizeof(line2), f) != NULL);
    fclose(f);
    if (!ok) return 0;
    line1[strcspn(line1, "\r\n")] = '\0';
    line2[strcspn(line2, "\r\n")] = '\0';
    (void)line1;
    return atoi(line2) < 0;
}

/* Short, fixed path -- od_control.info_path is a fixed char[60], and
   od_init() re-detects dropfile type by matching the filename TAIL
   ("door32.sys"), so the copy must both be short and end that way.
   PID-suffixed so concurrent node sessions never collide. */
static int WriteFixedDoor32Sys(const char *src_path) {
    FILE *in = fopen(src_path, "r");
    FILE *out;
    char line[256];
    int line_no = 0;

    if (!in) return 0;

#ifdef _WIN32
    snprintf(g_fixed_dropfile_path, sizeof(g_fixed_dropfile_path),
        "od%ddoor32.sys", (int)getpid());
#else
    snprintf(g_fixed_dropfile_path, sizeof(g_fixed_dropfile_path),
        "/tmp/od%ddoor32.sys", (int)getpid());
#endif
    out = fopen(g_fixed_dropfile_path, "w");
    if (!out) {
        fclose(in);
        return 0;
    }

    while (fgets(line, sizeof(line), in) != NULL) {
        line_no++;
        if (line_no == 1 || line_no == 2) {
            fputs("0\n", out);
        } else {
            fputs(line, out);
        }
    }

    fclose(in);
    fclose(out);
    return 1;
}

static void FixUpDropFileArgIfNeeded(int argc, char *argv[]) {
    int i;
    for (i = 1; i < argc - 1; i++) {
        if (strcasecmp(argv[i], "-D") == 0 ||
            strcasecmp(argv[i], "-DROPFILE") == 0) {
            if (HasNegativeHandle(argv[i + 1]) &&
                WriteFixedDoor32Sys(argv[i + 1])) {
                argv[i + 1] = g_fixed_dropfile_path;
            }
            return;
        }
    }
}

static AcDoor *g_active_door = NULL;

void ac_set_active_door(AcDoor *door) { g_active_door = door; }
AcDoor *ac_get_active_door(void) { return g_active_door; }

int ac_door_init(AcDoor *d, int argc, char **argv) {
    if (!d) return 0;
    memset(d, 0, sizeof(*d));

    sweep_stale_od_temp_files(".", "intro.ans");
#ifdef _WIN32
    sweep_stale_od_temp_files(".", "door32.sys");
#else
    sweep_stale_od_temp_files("/tmp", "door32.sys");
#endif

    FixUpDropFileArgIfNeeded(argc, argv);
    /* ANetCRAFT links OpenDoors::StaticConsole on Windows (see
       CMakeLists.txt), which defines OD_WINDOWS_CONSOLE -- that makes
       OpenDoor.h's od_parse_cmd_line a macro for
       od_parse_cmd_line_cons(argc, argv), the same (int, char**)
       signature POSIX already uses here. Getting this wrong (linking
       plain OpenDoors::Static on Windows) compiles and links fine but
       refuses to run under a console host at runtime ("requires a
       Windows GUI executable") -- caught on RDQ3 by an actual Wine
       run, not by a clean cross-compile; verify the same way here. */
    od_parse_cmd_line(argc, argv);

    /* Same reasoning as RDQ3/ANetCHESS: local/manual testing (Comm
       Type 0, no real socket) hangs od_init() waiting on carrier/BPS
       negotiation without these. Deliberately NOT DIS_LOCAL_INPUT -- a
       PTY-launched native door's only input path IS local input via
       od_force_local; disabling it silently drops every keypress. */
    od_control.od_disable = DIS_NAME_PROMPT | DIS_CARRIERDETECT |
        DIS_TIMEOUT | DIS_BPS_SETTING;

    od_init();

    if (g_fixed_dropfile_path[0] != '\0') {
        remove(g_fixed_dropfile_path);
    }

    /* Board/menu screens are drawn with explicit cursor positioning;
       OpenDoors' own built-in "Continue? [Y/n/=]" pagination during
       od_send_file() is never wanted here. */
    od_control.od_page_pausing = FALSE;

    /* NO_DOOR_FILE means od_init() found no dropfile at all -- treat
       that as a local test session. */
    d->local = (od_control.od_info_type == NO_DOOR_FILE) ? 1 : 0;
    d->node = (int)od_control.od_node;
    d->cols = 80;
    d->rows = (int)(od_control.user_screen_length
                    ? od_control.user_screen_length : 25);
    d->sec_level = (int)od_control.user_security;
    d->baud = (int)od_control.baud;
    if (od_control.user_name[0]) {
        size_t i;
        for (i = 0; i < sizeof(d->user_name) - 1 && od_control.user_name[i]; ++i)
            d->user_name[i] = od_control.user_name[i];
        d->user_name[i] = 0;
    } else {
        strcpy(d->user_name, "LocalUser");
    }
    /* OpenDoors' od_control has no generic "BBS name" field -- no cfg
       system exists yet in this rewrite (Phase 0), so a fixed fallback
       for now; revisit once ANetCRAFT gets its own cfg file, same as
       RDQ3's rdq3_cfg_bbs_name(). */
    strcpy(d->bbs_name, "ANetBBS");
    if (d->node <= 0) d->node = 1;

    ac_set_active_door(d);
    return 1;
}

void ac_door_close(AcDoor *d) {
    (void)d;
    ac_set_active_door(NULL);
    /* od_exit() is the real teardown call -- see main.c. Nothing to
       flush/close here; OpenDoors owns the transport. */
}

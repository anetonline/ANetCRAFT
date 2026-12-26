/* ANetCRAFT -- the best survivors.
 *
 * data/scores.txt holds one line for each player:
 *     score|days|monsters|goals|won|together|date|name
 * It is rewritten through a temporary file that takes its place in one step,
 * and under a lock, so two players leaving together both count.
 * data/anetcraft-scores.ans is rewritten with it, for a bulletin. */
#include "scores.h"
#include "files.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

#define SCORE_FILE  "data/scores.txt"
#define LOCK_FILE   "data/scores.lock"
#define ANS_FILE    "data/anetcraft-scores.ans"

static void clean_name(char *dst, size_t n, const char *src)
{
    size_t i = 0;
    for (; *src && i + 1 < n; src++) {
        unsigned char c = (unsigned char)*src;
        if (c < 32 || c == 127 || c == 255 || c == '|') continue;
        dst[i++] = (char)c;
    }
    dst[i] = '\0';
    while (i && dst[i - 1] == ' ') dst[--i] = '\0';
    if (!dst[0]) snprintf(dst, n, "Unknown");
}

static int cmp_score(const void *a, const void *b)
{
    long x = ((const Score *)a)->score, y = ((const Score *)b)->score;
    return x < y ? 1 : x > y ? -1 : 0;
}

static int write_list(const Score *list, int n)
{
    char tmp[64];
    FILE *f;
    int i;
    make_dir("data");
    snprintf(tmp, sizeof tmp, "data/scores.%d.tmp", (int)getpid());
    f = fopen(tmp, "w");
    if (!f) return 0;
    for (i = 0; i < n; i++)
        fprintf(f, "%ld|%d|%d|%d|%d|%d|%s|%s\n", list[i].score, list[i].days, list[i].kills, list[i].goals, list[i].won, list[i].together, list[i].date, list[i].name);
    if (fclose(f) != 0) { remove(tmp); return 0; }
    return replace_file(tmp, SCORE_FILE);
}

/* -1: the file is there but can't be read, so it must not be written over */
static int load(Score *list)
{
    FILE *f = fopen(SCORE_FILE, "r");
    char line[256];
    int n = 0;
    if (!f) return errno == ENOENT ? 0 : -1;
    while (n < SCORES_MAX && fgets(line, sizeof line, f)) {
        Score *s = &list[n];
        char *p = line, *field[8];
        int k;
        line[strcspn(line, "\r\n")] = '\0';
        for (k = 0; k < 8; k++) {
            field[k] = p;
            if (k < 7) { p = strchr(p, '|'); if (!p) break; *p++ = '\0'; }
        }
        if (k < 7) continue;
        memset(s, 0, sizeof *s);
        s->score = atol(field[0]); s->days = atoi(field[1]); s->kills = atoi(field[2]);
        s->goals = atoi(field[3]); s->won = atoi(field[4]); s->together = atoi(field[5]);
        snprintf(s->date, sizeof s->date, "%.11s", field[6]);
        clean_name(s->name, sizeof s->name, field[7]);
        if (s->score > 0) n++;
    }
    fclose(f);
    qsort(list, (size_t)n, sizeof *list, cmp_score);
    return n;
}
int scores_load(Score *list) { int n = load(list); return n < 0 ? 0 : n; }

static void write_ans(const Score *list, int n)
{
    FILE *f = fopen(ANS_FILE, "wb");
    int i;
    if (!f) return;
    fputs("\x1b[0m\x1b[2J\x1b[H\r\n", f);
    fputs("  \x1b[1;32m\xDC\xDC\x1b[0;33m\xDB\xDB \x1b[1;37mA N e t C R A F T \x1b[0;33m\xDB\xDB\x1b[1;32m\xDC\xDC  \x1b[0;32mBest Survivors\r\n", f);
    fputs("  \x1b[0;33m", f);
    for (i = 0; i < 70; i++) fputc(0xC4, f);
    fputs("\r\n", f);
    fputs("  \x1b[1;30m##  PLAYER                         SCORE   DAYS  MONSTERS  GOALS\r\n", f);
    for (i = 0; i < n && i < 15; i++)
        fprintf(f, "  %s%2d  %-26.26s %9ld  %5d  %8d  %2d/16%s\r\n",
                i == 0 ? "\x1b[1;33m" : i < 3 ? "\x1b[1;37m" : "\x1b[0;37m",
                i + 1, list[i].name, list[i].score, list[i].days, list[i].kills, list[i].goals, list[i].won ? " \x1b[1;35mGuardian!" : "");
    if (!n) fputs("  \x1b[0;37mNobody yet. The first tree is waiting.\r\n", f);
    fputs("\x1b[0m\r\n", f);
    fclose(f);
}

/* One line for each player: the best they've done.  better: 1 if it beat what
 * they had.  Returns their rank, 0 if they aren't on the board. */
int scores_add(const Score *in, int *better)
{
    Score list[SCORES_MAX + 1], s = *in;
    int n, i, rank = 0, had = 0;
    void *lock;
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    *better = 0;
    if (s.score <= 0) return 0;
    clean_name(s.name, sizeof s.name, in->name);
    if (tm) strftime(s.date, sizeof s.date, "%Y-%m-%d", tm);
    make_dir("data");
    lock = lock_file(LOCK_FILE);
    n = load(list);
    if (n < 0) { unlock_file(lock); return 0; }
    for (i = 0; i < n; i++) if (!strcmp(list[i].name, s.name)) { had = 1; if (s.score > list[i].score) { list[i] = s; *better = 1; } break; }
    if (!had) { list[n++] = s; *better = 1; }
    qsort(list, (size_t)n, sizeof *list, cmp_score);
    if (n > SCORES_MAX) n = SCORES_MAX;
    for (i = 0; i < n; i++) if (!strcmp(list[i].name, s.name)) rank = i + 1;
    if (*better && rank) { if (write_list(list, n)) write_ans(list, n); else rank = 0; }
    unlock_file(lock);
    return rank;
}

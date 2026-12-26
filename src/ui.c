/* ANetCRAFT -- the screens over the game.  See ui.h. */
#include "ui.h"
#include "sim.h"
#include "view.h"
#include "share.h"
#include "snd.h"
#include <stdio.h>
#include <string.h>
#define IDLE_MS (5 * 60 * 1000)

void (*ui_idle)(void);                   /* the world going on behind a window (playing together) */
static int ui_wait_typed(int ms)         /* the same, letters as they were typed */
{
    uint64_t end = term_now() + (uint64_t)ms;
    while (term_online() && term_now() < end) {
        int k = term_key_typed(25);
        if (k != KEY_NONE) return k;
        snd_poll();
        if (ui_idle) { ui_idle(); if (G.over) return KEY_ESC; }
    }
    return KEY_NONE;
}
int ui_wait_key(int ms)
{
    uint64_t end = term_now() + (uint64_t)ms;
    int alive = !G.over;
    for (;;) {
        int k, step = ui_idle ? 25 : 250;
        int64_t left = (int64_t)(end - term_now());
        if (left <= 0 || !term_online()) return KEY_NONE;
        snd_poll();                      /* keeps the music going round */
        if (!ui_idle) snd_idle();
        k = term_key(left > step ? step : (int)left);
        if (k != KEY_NONE) return k;
        if (ui_idle) { ui_idle(); if (alive && G.over) return KEY_ESC; }      /* something got you: the window closes */
    }
}
/* a line of text at the bottom of the screen; 0: thought better of it */
int ui_line(const char *ask, char *out, int max)
{
    int n = 0, x = 2 + (int)strlen(ask) + 1;
    out[0] = 0;
    for (;;) {
        int k;
        scr_fill(1, 22, 80, 1, ' ', ATTR(WHITE, BLUE));
        scr_put(2, 22, ask, ATTR(YELLOW, BLUE));
        scr_printf(x, 22, ATTR(WHITE, BLUE), "%s_", out);
        scr_flush();
        k = ui_wait_typed(60000);
        if (k == KEY_NONE || k == KEY_ESC) return 0;
        if (k == KEY_ENTER) return n > 0;
        if (k == KEY_BKSP) { if (n) out[--n] = 0; }
        else if (k >= 32 && k < 127 && n < max - 1 && x + n < 78) { out[n++] = (char)k; out[n] = 0; }
    }
}
static void window(int x, int y, int w, int h, const char *title)
{
    scr_fill(x, y, w, h, ' ', ATTR(GRAY, BLACK));
    scr_box(x, y, w, h, ATTR(BROWN, BLACK), title);
}
int ui_yes(const char *title, const char *line)
{
    int w = (int)strlen(line) + 8, x, k;
    if (w < 34) w = 34;
    x = (80 - w) / 2 + 1;
    window(x, 8, w, 7, title);
    scr_put(x + 4, 10, line, ATTR(WHITE, BLACK));
    scr_put(x + 4, 12, "Y yes    N no", ATTR(YELLOW, BLACK));
    scr_flush();
    do k = ui_wait_key(IDLE_MS); while (k != 'Y' && k != 'N' && k != KEY_ESC && k != KEY_NONE && k != KEY_ENTER);
    return k == 'Y' || k == KEY_ENTER;
}

static void slot(int x, int y, const Slot *s, int on, int held)
{
    int bg = on ? BLUE : BLACK;
    scr_put(x, y, "[     ]", ATTR(on ? YELLOW : held ? LCYAN : DGRAY, bg));
    if (!s->id) return;
    view_icon(x + 1, y, s->id, ATTR(item_color(s->id), bg));
    if (item_stack(s->id) > 1) scr_printf(x + 3, y, ATTR(WHITE, bg), "%d", s->n);
}
static int step_key(int *k)              /* W A S D as arrows */
{
    if (*k == 'W') *k = KEY_UP; else if (*k == 'S') *k = KEY_DOWN; else if (*k == 'A') *k = KEY_LEFT; else if (*k == 'D') *k = KEY_RIGHT;
    return *k;
}
static void put_down(Slot *hand, Slot *s, int one)       /* what's in the hand onto a slot */
{
    int most = item_stack(hand->id), k;
    if (s->id && s->id != hand->id) { if (!one) { Slot t = *s; *s = *hand; *hand = t; } return; }
    k = one ? 1 : hand->n;
    if (s->n + k > most) k = most - s->n;
    if (k <= 0) return;
    s->id = hand->id; s->n = (unsigned char)(s->n + k); hand->n = (unsigned char)(hand->n - k);
    if (!hand->n) hand->id = 0;
}

/* the pack, and under it a chest if one is open */
static void grid(Chest *c, const char *title)
{
    int sel = G.p.sel, n = c ? SLOTS + CHEST_SLOTS : SLOTS, k, i, h = c ? 17 : 13, cx = c ? c->x : 0, cy = c ? c->y : 0, quit = 0;
    Slot hand = { 0, 0 };
    while (!quit) {
        Slot *cur = sel < SLOTS ? &G.p.s[sel] : &c->s[sel - SLOTS];
        window(5, 3, 72, h, title);
        for (i = 0; i < n; i++) slot(7 + i % 9 * 7 + i % 9 / 9, (i < HOTBAR ? 5 : i < SLOTS ? 6 + i / 9 : 8 + i / 9), i < SLOTS ? &G.p.s[i] : &c->s[i - SLOTS], i == sel, i == G.p.sel);
        if (c) scr_put(7, 11, "In the chest:", ATTR(DGRAY, BLACK));
        scr_printf(7, h - 1, ATTR(WHITE, BLACK), "%s", cur->id ? item_name(cur->id) : "");
        if (item_food(cur->id)) scr_printf(34, h - 1, ATTR(GRAY, BLACK), "food: %d", item_food(cur->id));
        else if (item_armor(cur->id)) scr_printf(34, h - 1, ATTR(GRAY, BLACK), "stops %d%% of a blow", item_armor(cur->id));
        else if (item_tool(cur->id, NULL)) scr_printf(34, h - 1, ATTR(GRAY, BLACK), "hits for %d", item_damage(cur->id));
        if (hand.id) scr_printf(7, h, ATTR(YELLOW, BLACK), "Moving: %d %s", hand.n, item_name(hand.id));
        scr_put(7, h + 1, c ? "Enter pick up/put down  Space put one  T to the other side  Esc close" : "Enter pick up/put down  Space put one  1-9 to the hotbar  Esc close", ATTR(DGRAY, BLACK));
        scr_flush();
        k = ui_wait_key(IDLE_MS); step_key(&k);
        share_lock();
        if (c && (c->x != cx || c->y != cy)) { c = NULL; quit = 1; }       /* somebody took the chest away */
        else if (k == KEY_LEFT) sel = sel % 9 ? sel - 1 : sel + 8;
        else if (k == KEY_RIGHT) sel = sel % 9 < 8 ? sel + 1 : sel - 8;
        else if (k == KEY_UP) sel = (sel + n - 9) % n;
        else if (k == KEY_DOWN) sel = (sel + 9) % n;
        else if (k == KEY_ENTER) { if (hand.id) put_down(&hand, cur, 0); else { hand = *cur; cur->id = cur->n = 0; } }
        else if (k == ' ' && hand.id) put_down(&hand, cur, 1);
        else if (k == ' ' && cur->n > 1) { hand.id = cur->id; hand.n = (unsigned char)(cur->n / 2); cur->n = (unsigned char)(cur->n - hand.n); }     /* half of a pile */
        else if (k >= '1' && k <= '9') { Slot t = G.p.s[k - '1']; G.p.s[k - '1'] = *cur; *cur = t; }
        else if (k == 'T' && c && cur->id && !hand.id) {
            if (sel >= SLOTS) { int left = inv_add(cur->id, cur->n); cur->n = (unsigned char)left; if (!left) cur->id = 0; }
            else for (i = 0; i < CHEST_SLOTS && cur->id; i++) if (!c->s[i].id || c->s[i].id == cur->id) put_down(cur, &c->s[i], 0);
        } else if (k == KEY_ESC || k == KEY_NONE || k == 'I' || k == 'E' || k == 'Q') quit = 1;
        share_unlock();
    }
    share_lock();
    if (hand.id) {                       /* back where there is room: it came from here, so there is */
        int left = inv_add(hand.id, hand.n);
        for (i = 0; i < CHEST_SLOTS && c && left; i++) if (!c->s[i].id) { c->s[i].id = hand.id; c->s[i].n = (unsigned char)left; left = 0; }
    }
    share_unlock();
}
void ui_pack(void) { grid(NULL, "YOUR PACK"); }
void ui_chest(int x, int y) { Chest *c; share_lock(); c = chest_at(x, y, 1); share_unlock(); if (c) grid(c, "CHEST"); }

void ui_craft(void)
{
    static int at = 0;
    int list[80], n, i, k, top = 0, pass;
    for (;;) {
        int table = station_near(ST_TABLE), fire = station_near(ST_FURNACE);
        for (n = 0, pass = 0; pass < 2; pass++) for (i = 0; i < RECIPES && n < 80; i++) if (can_craft(i) == !pass) list[n++] = i;      /* what you can make comes first */
        if (at >= n) at = n - 1;
        if (at < top) top = at;
        if (at > top + 12) top = at - 12;
        window(3, 2, 76, 19, "CRAFTING");
        for (i = top; i < n && i < top + 13; i++) {
            const Recipe *r = &RECIPE[list[i]];
            int y = 4 + i - top, ok = can_craft(list[i]), bg = i == at ? BLUE : BLACK, x = 36, j;
            scr_fill(5, y, 72, 1, ' ', ATTR(GRAY, bg));
            view_icon(5, y, r->out, ATTR(item_color(r->out), bg));
            scr_printf(8, y, ATTR(ok ? WHITE : DGRAY, bg), r->n > 1 ? "%s x%d" : "%s", item_name(r->out), r->n);
            scr_put(28, y, r->station == ST_TABLE ? "table" : r->station == ST_FURNACE ? "furnace" : "", ATTR(r->station == ST_NONE || station_near(r->station) ? GREEN : RED, bg));
            for (j = 0; j < 3 && r->in[j].id; j++) {
                char t[48];
                int have = inv_count(r->in[j].id);
                snprintf(t, sizeof t, "%d %s (%d)", r->in[j].n, item_name(r->in[j].id), have);
                scr_put(x, y, t, ATTR(have >= r->in[j].n || G.p.creative ? LGREEN : ok ? GRAY : LRED, bg));
                x += (int)strlen(t) + 2;
            }
        }
        scr_printf(5, 18, ATTR(YELLOW, BLACK), "%-70.70s", g_msg_t > 0 ? g_msg : !table && !fire ? "Place a crafting table, and stand near it, to make tools." : "");
        scr_put(5, 19, "Up / Down choose   Enter make it   X make as many as you can   Esc close", ATTR(DGRAY, BLACK));
        scr_flush();
        k = ui_wait_key(IDLE_MS); step_key(&k);
        g_msg_t = 0;
        if (k == KEY_UP) at = (at + n - 1) % n;
        else if (k == KEY_DOWN) at = (at + 1) % n;
        else if (k == KEY_LEFT) at = at > 12 ? at - 12 : 0;
        else if (k == KEY_RIGHT) at = at + 12 < n ? at + 12 : n - 1;
        else if (k == KEY_ENTER || k == ' ' || k == 'X') {
            int r = list[at], times = 0;
            if (!can_craft(r)) { say(station_near(RECIPE[r].station) ? "You don't have what that takes (shown in red)." : RECIPE[r].station == ST_TABLE ? "That takes a crafting table nearby." : "That takes a furnace nearby."); continue; }
            share_lock();
            while (craft(r) && k == 'X' && ++times < 64 && !G.p.creative) ;
            share_unlock();
            for (pass = 0, n = 0; pass < 2; pass++) for (i = 0; i < RECIPES; i++) if (can_craft(i) == !pass) { if (i == r) at = n; n++; }       /* stay on it */
        } else if (k == KEY_ESC || k == KEY_NONE || k == 'C' || k == 'E' || k == 'Q') return;
    }
}

static const char *const HELP[][17] = {
  { "CONTROLS",
    "A D          walk (tap for one step, hold to keep going)",
    "W or Space   jump, swim up, climb a ladder",
    "S            down a ladder, dive",
    "Arrow keys   move the [ ] cursor: that's where you dig and build",
    "F            dig, or hit what's in front of you (hold it down)",
    "P            place what's in your hand, pour, hoe, or plant seeds",
    "E            use: open a chest or door, sleep, eat, put on armor",
    "1 - 9        choose what's in your hand",
    "I  C         your pack, and crafting",
    "T            talk, when you play together",
    "V  M  N      the next display; music and sound on or off",
    "G            your goals and score",
    "Q            save, and back to the menu", "",
    "In a hole? Jump and place a block under your feet.", 0 },
  { "THE FIRST DAY",
    "1. Dig into a tree (F). Logs make planks, planks make sticks.",
    "2. Make a crafting table, place it (P), and stay near it.",
    "3. Make a wood pickaxe. Stone gives cobblestone: better tools.",
    "4. Coal and sticks make torches. Monsters appear in the dark, and",
    "   torchlight keeps them away.",
    "5. A furnace turns iron ore into iron, sand into glass, and cooks.",
    "6. Three wool and three planks make a bed: sleep through the night,",
    "   and wake there if you die.", "",
    "A better pickaxe is not only quicker: iron takes stone, gold and",
    "diamond take iron, and obsidian takes diamond.", "",
    "Health comes back by itself while you're well fed.", 0 },
  { "CREATURES",
    "Cows, sheep   meat, and wool from sheep.", "",
    "Zombie        slow and stubborn. Sunlight burns it.",
    "Skeleton      shoots arrows. Get behind a wall, or get close.",
    "Creeper       hisses and flashes, then explodes. Back off!",
    "Spider        quick, jumps, and climbs walls.", "",
    "Nights are dangerous on the surface. Dark caves always are.", "",
    "Deep below, past the lava, lies the Guardian's hall. It wakes when",
    "you walk in. Bring diamond, armor, food and a bow. Beat it, and you",
    "have won ANetCRAFT - and can go on building for as long as you like.", 0 },
  { "TOGETHER",
    "Playing together puts you in the one world this BBS shares. Whoever",
    "is on another node at the same time is in it with you, up to eight.", "",
    "What you build stays. Your pack is your own, but chests are open to",
    "all, so mind where you leave your diamonds.", "",
    "T             says something to everyone in the world",
    "Sleeping      brings the morning once everybody sleeps",
    "The Guardian  counts for everyone who stood there when it fell. It",
    "              rises again a day later.", "",
    "You can't hurt each other, but time doesn't stop while you look into",
    "your pack.", 0 },
};
void ui_help(void)
{
    int page = 0, k, i, pages = sizeof HELP / sizeof HELP[0];
    for (;;) {
        window(4, 2, 74, 19, HELP[page][0]);
        for (i = 1; i < 17 && HELP[page][i]; i++) scr_put(7, 3 + i, HELP[page][i], ATTR(GRAY, BLACK));
        scr_printf(7, 19, ATTR(DGRAY, BLACK), "Page %d of %d    Left / Right: more    any other key: back", page + 1, pages);
        scr_flush();
        k = ui_wait_key(IDLE_MS); step_key(&k);
        if (k == KEY_RIGHT || k == ' ') page = (page + 1) % pages;
        else if (k == KEY_LEFT) page = (page + pages - 1) % pages;
        else return;
    }
}

void ui_goals(void)
{
    int i, n = 0;
    window(4, 2, 74, 19, "GOALS");
    for (i = 0; i < DONE_COUNT; i++) {
        int got = (G.done >> i & 1) != 0, x = 7 + i / 8 * 36, y = 4 + i % 8;
        n += got;
        scr_putc(x, y, got ? 0xFB : 0xFA, ATTR(got ? LGREEN : DGRAY, BLACK));
        scr_printf(x + 2, y, ATTR(got ? WHITE : GRAY, BLACK), "%-24s", DONE_NAME[i]);
        scr_printf(x + 27, y, ATTR(got ? YELLOW : DGRAY, BLACK), "%5d", DONE_POINTS[i]);
    }
    scr_printf(7, 14, ATTR(WHITE, BLACK), "Reached %d of %d    Day %d    Monsters beaten %d    Deaths %d", n, DONE_COUNT, G.p.played / DAY_TICKS + 1, G.kills, G.deaths);
    scr_printf(7, 16, ATTR(YELLOW, BLACK), "Score %d", score());
    scr_put(20, 16, "(10 for each monster, 50 for each day, and the goals)", ATTR(DGRAY, BLACK));
    scr_put(7, 19, "Any key: back", ATTR(DGRAY, BLACK));
    scr_flush();
    ui_wait_key(IDLE_MS);
}

void ui_victory(void)
{
    uint64_t quiet = term_now() + 1500;
    window(10, 4, 62, 15, "VICTORY");
    scr_put(24, 6, "THE GUARDIAN HAS FALLEN!", ATTR(LMAGENTA, BLACK));
    scr_put(14, 8, "The hall below the lava is still. You came to this world", ATTR(WHITE, BLACK));
    scr_put(14, 9, "with empty hands, and now its heart is yours.", ATTR(WHITE, BLACK));
    scr_printf(14, 11, ATTR(GRAY, BLACK), "It took you %d day%s and %d death%s.", G.p.played / DAY_TICKS + 1, G.p.played < DAY_TICKS ? "" : "s", G.deaths, G.deaths == 1 ? "" : "s");
    scr_printf(14, 12, ATTR(GRAY, BLACK), "You beat %d monsters.", G.kills);
    scr_printf(14, 14, ATTR(YELLOW, BLACK), "Score %d", score());
    scr_put(14, 16, "The world is still yours to build in.   Enter: go on", ATTR(LGREEN, BLACK));
    scr_flush();
    while (term_online()) { int k = ui_wait_key(IDLE_MS); if (k == KEY_NONE || (term_now() > quiet && (k == KEY_ENTER || k == KEY_ESC))) return; }
}

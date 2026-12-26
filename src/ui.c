#include "../include/ui.h"
#include "../include/mining.h"
#include "../include/anetcraft.h"
#include <stdio.h>
#include <string.h>

#define TOTAL_SLOTS (HOTBAR_N + INV_ROWS * INV_COLS)

void ac_ui_init(AcUiState *ui) {
    ui->mode = UI_GAME;
    ui->cursor = 0;
    ui->help_page = 0;
    ui->confirmed_quit = 0;
}

static const AcSlot *slot_at_const(const AcPlayer *p, int i) {
    if (i < HOTBAR_N) return &p->hot[i];
    i -= HOTBAR_N;
    return &p->inv[i / INV_COLS][i % INV_COLS];
}

static void draw_slot(int row, int col, const AcSlot *s, int selected) {
    char label[16];
    if (s->id == 0) snprintf(label, sizeof(label), "  .   ");
    else snprintf(label, sizeof(label), " %c x%-2d", ac_item_char(s->id), s->count);
    ac_doutf("\x1b[%d;%dH\x1b[0;%s%d;%dm[%s]", row, col,
              selected ? "1;" : "", selected ? 30 : 37, selected ? 47 : 40, label);
}

static void draw_inventory(const AcPlayer *p, int cursor) {
    int i;
    ac_doutf("\x1b[2;1H\x1b[0;1;37;44m\x1b[2K Inventory -- arrows move, Enter swaps into hotbar slot %d, I/Esc closes ",
              p->hot_sel + 1);
    ac_doutf("\x1b[4;3H\x1b[0;1;33;40mHotbar:");
    for (i = 0; i < HOTBAR_N; i++)
        draw_slot(6, 3 + i * 9, slot_at_const(p, i), cursor == i);
    ac_doutf("\x1b[8;3H\x1b[0;1;33;40mBackpack:");
    {
        int r, c;
        for (r = 0; r < INV_ROWS; r++)
            for (c = 0; c < INV_COLS; c++) {
                int idx = HOTBAR_N + r * INV_COLS + c;
                draw_slot(10 + r * 2, 3 + c * 9, slot_at_const(p, idx), cursor == idx);
            }
    }
    {
        const AcSlot *sel = slot_at_const(p, cursor);
        ac_doutf("\x1b[18;3H\x1b[0;37;40m\x1b[2KSelected: %s",
                  sel->id ? ac_item_name(sel->id) : "(empty)");
    }
    for (i = 19; i <= 21; i++) ac_doutf("\x1b[%d;1H\x1b[2K", i);
}

static void draw_crafting(const AcPlayer *p, const AcWorld *w, int cursor) {
    int near_bench = ac_near_bench(w, ac_player_bx(p), ac_player_by(p));
    int i;
    ac_doutf("\x1b[2;1H\x1b[0;1;37;44m\x1b[2K Crafting -- arrows select, Enter crafts, C/Esc closes %s",
              near_bench ? " (near a crafting table)" : "");
    for (i = 0; i < AC_NUM_RECIPES && i < 18; i++) {
        const AcRecipe *r = &AC_RECIPES[i];
        char ingr[48];
        int n = 0, k;
        ingr[0] = 0;
        for (k = 0; k < r->n_ingr; k++) {
            char part[24];
            int have = ac_player_count(p, r->ingr[k].id);
            snprintf(part, sizeof(part), "%s%s x%d(%d)", k ? ", " : "",
                      ac_item_name(r->ingr[k].id), r->ingr[k].need, have);
            n += snprintf(ingr + n, sizeof(ingr) - (size_t)n, "%s", part);
            if (n >= (int)sizeof(ingr)) break;
        }
        ac_doutf("\x1b[%d;3H\x1b[0;%s%d;%dm\x1b[2K%c %-16s x%-2d needs %-38s%s",
                  4 + i, i == cursor ? "1;" : "", i == cursor ? 30 : 37,
                  i == cursor ? 47 : 40, i == cursor ? '>' : ' ',
                  ac_item_name(r->result), r->count, ingr,
                  r->bench ? " [bench]" : "");
    }
}

/* Real gap reported live (2026-09-25, same day/ask as the ANetBBS
 * built-in game's own in-game help): the old help was five terse
 * lines covering only the basic controls -- nothing about survival,
 * mobs, tools, the level/Guardian progression, or multiplayer, even
 * though every one of those is a real, shipped system. Paginated to
 * fit the viewport (rows 2-21, VIEW_H=20) with real headroom: title
 * (row 2) + page indicator (row 3) + separator (row 4) leaves 16
 * content rows, and AC_HELP_PAGE_LINE_BUDGET below is enforced by
 * anetcraft_help_page_sizing_test.py rather than trusted by eye --
 * the same discipline the ANetBBS side's HELP_PAGES used. */
#define AC_HELP_PAGE_LINE_BUDGET 16
typedef struct {
    const char *title;
    const char *lines[AC_HELP_PAGE_LINE_BUDGET];
    int n_lines;
} AcHelpPage;

static const AcHelpPage AC_HELP_PAGES[] = {
    { "CONTROLS", {
        "A / D          Move left / right",
        "W / Space      Jump",
        "S              Crouch / swim down",
        "Arrow keys     Move the mining/placing cursor",
        "F              Mine a block, or attack a mob under the cursor",
        "P              Place your held item",
        "E              Eat your held item (if it's food)",
        "1-9            Select a hotbar slot",
        "I              Open/close your inventory",
        "C              Open/close the crafting menu",
        "?              Open/close this help -- Left/Right or Space to page",
        "Q              Quit -- asks to confirm, then returns to the main menu",
    }, 12 },
    { "SURVIVAL, HEALTH & DEATH", {
        "Survival mode: you start with nothing and must gather, craft, and",
        "fight your way up through better tools and gear.",
        "",
        "Health drops from mob attacks and starvation, and regenerates",
        "slowly over time.",
        "",
        "Hunger drains slowly as you play. Once empty, it starts costing",
        "you health instead -- eat food to refill it.",
        "",
        "If your health reaches zero, you respawn at your starting point",
        "with full health and hunger, keeping everything you're carrying",
        "-- death costs you a trip back, not your items.",
        "",
        "Creative mode: unlimited materials, free flight, instant block",
        "breaking, no hunger or death.",
    }, 15 },
    { "MINING, TOOLS & CRAFTING", {
        "Hold F over a block within reach to mine it. Different tools",
        "mine different materials much faster -- the right tool for the",
        "block matters.",
        "",
        "Tool tiers, weakest to strongest: Wood -> Stone -> Iron ->",
        "Diamond. Each tier mines faster and, as a weapon, hits harder.",
        "",
        "Crafting Tables (place one, then stand near it) unlock tools",
        "and weapons. A few basics (planks, sticks, torches) can be",
        "crafted anywhere, no table needed.",
        "",
        "Ore reveals itself as you dig deeper: coal near the surface,",
        "iron a bit deeper, gold deeper still, and diamond deepest of",
        "all.",
    }, 13 },
    { "MOBS & COMBAT", {
        "Passive:",
        "  Cow          Wanders peacefully, drops meat when defeated.",
        "",
        "Hostile (mostly at night and underground):",
        "  Zombie       Chases and attacks on contact.",
        "  Skeleton     Keeps its distance, drops bones.",
        "  Creeper      Arms a fuse if you stay close, then explodes --",
        "               damages you and clears nearby blocks. Back off!",
        "",
        "The capstone encounter:",
        "  Guardian     A one-time, much tougher fight that appears once",
        "               you reach The Depths with a diamond pickaxe and",
        "               sword ever crafted. Defeating it is the game's",
        "               win condition.",
    }, 14 },
    { "LEVELS & THE GUARDIAN", {
        "ANetCRAFT's world is organized into four depth-tiered levels.",
        "A banner announces the first time you reach each one:",
        "",
        "  1. Surface        Gather wood, craft your first tools,",
        "                     survive your first night.",
        "  2. Shallow Caves   Coal and iron ore, real hostile-mob",
        "                     pressure.",
        "  3. Deep Caves      Gold and diamond ore, tougher mobs.",
        "  4. The Depths      The deepest, most dangerous layer.",
        "",
        "Reach The Depths with a diamond pickaxe and diamond sword ever",
        "crafted, and the Guardian appears nearby. Defeat it, and",
        "you've conquered ANetCRAFT -- or keep building; there's no",
        "wrong way to play.",
    }, 13 },
    { "MULTIPLAYER", {
        "Two players can share one world in real time from the main",
        "menu:",
        "",
        "  H  Host Multiplayer   Starts a fresh shared survival world.",
        "  J  Join Multiplayer   Connects to whoever's currently",
        "                         hosting (same save directory).",
        "",
        "The host runs the actual simulation; the guest sees and acts",
        "in the same live world, rendered in a different color.",
        "",
        "Hosting from a continued save, or in Creative mode, is",
        "available via the -mp host command-line flag instead of the",
        "menu.",
    }, 12 },
};
#define AC_NUM_HELP_PAGES ((int)(sizeof(AC_HELP_PAGES) / sizeof(AC_HELP_PAGES[0])))

static void draw_help(int page) {
    const AcHelpPage *hp;
    int i;
    if (page < 0) page = 0;
    if (page >= AC_NUM_HELP_PAGES) page = AC_NUM_HELP_PAGES - 1;
    hp = &AC_HELP_PAGES[page];

    ac_doutf("\x1b[2;1H\x1b[0;1;37;44m\x1b[2K Help -- %s", hp->title);
    ac_doutf("\x1b[3;3H\x1b[0;1;30;40m\x1b[2KPage %d/%d -- Left/Right or Space to page, ? or Esc to close",
              page + 1, AC_NUM_HELP_PAGES);
    ac_doutf("\x1b[4;3H\x1b[0;1;30;40m\x1b[2K--------------------------------------------------------------------");
    for (i = 0; i < hp->n_lines; i++)
        ac_doutf("\x1b[%d;3H\x1b[0;37;40m\x1b[2K%s", 5 + i, hp->lines[i]);
    for (i = 5 + hp->n_lines; i <= 21; i++)
        ac_doutf("\x1b[%d;1H\x1b[2K", i);
}

static void draw_confirm_quit(void) {
    ac_doutf("\x1b[2;1H\x1b[0;1;37;41m\x1b[2K Quit to the main menu?");
    ac_doutf("\x1b[4;3H\x1b[0;37;40m\x1b[2KYour progress will be saved.");
    ac_doutf("\x1b[6;3H\x1b[0;1;32mY\x1b[0;37mes    \x1b[0;1;31mN\x1b[0;37mo\x1b[0m");
    {
        int r;
        for (r = 7; r <= 21; r++) ac_doutf("\x1b[%d;1H\x1b[2K", r);
    }
}

void ac_ui_draw(const AcUiState *ui, const AcPlayer *p, const AcWorld *w) {
    switch (ui->mode) {
        case UI_INVENTORY:    draw_inventory(p, ui->cursor); break;
        case UI_CRAFTING:     draw_crafting(p, w, ui->cursor); break;
        case UI_HELP:          draw_help(ui->help_page); break;
        case UI_CONFIRM_QUIT:  draw_confirm_quit(); break;
        case UI_GAME: default: break;
    }
}

static char g_ui_msg[80];

const char *ac_ui_handle_key(AcUiState *ui, AcPlayer *p, const AcWorld *w, AcKeyEvent ev) {
    g_ui_msg[0] = 0;

    if (ui->mode == UI_INVENTORY) {
        if (ev.kind == AC_KEY_LEFT && ui->cursor % 9 > 0) ui->cursor--;
        else if (ev.kind == AC_KEY_RIGHT && ui->cursor % 9 < 8) ui->cursor++;
        else if (ev.kind == AC_KEY_UP && ui->cursor >= 9) ui->cursor -= 9;
        else if (ev.kind == AC_KEY_DOWN && ui->cursor + 9 < TOTAL_SLOTS) ui->cursor += 9;
        else if (ev.kind == AC_KEY_ENTER) {
            AcSlot tmp = p->hot[p->hot_sel];
            AcSlot *cur = (ui->cursor < HOTBAR_N) ? &p->hot[ui->cursor]
                        : &p->inv[(ui->cursor - HOTBAR_N) / INV_COLS][(ui->cursor - HOTBAR_N) % INV_COLS];
            p->hot[p->hot_sel] = *cur;
            *cur = tmp;
            snprintf(g_ui_msg, sizeof(g_ui_msg), "Swapped.");
        } else if (ev.kind == AC_KEY_CHAR && (ev.ch == 'i' || ev.ch == 'I')) {
            ui->mode = UI_GAME;
        } else if (ev.kind == AC_KEY_ESCAPE) {
            ui->mode = UI_GAME;
        }
        return g_ui_msg[0] ? g_ui_msg : NULL;
    }

    if (ui->mode == UI_CRAFTING) {
        if (ev.kind == AC_KEY_UP && ui->cursor > 0) ui->cursor--;
        else if (ev.kind == AC_KEY_DOWN && ui->cursor < AC_NUM_RECIPES - 1) ui->cursor++;
        else if (ev.kind == AC_KEY_ENTER) {
            int overflow = 0;
            if (ac_craft(p, w, ui->cursor, &overflow)) {
                if (overflow)
                    snprintf(g_ui_msg, sizeof(g_ui_msg), "Crafted, but %d overflowed and was lost!", overflow);
                else
                    snprintf(g_ui_msg, sizeof(g_ui_msg), "Crafted %s.", ac_item_name(AC_RECIPES[ui->cursor].result));
            } else {
                snprintf(g_ui_msg, sizeof(g_ui_msg), "Can't craft that (missing materials or no bench nearby).");
            }
        } else if (ev.kind == AC_KEY_CHAR && (ev.ch == 'c' || ev.ch == 'C')) {
            ui->mode = UI_GAME;
        } else if (ev.kind == AC_KEY_ESCAPE) {
            ui->mode = UI_GAME;
        }
        return g_ui_msg[0] ? g_ui_msg : NULL;
    }

    if (ui->mode == UI_HELP) {
        if (ev.kind == AC_KEY_LEFT) {
            if (ui->help_page > 0) ui->help_page--;
        } else if (ev.kind == AC_KEY_RIGHT) {
            if (ui->help_page < AC_NUM_HELP_PAGES - 1) ui->help_page++;
        } else if (ev.kind == AC_KEY_CHAR && ev.ch == ' ') {
            if (ui->help_page < AC_NUM_HELP_PAGES - 1) ui->help_page++;
        } else if (ev.kind == AC_KEY_CHAR && ev.ch == '?') {
            ui->mode = UI_GAME;
        } else if (ev.kind == AC_KEY_ESCAPE) {
            ui->mode = UI_GAME;
        }
        return NULL;
    }

    /* Real gap reported live (2026-09-25): Q used to quit instantly and
       unconditionally -- a single mistyped key (reported case: meaning
       to hit W) silently ended the whole session with no chance to
       change your mind. main() now routes Q into this mode instead of
       quitting directly; only Y sets confirmed_quit, which main()'s own
       loop turns into an actual (still autosaving) quit -- back to the
       main menu, not a full door exit, per that same report. */
    if (ui->mode == UI_CONFIRM_QUIT) {
        if (ev.kind == AC_KEY_CHAR && (ev.ch == 'y' || ev.ch == 'Y')) {
            ui->confirmed_quit = 1;
        } else if (ev.kind == AC_KEY_CHAR && (ev.ch == 'n' || ev.ch == 'N')) {
            ui->mode = UI_GAME;
        } else if (ev.kind == AC_KEY_ESCAPE) {
            ui->mode = UI_GAME;
        }
        return NULL;
    }

    return NULL;
}

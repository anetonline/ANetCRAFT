/* Modal overlay UI -- inventory grid, crafting menu, help screen.
 * Ported from ANetCraftGame.cs's overlay block (inventory/crafting UI
 * flow). Each overlay takes over key handling for its own duration
 * (arrow keys navigate instead of moving the player, Enter acts,
 * Escape/the same hotkey that opened it closes it) but the underlying
 * tick loop keeps running -- carrier loss is still checked every tick
 * even while an overlay is open. */
#ifndef ANETCRAFT_UI_H
#define ANETCRAFT_UI_H

#include "player.h"
#include "world.h"
#include "input.h"

typedef enum {
    UI_GAME,
    UI_INVENTORY,
    UI_CRAFTING,
    UI_HELP,
    UI_CONFIRM_QUIT
} AcUiMode;

typedef struct {
    AcUiMode mode;
    int cursor;   /* flat slot index (0..HOTBAR_N+INV_ROWS*INV_COLS-1) for
                     inventory mode; recipe index for crafting mode */
    int help_page;
    /* Set by ac_ui_handle_key() when Y is pressed in UI_CONFIRM_QUIT --
       main()'s own loop owns the actual `quit` flag (it also has to
       trigger the save-on-quit path), so this is the handoff signal
       rather than ac_ui_handle_key() reaching into main()'s locals
       directly. main() clears it back to 0 once consumed. */
    int confirmed_quit;
} AcUiState;

void ac_ui_init(AcUiState *ui);

/* Draws the current overlay (a no-op in UI_GAME). Row 2 downward,
 * matching the world viewport's own area, so the overlay fully covers
 * it while open. */
void ac_ui_draw(const AcUiState *ui, const AcPlayer *p, const AcWorld *w);

/* Handles one input event while an overlay is open. Returns a status
 * message to show (points into a static buffer, valid until the next
 * call), or NULL if nothing worth announcing happened. */
const char *ac_ui_handle_key(AcUiState *ui, AcPlayer *p, const AcWorld *w,
                              AcKeyEvent ev);

#endif /* ANETCRAFT_UI_H */

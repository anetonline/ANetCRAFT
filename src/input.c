#include "../include/input.h"
#include "OpenDoor.h"

typedef enum {
    ST_NORMAL,
    ST_GOT_ESC,
    ST_GOT_BRACKET,
    ST_GOT_O
} AcInputState;

static AcInputState g_state = ST_NORMAL;

/* Safety cap on raw bytes drained in one ac_input_poll() call -- a
 * flood of input (or a misbehaving client) must never stall the tick
 * loop indefinitely. Comfortably above anything a real escape sequence
 * or a fast typist's burst needs. */
#define MAX_RAW_PER_POLL 128

static void feed_byte(unsigned char b, AcKeyEvent *out, int max_events, int *n) {
    switch (g_state) {
        case ST_NORMAL:
            if (b == 0x1b) {
                g_state = ST_GOT_ESC;
            } else if (b == 0x0d || b == 0x0a) {
                if (*n < max_events) { out[*n].kind = AC_KEY_ENTER; out[*n].ch = '\n'; (*n)++; }
            } else if (b == 0x08 || b == 0x7f) {
                if (*n < max_events) { out[*n].kind = AC_KEY_BACKSPACE; (*n)++; }
            } else if (b >= 0x20 && b < 0x7f) {
                if (*n < max_events) { out[*n].kind = AC_KEY_CHAR; out[*n].ch = (char)b; (*n)++; }
            }
            /* other control bytes (telnet negotiation leftovers, etc)
               are silently dropped -- same posture as the original
               C# KeyParser. */
            break;

        case ST_GOT_ESC:
            if (b == '[') {
                g_state = ST_GOT_BRACKET;
            } else if (b == 'O') {
                g_state = ST_GOT_O;
            } else {
                /* Lone ESC (or an escape form this parser doesn't
                   know) -- report it as ESCAPE and reset. */
                g_state = ST_NORMAL;
                if (*n < max_events) { out[*n].kind = AC_KEY_ESCAPE; (*n)++; }
            }
            break;

        case ST_GOT_BRACKET:
        case ST_GOT_O:
            g_state = ST_NORMAL;
            switch (b) {
                case 'A': if (*n < max_events) { out[*n].kind = AC_KEY_UP;    (*n)++; } break;
                case 'B': if (*n < max_events) { out[*n].kind = AC_KEY_DOWN;  (*n)++; } break;
                case 'C': if (*n < max_events) { out[*n].kind = AC_KEY_RIGHT; (*n)++; } break;
                case 'D': if (*n < max_events) { out[*n].kind = AC_KEY_LEFT;  (*n)++; } break;
                default: break; /* unrecognized sequence tail -- drop */
            }
            break;
    }
}

int ac_input_poll(AcKeyEvent *out, int max_events) {
    int n = 0;
    int raw_count = 0;

    while (od_key_pending() && raw_count < MAX_RAW_PER_POLL) {
        char k = od_get_key(FALSE);
        raw_count++;

        if (k == 0) {
            /* Real DOS-BIOS-style 2-byte extended scan code (some
               serial/COM-port callers deliver these instead of raw
               ANSI escape bytes) -- resolve directly via OpenDoors'
               own OD_KEY_* constants, bypassing the ESC state machine
               entirely since this is a different wire convention. */
            char ext = od_get_key(FALSE);
            raw_count++;
            switch ((unsigned char)ext) {
                case OD_KEY_UP:    if (n < max_events) { out[n].kind = AC_KEY_UP;    n++; } break;
                case OD_KEY_DOWN:  if (n < max_events) { out[n].kind = AC_KEY_DOWN;  n++; } break;
                case OD_KEY_LEFT:  if (n < max_events) { out[n].kind = AC_KEY_LEFT;  n++; } break;
                case OD_KEY_RIGHT: if (n < max_events) { out[n].kind = AC_KEY_RIGHT; n++; } break;
                default: break;
            }
            continue;
        }

        feed_byte((unsigned char)k, out, max_events, &n);
    }

    return n;
}

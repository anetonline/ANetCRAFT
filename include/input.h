/* Non-blocking key input for the real-time tick loop.
 *
 * Real gap found empirically (Phase 1 PTY testing, not assumed):
 * OpenDoors' od_get_key(FALSE) does NOT do ANSI-escape-sequence
 * lookahead -- that resolution only happens on a blocking read
 * (confirmed against ODGetIn.c's own ODGetInputWait() call). A
 * non-blocking poll gets back the raw bytes of an arrow key one at a
 * time (0x1b, '[', 'A') instead of the resolved OD_KEY_UP extended
 * code. Since this game's tick loop can never block on input, this
 * module does its own lightweight ANSI-escape state machine --
 * functionally the same shape the original C# game's own KeyParser
 * (Door/DoorIO.cs) already used, just fed from od_get_key(FALSE)
 * instead of raw socket bytes. State persists between ac_input_poll()
 * calls so a sequence split across two ticks by network latency still
 * assembles correctly. */
#ifndef ANETCRAFT_INPUT_H
#define ANETCRAFT_INPUT_H

typedef enum {
    AC_KEY_NONE = 0,
    AC_KEY_CHAR,
    AC_KEY_UP,
    AC_KEY_DOWN,
    AC_KEY_LEFT,
    AC_KEY_RIGHT,
    AC_KEY_ENTER,
    AC_KEY_BACKSPACE,
    AC_KEY_ESCAPE
} AcKeyKind;

typedef struct {
    AcKeyKind kind;
    char ch; /* valid when kind == AC_KEY_CHAR */
} AcKeyEvent;

/* Drains everything currently pending (up to a generous internal
 * safety cap, so a flood of input can't stall a tick indefinitely) and
 * writes each resolved key event to out[]; returns the number written,
 * capped at max_events. Call every tick regardless of whether you
 * expect input, so an escape sequence split across ticks by network
 * latency still completes -- the partial-sequence state itself
 * persists internally between calls either way. */
int ac_input_poll(AcKeyEvent *out, int max_events);

#endif /* ANETCRAFT_INPUT_H */

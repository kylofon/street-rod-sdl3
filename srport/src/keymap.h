#pragma once
/* PORT: key bindings (keymap.c; the launcher's Game settings > Key bindings, handed over with --keys).
 * A key is an XT set-1 make code as host.c sends it, KEYMAP_GREY = sent after an E0 prefix. Street Rod
 * has no Shift / Ctrl / Alt combinations (Ctrl on its own is the sound key), so a key is one key. */
#include "types.h"

#define KEYMAP_GREY 0x0100

/* main.c --keys "name=code,...": the actions not on their default keys (code 0 = no key). False if the
 * list can't be read. */
bool keymap_parse(const char *spec);
/* platform/timer.c race_isr_enter / race_isr_leave: the bindings apply while a race runs. */
void keymap_set_active(bool on);
/* host.c key_event: key x went down / up. Returns -1 to send x as it is, 0 to send nothing, or 1 with
 * the key to send instead in *out (KEYMAP_GREY = E0 prefix, 0x80 = break). */
int keymap_map(u16 x, bool down, u16 *out);
void keymap_focus_lost(void);          /* platform/kbd.c: every key counts as up */

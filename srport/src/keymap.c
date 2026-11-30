/* PORT: key bindings (the launcher's Game settings > Key bindings); not in the original, which has fixed
 * keys.
 *
 * Keys are XT set-1 make codes as host.c sends them (KEYMAP_GREY = sent after an E0 prefix). While a race
 * runs, a key bound to an action is sent to the game as the action's own key; a key that is the default
 * of an action bound elsewhere is dropped; every other key goes through as it is. Outside races (menus,
 * the garage, typed names, the drive through town) the game gets the keys as they are. A key keeps what
 * it was given when it went down until it goes up, so nothing is left held when a race starts or ends.
 *
 * Kept in step with Street Rod Enhanced's src/keymap.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "keymap.h"

#define GREY KEYMAP_GREY

/* The launcher's list (launcher/keys.cpp): the same names and defaults. The game is sent the default. */
typedef struct {
    const char *name;
    u16 def;          /* the key it has by default, sent to the game */
    u16 key;          /* the key it has now (0 = none) */
} Action;

static Action actions[] = {
    { "gas",         GREY | 0x48, 0 },   /* Up */
    { "brake",       GREY | 0x50, 0 },   /* Down */
    { "steer_left",  GREY | 0x4B, 0 },   /* Left */
    { "steer_right", GREY | 0x4D, 0 },   /* Right */
    { "shift",       0x39,        0 },   /* Space: up, or down when braking */
    { "gear_up",     0x1E,        0 },   /* A (the port's, platform/kbd.c) */
    { "gear_down",   0x2C,        0 },   /* Z */
    { "sound",       0x1D,        0 },   /* Ctrl: sound on / off */
};
#define NACTIONS ((int)(sizeof actions / sizeof actions[0]))

static bool active;
/* per physical key (x & 0x1FF) while it is down: the game key sent for it, PASS = the key itself,
 * DROP = nothing; NONE = up */
#define NONE 0xFFFF
#define PASS 0xFFFE
#define DROP 0
static u16 sent[0x200];

static void init_once(void)
{
    static bool done;
    if (done) return;
    done = true;
    for (int i = 0; i < NACTIONS; i++) actions[i].key = actions[i].def;
    for (int i = 0; i < 0x200; i++) sent[i] = NONE;
}

bool keymap_parse(const char *spec)
{
    init_once();
    char buf[1024];
    snprintf(buf, sizeof buf, "%s", spec);
    for (char *item = strtok(buf, ","); item; item = strtok(NULL, ",")) {
        char *eq = strchr(item, '=');
        if (!eq) return false;
        *eq = 0;
        char *end;
        unsigned long code = strtoul(eq + 1, &end, 0);
        if (*end || (code & ~(unsigned long)(GREY | 0x7F))) return false;
        int i = 0;
        while (i < NACTIONS && strcmp(actions[i].name, item)) i++;
        if (i == NACTIONS) return false;
        actions[i].key = (u16)code;
    }
    return true;
}

void keymap_set_active(bool on) { active = on; }

int keymap_map(u16 x, bool down, u16 *out)
{
    init_once();
    u16 *s = &sent[x & 0x1FF];
    if (!down) {                                   /* the key goes up: as it went down */
        u16 was = *s;
        *s = NONE;
        if (was == NONE || was == PASS) return -1;
        if (was == DROP) return 0;
        *out = (u16)(was | 0x80);
        return 1;
    }
    if (*s == PASS) return -1;                     /* typematic repeat */
    if (*s != NONE && *s != DROP) { *out = *s; return 1; }
    if (!active) { *s = PASS; return -1; }
    for (int i = 0; i < NACTIONS; i++)
        if (actions[i].key == x) {
            *s = actions[i].def;
            *out = *s;
            return 1;
        }
    for (int i = 0; i < NACTIONS; i++)
        if (actions[i].def == x && actions[i].key != x) {
            *s = DROP;                             /* its action moved to another key */
            return 0;
        }
    *s = PASS;
    return -1;
}

void keymap_focus_lost(void)
{
    init_once();
    for (int i = 0; i < 0x200; i++) sent[i] = NONE;
}

/* The changes from the original game, each with a switch. changes.def lists them and says how
 * to add one. */
#pragma once
#include <stdbool.h>

struct Game;

typedef enum {
#define CHANGE(id, name, group, help) CHANGE_##id,
#include "changes.def"
#undef CHANGE
    CHANGE_COUNT
} Change;

/* The player's three options, each for many switches: Modern Graphics, Modern Music and
 * Modern Gameplay. GROUP_COUNT counts those; ITSELF is for a change that none of them sets. */
typedef enum { GROUP_GRAPHICS, GROUP_MUSIC, GROUP_GAMEPLAY, GROUP_COUNT, GROUP_ITSELF } ChangeGroup;

typedef struct {
    const char *name, *help;
    ChangeGroup group;
} ChangeInfo;

/* Ends with one that has no name. */
extern const ChangeInfo change_info[];

/* True for the new game's way, false for the original's. All are off in a cleared Game. */
bool change_on(const struct Game *game, Change change);
void change_set(struct Game *game, Change change, bool on);
void change_set_group(struct Game *game, ChangeGroup group, bool on);

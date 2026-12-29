#include "changes.h"

#include "game.h"

const ChangeInfo change_info[] = {
#define CHANGE(id, name, group, help) { name, help, GROUP_##group },
#include "changes.def"
#undef CHANGE
    { 0 }
};

_Static_assert((int)CHANGE_COUNT <= 64, "Game.changes has a bit for each");

bool change_on(const Game *g, Change change) { return g->changes >> change & 1; }

void change_set(Game *g, Change change, bool on) {
    const uint64_t bit = (uint64_t)1 << change;
    g->changes = on ? g->changes | bit : g->changes & ~bit;
}

void change_set_group(Game *g, ChangeGroup group, bool on) {
    for (int i = 0; i < (int)CHANGE_COUNT; i++)
        if (change_info[i].group == group) change_set(g, (Change)i, on);
}

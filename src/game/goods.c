#include "goods.h"

#include "game.h"

enum { GARLIC_MOST = 8 };
enum { GOODS = 0xED15, GOODS_SIZE = 3 };

uint8_t goods_text(const Rom *rom, uint8_t goods) {
    enum { BANK = 1, TEXTS = 0x8871 };
    return rom_byte(rom, BANK, TEXTS + goods);
}

static uint8_t goods_byte(const Rom *rom, uint8_t goods, unsigned at) { return rom_byte(rom, FIXED_BANK, rom_place(rom, GOODS) + goods * (unsigned)GOODS_SIZE + at); }

uint8_t goods_icon(const Rom *rom, uint8_t goods) { return goods_byte(rom, goods, 0); }

int goods_price(const Rom *rom, uint8_t goods) {
    const uint8_t high = goods_byte(rom, goods, 1), low = goods_byte(rom, goods, 2);
    return ((high >> 4) * 10 + (high & 15)) * 100 + (low >> 4) * 10 + (low & 15);
}

static uint8_t laurels_most(const Game *g) { return g->things & HAS_SILK_BAG ? 8 : 4; }

static uint8_t two_more(uint8_t count, uint8_t most) { return count + 2 < most ? count + 2 : most; }

/* Where the original keeps a thing, and its bit there. */
static uint8_t *place_of(Game *g, const Rom *rom, uint8_t goods, uint8_t *bit) {
    enum { OWNED = 0xEE12, IN_THINGS = 0x92, IN_WEAPONS = 0x4A };
    const unsigned at = rom_place(rom, OWNED) + goods * (unsigned)GOODS_SIZE;
    const uint8_t where = rom_byte(rom, FIXED_BANK, at);
    *bit = rom_byte(rom, FIXED_BANK, at + 2);
    return where == IN_THINGS ? &g->things : where == IN_WEAPONS ? &g->weapons : &g->relics;
}

static Refusal no_use(const Game *g, uint8_t goods) {
    const bool whips = change_on(g, CHANGE_WHIPS), owned = change_on(g, CHANGE_OWNED);
    if (goods >= SOLD_WHIPS) {
        const int whip = goods - SOLD_WHIPS + WHIP_THORN;
        return whips && whip < g->whip ? REFUSAL_WORSE : owned && whip == g->whip ? REFUSAL_OWNED : REFUSAL_NONE;
    }
    if (!owned) return REFUSAL_NONE;
    switch (goods) {
    case SOLD_CRYSTAL: return !(g->relics & HAS_CRYSTAL) ? REFUSAL_NONE : (g->relics & HAS_CRYSTAL) == WHITE_CRYSTAL ? REFUSAL_OWNED : REFUSAL_WORSE;
    case SOLD_HOLY_WATER: return g->weapons & HAS_HOLY_WATER ? REFUSAL_OWNED : REFUSAL_NONE;
    case SOLD_DAGGER: return g->weapons & HAS_DAGGER ? REFUSAL_OWNED : REFUSAL_NONE;
    case SOLD_STAKE: return g->weapons & HAS_STAKE ? REFUSAL_OWNED : REFUSAL_NONE;
    default: return REFUSAL_NONE;
    }
}

Refusal goods_refusal(const Game *g, const Rom *rom, uint8_t goods) {
    if (goods == SOLD_LAURELS && g->laurels >= laurels_most(g)) return REFUSAL_FULL;
    if (goods == SOLD_GARLIC && g->garlic >= GARLIC_MOST) return REFUSAL_FULL;
    const Refusal why = no_use(g, goods);
    return why ? why : g->hearts < goods_price(rom, goods) ? REFUSAL_HEARTS : REFUSAL_NONE;
}

bool goods_buy(Game *g, const Rom *rom, uint8_t goods) {
    if (goods_refusal(g, rom, goods)) return false;
    g->hearts = (uint16_t)(g->hearts - goods_price(rom, goods));
    if (goods >= SOLD_WHIPS) {
        g->whip = (uint8_t)(goods - SOLD_WHIPS + WHIP_THORN);
        return true;
    }
    if (goods == SOLD_CRYSTAL) g->relics &= (uint8_t)~HAS_CRYSTAL;
    if (goods == SOLD_LAURELS) g->laurels = two_more(g->laurels, laurels_most(g));
    if (goods == SOLD_GARLIC) g->garlic = two_more(g->garlic, GARLIC_MOST);
    uint8_t bit, *place = place_of(g, rom, goods, &bit);
    *place |= bit;
    return true;
}

/* He gives one crystal and gets the next. */
static bool trade_crystal(Game *g, uint8_t from, uint8_t to) {
    if ((g->relics & HAS_CRYSTAL) != from) return false;
    g->relics = (uint8_t)((g->relics & ~HAS_CRYSTAL) | to);
    return true;
}

uint8_t goods_give(Game *g, const Rom *rom, uint8_t gift) {
    enum { DIAMOND, LAURELS, SILK_BAG, BLUE, RED, FLAME_WHIP, SILVER_KNIFE };
    enum { ABOUT_DIAMOND = 0x12, ABOUT_KNIFE = 0x10, ABOUT_BAG = 0x0F, ABOUT_FLAME = 0x0E, NO_FLAME = 0x75, ABOUT_BLUE = 0x55, ABOUT_RED = 0x56, NOTHING = TEXT_NOTHING, LAURELS_TEXT = 0x9348 };
    switch (gift) {
    case DIAMOND: g->weapons |= HAS_DIAMOND; return ABOUT_DIAMOND;
    case LAURELS:
        g->things |= HAS_LAURELS;
        g->laurels = laurels_most(g);
        return rom_byte(rom, 1, LAURELS_TEXT);
    case SILK_BAG: g->things |= HAS_SILK_BAG; return ABOUT_BAG;
    case BLUE: return trade_crystal(g, WHITE_CRYSTAL, BLUE_CRYSTAL) ? ABOUT_BLUE : NOTHING;
    case RED: return trade_crystal(g, BLUE_CRYSTAL, RED_CRYSTAL) ? ABOUT_RED : NOTHING;
    case FLAME_WHIP:
        if (g->whip != WHIP_MORNING_STAR) return NO_FLAME;
        g->whip = WHIP_FLAME;
        game_sound(g, SOUND_FOUND);
        return ABOUT_FLAME;
    case SILVER_KNIFE: g->weapons |= HAS_SILVER_KNIFE; return ABOUT_KNIFE;
    default: return NOTHING;
    }
}

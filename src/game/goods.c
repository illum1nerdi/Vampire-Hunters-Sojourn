#include "goods.h"

#include "game.h"

enum { SOLD_LAURELS = 0, SOLD_GARLIC = 2, SOLD_CRYSTAL = 7, SOLD_WHIPS = 8 };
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

bool goods_buy(Game *g, const Rom *rom, uint8_t goods) {
    enum { GARLIC_MOST = 8, OWNED = 0xEE12, IN_THINGS = 0x92, IN_WEAPONS = 0x4A };
    const int price = goods_price(rom, goods);
    if (goods == SOLD_LAURELS && g->laurels >= laurels_most(g)) return false;
    if (goods == SOLD_GARLIC && g->garlic >= GARLIC_MOST) return false;
    if (g->hearts < price) return false;
    g->hearts = (uint16_t)(g->hearts - price);
    if (goods >= SOLD_WHIPS) {
        g->whip = (uint8_t)(goods - SOLD_WHIPS + WHIP_THORN);
        return true;
    }
    if (goods == SOLD_CRYSTAL) g->relics &= (uint8_t)~HAS_CRYSTAL;
    if (goods == SOLD_LAURELS) g->laurels = two_more(g->laurels, laurels_most(g));
    if (goods == SOLD_GARLIC) g->garlic = two_more(g->garlic, GARLIC_MOST);
    /* Where the original keeps it, and its bit there. */
    const unsigned at = rom_place(rom, OWNED) + goods * (unsigned)GOODS_SIZE;
    const uint8_t where = rom_byte(rom, FIXED_BANK, at), bit = rom_byte(rom, FIXED_BANK, at + 2);
    if (where == IN_THINGS) g->things |= bit;
    else if (where == IN_WEAPONS) g->weapons |= bit;
    else g->relics |= bit;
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

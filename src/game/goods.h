/* What merchants sell and what others give. The numbers are the original's. */
#pragma once
#include "rom.h"

struct Game;

/* What he can own, a bit each, as the original keeps it. */
enum { HAS_DAGGER = 0x01, HAS_SILVER_KNIFE = 0x02, HAS_GOLDEN_KNIFE = 0x04, HAS_HOLY_WATER = 0x08, HAS_DIAMOND = 0x10, HAS_FLAME = 0x20, HAS_STAKE = 0x40 };
enum { HAS_CRYSTAL = 0x60, WHITE_CRYSTAL = 0x20, BLUE_CRYSTAL = 0x40, RED_CRYSTAL = 0x60 }; /* with Dracula's parts, bits 0 to 4 */
enum { HAS_SILK_BAG = 0x01, HAS_SILVER_CROSS = 0x02, HAS_LAURELS = 0x04, HAS_GARLIC = 0x08 };

enum { SOLD_LAURELS = 0, SOLD_GARLIC = 2, SOLD_HOLY_WATER, SOLD_DAGGER, SOLD_STAKE = 6, SOLD_CRYSTAL, SOLD_WHIPS /* and two better ones */ };

/* What a merchant with these goods says. */
uint8_t goods_text(const Rom *rom, uint8_t goods);
uint8_t goods_icon(const Rom *rom, uint8_t goods); /* a tile of the scene */
int goods_price(const Rom *rom, uint8_t goods);

/* Why he can't have it. The original sells what he owns, or a worse whip, for the full price. */
typedef enum { REFUSAL_NONE, REFUSAL_HEARTS, REFUSAL_FULL, REFUSAL_OWNED, REFUSAL_WORSE } Refusal;
Refusal goods_refusal(const struct Game *game, const Rom *rom, uint8_t goods);

/* False if he can't have it. */
bool goods_buy(struct Game *game, const Rom *rom, uint8_t goods);

/* Someone gives him a thing. Returns the text about it. */
uint8_t goods_give(struct Game *game, const Rom *rom, uint8_t gift);

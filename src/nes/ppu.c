#include "ppu.h"

#include <string.h>

enum { DOTS = 341, VISIBLE = 240, BLANK = 241 };
enum { TALL = 0x20, SPRITE_HALF = 0x08, SCENE_HALF = 0x10, STEP_DOWN = 0x04, NMI_ON = 0x80 };
enum { GREY = 0x01, SCENE_EDGE = 0x02, SPRITE_EDGE = 0x04, SCENE_ON = 0x08, SPRITES_ON = 0x10 };
enum { OVERFLOW = 0x20, HIT = 0x40, IN_BLANK = 0x80 };

static int last_line(const Ppu *p) { return p->pal ? 311 : 261; } /* the one before the picture */

void ppu_start(Ppu *p, bool pal) {
    memset(p, 0, sizeof *p);
    p->pal = pal;
}

uint64_t ppu_next_picture(const Ppu *p) {
    const int at = p->line * DOTS + p->dot, blank = BLANK * DOTS + 1, whole = (last_line(p) + 1) * DOTS;
    /* A picture may be a dot shorter, and then this is a dot early, which does no harm. */
    return p->dots + (uint64_t)(at <= blank ? blank - at + 1 : whole - at + blank);
}

static uint8_t *name_at(Ppu *p, uint16_t address) {
    const unsigned screen = address >> 10 & 3;
    const unsigned page = p->mirroring < 2 ? p->mirroring : p->mirroring == 2 ? screen & 1 : screen >> 1;
    return &p->names[page << 10 | (address & 0x3FF)];
}

static uint8_t *palette_at(Ppu *p, uint16_t address) {
    unsigned i = address & 31;
    if (!(i & 3)) i &= 15; /* the see-through colors are shared */
    return &p->palette[i];
}

static uint8_t pattern(const Ppu *p, unsigned address) { return p->chr[address >> 12 & 1][address & 0xFFF]; }

static uint8_t load(Ppu *p, uint16_t address) {
    address &= 0x3FFF;
    return address < 0x2000 ? pattern(p, address) : *name_at(p, address);
}

static bool drawing(const Ppu *p) { return p->mask & (SCENE_ON | SPRITES_ON); }

static void next_column(Ppu *p) {
    if ((p->v & 31) == 31) p->v = (uint16_t)((p->v & ~31) ^ 0x400);
    else p->v++;
}

static void next_row(Ppu *p) {
    if ((p->v & 0x7000) != 0x7000) {
        p->v = (uint16_t)(p->v + 0x1000);
        return;
    }
    unsigned row = p->v >> 5 & 31;
    p->v &= 0x0FFF;
    if (row == 29) row = 0, p->v ^= 0x800;
    else row = (row + 1) & 31;
    p->v = (uint16_t)((p->v & ~0x3E0) | row << 5);
}

static void set_nmi(Ppu *p, bool before) {
    if (!before && p->status & IN_BLANK && p->control & NMI_ON) p->nmi = true;
}

uint8_t ppu_read(Ppu *p, int reg) {
    switch (reg) {
    case 2:
        p->bus = (uint8_t)((p->status & 0xE0) | (p->bus & 0x1F));
        p->status &= (uint8_t)~IN_BLANK;
        p->latch = 0;
        break;
    case 4: p->bus = p->oam[p->oam_at]; break;
    case 7:
        if ((p->v & 0x3FFF) >= 0x3F00) {
            p->bus = (uint8_t)((p->bus & 0xC0) | *palette_at(p, p->v));
            p->read_buffer = *name_at(p, p->v);
        } else {
            p->bus = p->read_buffer;
            p->read_buffer = load(p, p->v);
        }
        p->v = (uint16_t)((p->v + (p->control & STEP_DOWN ? 32 : 1)) & 0x7FFF);
        break;
    default: break;
    }
    return p->bus;
}

void ppu_write(Ppu *p, int reg, uint8_t value) {
    p->bus = value;
    switch (reg) {
    case 0: {
        const bool before = p->control & NMI_ON;
        p->control = value;
        p->t = (uint16_t)((p->t & ~0xC00) | (value & 3) << 10);
        set_nmi(p, before);
        break;
    }
    case 1: p->mask = value; break;
    case 3: p->oam_at = value; break;
    case 4:
        p->oam[p->oam_at] = (p->oam_at & 3) == 2 ? value & 0xE3 : value; /* three bits of the looks do not exist */
        p->oam_at++;
        break;
    case 5:
        if (!p->latch) {
            p->t = (uint16_t)((p->t & ~31) | value >> 3);
            p->fine_x = value & 7;
        } else {
            p->t = (uint16_t)((p->t & 0xC1F) | (value & 7) << 12 | (value & 0xF8) << 2);
        }
        p->latch ^= 1;
        break;
    case 6:
        if (!p->latch) {
            p->t = (uint16_t)((p->t & 0xFF) | (value & 0x3F) << 8);
        } else {
            p->t = (uint16_t)((p->t & 0xFF00) | value);
            p->v = p->t;
        }
        p->latch ^= 1;
        break;
    case 7: {
        const uint16_t at = p->v & 0x3FFF;
        if (at >= 0x3F00) *palette_at(p, at) = value & 0x3F;
        else if (at >= 0x2000) *name_at(p, at) = value; /* the patterns are ROM */
        p->v = (uint16_t)((p->v + (p->control & STEP_DOWN ? 32 : 1)) & 0x7FFF);
        break;
    }
    default: break;
    }
}

/* Which sprites the next line shows, and their patterns. */
static void find_sprites(Ppu *p) {
    const int tall = p->control & TALL ? 16 : 8;
    p->sprites = 0;
    for (int i = 0; i < 64; i++) {
        const uint8_t *o = &p->oam[i * 4];
        int row = p->line - o[0];
        if (row < 0 || row >= tall) continue;
        if (p->sprites == 8) {
            p->status |= OVERFLOW;
            break;
        }
        if (o[2] & 0x80) row = tall - 1 - row;
        unsigned at;
        if (tall == 16) at = (unsigned)(o[1] & 1) << 12 | (unsigned)(o[1] & 0xFE) << 4 | (unsigned)(row & 8) << 1 | (unsigned)(row & 7);
        else at = (p->control & SPRITE_HALF ? 0x1000u : 0) | (unsigned)o[1] << 4 | (unsigned)row;
        const int n = p->sprites++;
        p->sprite[n].x = o[3];
        p->sprite[n].look = o[2];
        p->sprite[n].low = pattern(p, at);
        p->sprite[n].high = pattern(p, at + 8);
        p->sprite[n].first = i == 0;
    }
}

static void draw_dot(Ppu *p) {
    const int x = p->dot - 1;
    unsigned scene = 0, sprite = 0;
    bool behind = false, first = false;
    if (p->mask & SCENE_ON && (x >= 8 || p->mask & SCENE_EDGE)) {
        const unsigned bit = 15u - p->fine_x;
        scene = (p->low >> bit & 1u) | (p->high >> bit & 1u) << 1;
        if (scene) scene |= (p->color_low >> bit & 1u) << 2 | (p->color_high >> bit & 1u) << 3;
    }
    if (p->mask & SPRITES_ON && (x >= 8 || p->mask & SPRITE_EDGE)) {
        for (int i = 0; i < p->sprites; i++) {
            const int at = x - p->sprite[i].x;
            if (at < 0 || at > 7) continue;
            const int bit = p->sprite[i].look & 0x40 ? at : 7 - at;
            const unsigned color = (p->sprite[i].low >> bit & 1u) | (p->sprite[i].high >> bit & 1u) << 1;
            if (!color) continue;
            sprite = 0x10 | (p->sprite[i].look & 3u) << 2 | color;
            behind = p->sprite[i].look & 0x20;
            first = p->sprite[i].first;
            break;
        }
    }
    if (first && scene && x != 255) p->status |= HIT;
    unsigned color = sprite && !(behind && scene) ? sprite : scene;
    if (!drawing(p) && (p->v & 0x3F00) == 0x3F00) color = p->v & 31; /* it shows the color that is being written */
    p->picture[p->line][x] = *palette_at(p, (uint16_t)color) & (p->mask & GREY ? 0x30 : 0x3F);
}

static void fetch_scene(Ppu *p) {
    const unsigned at = (p->control & SCENE_HALF ? 0x1000u : 0) | (unsigned)p->next_name << 4 | (unsigned)p->v >> 12;
    switch (p->dot & 7) {
    case 1:
        p->low = (uint16_t)((p->low & 0xFF00) | p->next_low);
        p->high = (uint16_t)((p->high & 0xFF00) | p->next_high);
        p->color_low = (uint16_t)((p->color_low & 0xFF00) | (p->next_color & 1 ? 0xFF : 0));
        p->color_high = (uint16_t)((p->color_high & 0xFF00) | (p->next_color & 2 ? 0xFF : 0));
        p->next_name = *name_at(p, p->v);
        break;
    case 3: {
        const uint8_t four = *name_at(p, (uint16_t)((p->v & 0xC00) | 0x3C0 | (p->v >> 4 & 0x38) | (p->v >> 2 & 7)));
        p->next_color = four >> ((p->v >> 4 & 4) | (p->v & 2)) & 3;
        break;
    }
    case 5: p->next_low = pattern(p, at); break;
    case 7: p->next_high = pattern(p, at + 8); break;
    case 0: next_column(p); break;
    default: break;
    }
}

static void do_dot(Ppu *p) {
    const int last = last_line(p);
    const bool on = drawing(p), shown = p->line < VISIBLE;
    if (shown && p->dot >= 1 && p->dot <= 256) draw_dot(p);
    if (on && (shown || p->line == last)) {
        const bool fetching = (p->dot >= 1 && p->dot <= 256) || (p->dot >= 321 && p->dot <= 336);
        if (fetching) {
            p->low = (uint16_t)(p->low << 1);
            p->high = (uint16_t)(p->high << 1);
            p->color_low = (uint16_t)(p->color_low << 1);
            p->color_high = (uint16_t)(p->color_high << 1);
        }
        if (fetching || p->dot == 257 || p->dot == 337) {
            if (p->dot == 257 || p->dot == 337) { /* the last tile moves in, and no more is read */
                p->low = (uint16_t)((p->low & 0xFF00) | p->next_low);
                p->high = (uint16_t)((p->high & 0xFF00) | p->next_high);
                p->color_low = (uint16_t)((p->color_low & 0xFF00) | (p->next_color & 1 ? 0xFF : 0));
                p->color_high = (uint16_t)((p->color_high & 0xFF00) | (p->next_color & 2 ? 0xFF : 0));
            } else {
                fetch_scene(p);
            }
        }
        if (p->dot == 256) next_row(p);
        if (p->dot == 257) {
            p->v = (uint16_t)((p->v & ~0x41F) | (p->t & 0x41F));
            if (shown) find_sprites(p);
            else p->sprites = 0;
        }
        if (p->line == last && p->dot >= 280 && p->dot <= 304) p->v = (uint16_t)((p->v & 0x41F) | (p->t & ~0x41F));
    } else if (p->dot == 257) {
        p->sprites = 0;
    }
    if (p->dot == 1) {
        if (p->line == BLANK) {
            p->status |= IN_BLANK;
            p->pictures++;
            set_nmi(p, false);
        } else if (p->line == last) {
            p->status = 0;
        }
    }
    p->dots++;
    if (++p->dot == DOTS || (p->dot == DOTS - 1 && p->line == last && p->odd && on && !p->pal)) {
        p->dot = 0;
        if (++p->line > last) {
            p->line = 0;
            p->odd = !p->odd;
        }
    }
}

void ppu_run(Ppu *p, uint64_t dots) {
    while (p->dots < dots) do_dot(p);
}

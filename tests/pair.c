#include "pair.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "game/places.h"

/* ---- the original's memory ---- */

static int decimal(uint8_t v) { return (v >> 4) * 10 + (v & 15); }

static void differ(Pair *p, const char *what, int is, int should) {
    const size_t at = strlen(p->different);
    snprintf(p->different + at, sizeof p->different - at, "%s %d should be %d; ", what, is, should);
}

/* Each of these compares one number and writes it down if it differs. */
#define SAME(what, is, should) do { if ((int)(is) != (int)(should)) differ(p, what, (int)(is), (int)(should)); } while (0)

/* False while he plays. */
static bool read_front(const uint8_t *r, PairFront *out) {
    enum { PART = 0x18, AT = 0x19, ENTERS = 0x4EF };
    const uint8_t part = r[PART], at = r[AT], enters = r[ENTERS];
    memset(out, 0, sizeof *out);
    switch (part) {
    case 5: case 6: return false;
    case 0: *out = (PairFront){ .part = FRONT_COMES, .at = at }; break;
    case 1: *out = (PairFront){ .part = FRONT_TITLE, .at = at, .x = (uint16_t)((r[0xFF] & 1) << 8 | r[0xFD]) }; break;
    case 8:
        *out = at >= 5 ? (PairFront){ .part = FRONT_ENTER, .at = enters } : (PairFront){ .part = FRONT_MENU, .at = at };
        if (at == 4) out->chosen = r[0x23];
        break;
    case 4: case 15: *out = (PairFront){ .part = FRONT_STARTS }; break;
    case 7: *out = (PairFront){ .part = FRONT_OVER, .at = at, .chosen = r[0x23] }; break;
    case 11: *out = (PairFront){ .part = FRONT_SHOWS, .at = (uint8_t)(at == 0 ? 0 : at == 1 ? enters - 5 : 6) }; break;
    case 12: *out = (PairFront){ .part = FRONT_WON, .at = 0 }; break;
    case 13: *out = (PairFront){ .part = FRONT_WON, .at = 1 }; break;
    case 9: *out = (PairFront){ .part = FRONT_WON, .at = 2 }; break;
    case 10: *out = (PairFront){ .part = FRONT_ENDS, .at = r[0x47A] }; break;
    case 14: *out = (PairFront){ .part = FRONT_ENDS, .at = 8 }; break;
    default: *out = (PairFront){ .part = 0xFF, .at = part }; break;
    }
    if (out->part == FRONT_ENTER && enters >= 2) {
        out->place = r[0x4F1];
        out->sign = r[0x4F4];
        out->typed_count = out->place; /* behind it is what was there before */
        memcpy(out->typed, r + 0x540, out->place < PASSWORD_SIGNS ? out->place : PASSWORD_SIGNS);
    }
    if (out->part == FRONT_SHOWS && at == 1 && enters > 6) {
        out->typed_count = PASSWORD_SIGNS;
        memcpy(out->typed, r + 0x530, PASSWORD_SIGNS);
    }
    return true;
}

/* -1 if this is no part of the game that is known. */
static int read_mode(const uint8_t *r) {
    static const int8_t MODES[] = { MODE_WAIT, MODE_WAIT, MODE_LOAD, MODE_PLAY, MODE_TEXT, MODE_FADES, MODE_TURNS, MODE_BRIGHTENS, MODE_SECTION, MODE_DOOR, MODE_AREA, MODE_DOOR, MODE_SHAKES };
    enum { PART = 0x2C, PAUSES = 0x26, BOX = 0x3F, BOX_KIND = 0x40, OPEN = 0xFF };
    if (r[PAUSES]) return r[PAUSES] == 1 ? MODE_STATUS : MODE_PAUSE;
    if (r[PART] >= sizeof MODES) return -1;
    if (r[PART] == 3 && r[BOX] == OPEN) return r[BOX_KIND] >> 5 == 7 ? MODE_LEVEL : MODE_TALK;
    return MODES[r[PART]];
}

/* ---- the comparison of a step ---- */

static void compare_front(Pair *p, const PairFront *old, bool in_front) {
    const Front *f = &p->game.front;
    SAME("part of the title", f->part, in_front ? old->part : 0);
    if (!in_front) return;
    SAME("at", f->at, old->at);
    if (old->part == FRONT_TITLE) SAME("x", f->x, old->x);
    if (old->part == FRONT_OVER || (old->part == FRONT_MENU && old->at == 4)) SAME("chosen", f->chosen, old->chosen);
    if (old->part == FRONT_ENTER && old->at >= 2) {
        SAME("place", f->place, old->place);
        SAME("sign", f->sign, old->sign);
    }
    if (memcmp(f->typed, old->typed, old->typed_count < PASSWORD_SIGNS ? old->typed_count : PASSWORD_SIGNS)) differ(p, "typed", 1, 0);
}

static void compare_actor(Pair *p, const uint8_t *r, int i) {
    const Game *g = &p->game;
    const Actor *a = i < ACTORS ? &g->actors[i] : &g->thrown[i - ACTORS];
    const int at = i < ACTORS ? i + 6 : i - ACTORS + 3; /* his weapons come before them */
    const uint8_t type = r[0x3B4 + at];
    if (!type && (!a->type || g->mode == MODE_LOAD)) return; /* it clears them while it loads the room */
    const uint8_t away = r[0x2C] == 3 && r[0x3F] != 0xFF && !r[0x26] ? 0xEF : 0xEB; /* the text hides them all */
    char name[32];
#define ACTOR_SAME(what, is, should) do { if ((int)(is) != (int)(should)) { snprintf(name, sizeof name, "%s#%d", what, i); differ(p, name, (int)(is), (int)(should)); } } while (0)
    ACTOR_SAME("type", a->type, type);
    ACTOR_SAME("place", a->place, r[0x432 + at]);
    ACTOR_SAME("state", a->state, r[0x3D8 + at]);
    ACTOR_SAME("away", a->away & away, r[0x3C6 + at] & away);
    ACTOR_SAME("x", a->x, r[0x348 + at]);
    ACTOR_SAME("x_part", a->x_part, r[0x35A + at]);
    ACTOR_SAME("y", a->y, r[0x324 + at]);
    ACTOR_SAME("y_part", a->y_part, r[0x336 + at]);
    ACTOR_SAME("speed_x", a->speed_x, (int16_t)(r[0x390 + at] << 8 | r[0x3A2 + at]));
    ACTOR_SAME("speed_y", a->speed_y, (int16_t)(r[0x36C + at] << 8 | r[0x37E + at]));
    ACTOR_SAME("right", a->right, r[0x420 + at] != 0);
    ACTOR_SAME("figure", a->figure, r[0x300 + at]);
    ACTOR_SAME("blink", a->blink, r[0x312 + at]);
    ACTOR_SAME("health", i < ACTORS ? a->health : a->count, r[0x4C2 + at]);
    ACTOR_SAME("hurt", a->hurt, r[0x4F8 + at]);
    ACTOR_SAME("step", a->step, r[0x444 + at]);
}

/* What can be stood on, near the view: all that the original has in memory of it. */
enum { GROUND = 0x520, PAGES = 2, ROWS = 30, BYTES = 8 };

/* Beside or below the last screen the original may take its own work memory for a screen. That
 * is no part of the ROM, so such tiles come from the original, as chance does. */
static bool beyond_the_rom(const Pair *p, const Rom *rom, int page, int row, int byte) {
    enum { BANK_ROOMS = 2, SCREENS = 4, ROM_STARTS = 0x8000 };
    const Room *room = &p->game.room;
    for (int screen = page; screen <= room->width; screen += PAGES)
        for (int at = row; at < (SCREENS + 1) * SCREEN_ROWS; at += ROWS) {
            if (screen < room->width && at < room->height * SCREEN_ROWS) continue;
            const unsigned blocks = rom_word(rom, BANK_ROOMS, room->screens + 2u * (unsigned)(at / SCREEN_ROWS * room->width + screen));
            if (blocks + (unsigned)(at % SCREEN_ROWS / 4 * BYTES + byte) < ROM_STARTS) return true;
        }
    return false;
}

static void compare_ground(Pair *p, const Rom *rom, const uint8_t *r) {
    char name[40];
    for (int i = 0; i < PAGES * ROWS * BYTES; i++) {
        const int page = i / (ROWS * BYTES), row = i / BYTES % ROWS, is = p->game.ground.cells[page][row][i % BYTES];
        if (is == r[GROUND + i]) continue;
        if (beyond_the_rom(p, rom, page, row, i % BYTES)) {
            p->game.ground.cells[page][row][i % BYTES] = r[GROUND + i];
            p->beyond++;
            continue;
        }
        snprintf(name, sizeof name, "ground, page %d row %d byte %d", page, row, i % BYTES);
        differ(p, name, is, r[GROUND + i]);
        return;
    }
}

static void compare_play(Pair *p, const Rom *rom, const uint8_t *r) {
    const Game *g = &p->game;
    const Simon *s = &g->simon;
    if (r[0x18] == 5) SAME("mode", g->mode, read_mode(r));
    if (g->mode == MODE_PLAY) compare_ground(p, rom, r);
    SAME("kind", g->kind, r[0x30]);
    SAME("area", g->area, r[0x50]);
    SAME("section", g->section, r[0x51]);
    SAME("view_x", g->view_x, r[0x54] << 8 | r[0x53]);
    SAME("view_x_part", g->view_x_part, r[0x52]);
    SAME("view_y", g->view_y, r[0x57] * 224 + r[0x56]);
    SAME("view_y_part", g->view_y_part, r[0x55]);
    SAME("x", s->x, r[0x348]);
    SAME("x_part", s->x_part, r[0x35A]);
    SAME("y", s->y, r[0x324]);
    SAME("y_part", s->y_part, r[0x336]);
    SAME("speed_x", s->speed_x, (int16_t)(r[0x6D] << 8 | r[0x6C]));
    SAME("speed_y", s->speed_y, (int16_t)(r[0x36C] << 8 | r[0x37E]));
    if (!g->dying) SAME("state", s->state, r[0x3D8]);
    SAME("figure", s->figure, r[0x300]);
    SAME("right", s->right, r[0x420] != 0);
    SAME("blink", s->blink, r[0x312]);
    for (int i = 0; i < 2; i++) { /* where a part of the whip was, once it is gone, doesn't matter */
        SAME(i ? "whip's end" : "whip", g->whip_move.part[i].figure, r[0x301 + i]);
        if (!g->whip_move.part[i].figure && !r[0x301 + i]) continue;
        SAME("whip's x", g->whip_move.part[i].x, r[0x349 + i]);
        SAME("whip's y", g->whip_move.part[i].y, r[0x325 + i]);
    }
    SAME("health", g->health, r[0x80]);
    SAME("most health", g->health_most, r[0x81]);
    SAME("lives", g->lives, r[0x31]);
    SAME("hearts", g->hearts, decimal(r[0x49]) * 100 + decimal(r[0x48]));
    SAME("level", g->level, r[0x8B]);
    SAME("experience", g->experience, decimal(r[0x47]) * 100 + decimal(r[0x46]));
    SAME("night", g->night, r[0x82]);
    SAME("day", g->day, decimal(r[0x83]));
    SAME("hour", g->hour, decimal(r[0x86]));
    SAME("minute", g->minute, decimal(r[0x85]));
    SAME("part of the minute", g->minute_wait, r[0x84]);
    SAME("safe", g->safe, r[0x4F8]);
    if (g->mode == MODE_TEXT || g->mode == MODE_TALK || g->mode == MODE_STATUS) SAME("box", g->box.at, r[0x7A]);
    SAME("laurels", g->laurels, r[0x4C]);
    SAME("garlic", g->garlic, r[0x4D]);
    SAME("weapons", g->weapons, r[0x4A]);
    SAME("relics", g->relics, r[0x91]);
    SAME("things", g->things, r[0x92]);
    SAME("whip in use", g->whip, r[0x434]);
    SAME("weapon", g->weapon, r[0x90]);
    SAME("relic", g->relic, r[0x4F]);
    SAME("in_weapons", g->in_weapons, r[0x33]);
    for (int i = 0; i < ACTORS + THROWN; i++) compare_actor(p, r, i);
}

/* A step more or less doesn't matter, nor what plays while the original loads a room. */
static void compare_sound(Pair *p, const Rom *rom, const uint8_t *r) {
    enum { CLOCK = 0xA9, PLAYS = 0xB1, LONG = 6 };
    if (!p->heard) p->sound.clock = (uint8_t)(r[CLOCK] - 1);
    p->heard = true;
    while (p->sound.clock != r[CLOCK]) {
        sound_step(&p->sound, rom, p->asked, (int)p->asked_count, false);
        p->asked_count = 0;
    }
    for (int i = 0; i < SOUND_CHANNELS; i++) {
        p->apart[i] = p->sound.voice[i].id != r[PLAYS + i] ? p->apart[i] + 1 : 0;
        if (p->apart[i] == LONG && p->game.mode != MODE_LOAD && !p->game.front.part) p->unheard++;
    }
}

/* ---- the comparison of a picture ---- */

static PairStep *step_at(Pair *p, long i) { return &p->step[i % PAIR_KEEPS]; }

static const PairFrame *frame_at(const Pair *p, long frame) {
    const PairFrame *f = &p->seen[frame % PAIR_FRAMES];
    return f->frame == frame ? f : NULL;
}

static bool shows(int mode) {
    return mode == MODE_PLAY || (mode >= MODE_TEXT && mode <= MODE_TALK && mode != MODE_TURNS) || mode == MODE_SHAKES || mode == MODE_STATUS || mode == MODE_PAUSE;
}

/* Counts the dots that differ for no known reason. The console leaves some sprites out where more
 * than eight are on a line, and the original changes in each picture which of two is in front.
 * The new game shows all, always in the same order. */
static int count_dots(const uint8_t *oam, uint8_t a[PICTURE_H][PICTURE_W], const Picture *b, int first, int end, const PairFrame *before, bool *any) {
    enum { MOST_ON_LINE = 8, TALL = 16, WIDE = 8 };
    int dots = 0;
    for (int y = first; y < end; y++) {
        uint8_t on[64];
        int count = 0;
        for (int i = 0; i < 64; i++)
            if (y > oam[i * 4] && y <= oam[i * 4] + TALL) on[count++] = oam[i * 4 + 3];
        for (int x = 0; x < PICTURE_W; x++) {
            if (a[y][x] == b->dot[y][x] || (before && before->picture[y][x] == b->dot[y][x])) continue;
            *any = true;
            int here = 0;
            for (int i = 0; i < count; i++) here += x >= on[i] && x < on[i] + WIDE;
            if (count <= MOST_ON_LINE && here < 2) dots++;
        }
    }
    return dots;
}

static void judge(Pair *p, const PairStep *s, long i, const PairFrame *f, int first, int end, const PairFrame *before) {
    enum { RESERVED = 11, BELOW = 0xEF };
    bool any = false;
    const int dots = count_dots(f->oam, ((PairFrame *)f)->picture, &s->picture, first, end, before, &any);
    p->pictures++;
    if (!dots) {
        p->by_sprites += any;
        return;
    }
    int unused = 0;
    for (int j = 0; j < 64; j++) unused += f->oam[j * 4] >= BELOW;
    if (unused <= RESERVED && !s->front.part) { /* the original had no sprite left */
        p->crowded++;
        return;
    }
    p->wrong++;
    if (dots <= p->most) return;
    p->most = dots;
    snprintf(p->worst, sizeof p->worst, "picture %ld, step %ld, %d.%d.%d, mode %d, title %d.%d: %d dots", f->frame, i, s->kind, s->area, s->section, s->mode, s->front.part, s->front.at, dots);
    memcpy(p->worst_picture[0], f->picture, sizeof f->picture);
    for (int j = 0; j < PICTURE_W * PICTURE_H; j++) p->worst_picture[1][j / PICTURE_W][j % PICTURE_W] = (uint8_t)s->picture.dot[j / PICTURE_W][j % PICTURE_W];
}

/* Of the step before the last three. What a step did is seen two pictures later in the original. */
static void compare_picture(Pair *p, long i) {
    enum { WRITES = 0x21, FIRST_LINE = 13, END_LINE = 229, RED = 0x15 };
    const PairStep *s = step_at(p, i), *next = step_at(p, i + 1), *third = step_at(p, i + 2), *fourth = step_at(p, i + 3);
    if (s->front.part) {
        PairFront one = s->front, two = third->front;
        one.x = two.x = 0;
        const long at = s->frame + (one.part == FRONT_TITLE ? 1 : 2); /* the scroll comes a picture before the cursors */
        const PairFrame *f = frame_at(p, at), *before = frame_at(p, at - 1);
        if (!f || !before || fourth->frame != s->frame + 3 || f->ram[WRITES] || memcmp(&one, &two, sizeof one)) return;
        if (one.part == FRONT_TITLE && !s->ram[0x19] && s->ram[0x2A] == 0xB3) return; /* it writes the text again, and the picture jumps once */
        judge(p, s, i, f, 0, PICTURE_H, one.part == FRONT_WON || one.part == FRONT_ENDS ? before : NULL); /* what it writes comes a picture before the figures */
        return;
    }
    if (s->mode == MODE_WAIT) { /* how many lives he has left */
        const PairFrame *f = frame_at(p, s->frame + 2), *after = frame_at(p, s->frame + 3);
        if (s->in_mode > 8 && f && after && after->ram[0x2C] == 1) judge(p, s, i, f, 0, PICTURE_H, NULL);
        return;
    }
    /* But the scene's tiles and colors only one picture later, and while play stops only those change. */
    const int late = s->mode == MODE_PLAY || s->mode == MODE_LEVEL ? 2 : 1;
    const PairFrame *f = frame_at(p, s->frame + late);
    if (!f || !shows(s->mode) || s->dark || (late == 2 ? third : next)->frame != s->frame + late || f->ram[WRITES]) return;
    if (f->ram[0x18] != 5 || !shows(read_mode(f->ram))) return;
    /* The colors come a picture before the rest, so a swamp starts and stops flashing earlier. The
     * text or a pause comes over the last step of play, and its first steps also hide the sprites.
     * A block that breaks is gone a picture earlier as well. */
    bool red = true;
    for (int c = 1; c < 16; c += 4) red &= f->palette[c] == RED;
    if ((late == 2 && (f->ram[0x2C] == 4 || f->ram[0x3F] == 0xFF || f->ram[0x26])) || (late == 1 && s->in_mode < 2 + (s->ram[0x40] >> 5 == 2)) || red != s->flash || (late == 2 && next->broken > s->broken)) {
        p->left_out++;
        return;
    }
    judge(p, s, i, f, FIRST_LINE, END_LINE, NULL);
}

/* ---- both ---- */

void pair_start(Pair *p, const Rom *rom, bool draws) {
    memset(p, 0, sizeof *p);
    p->draws = draws;
    pair_restart(p, rom);
}

void pair_restart(Pair *p, const Rom *rom) {
    memset(p->seen, 0, sizeof p->seen);
    memset(p->step, 0, sizeof p->step);
    p->on = p->heard = false;
    p->asked_count = 0;
    p->last_mode = 0xFF;
    memset(p->apart, 0, sizeof p->apart);
    nes_start(&p->nes, rom);
    memset(&p->game, 0, sizeof p->game);
    sound_start(&p->sound);
    p->steps = p->steps ? (p->steps + PAIR_KEEPS) / PAIR_KEEPS * PAIR_KEEPS : 0;
    p->frame += PAIR_FRAMES;
    memcpy(p->done, p->nes.ram, sizeof p->done);
}

/* The last step is over; the original's memory shows what it did. */
static bool finish(Pair *p, const Rom *rom) {
    Game *g = &p->game;
    PairStep *s = step_at(p, p->steps - 1);
    PairFront old;
    const bool in_front = read_front(p->done, &old);
    p->in_mode = !g->front.part && g->mode == p->last_mode ? (uint8_t)(p->in_mode < 0xFF ? p->in_mode + 1 : 0xFF) : 0;
    if (!g->front.part) p->last_mode = g->mode;
    p->different[0] = 0;
    compare_sound(p, rom, p->done);
    if (g->front.part || in_front) compare_front(p, &old, in_front);
    else compare_play(p, rom, p->done);
    if (p->draws) {
        s->mode = g->mode, s->in_mode = p->in_mode, s->dark = g->dark, s->box = g->box.at;
        s->kind = g->kind, s->area = g->area, s->section = g->section, s->state = g->simon.state;
        s->flash = g->flash_shows, s->broken = g->room.broken_count;
        s->front = old;
        memcpy(s->ram, p->done, sizeof s->ram);
        render_game(g, rom, &s->picture);
    }
    return !p->different[0];
}

bool pair_step(Pair *p, const Rom *rom, uint8_t buttons) {
    enum { CLOCK = 0x1D, CHANCE = 0x2E, HELD = 0xF7, WALKS_BY_ITSELF = 0x4ED, LONGEST = 600 };
    for (int i = 0; i < LONGEST; i++) {
        nes_frame(&p->nes, buttons);
        p->frame++;
        const uint8_t *r = p->nes.ram;
        if (p->draws) {
            PairFrame *f = &p->seen[p->frame % PAIR_FRAMES];
            f->frame = p->frame;
            memcpy(f->ram, r, sizeof f->ram);
            memcpy(f->oam, p->nes.ppu.oam, sizeof f->oam);
            memcpy(f->palette, p->nes.ppu.palette, sizeof f->palette);
            memcpy(f->picture, p->nes.ppu.picture, sizeof f->picture);
        }
        p->nes.apu.made = 0;
        if (r[CLOCK] == p->done[CLOCK]) { /* it still needs time for the last step */
            memcpy(p->done, r, sizeof p->done);
            continue;
        }
        const bool same = !p->on || finish(p, rom);
        if (!same) return false;
        if (!p->on) game_title(&p->game);
        p->on = true;
        /* Before Dracula comes, the original has its own buttons there. */
        const uint8_t held = r[WALKS_BY_ITSELF] || p->done[WALKS_BY_ITSELF] ? buttons : r[HELD];
        p->game.clock = r[CLOCK] - 1u;
        p->game.random = p->done[CHANCE];
        step_at(p, p->steps++)->frame = p->frame;
        game_step(&p->game, rom, held);
        for (int j = 0; j < p->game.sound_count && p->asked_count < sizeof p->asked; j++) p->asked[p->asked_count++] = p->game.sounds[j];
        memcpy(p->done, r, sizeof p->done);
        if (p->draws && p->steps > 3 && step_at(p, p->steps - 4)->frame > 0) compare_picture(p, p->steps - 4);
        return true;
    }
    snprintf(p->different, sizeof p->different, "the original stands still; ");
    return false;
}

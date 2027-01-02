/* The rules: plain C, whole numbers, no platform code. One step is one picture of the NES. */
#pragma once
#include "actor.h"
#include "atlas.h"
#include "box.h"
#include "front.h"
#include "journal.h"
#include "changes.h"
#include "menu.h"
#include "news.h"
#include "rom.h"
#include "sound.h"
#include "world.h"

enum { BUTTON_RIGHT = 1, BUTTON_LEFT = 2, BUTTON_DOWN = 4, BUTTON_UP = 8, BUTTON_START = 16, BUTTON_SELECT = 32, BUTTON_WHIP = 64, BUTTON_JUMP = 128 };

/* The original's numbers, as are those of the weapons and whips. */
typedef enum {
    SIMON_STANDS, SIMON_WALKS, SIMON_JUMPS, SIMON_KNEELS, SIMON_WHIPS, SIMON_FALLS,
    SIMON_HURT, /* something threw him back */
    SIMON_TO_STAIRS = 7, /* he walks to where they begin */
    SIMON_MOUNTS, SIMON_ON_STAIRS, SIMON_CLIMBS,
    SIMON_CARRIED /* by the whirlwind */
} SimonState;

typedef enum {
    WEAPON_NONE, WEAPON_DAGGER, WEAPON_SILVER_KNIFE, WEAPON_GOLDEN_KNIFE, WEAPON_HOLY_WATER, WEAPON_DIAMOND,
    WEAPON_SACRED_FLAME, WEAPON_OAK_STAKE, WEAPON_LAURELS, WEAPON_GARLIC, WEAPON_COUNT
} Weapon;

/* What he holds up or uses of the relics. */
typedef enum { RELIC_NONE, RELIC_RIB, RELIC_HEART, RELIC_EYE, RELIC_NAIL, RELIC_RING, RELIC_CRYSTAL, RELIC_COUNT } Relic;

typedef enum { WHIP_LEATHER, WHIP_THORN, WHIP_CHAIN, WHIP_MORNING_STAR, WHIP_FLAME, WHIP_COUNT } Whip;

/* A speed is in 256ths of a dot a step. Places have a whole part, which counts in what is
 * drawn and touched, and 256ths. */
typedef struct {
    uint8_t x, y; /* in the view; y of his middle. They wrap around as the original's do. */
    uint8_t x_part, y_part;
    int16_t speed_x, speed_y;
    uint8_t state;  /* SimonState */
    uint8_t before; /* the state in which he raised the whip */
    bool right;     /* where he looks */
    bool jumping;   /* until he falls fast; the view doesn't follow him then */
    Motion motion;
    uint8_t figure;
    uint8_t blink;
    /* Stairs. */
    uint8_t steps, wait; /* to go to them, or to the next stair */
    bool walk_left;      /* to them */
    bool goes_up;        /* he came to their lower end */
    bool rise_right;     /* they go up to the right */
    uint8_t climb_at;    /* which picture of climbing */
    uint8_t hurt_for;    /* steps in which he can't do anything */
} Simon;

/* The whip while it is out: its handle, and the rest once it is long. */
typedef struct {
    bool out;
    uint8_t at, wait; /* how far the move is */
    struct { uint8_t figure, x, y; bool aside; } part[2]; /* aside: beside the view */
    bool right;
    uint8_t blink;
} WhipMove;

typedef enum {
    MODE_PLAY,
    MODE_SECTION, /* he left the section to a side */
    MODE_AREA,    /* the way led to another area */
    MODE_LOAD,    /* the picture is dark while the original puts the room together */
    MODE_WAIT,    /* before the first room, and after a death */
    MODE_DEAD,
    MODE_TEXT,    /* night falls or the day breaks: the text about it */
    MODE_FADES, MODE_TURNS, MODE_BRIGHTENS,
    MODE_LEVEL,   /* he reached a new level */
    MODE_TALK,    /* someone speaks to him, or sells him something */
    MODE_DOOR,    /* into a house, or out of it */
    MODE_SHAKES,  /* the orb broke */
    MODE_STATUS,  /* the box in which he chooses a weapon and a relic */
    MODE_PAUSE,   /* only that all stands still */
    MODE_CUT,     /* it is night or day at once, and he can look around before play goes on */
    MODE_MENU     /* the new game's menus */
} Mode;
enum { SHAKES_FOR = 0x80 };

/* When the next room is there, its music starts, unless it plays already. */
enum { MUSIC_BY_PLACE, MUSIC_AT_THE_DOOR, MUSIC_STAYS = 0xFF };

/* Where he comes back after a death: the last ground he stood on. */
typedef struct { uint16_t view_x, view_y; uint8_t x, y, kind, area, section; } Checkpoint;

/* What the original has in memory of the room's ground: two bits for each tile's class, four tiles
 * in a byte, two pages of 32 columns. And how far it is with filling them. */
enum { GOES_ON = 1, GOES_BACK = 2, GOES_WHERE = 3, GOES_ALONE = 0x80 /* he moves, and not the view */ };
typedef struct {
    uint8_t cells[2][30][8];
    int8_t next_row[2];         /* for the columns at the left and at the right */
    int8_t last_from, last_top; /* the first column, in fours, and the first row, a step ago */
    uint8_t goes_x, goes_y;
} Ground;

enum { FADED = 0xFF };

/* What can be written on a button, but for letters. */
enum { BUTTON_KEY_X = 'x', BUTTON_CROSS = '+', BUTTON_SQUARE = '#', BUTTON_TRIANGLE = '^', BUTTON_CIRCLE = 'o' };

enum { TEXT_AT_ONCE = 0xFF };

typedef struct Game {
    Front front; /* the title and the like; while it is on, nothing else happens */
    uint64_t changes; /* a bit for each Change that is on */
    uint32_t clock;   /* counts the steps */
    uint32_t scene_steps; /* counts those in which water, wind and fire in the scene move */
    uint8_t held, pressed; /* buttons */
    uint8_t whip_button;   /* what is written on the whip's button: a letter or BUTTON_SQUARE; 0 is the key Z */
    uint8_t text_wait;     /* pictures between two signs in the new boxes, 0 for the usual 1, or TEXT_AT_ONCE */
    int8_t turn;           /* the buttons for the menus' next page, 1, and the one before, -1; the console has none. In play they swap his sub weapon */
    bool throws;           /* the sub weapon's own button went down; the console has none */
    bool checks;           /* the button that looks for a newer version went down; the console has none */
    uint8_t held_before;   /* the player's; before Dracula comes he walks by himself */

    uint8_t mode; /* Mode */
    uint8_t mode_wait;
    uint8_t dark; /* steps until the picture shows */
    bool in_weapons; /* the status box chooses a weapon, not a relic */
    uint8_t random; /* the original's number at this step; the only chance in the rules */

    /* Where he is. A section seen from the right has bit 7 set, as in the original. */
    uint8_t kind, area, section;
    int8_t drop;  /* how many screens lower the next section is */
    bool drop_turns; /* he came from the right, so it is to be taken from the new area */
    unsigned record; /* the area in the ROM */
    Room room;

    /* The view's corner in the room, in dots, and the camera's 256ths. */
    uint16_t view_x, view_y;
    uint8_t view_x_part, view_y_part;
    Ground ground;

    Simon simon;
    WhipMove whip_move;
    bool whipped_right, whipped_aside; /* the last time, and if its end was beside the view; a figure of the ending goes by that */
    uint8_t dying, dying_wait; /* 0: alive */
    bool no_pause;             /* from the second step of that on */
    bool place_on_ground;      /* after a death */
    Checkpoint back;
    struct { uint16_t view_x, view_y; uint8_t x, y, area; } door; /* the one by which he came in */
    bool ferry_goes, ferry_turns; /* he spoke to the ferryman, and with the heart */
    bool way_here, way_shut;   /* a way that shows only for the crystal, and he is above it */
    uint8_t kneel_left;        /* steps that he still has to kneel */
    struct { bool on; uint8_t at, wait; } castle; /* before the fight with Dracula */
    bool view_locked;          /* the view stays level until he falls through the floor */

    /* The time of day. The day starts at 6, the night at 18. */
    uint8_t day, hour, minute, minute_wait;
    bool night;
    Box box;
    Menu menu;
    uint8_t wish;                  /* Wish: what it asks for in this step */
    uint8_t option[OPTION_COUNT];  /* the options as they are, for the menu; it changes them there */
    Slot slots[SLOTS];             /* and the saved games */
    uint8_t last_slot;             /* the one he saved last */
    News news;
    Seen seen;                     /* where he has been */
    Journal journal;
    uint8_t clue_shows;   /* steps in which the picture says that there is a new note in it */
    uint8_t near_someone; /* steps in which he can still speak to whom he touched; the box is ready */
    uint8_t fade, fade_next; /* how bright the colors are, 0 to 3 */

    /* What is to be heard from this step on, in this order. */
    uint8_t sounds[8], sound_count;
    uint8_t music, music_due;

    Actor actors[ACTORS];
    Actor thrown[THROWN]; /* his weapons; the type is a Weapon */
    uint8_t acting;     /* whose turn it is */
    uint16_t who;       /* the room's list of them in the ROM */
    uint16_t last_view_x, last_view_y; /* where the view was before the last step */
    uint8_t enemy_look; /* Look: how the enemies are shaded, 0 as in the original */
    int8_t moved_x, moved_y; /* how the view moved, as they see it */
    uint8_t view_jumped;     /* up, as he left Dracula's castle; they don't see that */
    bool who_at_once;   /* all in the view come, not only those at its edge */
    uint8_t safe;       /* steps until he can be hurt again */
    uint8_t laurel_for; /* and by laurels, in every other step */
    bool over_pit;      /* in the room's last row */
    bool shield_up;     /* it is before him */
    uint8_t level;      /* 0 to 6 */
    uint16_t experience;
    uint8_t level_step, level_wait;

    uint8_t flash;            /* steps until the scene has its own colors again; in a swamp it flashes */
    bool flash_shows;

    uint8_t health, health_most;
    uint8_t lives;
    uint16_t hearts;
    uint8_t weapon;           /* Weapon, the one in use */
    uint8_t swap_shows;       /* steps in which the picture still shows all he can swap to */
    int8_t swap_way;          /* 1 to the next one, -1 to the one before */
    uint8_t laurels, garlic;  /* how many */
    uint8_t whip;             /* Whip */
    uint8_t relic;            /* Relic, the one in use; the rib is a shield */
    uint8_t weapons, relics, things; /* bits of what he has; see goods.h */
} Game;

/* The title, where it all starts. The changes stay as they are, here and below. */
void game_title(Game *game);

/* A new game, at once in the first town. For tests. */
void game_start(Game *game, const Rom *rom);

/* From the title, with nothing or with what a password gave him; and after the last life, where
 * he was, but without hearts and experience. */
void game_start_anew(Game *game);
void game_start_with_password(Game *game);
void game_continue(Game *game);

/* Puts him where Game.back says, with all else as it is. For a saved game. */
void game_resume(Game *game);

void game_step(Game *game, const Rom *rom, uint8_t buttons);

/* Sends him to a section, as if he walked there: from its left side, or with bit 7 set from
 * its right one. For tests. */
void game_enter(Game *game, int kind, int area, int section);

/* What the player sees, from the view's left edge: from 0 to 256 as in the original, or in a wide picture 372 dots,
 * which stop at the room's ends. A room of one screen is no wider than it was. Ask this, and not 0 and 255,
 * whenever something depends on being in sight. */
typedef struct { int from, to; } Sight;
Sight game_sight(const Game *game, int view_x);

/* In a house or a mansion. The clock stands still there. */
static inline bool game_inside(const Game *g) {
    enum { FIRST_HOUSE = 7, FIRST_MANSION = 6 };
    return (g->kind == KIND_TOWN && g->area >= FIRST_HOUSE) || (g->kind == KIND_MANSION && g->area >= FIRST_MANSION);
}

/* Asks for a sound or a piece of music, by the original's numbers; see sound.h. */
static inline void game_sound(Game *g, uint8_t sound) {
    if (g->sound_count < sizeof g->sounds) g->sounds[g->sound_count++] = sound;
    if (sound == SOUND_STOP || sound == SOUND_FADE) g->music = 0;
}

/* The place's music, by day or by night. */
void game_music(Game *game, const Rom *rom);

/* The tile at a place in the view, off from it by some dots. */
TileClass game_tile(const Game *game, int x, int y);

/* The same for a place beside the view as well. */
TileClass game_tile_wide(const Game *game, int x, int y);

/* A block of two by two tiles is gone. */
void game_break_block(Game *game, int col, int row);

/* The door behind him, before the fight with Dracula. */
void game_shut_door(Game *game);

/* Play stops while he blinks and all his health comes back. */
void game_level_up(Game *game);

/* Whether he can be in it: air, or a swamp. */
static inline bool tile_open(TileClass tile) { return tile == TILE_AIR || tile == TILE_SWAMP; }

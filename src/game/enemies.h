/* What each type does in a step, and what actor.c has for them. */
#pragma once
#include "game.h"

/* Whether the game has the rules of a type yet. */
bool enemy_known(uint8_t type);
void enemy_step(Game *game, const Rom *rom, Actor *actor);

/* Towards Simon. Speeds are in 256ths of a dot a step, forward ones where not said otherwise. */
void actor_face(const Game *game, Actor *actor);
void actor_go(Actor *actor, int speed);
void actor_go_to_simon(const Game *game, Actor *actor, int speed);
void actor_turn(Actor *actor);
void actor_turn_at_wall(const Game *game, const Rom *rom, Actor *actor);
void actor_turn_at_edge(const Game *game, const Rom *rom, Actor *actor);
void actor_stop(Actor *actor);
void actor_move(Actor *actor); /* by its speeds; it may be gone after that */
void actor_snap(const Game *game, Actor *actor); /* up onto the tile's edge */
void actor_set_motion(Actor *actor, const Rom *rom, uint8_t row);
void actor_remove(Actor *actor);

/* It stays with the scene when the view moves; it may be gone after that. */
void actor_follow_view(Actor *actor, int dx, int dy);
Actor *actor_free(Game *game); /* a place for a new one, or NULL */

/* Both are false in every other step, in which the original doesn't look. */
bool actor_blocked(const Game *game, const Rom *rom, const Actor *actor, int dx, int dy);
bool actor_over_edge(const Game *game, const Rom *rom, const Actor *actor, int dx, int dy);

/* An angle has 64 parts of the circle, from the right and downwards. There are six speeds. */
void actor_fly(Actor *actor, const Rom *rom, uint8_t angle, int speed);
void actor_shoot(Game *game, const Rom *rom, const Actor *from, ActorType type, uint8_t angle);
void actor_shoot_at_simon(Game *game, const Rom *rom, const Actor *from, ActorType type);

/* In places.c. */
void hermit(Game *game, const Rom *rom, Actor *actor);
void whirlwind(Game *game, const Rom *rom, Actor *actor);
void ferryman(Game *game, const Rom *rom, Actor *actor);
void ferry(Game *game, Actor *actor);

/* In bosses.c. */
void boss_death(Game *game, const Rom *rom, Actor *actor);
void boss_scythe(Game *game, const Rom *rom, Actor *actor);
void boss_carmilla(Game *game, const Rom *rom, Actor *actor);
void boss_tear(Actor *actor, const Rom *rom);
void boss_prize(Game *game, const Rom *rom, Actor *actor);
void boss_ember(Game *game, Actor *actor);
void boss_pyre(const Game *game, Actor *actor);
void boss_dracula(Game *game, const Rom *rom, Actor *actor);
void boss_shot(const Game *game, Actor *actor);
void boss_burns(Game *game, Actor *actor);
void dracula_comes(Game *game);

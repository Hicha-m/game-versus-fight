#ifndef TRAVERSAL_INTERNAL_H
#define TRAVERSAL_INTERNAL_H

#include "game/combat/combat.h"

Fighter probe_fighter_at(Vec2 position, bool has_sword);
bool probe_fighter_step(Fighter *probe, const Room *room, const PlayerCommand *command);
bool tile_is_standable(TileType tile);

#endif

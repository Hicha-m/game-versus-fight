#ifndef TERRAIN_CHECKS_H
#define TERRAIN_CHECKS_H

#include "game/arena/arena.h"

bool combat_room_playable(const Room *room);
bool combat_room_surfaces_reachable(const Room *room);

#endif

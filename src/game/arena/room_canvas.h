#ifndef ROOM_CANVAS_H
#define ROOM_CANVAS_H

#include "game/arena/arena.h"
#include "terrain_piece.h"

#define GROUND_BASE_ROW (ROOM_HEIGHT_TILES - 2)
#define TOP_VISIBLE_ROW 11

void room_clear(Room *room, ArenaTheme theme);
void room_stamp_shape(Room *room, const PieceShape *shape, i32 first_column, i32 base_level);
void room_finish(Room *room, i32 width_tiles, i32 duel_center);
void room_unfold_left_half(Room *room, i32 half_width);
void room_copy_mirrored(const Room *source, Room *destination);

#endif

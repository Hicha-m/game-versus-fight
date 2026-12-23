#ifndef TERRAIN_PIECE_H
#define TERRAIN_PIECE_H

#include "game/arena/arena.h"
#include "jump_limits.h"

#define PIECE_MAX_ROWS 10
#define PIECE_MAX_WIDTH ROOM_MAX_WIDTH_TILES

typedef enum PieceSymbol
{
    SYMBOL_EMPTY = '.',
    SYMBOL_GROUND = '#',
    SYMBOL_PLATFORM = '-',
    SYMBOL_CLOUD = '~',
    SYMBOL_SPIKE_PIT = '^',
    SYMBOL_BRIDGE_OVER_SPIKES = '=',
    SYMBOL_CEILING = '@'
} PieceSymbol;

typedef enum PieceRole
{
    PIECE_LINK,
    PIECE_DUEL_HALF,
    PIECE_OBSTACLE
} PieceRole;

typedef struct TerrainPiece
{
    const char *name;
    PieceRole role;
    u32 themes;
    i32 tier;
    bool fits_corridor;
    i32 max_stretch;
    const char *stretch_columns;
    const char *rows[PIECE_MAX_ROWS];
} TerrainPiece;

typedef struct PieceShape
{
    i32 width;
    i32 height;
    i32 entry_level;
    i32 exit_level;
    char cells[PIECE_MAX_ROWS][PIECE_MAX_WIDTH];
} PieceShape;

i32 terrain_piece_count(void);
const TerrainPiece *terrain_piece_at(i32 index);

bool piece_shape_from_rows(PieceShape *shape, const char *const *rows, const char *stretch_columns,
                           i32 stretch);
void piece_shape_flip(PieceShape *shape);
bool piece_shape_fits_jump(const PieceShape *shape, JumpLimits limits);

#endif

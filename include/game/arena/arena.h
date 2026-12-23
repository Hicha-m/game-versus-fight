#ifndef ARENA_H
#define ARENA_H

#include "core/types.h"
#include "core/constants.h"

#define CLOUD_SUPPORT_DURATION 0.45f
#define CLOUD_RECOVERY_SPEED 0.5f
#define CLOUD_REGROWTH_DURATION 6.0f

typedef enum TileType
{
    TILE_EMPTY = 0,
    TILE_SOLID,
    TILE_PLATFORM,
    TILE_HAZARD,
    TILE_CLOUD
} TileType;

typedef enum RoomType
{
    ROOM_TYPE_START_A = 0,
    ROOM_TYPE_MID_LEFT,
    ROOM_TYPE_CENTER,
    ROOM_TYPE_MID_RIGHT,
    ROOM_TYPE_END_B
} RoomType;

typedef enum RoomDirection
{
    ROOM_DIR_LEFT_TO_RIGHT = 0,
    ROOM_DIR_RIGHT_TO_LEFT
} RoomDirection;

typedef enum ArenaGenerationMode
{
    ARENA_MODE_DEFAULT = 0,
    ARENA_MODE_PROCEDURAL,
    ARENA_MODE_CORRIDOR
} ArenaGenerationMode;

typedef enum ArenaTheme
{
    ARENA_THEME_CASTLE,
    ARENA_THEME_WILDS,
    ARENA_THEME_MINES,
    ARENA_THEME_CLOUDS
} ArenaTheme;

typedef struct ArenaOptions
{
    ArenaTheme theme;
    ArenaGenerationMode mode;
    u32 seed;
    i32 difficulty;
} ArenaOptions;

typedef struct RoomSpawn
{
    Vec2 attacker_spawn;
    Vec2 defender_spawn;
} RoomSpawn;

typedef struct RoomTransition
{
    f32 left_trigger_x;
    f32 right_trigger_x;
} RoomTransition;

typedef struct Room
{
    ArenaTheme theme;
    RoomType type;
    RoomDirection direction;

    i32 width_tiles;
    i32 height_tiles;

    TileType tiles[ROOM_HEIGHT_TILES][ROOM_MAX_WIDTH_TILES];
    f32 cloud_wear[ROOM_HEIGHT_TILES][ROOM_MAX_WIDTH_TILES];

    RoomSpawn spawns;
    RoomTransition transition;
} Room;

typedef struct Arena
{
    Room rooms[ROOM_COUNT];
    i32 room_count;
    i32 current_room;
} Arena;

bool arena_init(Arena *arena);
void arena_shutdown(Arena *arena);

void arena_build_default(Arena *arena);

bool arena_init_with_options(Arena *arena, const ArenaOptions *options);
void arena_build_room_pair(Arena *arena, const ArenaOptions *options, i32 distance_from_center,
                           i32 attempt);

ArenaOptions arena_options_default(void);
ArenaOptions arena_options_procedural(u32 seed, i32 difficulty);
ArenaOptions arena_options_corridor(u32 seed);

Room *arena_get_current_room(Arena *arena);
const Room *arena_get_current_room_const(const Arena *arena);
const Room *arena_get_room_const(const Arena *arena, i32 room_index);
i32 arena_middle_room_index(const Arena *arena);
bool arena_set_middle_room(Arena *arena);

TileType room_get_tile(const Room *room, i32 tx, i32 ty);
void room_wear_cloud(Room *room, i32 column, i32 row, f32 dt);
void room_recover_clouds(Room *room, f32 dt);

bool arena_can_transition_left(const Arena *arena, const Vec2 *player_pos);
bool arena_can_transition_right(const Arena *arena, const Vec2 *player_pos);
bool arena_transition_left(Arena *arena);
bool arena_transition_right(Arena *arena);

bool room_validate_spawns(const Room *room);

#endif

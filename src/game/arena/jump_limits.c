#include "jump_limits.h"
#include "core/constants.h"

#define RISE_MARGIN 8.0f
#define TAKEOFF_MARGIN 48.0f
#define LANDING_MARGIN PLAYER_WIDTH

JumpLimits jump_limits_from_player(void)
{
    f32 rise = PLAYER_JUMP_SPEED * PLAYER_JUMP_SPEED / (2.0f * PLAYER_GRAVITY);
    f32 air_time = -2.0f * PLAYER_JUMP_SPEED / PLAYER_GRAVITY;
    f32 distance = air_time * PLAYER_MOVE_SPEED;
    return (JumpLimits){
        .rise_tiles = (i32)((rise - RISE_MARGIN) / TILE_SIZE),
        .gap_tiles = (i32)((distance - TAKEOFF_MARGIN - LANDING_MARGIN) / TILE_SIZE),
    };
}

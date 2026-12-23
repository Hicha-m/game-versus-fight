#include "fighter_pose.h"

#include <math.h>

#define WALK_ANIMATION_SPEED 20.0f
#define FORWARD_JUMP_SPEED 60.0f
#define GET_UP_DURATION 0.18f
#define CLIMB_SPEED -20.0f
#define DEFAULT_STRIKE_DURATION (DEFAULT_ATTACK_DURATION * ATTACK_DURATION_MULTIPLIER)

static const ClipId action_clips[FIGHTER_ACTION_COUNT][2] = {
    [FIGHTER_ACTION_IDLE] = {CLIP_STAND_UNARMED, CLIP_STAND_MID},
    [FIGHTER_ACTION_RUN] = {CLIP_RUN, CLIP_RUN},
    [FIGHTER_ACTION_JUMP] = {CLIP_JUMP, CLIP_JUMP},
    [FIGHTER_ACTION_FALL] = {CLIP_FALL, CLIP_FALL},
    [FIGHTER_ACTION_ATTACK_HIGH] = {CLIP_PUNCH, CLIP_ATTACK_HIGH},
    [FIGHTER_ACTION_ATTACK_MID] = {CLIP_PUNCH, CLIP_ATTACK_MID},
    [FIGHTER_ACTION_ATTACK_LOW] = {CLIP_PUNCH, CLIP_ATTACK_LOW},
    [FIGHTER_ACTION_THROW] = {CLIP_THROW, CLIP_THROW},
    [FIGHTER_ACTION_ROLL] = {CLIP_ROLL, CLIP_ROLL},
    [FIGHTER_ACTION_STUN] = {CLIP_STUN_UNARMED, CLIP_STUN_ARMED},
    [FIGHTER_ACTION_DEAD] = {CLIP_DEATH_GROUND, CLIP_DEATH_GROUND},
    [FIGHTER_ACTION_CROUCH] = {CLIP_CROUCH, CLIP_CROUCH},
    [FIGHTER_ACTION_DIVE_KICK] = {CLIP_DIVE_KICK, CLIP_DIVE_KICK},
    [FIGHTER_ACTION_SWEEP] = {CLIP_SWEEP, CLIP_SWEEP},
    [FIGHTER_ACTION_KNOCKED_DOWN] = {CLIP_KNOCKED_DOWN, CLIP_KNOCKED_DOWN},
    [FIGHTER_ACTION_WALL_SLIDE] = {CLIP_WALL_SLIDE, CLIP_WALL_SLIDE},
};

static const ClipId stand_clips[] = {CLIP_STAND_HIGH, CLIP_STAND_MID, CLIP_STAND_LOW};
static const ClipId walk_clips[] = {CLIP_WALK_HIGH, CLIP_WALK_MID, CLIP_WALK_LOW};

f32 fighter_center_x(const FighterState *state)
{
    return state->pos.x + PLAYER_WIDTH * 0.5f;
}

RectF fighter_body_rect(const FighterState *state)
{
    bool low = !state->alive || state->crouching || state->knocked_down ||
               state->action == FIGHTER_ACTION_ROLL;
    f32 height = low ? PLAYER_HEIGHT * 0.5f : PLAYER_HEIGHT;
    return (RectF){state->pos.x, state->pos.y + PLAYER_HEIGHT - height, PLAYER_WIDTH, height};
}

static ClipId idle_clip(const FighterState *state)
{
    bool walking = fabsf(state->vel.x) > WALK_ANIMATION_SPEED;
    if (!state->has_sword)
        return walking ? CLIP_RUN : CLIP_STAND_UNARMED;
    if (state->throw_ready)
        return CLIP_THROW_READY;
    return walking ? walk_clips[state->sword_line] : stand_clips[state->sword_line];
}

static ClipId living_clip(const FighterState *state)
{
    switch (state->action)
    {
    case FIGHTER_ACTION_IDLE:
        return idle_clip(state);
    case FIGHTER_ACTION_JUMP:
        return fabsf(state->vel.x) > FORWARD_JUMP_SPEED ? CLIP_JUMP_FORWARD : CLIP_JUMP;
    case FIGHTER_ACTION_THROW:
        return state->grounded ? CLIP_THROW : CLIP_THROW_AIR;
    case FIGHTER_ACTION_DIVE_KICK:
        return state->grounded ? CLIP_DIVE_LANDING : CLIP_DIVE_KICK;
    case FIGHTER_ACTION_KNOCKED_DOWN:
        return state->stun_timer < GET_UP_DURATION ? CLIP_GET_UP : CLIP_KNOCKED_DOWN;
    case FIGHTER_ACTION_WALL_SLIDE:
        return state->vel.y < CLIMB_SPEED ? CLIP_WALL_CLIMB : CLIP_WALL_SLIDE;
    default:
        return action_clips[state->action][state->has_sword];
    }
}

static f32 action_progress(const FighterState *state)
{
    if (state->action == FIGHTER_ACTION_KNOCKED_DOWN)
        return 1 - state->stun_timer / GET_UP_DURATION;
    if (state->action_duration > 0)
        return state->action_time / state->action_duration;
    return state->animation_time / DEFAULT_STRIKE_DURATION;
}

static i32 pose_frame(ClipId clip, ClipCursor cursor)
{
    return clip_frame_index(clip_definition(clip), clip_get(clip)->frame_count, cursor);
}

FighterPose fighter_living_pose(const FighterState *state)
{
    ClipId clip = living_clip(state);
    f32 forward = state->facing_right ? 1.0f : -1.0f;
    ClipCursor cursor = {.time = state->animation_time,
                         .progress = action_progress(state),
                         .distance = state->pos.x * forward};
    bool against_wall = clip_definition(clip)->anchor == ANCHOR_WALL && state->wall_direction != 0;
    bool faces_left = against_wall ? state->wall_direction < 0 : !state->facing_right;
    return (FighterPose){.clip = clip, .frame = pose_frame(clip, cursor), .mirrored = faces_left};
}

FighterPose fighter_pose(const FighterState *state, const Room *room)
{
    return state->alive && state->action != FIGHTER_ACTION_DEAD ? fighter_living_pose(state)
                                                                : fighter_corpse_pose(state, room);
}

f32 ground_distance_below(const Room *room, f32 left, f32 right, f32 feet_y)
{
    i32 first_column = (i32)floorf(left / TILE_SIZE);
    i32 last_column = (i32)floorf((right - 0.01f) / TILE_SIZE);
    i32 first_row = (i32)ceilf((feet_y - 0.5f) / TILE_SIZE);
    for (i32 row = first_row; row < room->height_tiles; row++)
        for (i32 column = first_column; column <= last_column; column++)
            if (room_get_tile(room, column, row) != TILE_EMPTY)
                return fmaxf(0, row * TILE_SIZE - feet_y);
    return (room->height_tiles + 2) * TILE_SIZE - feet_y;
}

FighterPose fighter_corpse_pose(const FighterState *state, const Room *room)
{
    f32 distance = ground_distance_below(room, state->pos.x, state->pos.x + PLAYER_WIDTH,
                                         state->pos.y + PLAYER_HEIGHT);
    f32 time = state->animation_time;
    f32 landing_time = sqrtf(2 * distance / PLAYER_GRAVITY);
    FighterPose pose = {.clip = CLIP_DEATH_GROUND, .mirrored = !state->facing_right};
    if (landing_time > 0.1f)
        pose.clip = time < landing_time ? CLIP_DEATH_AIR : CLIP_DEATH_LANDED;
    pose.fall_offset = fminf(distance, PLAYER_GRAVITY * time * time * 0.5f);
    f32 clip_time = pose.clip == CLIP_DEATH_LANDED ? time - landing_time : time;
    pose.frame = pose_frame(pose.clip, (ClipCursor){.time = clip_time});
    return pose;
}

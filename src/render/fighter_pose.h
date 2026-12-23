#ifndef RENDER_FIGHTER_POSE_H
#define RENDER_FIGHTER_POSE_H

#include "clips.h"
#include "game/combat/combat.h"

#define FIGHTER_ACTION_COUNT (FIGHTER_ACTION_WALL_SLIDE + 1)

typedef struct FighterPose
{
    ClipId clip;
    i32 frame;
    bool mirrored;
    f32 fall_offset;
} FighterPose;

FighterPose fighter_pose(const FighterState *state, const Room *room);
FighterPose fighter_living_pose(const FighterState *state);
FighterPose fighter_corpse_pose(const FighterState *state, const Room *room);
f32 ground_distance_below(const Room *room, f32 left, f32 right, f32 feet_y);
f32 fighter_center_x(const FighterState *state);
RectF fighter_body_rect(const FighterState *state);

#endif

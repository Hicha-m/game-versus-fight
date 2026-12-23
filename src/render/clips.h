#ifndef RENDER_CLIPS_H
#define RENDER_CLIPS_H

#include <SDL3/SDL.h>
#include "core/types.h"

#define CLIP_MAX_FRAMES 32
#define ATTACK_CONTACT_START_RATIO 0.2f
#define ATTACK_CONTACT_END_RATIO 0.65f

typedef enum ClipId
{
    CLIP_STAND_UNARMED,
    CLIP_STAND_HIGH,
    CLIP_STAND_MID,
    CLIP_STAND_LOW,
    CLIP_WALK_HIGH,
    CLIP_WALK_MID,
    CLIP_WALK_LOW,
    CLIP_THROW_READY,
    CLIP_RUN,
    CLIP_JUMP,
    CLIP_JUMP_FORWARD,
    CLIP_FALL,
    CLIP_ATTACK_HIGH,
    CLIP_ATTACK_MID,
    CLIP_ATTACK_LOW,
    CLIP_PUNCH,
    CLIP_THROW,
    CLIP_THROW_AIR,
    CLIP_ROLL,
    CLIP_CROUCH,
    CLIP_DIVE_KICK,
    CLIP_DIVE_LANDING,
    CLIP_SWEEP,
    CLIP_STUN_ARMED,
    CLIP_STUN_UNARMED,
    CLIP_KNOCKED_DOWN,
    CLIP_GET_UP,
    CLIP_WALL_SLIDE,
    CLIP_WALL_CLIMB,
    CLIP_DEATH_GROUND,
    CLIP_DEATH_AIR,
    CLIP_DEATH_LANDED,
    CLIP_BLOOD,
    CLIP_COUNT
} ClipId;

typedef enum ClipPlayback
{
    PLAYBACK_TIME,
    PLAYBACK_PROGRESS,
    PLAYBACK_STRIKE,
    PLAYBACK_DISTANCE
} ClipPlayback;

typedef enum ClipAnchor
{
    ANCHOR_FEET,
    ANCHOR_CANVAS,
    ANCHOR_WALL
} ClipAnchor;

typedef enum SwordAttachment
{
    SWORD_IN_HAND,
    SWORD_ON_CANVAS
} SwordAttachment;

typedef struct StrikeFrames
{
    i32 contact_first;
    i32 contact_last;
    i32 recovery_first;
} StrikeFrames;

typedef struct ClipDefinition
{
    const char *sprite;
    i32 first_frame;
    i32 frame_limit;
    bool loops;
    ClipPlayback playback;
    f32 rate;
    ClipAnchor anchor;
    StrikeFrames strike;
    const char *sword_sprite;
    SwordAttachment sword_attachment;
    SDL_Point sword_offset;
} ClipDefinition;

typedef struct ClipFrame
{
    SDL_Texture *texture;
    SDL_Texture *mirrored_texture;
    i32 width;
    i32 height;
    i32 left;
    i32 right;
    i32 top;
    i32 bottom;
    SDL_Point hand;
    SDL_Point grip;
} ClipFrame;

typedef struct Clip
{
    ClipFrame frames[CLIP_MAX_FRAMES];
    i32 frame_count;
    ClipFrame sword_frames[CLIP_MAX_FRAMES];
    i32 sword_frame_count;
    f32 body_x;
    i32 front_x;
    i32 canvas_bottom;
} Clip;

typedef struct ClipCursor
{
    f32 time;
    f32 progress;
    f32 distance;
} ClipCursor;

const ClipDefinition *clip_definition(ClipId id);
i32 clip_frame_index(const ClipDefinition *definition, i32 frame_count, ClipCursor cursor);

void clips_load(SDL_Renderer *renderer);
void clips_unload(void);
const Clip *clip_get(ClipId id);
const ClipFrame *clip_get_frame(ClipId id, i32 index);
const ClipFrame *clip_get_sword_frame(ClipId id, i32 index);

#endif

#include "clips.h"

#include <math.h>

#define THRUST_FRAMES {.contact_first = 3, .contact_last = 10, .recovery_first = 13}
#define PUNCH_FRAMES {.contact_first = 2, .contact_last = 7, .recovery_first = 8}
#define SWEEP_FRAMES {.contact_first = 3, .contact_last = 6, .recovery_first = 7}

static const ClipDefinition definitions[CLIP_COUNT] = {
    [CLIP_STAND_UNARMED] = {.sprite = "sManNoWeaponStand", .loops = true, .rate = 14},
    [CLIP_STAND_HIGH] = {.sprite = "sManSwordStandHi", .loops = true, .rate = 12},
    [CLIP_STAND_MID] = {.sprite = "sManSwordStandMed", .loops = true, .rate = 12},
    [CLIP_STAND_LOW] = {.sprite = "sManSwordStandLo", .loops = true, .rate = 12},
    [CLIP_WALK_HIGH] = {.sprite = "sManSwordForwardHi",
                        .loops = true,
                        .playback = PLAYBACK_DISTANCE,
                        .rate = 10},
    [CLIP_WALK_MID] = {.sprite = "sManSwordForwardMed",
                       .loops = true,
                       .playback = PLAYBACK_DISTANCE,
                       .rate = 10},
    [CLIP_WALK_LOW] = {.sprite = "sManSwordForwardLo",
                       .loops = true,
                       .playback = PLAYBACK_DISTANCE,
                       .rate = 10},
    [CLIP_THROW_READY] = {.sprite = "sManThrowStanding",
                          .frame_limit = 2,
                          .loops = true,
                          .rate = 5,
                          .sword_sprite = "sSwordThrowStanding",
                          .sword_attachment = SWORD_ON_CANVAS,
                          .sword_offset = {-5, -11}},
    [CLIP_RUN] = {.sprite = "sManRun",
                  .loops = true,
                  .playback = PLAYBACK_DISTANCE,
                  .rate = 9,
                  .sword_sprite = "sSwordRun",
                  .sword_attachment = SWORD_ON_CANVAS,
                  .sword_offset = {12, -3}},
    [CLIP_JUMP] = {.sprite = "sManJump",
                   .rate = 15,
                   .anchor = ANCHOR_CANVAS,
                   .sword_sprite = "sSwordJump"},
    [CLIP_JUMP_FORWARD] = {.sprite = "sManJumpForward",
                           .rate = 1,
                           .sword_sprite = "sSwordJumpForward"},
    [CLIP_FALL] = {.sprite = "sManFall",
                   .loops = true,
                   .rate = 14,
                   .anchor = ANCHOR_CANVAS,
                   .sword_sprite = "sSwordFall",
                   .sword_attachment = SWORD_ON_CANVAS,
                   .sword_offset = {0, -9}},
    [CLIP_ATTACK_HIGH] = {.sprite = "sManSwordAttackHi",
                          .playback = PLAYBACK_STRIKE,
                          .strike = THRUST_FRAMES},
    [CLIP_ATTACK_MID] = {.sprite = "sManSwordAttackMed",
                         .playback = PLAYBACK_STRIKE,
                         .strike = THRUST_FRAMES},
    [CLIP_ATTACK_LOW] = {.sprite = "sManSwordAttackLo",
                         .playback = PLAYBACK_STRIKE,
                         .strike = THRUST_FRAMES},
    [CLIP_PUNCH] = {.sprite = "sManNoWeaponAttackPunch",
                    .playback = PLAYBACK_STRIKE,
                    .strike = PUNCH_FRAMES},
    [CLIP_THROW] = {.sprite = "sManThrowStanding", .first_frame = 3, .playback = PLAYBACK_PROGRESS},
    [CLIP_THROW_AIR] = {.sprite = "sManThrowMidAir",
                        .first_frame = 3,
                        .playback = PLAYBACK_PROGRESS},
    [CLIP_ROLL] = {.sprite = "sManJumpRoll",
                   .playback = PLAYBACK_PROGRESS,
                   .sword_sprite = "sSwordRoll",
                   .sword_attachment = SWORD_ON_CANVAS,
                   .sword_offset = {0, 2}},
    [CLIP_CROUCH] = {.sprite = "sManCrawl",
                     .loops = true,
                     .playback = PLAYBACK_DISTANCE,
                     .rate = 9,
                     .sword_sprite = "sSwordCrawl",
                     .sword_attachment = SWORD_ON_CANVAS,
                     .sword_offset = {15, -5}},
    [CLIP_DIVE_KICK] = {.sprite = "sManDiveKick",
                        .playback = PLAYBACK_PROGRESS,
                        .sword_sprite = "sSwordDiveKick",
                        .sword_attachment = SWORD_ON_CANVAS,
                        .sword_offset = {5, -4}},
    [CLIP_DIVE_LANDING] = {.sprite = "sManDiveKickSkid",
                           .playback = PLAYBACK_PROGRESS,
                           .sword_sprite = "sSwordDivekickSkid",
                           .sword_attachment = SWORD_ON_CANVAS},
    [CLIP_SWEEP] = {.sprite = "sManSweepTheLeg",
                    .playback = PLAYBACK_STRIKE,
                    .strike = SWEEP_FRAMES,
                    .sword_sprite = "sSwordSweepTheLeg",
                    .sword_attachment = SWORD_ON_CANVAS,
                    .sword_offset = {3, -4}},
    [CLIP_STUN_ARMED] = {.sprite = "sManPushedBackMid", .rate = 36, .sword_sprite = "sSwordJump"},
    [CLIP_STUN_UNARMED] = {.sprite = "sManNoWeaponStandPunchedHi", .rate = 36},
    [CLIP_KNOCKED_DOWN] = {.sprite = "sManTripBackwards", .frame_limit = 8, .rate = 24},
    [CLIP_GET_UP] = {.sprite = "sManGetUp", .playback = PLAYBACK_PROGRESS},
    [CLIP_WALL_SLIDE] = {.sprite = "sManSlideDownWall",
                         .rate = 1,
                         .anchor = ANCHOR_WALL,
                         .sword_sprite = "sSwordSlideDownWall",
                         .sword_attachment = SWORD_ON_CANVAS},
    [CLIP_WALL_CLIMB] = {.sprite = "sManRunUpWall",
                         .loops = true,
                         .rate = 16,
                         .anchor = ANCHOR_WALL,
                         .sword_sprite = "sSwordRunUpWall",
                         .sword_attachment = SWORD_ON_CANVAS},
    [CLIP_DEATH_GROUND] = {.sprite = "sManCollapse2", .rate = 28},
    [CLIP_DEATH_AIR] = {.sprite = "sManDeadFall", .first_frame = 3, .rate = 14},
    [CLIP_DEATH_LANDED] = {.sprite = "sManCollapse2", .first_frame = 14, .rate = 20},
    [CLIP_BLOOD] = {.sprite = "sBloodEffect", .rate = 24, .anchor = ANCHOR_CANVAS},
};

const ClipDefinition *clip_definition(ClipId id)
{
    return id >= 0 && id < CLIP_COUNT ? &definitions[id] : NULL;
}

static i32 clamp_frame(i32 frame, i32 frame_count)
{
    if (frame < 0)
        return 0;
    return frame < frame_count ? frame : frame_count - 1;
}

static i32 wrap_frame(i32 frame, i32 frame_count)
{
    i32 wrapped = frame % frame_count;
    return wrapped < 0 ? wrapped + frame_count : wrapped;
}

static i32 frame_in_span(i32 first, i32 last, f32 progress)
{
    i32 count = last - first + 1;
    return first + clamp_frame((i32)(progress * count), count);
}

static i32 strike_frame(const StrikeFrames *strike, i32 frame_count, f32 progress)
{
    if (progress < ATTACK_CONTACT_START_RATIO)
        return frame_in_span(0, strike->contact_first - 1, progress / ATTACK_CONTACT_START_RATIO);
    if (progress <= ATTACK_CONTACT_END_RATIO)
        return frame_in_span(strike->contact_first, strike->contact_last,
                             (progress - ATTACK_CONTACT_START_RATIO) /
                                 (ATTACK_CONTACT_END_RATIO - ATTACK_CONTACT_START_RATIO));
    return frame_in_span(strike->recovery_first, frame_count - 1,
                         (progress - ATTACK_CONTACT_END_RATIO) / (1 - ATTACK_CONTACT_END_RATIO));
}

i32 clip_frame_index(const ClipDefinition *definition, i32 frame_count, ClipCursor cursor)
{
    if (!definition || frame_count <= 0)
        return 0;
    i32 frame = 0;
    switch (definition->playback)
    {
    case PLAYBACK_TIME:
        frame = (i32)floorf(cursor.time * definition->rate);
        break;
    case PLAYBACK_DISTANCE:
        frame = (i32)floorf(cursor.distance / definition->rate);
        break;
    case PLAYBACK_PROGRESS:
        frame = (i32)floorf(cursor.progress * frame_count);
        break;
    case PLAYBACK_STRIKE:
        frame = strike_frame(&definition->strike, frame_count, cursor.progress);
        break;
    }
    return definition->loops ? wrap_frame(frame, frame_count) : clamp_frame(frame, frame_count);
}

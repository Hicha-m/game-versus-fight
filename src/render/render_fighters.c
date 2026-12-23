#include "render_internal.h"

#define CHEST_HEIGHT 26.0f

static const SDL_Color bounds_color = {255, 0, 255, 255};

SpritePlacement fighter_placement(const FighterState *state, const FighterPose *pose)
{
    const Clip *clip = clip_get(pose->clip);
    const ClipFrame *frame = &clip->frames[pose->frame];
    ClipAnchor anchor = clip_definition(pose->clip)->anchor;
    f32 direction = pose->mirrored ? -1.0f : 1.0f;
    SpritePlacement placement = {.mirrored = pose->mirrored};
    placement.world.x = fighter_center_x(state);
    placement.world.y = state->pos.y + PLAYER_HEIGHT + pose->fall_offset;
    placement.origin.x = clip->body_x;
    placement.origin.y = (f32)(anchor == ANCHOR_FEET ? frame->bottom : clip->canvas_bottom);
    if (anchor == ANCHOR_WALL)
    {
        placement.world.x += direction * PLAYER_WIDTH * 0.5f;
        placement.origin.x = (f32)clip->front_x;
    }
    return placement;
}

static void render_blood(const RenderView *view, const FighterState *state, SDL_Color color)
{
    const ClipDefinition *definition = clip_definition(CLIP_BLOOD);
    const Clip *clip = clip_get(CLIP_BLOOD);
    i32 index = (i32)(state->animation_time * definition->rate);
    const ClipFrame *frame = clip_get_frame(CLIP_BLOOD, index);
    if (!frame)
        return;
    SpritePlacement placement = {
        .world = {fighter_center_x(state), state->pos.y + PLAYER_HEIGHT - CHEST_HEIGHT},
        .origin = {0, clip->frames[0].bottom - 1.0f},
        .mirrored = state->facing_right};
    draw_sprite(view, frame, placement, color);
}

static void render_body_fallback(const RenderView *view, const Fighter *fighter, SDL_Color color)
{
    RectF body = fighter_body_rect(&fighter->state);
    draw_world_rect(view, (SDL_FRect){body.x, body.y, body.w, body.h}, color);
    render_sword_line(view, fighter, color_white);
}

void render_fighter(const RenderView *view, const Fighter *fighter, const Room *room,
                    SDL_Color color)
{
    const FighterState *state = &fighter->state;
    FighterPose pose = fighter_pose(state, room);
    if (state->alive && !clip_get_frame(pose.clip, pose.frame))
        pose = (FighterPose){.clip = CLIP_STAND_UNARMED, .mirrored = !state->facing_right};
    const ClipFrame *frame = clip_get_frame(pose.clip, pose.frame);
    if (!frame)
    {
        render_body_fallback(view, fighter, color);
        return;
    }
    SpritePlacement placement = fighter_placement(state, &pose);
    placement.world.x += sword_recoil(fighter, frame, placement);
    draw_sprite(view, frame, placement, color);
    if (state->alive)
        render_fighter_sword(view, fighter, &pose, placement);
    else
        render_blood(view, state, color);
}

void render_fighter_bounds(const RenderView *view, const Fighter *fighter)
{
    RectF body = fighter_body_rect(&fighter->state);
    SDL_FPoint corner = view_from_world(view, body.x, body.y);
    SDL_FRect outline = {corner.x, corner.y, body.w, body.h};
    draw_set_color(view->renderer, bounds_color);
    SDL_RenderRect(view->renderer, &outline);
    render_sword_line(view, fighter, bounds_color);
}

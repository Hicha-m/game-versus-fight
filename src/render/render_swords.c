#include "render_internal.h"

#include <math.h>

#define BLADE_MIN_PIXELS 8
#define BLADE_MAX_RECOIL_PIXELS 3
#define GUARD_POSITION 2
#define GROUND_SNAP_DISTANCE 6.0f

typedef struct Blade
{
    SDL_FPoint hand;
    SDL_FPoint tip;
    f32 direction;
} Blade;

static f32 direction_of(bool mirrored)
{
    return mirrored ? -1.0f : 1.0f;
}

static SDL_FPoint hand_position(const ClipFrame *frame, SpritePlacement body)
{
    f32 forward = (frame->hand.x + 1 - body.origin.x) * SPRITE_PIXEL_SIZE;
    f32 down = (frame->hand.y + 0.5f - body.origin.y) * SPRITE_PIXEL_SIZE;
    return (SDL_FPoint){body.world.x + forward * direction_of(body.mirrored), body.world.y + down};
}

static SDL_FPoint simulated_tip(const Fighter *fighter)
{
    f32 direction = direction_of(!fighter->state.facing_right);
    f32 reach = PLAYER_WIDTH * 0.5f + combat_sword_reach(fighter);
    return (SDL_FPoint){fighter_center_x(&fighter->state) + direction * reach,
                        combat_sword_y(fighter)};
}

void render_sword_line(const RenderView *view, const Fighter *fighter, SDL_Color color)
{
    f32 reach = combat_sword_reach(fighter);
    if (reach <= 0)
        return;
    f32 front = fighter_center_x(&fighter->state) + PLAYER_WIDTH * 0.5f;
    f32 left = fighter->state.facing_right ? front : front - PLAYER_WIDTH - reach;
    draw_world_rect(view, (SDL_FRect){left, combat_sword_y(fighter), reach, 1}, color);
}

f32 sword_recoil(const Fighter *fighter, const ClipFrame *frame, SpritePlacement body)
{
    if (combat_sword_reach(fighter) <= 0)
        return 0;
    f32 direction = direction_of(body.mirrored);
    f32 length =
        (simulated_tip(fighter).x - hand_position(frame, body).x) * direction / SPRITE_PIXEL_SIZE;
    f32 missing = ceilf(BLADE_MIN_PIXELS - length);
    return -direction * SPRITE_PIXEL_SIZE * SDL_clamp(missing, 0.0f, BLADE_MAX_RECOIL_PIXELS);
}

static void draw_blade_pixel(const RenderView *view, const Blade *blade, i32 from_tip, f32 row,
                             f32 height)
{
    f32 x = blade->tip.x - blade->direction * (from_tip + 0.5f) * SPRITE_PIXEL_SIZE;
    f32 y = blade->tip.y + row * SPRITE_PIXEL_SIZE;
    draw_world_rect(view,
                    (SDL_FRect){x - SPRITE_PIXEL_SIZE * 0.5f, y - height * SPRITE_PIXEL_SIZE * 0.5f,
                                SPRITE_PIXEL_SIZE, height * SPRITE_PIXEL_SIZE},
                    color_white);
}

static void draw_blade(const RenderView *view, const Blade *blade)
{
    f32 length = (blade->tip.x - blade->hand.x) * blade->direction / SPRITE_PIXEL_SIZE;
    i32 pixels = SDL_max(BLADE_MIN_PIXELS, (i32)ceilf(length));
    f32 rise = (blade->hand.y - blade->tip.y) / SPRITE_PIXEL_SIZE;
    for (i32 i = 0; i < pixels; i++)
    {
        f32 row = roundf(rise * i / pixels);
        bool is_guard = i == pixels - 1 - GUARD_POSITION;
        draw_blade_pixel(view, blade, i, row, is_guard ? 3.0f : 1.0f);
    }
}

static void draw_carried_sword(const RenderView *view, const FighterPose *pose,
                               SpritePlacement body)
{
    const ClipDefinition *definition = clip_definition(pose->clip);
    const ClipFrame *sword = clip_get_sword_frame(pose->clip, pose->frame);
    const ClipFrame *man = clip_get_frame(pose->clip, pose->frame);
    if (!sword)
        return;
    SDL_Point offset = definition->sword_offset;
    if (definition->sword_attachment == SWORD_IN_HAND)
        offset = (SDL_Point){man->hand.x - sword->grip.x, man->hand.y - sword->grip.y};
    body.origin.x -= offset.x;
    body.origin.y -= offset.y;
    draw_sprite(view, sword, body, color_white);
}

void render_fighter_sword(const RenderView *view, const Fighter *fighter, const FighterPose *pose,
                          SpritePlacement body)
{
    if (!fighter->state.has_sword)
        return;
    if (combat_sword_reach(fighter) <= 0)
    {
        draw_carried_sword(view, pose, body);
        return;
    }
    Blade blade = {.hand = hand_position(clip_get_frame(pose->clip, pose->frame), body),
                   .tip = simulated_tip(fighter),
                   .direction = direction_of(!fighter->state.facing_right)};
    draw_blade(view, &blade);
}

static void draw_loose_sword(const RenderView *view, SDL_FPoint center, f64 degrees)
{
    SDL_Texture *texture = assets_get_texture(ASSET_TEX_SWORD);
    SDL_FPoint size = {THROW_PROJECTILE_WIDTH, SPRITE_PIXEL_SIZE};
    if (texture)
        size = (SDL_FPoint){texture->w * SPRITE_PIXEL_SIZE, texture->h * SPRITE_PIXEL_SIZE};
    SDL_FPoint corner = view_from_world(view, center.x - size.x * 0.5f, center.y - size.y * 0.5f);
    SDL_FRect target = {corner.x, corner.y, size.x, size.y};
    if (!texture)
    {
        draw_rect(view->renderer, target, color_white);
        return;
    }
    SDL_SetTextureColorMod(texture, color_white.r, color_white.g, color_white.b);
    SDL_RenderTextureRotated(view->renderer, texture, NULL, &target, degrees, NULL, SDL_FLIP_NONE);
}

static void draw_ground_sword(const RenderView *view, const GroundSword *sword, const Room *room)
{
    f32 center_x = sword->pos.x + PLAYER_WIDTH * 0.5f;
    f32 floor_y = sword->pos.y + PLAYER_HEIGHT;
    f32 distance = ground_distance_below(room, sword->pos.x, sword->pos.x + 1, floor_y);
    if (distance < GROUND_SNAP_DISTANCE)
        floor_y += distance;
    draw_loose_sword(view, (SDL_FPoint){center_x, floor_y - 1.5f * SPRITE_PIXEL_SIZE}, 0);
}

void render_loose_swords(const RenderView *view, const CombatState *combat, const Room *room)
{
    const ThrownSword *thrown[] = {&combat->thrown_sword, &combat->second_thrown_sword};
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        if (combat->ground_swords[i].active)
            draw_ground_sword(view, &combat->ground_swords[i], room);
        if (thrown[i]->active)
            draw_loose_sword(view, (SDL_FPoint){thrown[i]->pos.x, thrown[i]->pos.y},
                             thrown[i]->rotation_deg);
    }
}

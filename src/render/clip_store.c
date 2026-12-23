#include "assets_private.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define SPRITE_PATH_SIZE 256
#define HAND_SEARCH_HEIGHT 0.7f

static Clip clips[CLIP_COUNT];

static bool pixel_is_opaque(const SDL_Surface *surface, i32 x, i32 y)
{
    const u8 *row = (const u8 *)surface->pixels + (size_t)y * (size_t)surface->pitch;
    return row[x * 4 + 3] > 127;
}

static void include_pixel(ClipFrame *frame, i32 x, i32 y)
{
    frame->left = SDL_min(frame->left, x);
    frame->right = SDL_max(frame->right, x + 1);
    frame->top = SDL_min(frame->top, y);
    frame->bottom = SDL_max(frame->bottom, y + 1);
}

static void measure_bounds(ClipFrame *frame, const SDL_Surface *surface)
{
    frame->width = surface->w;
    frame->height = surface->h;
    frame->left = surface->w;
    frame->top = surface->h;
    for (i32 y = 0; y < surface->h; y++)
        for (i32 x = 0; x < surface->w; x++)
            if (pixel_is_opaque(surface, x, y))
                include_pixel(frame, x, y);
}

static void measure_hand(ClipFrame *frame, const SDL_Surface *surface)
{
    i32 limit = frame->top + (i32)ceilf((frame->bottom - frame->top) * HAND_SEARCH_HEIGHT);
    for (i32 x = frame->right - 1; x >= frame->left; x--)
        for (i32 y = frame->top; y < limit; y++)
            if (pixel_is_opaque(surface, x, y))
            {
                frame->hand = (SDL_Point){x, y};
                return;
            }
}

static void measure_grip(ClipFrame *frame, const SDL_Surface *surface)
{
    for (i32 x = frame->left; x < frame->right; x++)
        if (pixel_is_opaque(surface, x, frame->bottom - 1))
        {
            frame->grip = (SDL_Point){x, frame->bottom - 1};
            return;
        }
}

static f32 measure_body_x(const SDL_Surface *surface)
{
    i32 count = 0, sum = 0;
    for (i32 y = 0; y < surface->h; y++)
        for (i32 x = 0; x < surface->w; x++)
            if (pixel_is_opaque(surface, x, y))
            {
                sum += x;
                count++;
            }
    return count > 0 ? roundf(((f32)sum / count + 0.5f) * 2) / 2 : surface->w * 0.5f;
}

static bool load_frame(SDL_Renderer *renderer, const char *sprite, i32 index, ClipFrame *frame,
                       f32 *body_x)
{
    char path[SPRITE_PATH_SIZE];
    snprintf(path, sizeof(path), "assets/sprites/%s/%s_%d", sprite, sprite, index);
    SDL_Surface *surface = assets_load_surface(path);
    if (!surface)
        return false;
    frame->texture = assets_create_texture(renderer, surface);
    measure_bounds(frame, surface);
    measure_hand(frame, surface);
    measure_grip(frame, surface);
    if (body_x)
        *body_x = measure_body_x(surface);
    SDL_FlipSurface(surface, SDL_FLIP_HORIZONTAL);
    frame->mirrored_texture = assets_create_texture(renderer, surface);
    SDL_DestroySurface(surface);
    return frame->texture && frame->mirrored_texture;
}

static void load_body_frames(SDL_Renderer *renderer, const ClipDefinition *definition, Clip *clip)
{
    i32 limit = definition->frame_limit > 0 ? definition->frame_limit : CLIP_MAX_FRAMES;
    while (clip->frame_count < limit)
    {
        ClipFrame *frame = &clip->frames[clip->frame_count];
        f32 *body_x = clip->frame_count == 0 ? &clip->body_x : NULL;
        if (!load_frame(renderer, definition->sprite, definition->first_frame + clip->frame_count,
                        frame, body_x))
            break;
        clip->front_x = SDL_max(clip->front_x, frame->right);
        clip->canvas_bottom = SDL_max(clip->canvas_bottom, frame->bottom);
        clip->frame_count++;
    }
}

static void load_sword_frames(SDL_Renderer *renderer, const ClipDefinition *definition, Clip *clip)
{
    if (!definition->sword_sprite)
        return;
    i32 limit = definition->frame_limit > 0 ? definition->frame_limit : CLIP_MAX_FRAMES;
    while (clip->sword_frame_count < limit &&
           load_frame(renderer, definition->sword_sprite,
                      definition->first_frame + clip->sword_frame_count,
                      &clip->sword_frames[clip->sword_frame_count], NULL))
        clip->sword_frame_count++;
}

void clips_load(SDL_Renderer *renderer)
{
    for (i32 id = 0; id < CLIP_COUNT; id++)
    {
        const ClipDefinition *definition = clip_definition((ClipId)id);
        load_body_frames(renderer, definition, &clips[id]);
        load_sword_frames(renderer, definition, &clips[id]);
        if (clips[id].frame_count == 0)
            SDL_Log("clips_load: missing sprite '%s'", definition->sprite);
    }
}

static void destroy_frame(ClipFrame *frame)
{
    SDL_DestroyTexture(frame->texture);
    SDL_DestroyTexture(frame->mirrored_texture);
}

void clips_unload(void)
{
    for (i32 id = 0; id < CLIP_COUNT; id++)
        for (i32 i = 0; i < CLIP_MAX_FRAMES; i++)
        {
            destroy_frame(&clips[id].frames[i]);
            destroy_frame(&clips[id].sword_frames[i]);
        }
    memset(clips, 0, sizeof(clips));
}

const Clip *clip_get(ClipId id)
{
    return id >= 0 && id < CLIP_COUNT ? &clips[id] : NULL;
}

const ClipFrame *clip_get_frame(ClipId id, i32 index)
{
    const Clip *clip = clip_get(id);
    return clip && index >= 0 && index < clip->frame_count ? &clip->frames[index] : NULL;
}

const ClipFrame *clip_get_sword_frame(ClipId id, i32 index)
{
    const Clip *clip = clip_get(id);
    if (!clip || clip->frame_count == 0 || clip->sword_frame_count == 0)
        return NULL;
    i32 sword_index = clip->sword_frame_count == clip->frame_count
                          ? index
                          : index * clip->sword_frame_count / clip->frame_count;
    return &clip->sword_frames[sword_index];
}

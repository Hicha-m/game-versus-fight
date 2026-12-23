#ifndef RENDER_ASSETS_H
#define RENDER_ASSETS_H

#include <SDL3/SDL.h>
#include "clips.h"
#include "core/types.h"

typedef enum
{
    ASSET_TEX_SWORD,
    ASSET_TEX_PILLAR,
    ASSET_TEX_WINDOW,
    ASSET_TEX_CANDLE,
    ASSET_TEX_LEAVES,
    ASSET_TEX_TREE,
    ASSET_TEX_TRUNK,
    ASSET_TEX_BOULDERS,
    ASSET_TEX_DIRT,
    ASSET_TEX_CLOUD,
    ASSET_TEX_GO_RIGHT,
    ASSET_TEX_GO_LEFT,
    ASSET_TEX_WINNER,
    ASSET_TEX_COUNT
} AssetTextureId;

GameError assets_init(SDL_Renderer *renderer);
void assets_shutdown(void);
SDL_Texture *assets_get_texture(AssetTextureId id);

SDL_Surface *assets_load_surface(const char *path_without_extension);
SDL_Texture *assets_create_texture(SDL_Renderer *renderer, SDL_Surface *surface);

#endif

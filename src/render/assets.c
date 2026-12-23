#include "assets_private.h"
#include "sdl3_image_compat.h"

#include <stdio.h>

#define PATH_BUFFER_SIZE 512

static SDL_Texture *textures[ASSET_TEX_COUNT];

static const char *const texture_paths[ASSET_TEX_COUNT] = {
    [ASSET_TEX_SWORD] = "assets/sprites/sSword/sSword_0",
    [ASSET_TEX_PILLAR] = "assets/sprites/sPillarTest/sPillarTest_0",
    [ASSET_TEX_WINDOW] = "assets/sprites/sGothicWindow/sGothicWindow_0",
    [ASSET_TEX_CANDLE] = "assets/sprites/sWallCandle/sWallCandle_0",
    [ASSET_TEX_LEAVES] = "assets/texture/Backgrounds/bLeavesLayer_0",
    [ASSET_TEX_TREE] = "assets/texture/Backgrounds/bTrees_0",
    [ASSET_TEX_TRUNK] = "assets/texture/Backgrounds/bTrunks_0",
    [ASSET_TEX_BOULDERS] = "assets/texture/Backgrounds/bRocks_0",
    [ASSET_TEX_DIRT] = "assets/texture/Backgrounds/bDirt_0",
    [ASSET_TEX_CLOUD] = "assets/sprites/sCloud/sCloud_0",
    [ASSET_TEX_GO_RIGHT] = "assets/sprites/sGO/sGO_1",
    [ASSET_TEX_GO_LEFT] = "assets/sprites/sGO/sGO_2",
    [ASSET_TEX_WINNER] = "assets/sprites/sWinner/sWinner_0",
};

static SDL_Surface *load_image_file(const char *path)
{
#if GAME_HAS_SDL3_IMAGE
    return IMG_Load(path);
#else
    return SDL_LoadBMP(path);
#endif
}

static SDL_Surface *load_first_match(const char *path_without_extension)
{
    static const char *const prefixes[] = {"", "../", "../../"};
#if GAME_HAS_SDL3_IMAGE
    static const char *const extensions[] = {".png", ".bmp"};
#else
    static const char *const extensions[] = {".bmp"};
#endif
    for (size_t p = 0; p < SDL_arraysize(prefixes); p++)
        for (size_t e = 0; e < SDL_arraysize(extensions); e++)
        {
            char path[PATH_BUFFER_SIZE];
            snprintf(path, sizeof(path), "%s%s%s", prefixes[p], path_without_extension,
                     extensions[e]);
            if (!SDL_GetPathInfo(path, NULL))
                continue;
            SDL_Surface *surface = load_image_file(path);
            if (surface)
                return surface;
        }
    return NULL;
}

SDL_Surface *assets_load_surface(const char *path_without_extension)
{
    SDL_Surface *source = load_first_match(path_without_extension);
    if (!source)
        return NULL;
    SDL_Surface *converted = SDL_ConvertSurface(source, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(source);
    return converted;
}

SDL_Texture *assets_create_texture(SDL_Renderer *renderer, SDL_Surface *surface)
{
    SDL_Texture *texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (texture)
        SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    return texture;
}

GameError assets_init(SDL_Renderer *renderer)
{
    if (!renderer)
        return GAME_ERROR_INVALID_ARGUMENT;
    assets_shutdown();
    for (i32 i = 0; i < ASSET_TEX_COUNT; i++)
    {
        SDL_Surface *surface = assets_load_surface(texture_paths[i]);
        if (!surface)
        {
            SDL_Log("assets_init: missing texture '%s'", texture_paths[i]);
            continue;
        }
        textures[i] = assets_create_texture(renderer, surface);
        SDL_DestroySurface(surface);
    }
    clips_load(renderer);
    return GAME_OK;
}

void assets_shutdown(void)
{
    for (i32 i = 0; i < ASSET_TEX_COUNT; i++)
    {
        SDL_DestroyTexture(textures[i]);
        textures[i] = NULL;
    }
    clips_unload();
}

SDL_Texture *assets_get_texture(AssetTextureId id)
{
    return id >= 0 && id < ASSET_TEX_COUNT ? textures[id] : NULL;
}

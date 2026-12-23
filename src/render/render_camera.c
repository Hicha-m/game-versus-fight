#include "render_internal.h"

#include <math.h>

#include "utils/utils.h"

#define CAMERA_ZOOM 2.0f
#define CAMERA_LERP_SPEED 0.15f
#define CAMERA_MAX_ELAPSED 0.1f
#define CAMERA_SHARED_VIEW_DISTANCE (WINDOW_WIDTH * 0.6f)

static f32 camera_floor_y(f32 zoom)
{
    return fmaxf(0, ROOM_HEIGHT_TILES * TILE_SIZE - WINDOW_HEIGHT / zoom);
}

void render_camera_reset(RenderContext *render)
{
    render->last_camera_tick = 0;
    render->last_room = -1;
    render->camera.zoom = CAMERA_ZOOM;
    render->camera.position = (Vec2){0, camera_floor_y(CAMERA_ZOOM)};
    render->camera_target = render->camera.position;
    render->camera_lerp_speed = CAMERA_LERP_SPEED;
}

static i32 camera_leader(const Game *game)
{
    i32 killer = game->combat.kill_attacker_index;
    if (killer >= 0 && killer < MAX_PLAYERS && game->combat.fighters[killer].state.alive)
        return killer;
    if (game->room_push_direction == 0)
        return -1;
    i32 runner = game->room_push_direction > 0 ? 0 : 1;
    return game->combat.fighters[runner].state.alive ? runner : -1;
}

static f32 camera_focus_x(const Game *game)
{
    f32 centers[MAX_PLAYERS] = {fighter_center_x(&game->combat.fighters[0].state),
                                fighter_center_x(&game->combat.fighters[1].state)};
    f32 middle = (centers[0] + centers[1]) * 0.5f;
    i32 leader = camera_leader(game);
    if (leader < 0)
        return middle;
    bool leader_pushes = game->room_push_direction == (leader == 0 ? 1 : -1);
    bool opponent_alive = game->combat.fighters[1 - leader].state.alive;
    bool opponent_far = fabsf(centers[0] - centers[1]) > CAMERA_SHARED_VIEW_DISTANCE;
    return !leader_pushes && opponent_alive && opponent_far ? middle : centers[leader];
}

static f32 camera_blend(RenderContext *render)
{
    u64 tick = SDL_GetTicks();
    f32 elapsed = render->last_camera_tick
                      ? fminf((tick - render->last_camera_tick) / 1000.0f, CAMERA_MAX_ELAPSED)
                      : FIXED_DT;
    render->last_camera_tick = tick;
    return 1.0f - powf(1.0f - render->camera_lerp_speed, elapsed * TARGET_TPS);
}

static void hide_corpses_from_previous_room(RenderContext *render, const Game *game)
{
    bool entered_room = render->last_room != game->arena.current_room;
    for (i32 i = 0; i < MAX_PLAYERS; i++)
    {
        bool alive = game->combat.fighters[i].state.alive;
        render->corpse_hidden[i] = !alive && (entered_room || render->corpse_hidden[i]);
    }
}

void render_camera_update(RenderContext *render, const Game *game)
{
    const Room *room = arena_get_current_room_const(&game->arena);
    if (!room)
        return;
    f32 view_width = WINDOW_WIDTH / render->camera.zoom;
    f32 max_x = fmaxf(0, room->width_tiles * TILE_SIZE - view_width);
    render->camera_target.x = clampf(camera_focus_x(game) - view_width * 0.5f, 0, max_x);
    render->camera_target.y = camera_floor_y(render->camera.zoom);

    hide_corpses_from_previous_room(render, game);
    f32 blend = camera_blend(render);
    if (render->last_room != game->arena.current_room)
        blend = 1;
    render->last_room = game->arena.current_room;
    render->camera.position.x += (render->camera_target.x - render->camera.position.x) * blend;
    render->camera.position.y = render->camera_target.y;
}

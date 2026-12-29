#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <SDL3/SDL.h>
#include "game/game.h"
#include "game/game_internal.h"
#include "game/combat/combat_internal.h"
#include "engine/engine.h"
#include "render/render.h"

static Arena arena;
static CombatState combat;

static void duel(void)
{
    arena_init(&arena);
    arena_build_default(&arena);
    combat_init(&combat);
    combat_reset_round(&combat, &arena);
    for (i32 i = 0; i < 2; i++)
    {
        combat.fighters[i].state.pos = (Vec2){100 + i * 40, 592};
        combat.fighters[i].state.grounded = true;
    }
}

static void tapping_up_raises_guard(void)
{
    duel();
    PlayerCommand high = {.up_pressed = true, .up_held = true};
    fighter_apply_command(&combat.fighters[0], &high, FIXED_DT);
    assert(combat.fighters[0].state.sword_line == SWORD_LINE_HIGH &&
           !combat.fighters[0].state.throw_ready);
}

static void matching_guard_parries(void)
{
    duel();
    combat.fighters[0].state.is_attacking = true;
    combat_resolve_attacks(&combat);
    assert(combat.fighters[0].state.has_sword && combat.fighters[1].state.has_sword);
    assert(combat.fighters[0].state.alive && combat.fighters[1].state.alive);
    assert(combat.fighters[1].state.is_parrying);
}

static void guard_change_disarms(void)
{
    duel();
    combat.fighters[1].state.guard_changed = true;
    combat_resolve_attacks(&combat);
    assert(!combat.fighters[0].state.has_sword && combat.fighters[1].state.has_sword);
    assert(combat.ground_swords[0].active);
}

static void low_guard_impales_roll(void)
{
    duel();
    combat.fighters[1].state.pos.x = 140;
    combat.fighters[0].state.pos.x = 116;
    combat.fighters[0].state.action = FIGHTER_ACTION_ROLL;
    combat.fighters[0].state.vel.x = 320;
    combat.fighters[0].state.crouching = true;
    combat.fighters[1].state.sword_line = SWORD_LINE_LOW;
    combat_resolve_attacks(&combat);
    assert(!combat.fighters[0].state.alive);
}

static void roll_passes_under_high_guard(void)
{
    duel();
    combat.fighters[0].state.pos.x = 116;
    combat.fighters[0].state.action = FIGHTER_ACTION_ROLL;
    combat.fighters[0].state.vel.x = 320;
    combat.fighters[0].state.crouching = true;
    combat.fighters[1].state.sword_line = SWORD_LINE_HIGH;
    combat_resolve_attacks(&combat);
    assert(combat.fighters[0].state.alive);
}

static void jumping_on_a_blade_kills(void)
{
    duel();
    combat.fighters[0].state.pos = (Vec2){116, 580};
    combat.fighters[0].state.grounded = false;
    combat.fighters[0].state.vel.y = 160;
    combat.fighters[1].state.sword_line = SWORD_LINE_HIGH;
    combat_resolve_attacks(&combat);
    assert(!combat.fighters[0].state.alive);
}

static void air_attack_is_a_dive_kick(void)
{
    duel();
    combat.fighters[0].state.grounded = false;
    PlayerCommand attack = {.thrust_pressed = true};
    fighter_apply_command(&combat.fighters[0], &attack, FIXED_DT);
    assert(combat.fighters[0].state.action == FIGHTER_ACTION_DIVE_KICK);
    assert(combat.fighters[0].state.vel.y > 0 && combat_sword_reach(&combat.fighters[0]) == 0);
}

static void sweep_knocks_down(void)
{
    duel();
    PlayerCommand sweep = {.thrust_pressed = true, .crouch_held = true};
    fighter_apply_command(&combat.fighters[0], &sweep, FIXED_DT);
    assert(combat.fighters[0].state.action == FIGHTER_ACTION_SWEEP);
    combat.fighters[0].state.action_time = 0.08f;
    combat.fighters[1].state.pos.x = 130;
    combat_resolve_attacks(&combat);
    assert(combat.fighters[1].state.knocked_down && !combat.fighters[1].state.has_sword);
}

static void roll_gives_no_invincibility(void)
{
    duel();
    PlayerCommand roll = {.roll_pressed = true};
    fighter_apply_command(&combat.fighters[0], &roll, FIXED_DT);
    assert(combat.fighters[0].state.invincibility_timer == 0);
}

static void wall_jump_leaves_the_wall(void)
{
    duel();
    combat.fighters[0].state.wall_direction = 1;
    combat.fighters[0].state.grounded = false;
    PlayerCommand jump = {.jump_pressed = true};
    fighter_apply_command(&combat.fighters[0], &jump, FIXED_DT);
    assert(combat.fighters[0].state.vel.x < 0 && combat.fighters[0].state.vel.y < 0);
}

static void both_players_throw_horizontally(void)
{
    duel();
    PlayerCommand throw = {.throw_pressed = true};
    combat_try_spawn_throw(&combat, 0, &throw);
    combat_try_spawn_throw(&combat, 1, &throw);
    assert(combat.thrown_sword.active && combat.second_thrown_sword.active);
    f32 initial_y = combat.thrown_sword.pos.y;
    for (i32 i = 0; i < 20; i++)
        combat_update_thrown_sword_physics(&combat, arena_get_current_room_const(&arena), FIXED_DT);
    assert(combat.thrown_sword.active && combat.thrown_sword.pos.y == initial_y);
}

static void inputs_become_contextual_commands(void)
{
    duel();
    PlayerInput input = {0};
    input.actions[ACTION_UP].down = true;
    input.actions[ACTION_THRUST].pressed = true;
    PlayerCommand cmd;
    game_build_player_command_from_input(&cmd, &input);
    assert(cmd.thrust_pressed && cmd.up_held && !cmd.throw_pressed);
    input = (PlayerInput){0};
    input.actions[ACTION_DOWN].pressed = true;
    input.actions[ACTION_DOWN].down = true;
    input.actions[ACTION_RIGHT].down = true;
    game_build_player_command_from_input(&cmd, &input);
    assert(cmd.roll_pressed && !cmd.jump_pressed);
}

static void rules(void)
{
    tapping_up_raises_guard();
    matching_guard_parries();
    guard_change_disarms();
    low_guard_impales_roll();
    roll_passes_under_high_guard();
    jumping_on_a_blade_kills();
    air_attack_is_a_dive_kick();
    sweep_knocks_down();
    roll_gives_no_invincibility();
    wall_jump_leaves_the_wall();
    both_players_throw_horizontally();
    inputs_become_contextual_commands();
}

static void save_screenshot(Engine *engine, const char *filename)
{
    SDL_Surface *surface = SDL_RenderReadPixels(engine_get_renderer_handle(engine), NULL);
    assert(surface);
    assert(SDL_SaveBMP(surface, filename));
    SDL_DestroySurface(surface);
}

static void each_theme_is_playable_and_drawn(Engine *engine, RenderContext *render, Game *game)
{
    for (i32 theme = 0; theme < 4; theme++)
    {
        ArenaOptions options = arena_options_default();
        options.theme = (ArenaTheme)theme;
        game_set_arena_options(game, &options);
        assert(game_regenerate_arena(game));
        game_start_match(game);
        assert(game->arena.rooms[2].theme == theme);
        assert(combat_room_traversable(&game->arena.rooms[2]));
        render_frame(render, engine, game);
        char filename[64];
        snprintf(filename, sizeof(filename), "comparison-theme-%d.bmp", theme);
        save_screenshot(engine, filename);
    }
}

static void clouds_give_way_under_a_standing_fighter(Game *game)
{
    ArenaOptions clouds = arena_options_default();
    clouds.theme = ARENA_THEME_CLOUDS;
    assert(arena_init_with_options(&game->arena, &clouds));
    game_start_match(game);
    for (i32 i = 0; i < 2; i++)
        game->combat.fighters[i].controller.type = CONTROLLER_HUMAN;
    game->combat.fighters[0].state.pos = (Vec2){128, 592};
    game->combat.fighters[0].state.grounded = true;
    FrameInput idle = {0};
    for (i32 i = 0; i < 32; i++)
        game_update(game, &idle, FIXED_DT);
    assert(game->arena.rooms[2].tiles[20][4] == TILE_EMPTY);
}

static void collapsed_clouds_grow_back(void)
{
    static Room room;
    room.width_tiles = ROOM_MAX_WIDTH_TILES;
    room.height_tiles = ROOM_HEIGHT_TILES;
    room.tiles[8][4] = room.tiles[12][4] = TILE_CLOUD;
    for (f32 time = 0; time < 1.0f; time += FIXED_DT)
    {
        room_wear_cloud(&room, 4, 8, FIXED_DT);
        room_recover_clouds(&room, FIXED_DT);
    }
    assert(room.tiles[8][4] == TILE_EMPTY);
    room_wear_cloud(&room, 4, 12, FIXED_DT);
    assert(room.tiles[12][4] == TILE_CLOUD);
    for (f32 time = 0; time < CLOUD_REGROWTH_DURATION; time += FIXED_DT)
        room_recover_clouds(&room, FIXED_DT);
    assert(room.tiles[8][4] == TILE_CLOUD && room.cloud_wear[12][4] == 0);
}

static void themes(void)
{
    EngineConfig opts = {.title = "Nidhogg comparison", .window_width = 1280, .window_height = 720};
    Engine *engine = engine_create(&opts);
    RenderContext render = {0};
    Game game = {0};
    assert(engine);
    assert(render_init(&render, engine));
    assert(game_init(&game));
    each_theme_is_playable_and_drawn(engine, &render, &game);
    clouds_give_way_under_a_standing_fighter(&game);
    collapsed_clouds_grow_back();
    game.phase = GAME_PHASE_VICTORY;
    game.victory_winner_index = 0;
    game.victory_time = 1.4f;
    render_frame(&render, engine, &game);
    save_screenshot(engine, "comparison-ending.bmp");
    game_shutdown(&game);
    render_shutdown(&render);
    engine_destroy(engine);
    remove(CONFIG_FILENAME);
}

int main(void)
{
    rules();
    themes();
    puts("Nidhogg reference regression checks passed");
    return 0;
}

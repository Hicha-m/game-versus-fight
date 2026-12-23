#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine/engine.h"
#include "game/combat/combat_internal.h"
#include "render/render_internal.h"

#define TEST_ZOOM 2.0f
#define SCREEN_PIXELS_PER_SPRITE_PIXEL 3
#define STAGE_WIDTH 640
#define FLOOR_ROW 5
#define FLOOR_Y (FLOOR_ROW * TILE_SIZE)
#define STANDING_Y (FLOOR_Y - PLAYER_HEIGHT)
#define MAX_SWORD_ERROR 2.0f
#define MAX_LOOP_JUMP_RATIO 1.25f
#define ATTACK_TICKS 11

typedef struct PixelBounds
{
    i32 left;
    i32 right;
    i32 top;
    i32 bottom;
    i32 count;
} PixelBounds;

typedef struct Stage
{
    Engine *engine;
    RenderContext render;
    RenderView view;
    Arena arena;
} Stage;

static Stage stage;

static const ClipId ground_clips[] = {
    CLIP_STAND_UNARMED, CLIP_STAND_HIGH,   CLIP_STAND_MID,    CLIP_STAND_LOW,   CLIP_WALK_HIGH,
    CLIP_WALK_MID,      CLIP_WALK_LOW,     CLIP_THROW_READY,  CLIP_RUN,         CLIP_ATTACK_HIGH,
    CLIP_ATTACK_MID,    CLIP_ATTACK_LOW,   CLIP_PUNCH,        CLIP_THROW,       CLIP_ROLL,
    CLIP_CROUCH,        CLIP_DIVE_LANDING, CLIP_SWEEP,        CLIP_STUN_ARMED,  CLIP_STUN_UNARMED,
    CLIP_KNOCKED_DOWN,  CLIP_GET_UP,       CLIP_DEATH_GROUND, CLIP_DEATH_LANDED};

static void stage_open(void)
{
    EngineConfig config = {.title = "Animation",
                           .window_width = STAGE_WIDTH,
                           .window_height = FLOOR_ROW * TILE_SIZE * 2 + 32};
    stage.engine = engine_create(&config);
    assert(stage.engine);
    assert(render_init(&stage.render, stage.engine));
    stage.view.renderer = engine_get_renderer_handle(stage.engine);
    stage.view.camera.zoom = TEST_ZOOM;
    stage.arena.room_count = 1;
    Room *room = &stage.arena.rooms[0];
    room->width_tiles = ROOM_DEFAULT_WIDTH_TILES;
    room->height_tiles = ROOM_HEIGHT_TILES;
    room->transition = (RoomTransition){0, ROOM_DEFAULT_WIDTH_TILES * TILE_SIZE};
    for (i32 x = 0; x < room->width_tiles; x++)
        room->tiles[FLOOR_ROW][x] = TILE_SOLID;
    room->spawns.attacker_spawn = (Vec2){150, STANDING_Y};
    room->spawns.defender_spawn = (Vec2){1000, STANDING_Y};
}

static void stage_close(void)
{
    render_shutdown(&stage.render);
    engine_destroy(stage.engine);
}

static const Room *stage_room(void)
{
    return &stage.arena.rooms[0];
}

static CombatState start_duel(bool armed, SwordLine line, bool facing_right)
{
    CombatState combat;
    assert(combat_init(&combat));
    combat_reset_round(&combat, &stage.arena);
    combat.fighters[0].state.has_sword = armed;
    combat.fighters[0].state.sword_line = line;
    combat.fighters[0].state.facing_right = facing_right;
    combat.fighters[1].state.has_sword = false;
    return combat;
}

static void step_player(CombatState *combat, PlayerCommand command)
{
    PlayerCommand idle = {0};
    combat_step(combat, &stage.arena, &command, &idle, FIXED_DT);
}

static void clear_screen(void)
{
    SDL_SetRenderScale(stage.view.renderer, 1, 1);
    draw_set_color(stage.view.renderer, (SDL_Color){0, 0, 0, 255});
    SDL_RenderClear(stage.view.renderer);
    SDL_SetRenderScale(stage.view.renderer, TEST_ZOOM, TEST_ZOOM);
}

static SDL_Surface *read_screen(void)
{
    SDL_Surface *pixels = SDL_RenderReadPixels(stage.view.renderer, NULL);
    assert(pixels);
    SDL_Surface *converted = SDL_ConvertSurface(pixels, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(pixels);
    assert(converted);
    return converted;
}

static SDL_Surface *capture_fighter(const Fighter *fighter)
{
    clear_screen();
    render_fighter(&stage.view, fighter, stage_room(), player_colors[0]);
    return read_screen();
}

static SDL_Surface *capture_clip_frame(const FighterState *state, ClipId clip, i32 frame)
{
    FighterPose pose = {.clip = clip, .frame = frame, .mirrored = !state->facing_right};
    clear_screen();
    draw_sprite(&stage.view, clip_get_frame(clip, frame), fighter_placement(state, &pose),
                player_colors[0]);
    return read_screen();
}

static const SDL_Color *pixel_row(const SDL_Surface *surface, i32 y)
{
    return (const SDL_Color *)((const u8 *)surface->pixels + y * surface->pitch);
}

static bool same_color(SDL_Color first, SDL_Color second)
{
    return first.r == second.r && first.g == second.g && first.b == second.b;
}

static bool pixel_matches(const SDL_Surface *surface, i32 x, i32 y, SDL_Color color)
{
    return same_color(pixel_row(surface, y)[x], color);
}

static PixelBounds find_color(const SDL_Surface *surface, SDL_Color color)
{
    PixelBounds bounds = {.left = surface->w, .top = surface->h};
    for (i32 y = 0; y < surface->h; y++)
        for (i32 x = 0; x < surface->w; x++)
            if (pixel_matches(surface, x, y, color))
            {
                bounds.left = SDL_min(bounds.left, x);
                bounds.right = SDL_max(bounds.right, x + 1);
                bounds.top = SDL_min(bounds.top, y);
                bounds.bottom = SDL_max(bounds.bottom, y + 1);
                bounds.count++;
            }
    return bounds;
}

static i32 count_differences(const SDL_Surface *first, const SDL_Surface *second)
{
    i32 differences = 0;
    for (i32 y = 0; y < first->h; y++)
        for (i32 x = 0; x < first->w; x++)
            if (pixel_matches(first, x, y, player_colors[0]) !=
                pixel_matches(second, x, y, player_colors[0]))
                differences++;
    return differences;
}

static void every_action_is_drawn(void)
{
    for (i32 clip = 0; clip < CLIP_COUNT; clip++)
        assert(clip_get((ClipId)clip)->frame_count > 0);
    assert(clip_get(CLIP_ATTACK_MID)->frame_count == 15);
    assert(clip_get(CLIP_RUN)->frame_count == 24);
    for (i32 action = 0; action < FIGHTER_ACTION_COUNT; action++)
        for (i32 armed = 0; armed < 2; armed++)
        {
            CombatState combat = start_duel(armed, SWORD_LINE_MID, true);
            Fighter *fighter = &combat.fighters[0];
            fighter->state.action = (FighterAction)action;
            fighter->state.alive = action != FIGHTER_ACTION_DEAD;
            SDL_Surface *image = capture_fighter(fighter);
            assert(find_color(image, player_colors[0]).count > 500);
            bool sword_expected = armed && action != FIGHTER_ACTION_DEAD &&
                                  action != FIGHTER_ACTION_THROW &&
                                  action != FIGHTER_ACTION_KNOCKED_DOWN;
            if (sword_expected)
                assert(find_color(image, color_white).count > 0);
            if (!armed)
                assert(find_color(image, color_white).count == 0);
            SDL_DestroySurface(image);
        }
}

static void animation_restarts_with_each_action(void)
{
    const PlayerCommand commands[] = {{.jump_pressed = true},
                                      {.thrust_pressed = true},
                                      {.roll_pressed = true},
                                      {.throw_pressed = true}};
    for (size_t i = 0; i < SDL_arraysize(commands); i++)
    {
        CombatState combat = start_duel(true, SWORD_LINE_MID, true);
        PlayerCommand idle = {0};
        for (i32 tick = 0; tick < 23; tick++)
            step_player(&combat, idle);
        FighterState *state = &combat.fighters[0].state;
        assert(state->action == FIGHTER_ACTION_IDLE && state->animation_time > 0.35f);
        step_player(&combat, commands[i]);
        assert(state->action != FIGHTER_ACTION_IDLE && state->animation_time == 0);
        assert(fighter_living_pose(state).frame == 0);
        FighterAction action = state->action;
        step_player(&combat, idle);
        assert(state->action == action && fabsf(state->animation_time - FIXED_DT) < 0.0001f);
    }
}

static void check_strike(ClipId clip, bool armed, SwordLine line)
{
    CombatState combat = start_duel(armed, line, true);
    FighterState *state = &combat.fighters[0].state;
    const StrikeFrames *strike = &clip_definition(clip)->strike;
    i32 last_frame = clip_get(clip)->frame_count - 1;
    i32 first_seen = -1, last_seen = -1, contacts = 0, distinct = 0;
    for (i32 tick = 0; tick < ATTACK_TICKS; tick++)
    {
        step_player(&combat, (PlayerCommand){.thrust_pressed = tick == 0});
        if (!state->is_attacking)
            break;
        FighterPose pose = fighter_living_pose(state);
        assert(pose.clip == clip && pose.frame >= last_seen);
        distinct += pose.frame != last_seen;
        first_seen = first_seen < 0 ? pose.frame : first_seen;
        last_seen = pose.frame;
        f32 progress = state->action_time / state->action_duration;
        bool can_hit =
            progress >= ATTACK_CONTACT_START_RATIO && progress <= ATTACK_CONTACT_END_RATIO;
        bool shows_contact =
            pose.frame >= strike->contact_first && pose.frame <= strike->contact_last;
        assert(can_hit == shows_contact);
        if (armed)
            assert((combat_sword_reach(&combat.fighters[0]) > SWORD_BODY_REACH_X) == can_hit);
        contacts += can_hit;
    }
    assert(first_seen == 0 && last_seen == last_frame && contacts >= 3 && distinct >= 8);
}

static void strikes_show_start_contact_and_end(void)
{
    check_strike(CLIP_ATTACK_HIGH, true, SWORD_LINE_HIGH);
    check_strike(CLIP_ATTACK_MID, true, SWORD_LINE_MID);
    check_strike(CLIP_ATTACK_LOW, true, SWORD_LINE_LOW);
    check_strike(CLIP_PUNCH, false, SWORD_LINE_MID);
}

static void timed_actions_play_every_frame(void)
{
    CombatState combat = start_duel(true, SWORD_LINE_MID, true);
    FighterState *state = &combat.fighters[0].state;
    u32 seen = 0;
    step_player(&combat, (PlayerCommand){.roll_pressed = true});
    while (state->action == FIGHTER_ACTION_ROLL)
    {
        seen |= 1u << fighter_living_pose(state).frame;
        step_player(&combat, (PlayerCommand){0});
    }
    assert(seen == (1u << clip_get(CLIP_ROLL)->frame_count) - 1);
}

static void check_loop(ClipId id)
{
    const Clip *clip = clip_get(id);
    CombatState combat = start_duel(false, SWORD_LINE_MID, true);
    const FighterState *state = &combat.fighters[0].state;
    i32 largest_step = 0;
    SDL_Surface *first = capture_clip_frame(state, id, 0);
    SDL_Surface *previous = capture_clip_frame(state, id, 0);
    for (i32 frame = 1; frame < clip->frame_count; frame++)
    {
        SDL_Surface *current = capture_clip_frame(state, id, frame);
        largest_step = SDL_max(largest_step, count_differences(previous, current));
        SDL_DestroySurface(previous);
        previous = current;
    }
    assert(count_differences(previous, first) <= largest_step * MAX_LOOP_JUMP_RATIO);
    SDL_DestroySurface(previous);
    SDL_DestroySurface(first);
}

static void check_loop_order(ClipId id)
{
    const ClipDefinition *definition = clip_definition(id);
    i32 count = clip_get(id)->frame_count;
    for (i32 i = -2 * count; i < 2 * count; i++)
    {
        f32 now = (i + 0.5f) / definition->rate, next = (i + 1.5f) / definition->rate;
        ClipCursor current = {.time = now, .distance = (i + 0.5f) * definition->rate};
        ClipCursor following = {.time = next, .distance = (i + 1.5f) * definition->rate};
        assert(clip_frame_index(definition, count, following) ==
               (clip_frame_index(definition, count, current) + 1) % count);
    }
}

static void loops_have_no_jump(void)
{
    for (i32 clip = 0; clip < CLIP_COUNT; clip++)
        if (clip_definition((ClipId)clip)->loops)
        {
            check_loop((ClipId)clip);
            check_loop_order((ClipId)clip);
        }
}

static void feet_touch_the_floor(void)
{
    for (size_t i = 0; i < SDL_arraysize(ground_clips); i++)
        for (i32 frame = 0; frame < clip_get(ground_clips[i])->frame_count; frame++)
            for (i32 right = 0; right < 2; right++)
            {
                CombatState combat = start_duel(true, SWORD_LINE_MID, right);
                combat.fighters[0].state.pos.x += frame * 0.37f;
                SDL_Surface *image =
                    capture_clip_frame(&combat.fighters[0].state, ground_clips[i], frame);
                i32 bottom = find_color(image, player_colors[0]).bottom;
                assert(abs(bottom - (i32)(FLOOR_Y * TEST_ZOOM)) < 1);
                SDL_DestroySurface(image);
            }
}

static void feet_stay_on_the_floor_while_moving(void)
{
    for (i32 right = 0; right < 2; right++)
    {
        CombatState combat = start_duel(true, SWORD_LINE_MID, right);
        combat.fighters[0].state.pos.x = right ? 30 : 260;
        for (i32 tick = 0; tick < 45; tick++)
        {
            step_player(&combat, (PlayerCommand){.right_pressed = right, .left_pressed = !right});
            assert(combat.fighters[0].state.grounded);
            SDL_Surface *image = capture_fighter(&combat.fighters[0]);
            PixelBounds body = find_color(image, player_colors[0]);
            assert(abs(body.bottom - (i32)(FLOOR_Y * TEST_ZOOM)) < 1);
            SDL_DestroySurface(image);
        }
    }
}

static void scale_is_uniform(void)
{
    CombatState combat = start_duel(false, SWORD_LINE_MID, true);
    for (i32 clip = 0; clip < CLIP_COUNT; clip++)
        for (i32 index = 0; index < clip_get((ClipId)clip)->frame_count; index++)
        {
            const ClipFrame *frame = clip_get_frame((ClipId)clip, index);
            SDL_Surface *image = capture_clip_frame(&combat.fighters[0].state, (ClipId)clip, index);
            PixelBounds body = find_color(image, player_colors[0]);
            i32 scale = SCREEN_PIXELS_PER_SPRITE_PIXEL;
            assert(body.right - body.left == (frame->right - frame->left) * scale);
            assert(body.bottom - body.top == (frame->bottom - frame->top) * scale);
            SDL_DestroySurface(image);
        }
}

static bool blade_starts_at_hand(const SDL_Surface *image, PixelBounds sword, bool facing_right)
{
    i32 base_x = facing_right ? sword.left : sword.right - 1;
    i32 radius = SCREEN_PIXELS_PER_SPRITE_PIXEL;
    for (i32 y = sword.top - radius; y < sword.bottom + radius; y++)
        for (i32 x = base_x - radius; x <= base_x + radius; x++)
            if (pixel_matches(image, x, y, player_colors[0]))
                return true;
    return false;
}

static f32 blade_tip_y(const SDL_Surface *image, PixelBounds sword, bool facing_right)
{
    i32 column = facing_right ? sword.right - 1 : sword.left;
    i32 sum = 0, count = 0;
    for (i32 y = sword.top; y < sword.bottom; y++)
        if (pixel_matches(image, column, y, color_white))
        {
            sum += y;
            count++;
        }
    return (f32)sum / count + 0.5f;
}

static void check_blade(const Fighter *fighter)
{
    const FighterState *state = &fighter->state;
    f32 reach = combat_sword_reach(fighter);
    assert(reach > 0);
    f32 tip_x = state->facing_right ? state->pos.x + PLAYER_WIDTH + reach : state->pos.x - reach;
    SDL_Surface *image = capture_fighter(fighter);
    PixelBounds sword = find_color(image, color_white);
    f32 drawn_tip = (f32)(state->facing_right ? sword.right : sword.left);
    assert(fabsf(drawn_tip - tip_x * TEST_ZOOM) < MAX_SWORD_ERROR);
    assert(fabsf(blade_tip_y(image, sword, state->facing_right) -
                 combat_sword_y(fighter) * TEST_ZOOM) < MAX_SWORD_ERROR);
    assert(blade_starts_at_hand(image, sword, state->facing_right));
    SDL_DestroySurface(image);
}

static void blade_matches_simulation(void)
{
    for (i32 line = SWORD_LINE_HIGH; line <= SWORD_LINE_LOW; line++)
        for (i32 right = 0; right < 2; right++)
        {
            CombatState combat = start_duel(true, (SwordLine)line, right);
            combat.fighters[0].state.pos.x += 0.3f;
            check_blade(&combat.fighters[0]);
            for (i32 tick = 0; tick < ATTACK_TICKS + 5; tick++)
            {
                step_player(&combat, (PlayerCommand){.thrust_pressed = tick == 0});
                check_blade(&combat.fighters[0]);
            }
        }
}

static void mirrored_fighters_are_symmetrical(void)
{
    for (i32 clip = 0; clip < CLIP_COUNT; clip++)
    {
        CombatState combat = start_duel(true, SWORD_LINE_MID, true);
        FighterState *state = &combat.fighters[0].state;
        SDL_Surface *right = capture_clip_frame(state, (ClipId)clip, 0);
        state->facing_right = false;
        SDL_Surface *left = capture_clip_frame(state, (ClipId)clip, 0);
        PixelBounds a = find_color(right, player_colors[0]);
        PixelBounds b = find_color(left, player_colors[0]);
        i32 axis = (i32)(fighter_center_x(state) * TEST_ZOOM * 2);
        assert(a.count == b.count);
        assert(abs(a.left + b.right - axis) <= 1 && abs(a.right + b.left - axis) <= 1);
        SDL_DestroySurface(right);
        SDL_DestroySurface(left);
    }
}

static void corpses_come_to_rest(void)
{
    for (i32 height = 0; height <= 105; height += 35)
    {
        CombatState combat = start_duel(true, SWORD_LINE_MID, true);
        Fighter *fighter = &combat.fighters[0];
        fighter->state.pos.y -= height;
        combat_record_kill(&combat, 1, 0, true);
        FighterPose start = fighter_pose(&fighter->state, stage_room());
        assert(start.frame == 0 && start.fall_offset == 0);
        for (i32 tick = 0; tick < 100; tick++)
            step_player(&combat, (PlayerCommand){0});
        FighterPose rest = fighter_pose(&fighter->state, stage_room());
        assert(rest.frame == clip_get(rest.clip)->frame_count - 1);
        SDL_Surface *image = capture_fighter(fighter);
        PixelBounds body = find_color(image, player_colors[0]);
        assert(abs(body.bottom - (i32)(FLOOR_Y * TEST_ZOOM)) < 1);
        assert(body.bottom - body.top < PLAYER_HEIGHT);
        SDL_DestroySurface(image);
    }
}

static void corpses_stay_in_their_room(void)
{
    Game game = {0};
    game.arena.room_count = 2;
    game.arena.rooms[0] = game.arena.rooms[1] = *stage_room();
    game.combat = start_duel(true, SWORD_LINE_MID, true);
    RenderContext render = {0};
    render_camera_reset(&render);
    render_camera_update(&render, &game);
    game.combat.fighters[1].state.alive = false;
    render_camera_update(&render, &game);
    assert(!render.corpse_hidden[1]);
    game.arena.current_room = 1;
    render_camera_update(&render, &game);
    render_camera_update(&render, &game);
    assert(render.corpse_hidden[1] && !render.corpse_hidden[0]);
    game.combat.fighters[1].state.alive = true;
    render_camera_update(&render, &game);
    assert(!render.corpse_hidden[1]);
}

int main(void)
{
    stage_open();
    every_action_is_drawn();
    animation_restarts_with_each_action();
    strikes_show_start_contact_and_end();
    timed_actions_play_every_frame();
    loops_have_no_jump();
    feet_touch_the_floor();
    feet_stay_on_the_floor_while_moving();
    scale_is_uniform();
    blade_matches_simulation();
    mirrored_fighters_are_symmetrical();
    corpses_come_to_rest();
    corpses_stay_in_their_room();
    stage_close();
    puts("Animation checks passed");
    return 0;
}

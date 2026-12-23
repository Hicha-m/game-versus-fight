#include <math.h>
#include <stdlib.h>

#include "ai_internal.h"

#define ROUTE_REFRESH_TIME 0.15f
#define STEERING_REFRESH_TICKS 3.0f
#define SIMULATION_TICKS 120
#define WALK_ON_TICKS 30
#define RUN_PIXELS_PER_TICK (PLAYER_MOVE_SPEED * FIXED_DT)
#define DEATH_SCORE -1.0e6f
#define UNREACHED_SURFACE_COST 60.0f
#define SHORTCUT_COST 60.0f
#define BARRIER_COST 160.0f
#define BLOCKED_COST 600.0f
#define CLIMB_SPEED -140.0f
#define FLAT_RUN_CHECK 48.0f
#define STEP_CHECK 40.0f
#define STEP_HOLD_LIMIT (RUN_HOLSTER_DELAY - 0.04f)
#define STUCK_DISTANCE 12.0f
#define STUCK_TIME 1.2f
#define DETOUR_TIME 0.45f
#define ALIGNED_DISTANCE 6.0f

typedef struct Maneuver
{
    i32 direction;
    i32 jump_tick;
} Maneuver;

#define NEVER_JUMP (-1)

typedef struct Simulation
{
    Arena arena;
    CombatState combat;
} Simulation;

PlayerCommand ai_walk_command(i32 direction)
{
    PlayerCommand cmd = {.target_sword_line = SWORD_LINE_MID};
    cmd.right_pressed = direction > 0;
    cmd.left_pressed = direction < 0;
    return cmd;
}

static void simulation_init(Simulation *simulation, const AIContext *ctx)
{
    simulation->arena.room_count = 1;
    simulation->arena.current_room = 0;
    simulation->arena.rooms[0] = *ctx->room;
    combat_init(&simulation->combat);
}

static bool on_ground_after_flight(const FighterState *state, i32 tick, Maneuver maneuver,
                                   bool flew)
{
    if (!state->grounded || tick <= maneuver.jump_tick)
        return false;
    return flew || (maneuver.jump_tick == NEVER_JUMP && tick >= WALK_ON_TICKS);
}

static bool reached_surface(const FighterState *state, const AIWaypoint *waypoint)
{
    i32 column = (i32)((state->pos.x + PLAYER_WIDTH * 0.5f) / TILE_SIZE);
    return state->grounded && ai_feet_row(state) == waypoint->row &&
           column >= waypoint->first_column && column <= waypoint->last_column;
}

static bool wall_stands_before(const Room *room, const FighterState *state,
                               const AIWaypoint *waypoint)
{
    i32 column = (i32)((state->pos.x + PLAYER_WIDTH * 0.5f) / TILE_SIZE);
    i32 target = (i32)((waypoint->x + PLAYER_WIDTH * 0.5f) / TILE_SIZE);
    i32 feet = ai_feet_row(state);
    i32 knee_row = (feet < waypoint->row ? feet : waypoint->row) - 1;
    i32 direction = target > column ? 1 : -1;
    for (; column != target; column += direction)
        if (room_get_tile(room, column, knee_row) == TILE_SOLID)
            return true;
    return false;
}

static f32 cost_to_waypoint(const Room *room, const FighterState *state, const AIWaypoint *waypoint)
{
    f32 distance = fabsf(state->pos.x - waypoint->x);
    if (reached_surface(state, waypoint))
        return waypoint->is_goal ? distance : 0;
    i32 rows = abs(ai_feet_row(state) - waypoint->row);
    f32 barrier = wall_stands_before(room, state, waypoint) ? BARRIER_COST : 0;
    return distance + barrier + UNREACHED_SURFACE_COST + (f32)(rows * TILE_SIZE);
}

static f32 cost_to_goal(const FighterState *state, Vec2 goal)
{
    return fabsf(state->pos.x - goal.x) + fabsf(state->pos.y - goal.y);
}

static f32 score_landing(const AIContext *ctx, const FighterState *state,
                         const AIWaypoint *waypoint, i32 ticks)
{
    Vec2 goal = ctx->ai->travel.goal;
    f32 routed = cost_to_waypoint(ctx->room, state, waypoint) + fabsf(waypoint->x - goal.x);
    f32 cost = fminf(routed, cost_to_goal(state, goal) + SHORTCUT_COST);
    if (state->wall_direction != 0 || !state->grounded)
        cost += BLOCKED_COST;
    return -cost - (f32)ticks * RUN_PIXELS_PER_TICK;
}

static bool should_climb(const FighterState *state)
{
    return state->wall_direction != 0 && state->vel.y > CLIMB_SPEED;
}

static f32 simulate_maneuver(Simulation *simulation, const AIContext *ctx,
                             const AIWaypoint *waypoint, Maneuver maneuver)
{
    CombatState *combat = &simulation->combat;
    FighterState *state = &combat->fighters[0].state;
    PlayerCommand idle = {0};
    bool flew = !ctx->self->state.grounded;

    combat->fighters[0] = *ctx->self;
    combat->fighters[1].state.alive = false;
    combat->respawn_timers[1] = 0;
    i32 tick = 0;
    for (; tick < SIMULATION_TICKS; tick++)
    {
        PlayerCommand cmd = ai_walk_command(maneuver.direction);
        cmd.jump_pressed = tick == maneuver.jump_tick;
        cmd.up_held = should_climb(state);
        combat_step(combat, &simulation->arena, &cmd, &idle, FIXED_DT);
        if (!state->alive)
            return DEATH_SCORE + (f32)tick;
        flew = flew || !state->grounded;
        if (on_ground_after_flight(state, tick, maneuver, flew))
            break;
    }
    return score_landing(ctx, state, waypoint, tick);
}

static Maneuver choose_maneuver(const AIContext *ctx, const AIWaypoint *waypoint)
{
    f32 offset = waypoint->x - ctx->self->state.pos.x;
    i32 toward = fabsf(offset) < ALIGNED_DISTANCE ? 0 : (offset > 0 ? 1 : -1);
    i32 ahead = toward ? toward : ctx->exit_direction;
    const Maneuver grounded[] = {{toward, NEVER_JUMP}, {toward, 0}, {toward, 5}, {toward, 10},
                                 {toward, 16},         {0, 0},      {-ahead, 0}, {ahead, 0}};
    const Maneuver airborne[] = {
        {ahead, NEVER_JUMP}, {0, NEVER_JUMP}, {-ahead, NEVER_JUMP}, {ahead, 0}};
    bool on_ground = ctx->self->state.grounded;
    const Maneuver *options = on_ground ? grounded : airborne;
    size_t count =
        on_ground ? sizeof(grounded) / sizeof(grounded[0]) : sizeof(airborne) / sizeof(airborne[0]);

    Simulation simulation;
    simulation_init(&simulation, ctx);
    Maneuver best = options[0];
    f32 best_score = simulate_maneuver(&simulation, ctx, waypoint, best);
    for (size_t i = 1; i < count; i++)
    {
        f32 score = simulate_maneuver(&simulation, ctx, waypoint, options[i]);
        if (score > best_score)
        {
            best_score = score;
            best = options[i];
        }
    }
    return best;
}

static PlayerCommand steer(AIContext *ctx, const AIWaypoint *waypoint)
{
    AITravelMemory *travel = &ctx->ai->travel;
    const FighterState *state = &ctx->self->state;
    f32 offset = waypoint->x - state->pos.x;
    i32 direction = offset > 0 ? 1 : -1;
    bool same_surface = ai_feet_row(state) == waypoint->row;

    if (state->grounded && same_surface && fabsf(offset) < ALIGNED_DISTANCE)
        return ai_walk_command(0);
    if (state->grounded && same_surface &&
        ai_ground_is_flat(ctx->room, state, direction, fminf(FLAT_RUN_CHECK, fabsf(offset))))
    {
        travel->steering_timer = 0;
        return ai_walk_command(direction);
    }
    if (travel->steering_timer <= 0)
    {
        Maneuver maneuver = choose_maneuver(ctx, waypoint);
        travel->steering = ai_walk_command(maneuver.direction);
        travel->steering_timer = STEERING_REFRESH_TICKS * ctx->dt;
        PlayerCommand cmd = travel->steering;
        cmd.jump_pressed = maneuver.jump_tick == 0;
        cmd.up_held = should_climb(state);
        return cmd;
    }
    PlayerCommand cmd = travel->steering;
    cmd.up_held = should_climb(state);
    return cmd;
}

static void watch_progress(AIContext *ctx)
{
    AITravelMemory *travel = &ctx->ai->travel;
    f32 x = ctx->self->state.pos.x;
    if (fabsf(x - travel->progress_x) > STUCK_DISTANCE)
    {
        travel->progress_x = x;
        travel->stuck_time = 0;
        return;
    }
    travel->stuck_time += ctx->dt;
    if (travel->stuck_time < STUCK_TIME)
        return;
    travel->stuck_time = 0;
    travel->detour_timer = DETOUR_TIME;
    travel->detour_direction = ai_chance(ctx->ai, 0.5f) ? 1 : -1;
}

static bool route_is_stale(const AITravelMemory *travel, Vec2 goal)
{
    return travel->route_timer <= 0 || fabsf(goal.x - travel->goal.x) > TILE_SIZE ||
           fabsf(goal.y - travel->goal.y) > TILE_SIZE;
}

PlayerCommand ai_travel(AIContext *ctx, Vec2 goal)
{
    AITravelMemory *travel = &ctx->ai->travel;
    const FighterState *state = &ctx->self->state;

    watch_progress(ctx);
    if (route_is_stale(travel, goal))
    {
        travel->waypoint = ai_find_waypoint(ctx->room, state, goal);
        travel->goal = goal;
        travel->route_timer = ROUTE_REFRESH_TIME;
    }
    AIWaypoint waypoint = travel->waypoint;
    if (!waypoint.valid)
        waypoint = (AIWaypoint){.x = goal.x, .row = ai_feet_row(state), .is_goal = true};
    if (travel->detour_timer > 0 && state->grounded)
        waypoint.x = state->pos.x + (f32)travel->detour_direction * 3.0f * TILE_SIZE;
    return steer(ctx, &waypoint);
}

PlayerCommand ai_step(AIContext *ctx, i32 direction)
{
    const FighterState *state = &ctx->self->state;
    if (!ai_ground_is_flat(ctx->room, state, direction, STEP_CHECK))
        return ai_walk_command(0);
    bool about_to_run = state->move_hold_time >= STEP_HOLD_LIMIT;
    return ai_walk_command(about_to_run ? 0 : direction);
}

PlayerCommand ai_run_to_exit(AIContext *ctx)
{
    f32 width = (f32)(ctx->room->width_tiles * TILE_SIZE);
    Vec2 goal = {ctx->exit_direction > 0 ? width - PLAYER_WIDTH : 0, ctx->self->state.pos.y};
    return ai_travel(ctx, goal);
}

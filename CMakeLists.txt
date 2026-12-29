cmake_minimum_required(VERSION 3.25)

project(game_versus_fight C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

find_package(SDL3 REQUIRED CONFIG)

find_package(SDL3_image CONFIG)

add_library(game_core STATIC
    src/engine/audio.c
    src/engine/engine.c
    src/engine/input.c

    src/game/arena/arena.c
    src/game/arena/arena_builder.c
    src/game/arena/arena_random.c
    src/game/arena/arena_validate.c
    src/game/arena/clouds.c
    src/game/arena/handmade_rooms.c
    src/game/arena/jump_limits.c
    src/game/arena/piece_shape.c
    src/game/arena/room_assembler.c
    src/game/arena/room_canvas.c
    src/game/arena/terrain_pieces.c
    src/game/combat/action_state.c
    src/game/combat/blade.c
    src/game/combat/body_contact.c
    src/game/combat/combat.c
    src/game/combat/commands.c
    src/game/combat/deaths.c
    src/game/combat/fighter_state.c
    src/game/combat/ground_swords.c
    src/game/combat/movement.c
    src/game/combat/physics.c
    src/game/combat/reachability.c
    src/game/combat/respawn.c
    src/game/combat/strikes.c
    src/game/combat/thrown_swords.c
    src/game/combat/traversal.c
    src/game/ai/ai.c
    src/game/ai/ai_duel.c
    src/game/ai/ai_guard.c
    src/game/ai/ai_movement.c
    src/game/ai/ai_objectives.c
    src/game/ai/ai_perception.c
    src/game/ai/ai_plans.c
    src/game/ai/ai_profile.c
    src/game/ai/ai_random.c
    src/game/ai/ai_route.c
    src/game/ai/ai_tactics.c
    src/game/ai/ai_terrain.c
    src/game/config.c
    src/game/config_parser.c
    src/game/game.c
    src/game/game_arena.c
    src/game/game_commands.c
    src/game/game_match.c
    src/game/game_rooms.c
    src/game/menu.c
    src/game/menu_screens.c

    src/render/render.c
    src/render/render_menu.c
    src/render/render_victory.c
    src/render/render_backdrop.c
    src/render/render_camera.c
    src/render/render_draw.c
    src/render/render_fighters.c
    src/render/render_hud.c
    src/render/render_swords.c
    src/render/render_tiles.c
    src/render/assets.c
    src/render/clip_store.c
    src/render/clip_table.c
    src/render/fighter_pose.c

    src/utils/log.c
    src/utils/utils.c
)

target_include_directories(game_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

if(MSVC)
    target_compile_options(game_core PRIVATE /W4)
else()
    target_compile_options(game_core PRIVATE
        -Wall
        -Wextra
        -Wpedantic
    )
endif()

add_executable(game_app
    src/main.c
)

target_link_libraries(game_app PRIVATE game_core)
target_link_libraries(game_core PUBLIC SDL3::SDL3)

if(SDL3_image_FOUND)
    target_link_libraries(game_core PUBLIC SDL3_image::SDL3_image)
    target_compile_definitions(game_core PUBLIC GAME_HAS_SDL3_IMAGE=1)

    find_path(SDL3_IMAGE_INCLUDE_DIR NAMES SDL3_image/SDL_image.h SDL_image.h)
    if(SDL3_IMAGE_INCLUDE_DIR)
        target_compile_definitions(game_core PUBLIC GAME_HAS_SDL3_IMAGE_HEADER=1)
    endif()

    message(STATUS "SDL3_image found - PNG support enabled")
else()
    message(STATUS "SDL3_image not found - using BMP fallback only")
endif()

if(NOT MSVC AND NOT WIN32)
    target_link_libraries(game_core PUBLIC m)
endif()

option(GAME_BUILD_TESTS "Build regression and integration tests" ON)

function(add_game_test name)
    add_executable(${name} ${ARGN})
    target_link_libraries(${name} PRIVATE game_core)
    if(MSVC)
        target_compile_options(${name} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${name} PRIVATE -UNDEBUG)
    endif()

    set(work_directory ${CMAKE_CURRENT_BINARY_DIR}/${name}-work)
    file(MAKE_DIRECTORY ${work_directory})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES
        WORKING_DIRECTORY ${work_directory}
        ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_AUDIODRIVER=dummy"
        TIMEOUT 120
    )
endfunction()

if(GAME_BUILD_TESTS)
    enable_testing()

    add_game_test(game_tests
        tests/test_main.c
        tests/test_ai.c
        tests/test_arena.c
        tests/test_combat.c
        tests/test_engine.c
        tests/test_game.c
        tests/test_rules.c
    )
    add_game_test(nidhogg_tests tests/test_nidhogg.c)
    add_game_test(audit_tests tests/test_audit.c)
    add_game_test(animation_tests tests/test_animation.c)
    add_game_test(regression_tests tests/test_regressions.c)
    add_game_test(generation_tests tests/test_generation.c)

    get_target_property(simulation_sources game_core SOURCES)
    list(FILTER simulation_sources INCLUDE REGEX "^src/(game|utils)/")
    add_game_test(ai_match_tests tests/test_ai_matches.c ${simulation_sources})
    if(NOT MSVC)
        target_compile_options(ai_match_tests PRIVATE -O2)
    endif()
    add_test(NAME ai_mirror_match_tests COMMAND ai_match_tests mirror)
    set_tests_properties(ai_mirror_match_tests PROPERTIES
        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/ai_match_tests-work
        ENVIRONMENT "SDL_VIDEODRIVER=dummy;SDL_RENDER_DRIVER=software;SDL_AUDIODRIVER=dummy"
        TIMEOUT 120
    )

    add_test(NAME architecture_rules
        COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/scripts/check_architecture.sh
    )
endif()

add_custom_target(run_game
    COMMAND $<TARGET_FILE:game_app>
    DEPENDS game_app
    WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}
    COMMENT "Build and run game_app"
)

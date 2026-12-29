cmake_minimum_required(VERSION 3.15)
project(retronomicon-platformer VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# The workspace adds the engine before this directory.
add_library(retronomicon-platformer
    src/camera_follow.cpp
    src/collision.cpp
    src/controls.cpp
    src/level_loader.cpp
    src/platformer_scene.cpp
    src/platformer_world.cpp
    src/player_attack.cpp
    src/player_controller.cpp
    src/sprite_catalog.cpp
    src/tile_grid.cpp
    src/tilemap_component.cpp
)
target_include_directories(retronomicon-platformer PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(retronomicon-platformer
    PUBLIC retronomicon
    PRIVATE nlohmann_json::nlohmann_json
)

if(TARGET Catch2::Catch2WithMain)
    add_executable(retronomicon-platformer-tests
        tests/test_camera.cpp
        tests/test_collision.cpp
        tests/test_controls.cpp
        tests/test_drawing.cpp
        tests/test_level_loader.cpp
        tests/test_platformer_scene.cpp
        tests/test_platformer_world.cpp
        tests/test_player_attack.cpp
        tests/test_player_controller.cpp
    )
    target_link_libraries(retronomicon-platformer-tests
        PRIVATE retronomicon-platformer Catch2::Catch2WithMain)
    retronomicon_register_tests(retronomicon-platformer-tests)
endif()

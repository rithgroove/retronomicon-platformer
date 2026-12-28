#include "retronomicon/platformer/level_loader.h"
#include "retronomicon/platformer/platformer_world.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>
#include <vector>

using namespace retronomicon::platformer;
using Catch::Approx;

namespace {

PlatformerWorld worldFrom(const std::vector<std::string>& map) {
    std::string rows;
    for (const auto& row : map) rows += (rows.empty() ? "\"" : ",\"") + row + "\"";
    return PlatformerWorld(LevelLoader::loadFromString(R"({"name":"Test","map":[)" + rows + "]}"));
}

int count(const std::vector<Event>& events, EventType type) {
    return static_cast<int>(std::count_if(events.begin(), events.end(),
                                          [type](const Event& event) { return event.type == type; }));
}

/// Steps with the same input and returns every event.
std::vector<Event> play(PlatformerWorld& world, int steps, const PlayerInput& input = {}) {
    std::vector<Event> all;
    for (int i = 0; i < steps; ++i) {
        const auto& events = world.step(input);
        all.insert(all.end(), events.begin(), events.end());
    }
    return all;
}

const PlayerInput right{1}, left{-1};

/// Runs right, and jumps at walls, before gaps and spikes, and when an enemy is close.
PlayerInput autopilot(const PlatformerWorld& world, bool& held) {
    const auto& player = world.getPlayer();
    const auto& grid = world.getLevel().grid;
    PlayerInput input{1, false, held};
    if (!world.getController().isOnGround()) return input;
    const int row = static_cast<int>(player.bottom() / 32);
    const int ahead = static_cast<int>((player.right() + 8) / 32);
    bool jump = grid.at(ahead, row) == Tile::Empty || grid.at(ahead, row) == Tile::Hazard ||
                grid.at(ahead, row - 1) == Tile::Solid || grid.at(ahead, row - 1) == Tile::Hazard;
    for (const auto& enemy : world.getEnemies()) {
        const float distance = enemy.body.left() - player.right();
        jump = jump || (enemy.alive && distance > 0 && distance < 60 &&
                        enemy.body.bottom() == player.bottom());
    }
    input.jumpPressed = jump;
    input.jumpHeld = held = jump;
    return input;
}

const std::vector<std::string> course{
    "................................",
    "................................",
    "................................",
    "......................ooo.......",
    ".....oo..............=====......",
    ".P........##.....C............X.",
    "######..######^^#######..#######",
    "######..###############..#######"};

} // namespace

TEST_CASE("Player collects each coin once", "[platformer]") {
    auto world = worldFrom({".......", "P.oo..X", "#######"});
    const auto events = play(world, 40, right);
    REQUIRE(count(events, EventType::CoinCollected) == 2);
    REQUIRE(world.getCollectedCoins() == 2);
    REQUIRE(world.getCoins()[0].collected);
    REQUIRE(count(play(world, 30, left), EventType::CoinCollected) == 0);
}

TEST_CASE("Level ends at the exit and then stands still", "[platformer]") {
    auto world = worldFrom({"......", "P...X.", "######"});
    const auto events = play(world, 60, right);
    REQUIRE(count(events, EventType::LevelCompleted) == 1);
    REQUIRE(world.isCompleted());
    const float x = world.getPlayer().position.x, time = world.getTime();
    REQUIRE(time > 0.3f);
    REQUIRE(time < 1.0f);
    REQUIRE(play(world, 10, right).empty());
    REQUIRE(world.getPlayer().position.x == x);
    REQUIRE(world.getTime() == time);
}

TEST_CASE("Spikes and pits return the player to the start", "[platformer]") {
    for (const std::string floor : {"###^^###", "###..###"}) {
        auto world = worldFrom({"........", "P......X", floor, floor == "###^^###" ? "########" : "###..###"});
        int steps = 0;
        while (world.getDeaths() == 0 && steps++ < 200) play(world, 1, right);
        REQUIRE(world.getDeaths() == 1);
        REQUIRE(world.getPlayer().position.x == 16);
        REQUIRE(world.getPlayer().position.y == 64);
        REQUIRE(world.getPlayer().velocity.x == 0);
        // No sprite may slide across the level on the way back.
        REQUIRE(world.getPreviousPlayerPosition().x == 16);
        REQUIRE_FALSE(world.isCompleted());
    }
}

TEST_CASE("Spikes forgive a near miss", "[platformer]") {
    auto world = worldFrom({"......", "P.^..X", "######"});
    while (world.getPlayer().right() < 66) REQUIRE(count(play(world, 1, right), EventType::Died) == 0);
    REQUIRE(count(play(world, 10, right), EventType::Died) == 1);
}

TEST_CASE("Checkpoint keeps progress and coins after a death", "[platformer]") {
    auto world = worldFrom({"..........", "..........", "P.o.C.^..X", "##########"});
    auto events = play(world, 70, right);
    REQUIRE(count(events, EventType::CheckpointReached) == 1);
    REQUIRE(count(events, EventType::Died) >= 1);
    REQUIRE(world.getCheckpoint() == 0);
    REQUIRE(world.getCollectedCoins() == 1);
    while (count(play(world, 1, right), EventType::Died) == 0) {}
    REQUIRE(world.getPlayer().position.x == 4 * 32 + 16);
    REQUIRE(count(play(world, 1), EventType::CheckpointReached) == 0);
}

TEST_CASE("Returning to an older checkpoint does not lose progress", "[platformer]") {
    auto world = worldFrom({"...........", "P..C...C..X", "###########"});
    while (world.getCheckpoint() != 1) play(world, 1, right);
    play(world, 90, left);
    REQUIRE(world.getPlayer().position.x < 3 * 32);
    REQUIRE(world.getCheckpoint() == 1);
}

TEST_CASE("Enemies turn at walls, ledges, spikes and the level edge", "[platformer]") {
    const auto range = [](const std::vector<std::string>& map) {
        auto world = worldFrom(map);
        float low = 1e9f, high = -1e9f;
        for (int i = 0; i < 900; ++i) {
            play(world, 1);
            const auto& enemy = world.getEnemies()[0];
            REQUIRE(enemy.alive);
            low = std::min(low, enemy.body.left());
            high = std::max(high, enemy.body.right());
        }
        REQUIRE(world.getDeaths() == 0);
        return std::pair(low, high);
    };
    const auto walls = range({"...........", "PX.#..E..#.", "###########"});
    REQUIRE(walls.first == 4 * 32);
    REQUIRE(walls.second == 9 * 32);
    const auto ledges = range({"...........", "PX....E....", "###.=###=.#"});
    REQUIRE(ledges.first >= 4 * 32);
    REQUIRE(ledges.first < 4 * 32 + 2);
    REQUIRE(ledges.second <= 9 * 32);
    REQUIRE(ledges.second > 9 * 32 - 2);
    const auto spikes = range({"...........", "PX.^..E....", "###########"});
    REQUIRE(spikes.first >= 4 * 32);
    REQUIRE(spikes.second == 11 * 32);
    // On a single tile it stays on that tile.
    const auto pillar = range({".......", "PX..E..", "##..#..", "##..#.."});
    REQUIRE(pillar.first >= 4 * 32);
    REQUIRE(pillar.second <= 5 * 32);
}

TEST_CASE("Enemy falls to the ground and is gone if there is none", "[platformer]") {
    auto world = worldFrom({"...E..E", ".......", "PX.....", "#####.."});
    play(world, 30);
    REQUIRE(world.getEnemies()[0].body.position.y == 96);
    play(world, 60);
    REQUIRE(world.getEnemies()[0].alive);
    REQUIRE_FALSE(world.getEnemies()[1].alive);
}

TEST_CASE("Touching an enemy from the side is fatal", "[platformer]") {
    auto world = worldFrom({"........", "P....E.X", "########"});
    const auto events = play(world, 60, right);
    REQUIRE(count(events, EventType::Died) >= 1);
    REQUIRE(count(events, EventType::EnemyDefeated) == 0);

    // Standing still is no protection either.
    auto still = worldFrom({"........", "P..E...X", "########"});
    REQUIRE(count(play(still, 120), EventType::Died) >= 1);
}

TEST_CASE("Landing on an enemy defeats it and bounces the player", "[platformer]") {
    // The enemy is boxed in below the start.
    auto world = worldFrom({"P....", ".....", ".....", ".....", "E#..X", "#####"});
    std::vector<Event> events;
    while (count(events, EventType::EnemyDefeated) == 0) {
        events = play(world, 1);
        REQUIRE(count(events, EventType::Died) == 0);
        REQUIRE(world.getTime() < 3);
    }
    REQUIRE_FALSE(world.getEnemies()[0].alive);
    REQUIRE(world.getPlayer().velocity.y < 0);
    const float height = world.getPlayer().position.y;
    play(world, 10);
    REQUIRE(world.getPlayer().position.y < height - 30);
    // The enemy is gone, so the way down is safe.
    REQUIRE(count(play(world, 90), EventType::Died) == 0);
    REQUIRE(world.getPlayer().position.y == 5 * 32);
}

TEST_CASE("Enemies return after a death", "[platformer]") {
    auto world = worldFrom({"P.....", "......", "......", "......", "E#.^.X", "######"});
    while (world.getEnemies()[0].alive) play(world, 1);
    PlayerInput input = right;
    int steps = 0;
    while (world.getDeaths() == 0 && steps++ < 400) {
        input.jumpPressed = world.getController().isOnGround() && world.getPlayer().position.x < 32;
        input.jumpHeld = true;
        play(world, 1, input);
    }
    REQUIRE(world.getDeaths() == 1);
    REQUIRE(world.getEnemies()[0].alive);
    REQUIRE(world.getEnemies()[0].body.position.x == 16);
}

TEST_CASE("Previous positions are those before the last step", "[platformer]") {
    auto world = worldFrom({"..........", "P......E.X", "##########"});
    for (int i = 0; i < 30; ++i) {
        const float player = world.getPlayer().position.x;
        const float enemy = world.getEnemies()[0].body.position.x;
        play(world, 1, right);
        REQUIRE(world.getPreviousPlayerPosition().x == player);
        REQUIRE(world.getEnemies()[0].previousPosition.x == enemy);
        REQUIRE(world.getPlayer().position.x > player);
        REQUIRE(world.getEnemies()[0].body.position.x < enemy);
    }
}

TEST_CASE("Jumping and landing are reported", "[platformer]") {
    auto world = worldFrom({".....", ".....", ".....", ".....", "P...X", "#####"});
    play(world, 5);
    auto events = play(world, 1, {0, true, true});
    REQUIRE(count(events, EventType::Jumped) == 1);
    events = play(world, 60, {0, false, true});
    REQUIRE(count(events, EventType::Jumped) == 0);
    REQUIRE(count(events, EventType::Landed) == 1);
}

TEST_CASE("Scripted player finishes a whole level, twice the same way", "[platformer]") {
    const auto run = [] {
        auto map = course;
        map[5][26] = 'E';
        auto world = worldFrom(map);
        bool held = false;
        std::vector<Event> events;
        for (int i = 0; i < 60 * 30 && !world.isCompleted(); ++i) {
            const auto step = play(world, 1, autopilot(world, held));
            events.insert(events.end(), step.begin(), step.end());
        }
        REQUIRE(world.isCompleted());
        REQUIRE(world.getCheckpoint() == 0);
        REQUIRE(world.getDeaths() == 0);
        REQUIRE(count(events, EventType::CoinCollected) == world.getCollectedCoins());
        REQUIRE(count(events, EventType::Died) == world.getDeaths());
        return events;
    };
    const auto first = run(), second = run();
    REQUIRE(first.size() == second.size());
    for (std::size_t i = 0; i < first.size(); ++i) {
        REQUIRE(first[i].type == second[i].type);
        REQUIRE(first[i].position.x == second[i].position.x);
        REQUIRE(first[i].position.y == second[i].position.y);
    }
}

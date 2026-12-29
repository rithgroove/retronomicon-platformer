#include "test_grid.h"

#include "retronomicon/platformer/level_loader.h"
#include "retronomicon/platformer/platformer_world.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>

using namespace retronomicon::platformer;
using State = PlayerAttack::State;

namespace {

MovementSettings fast() {
    MovementSettings settings;
    settings.runSpeed = 240;
    settings.groundAcceleration = settings.groundBraking = settings.airAcceleration = 100000;
    settings.dashSpeed = 480;
    settings.airJumps = 1;
    settings.airDashes = 1;
    settings.wallSlideSpeed = 130;
    settings.wallJumpSpeed = 640;
    return settings;
}

PlayerInput right() { return {1, false, false}; }

PlayerInput dash(bool pressed, float move = 0) {
    PlayerInput input;
    input.move = move;
    input.dashPressed = pressed;
    input.dashHeld = true;
    return input;
}

PlayerInput jump(bool pressed, float move = 0) { return {move, pressed, true}; }

PlayerInput punch() {
    PlayerInput input;
    input.punchPressed = true;
    return input;
}

PlayerInput rocket() {
    PlayerInput input;
    input.rocketPressed = true;
    return input;
}

/// A long floor with a wall at the right end of the grid.
struct Runner {
    TileGrid grid{60, 10};
    Body body{{100, 256}, {0, 0}, 20, 40};
    PlayerController controller;

    explicit Runner(const MovementSettings& settings = fast()) : controller(settings) {
        for (int column = 0; column < 60; ++column) grid.set(column, 8, Tile::Solid);
        step({});
    }
    void step(const PlayerInput& input, int count = 1) {
        for (int i = 0; i < count; ++i) controller.step(body, grid, input);
    }
};

PlatformerWorld worldFrom(const std::string& map) {
    return PlatformerWorld(LevelLoader::loadFromString(R"({"name": "Test", "map": )" + map + "}"), fast());
}

int count(const std::vector<Event>& events, EventType type) {
    return int(std::count_if(events.begin(), events.end(), [&](const Event& event) { return event.type == type; }));
}

} // namespace

TEST_CASE("Running can start, stop and turn at once", "[platformer][moves]") {
    Runner runner;
    runner.step(right());
    REQUIRE(runner.body.velocity.x == 240);
    runner.step({-1, false, false});
    REQUIRE(runner.body.velocity.x == -240);
    runner.step({});
    REQUIRE(runner.body.velocity.x == 0);
}

TEST_CASE("Dash runs its length, stops when let go and never starts by itself", "[platformer][moves]") {
    Runner runner;
    runner.step(dash(true));
    REQUIRE(runner.controller.hasDashed());
    REQUIRE(runner.body.velocity.x == 480);
    runner.step(dash(false), 29);
    REQUIRE(runner.controller.isDashing());
    runner.step(dash(false));
    REQUIRE_FALSE(runner.controller.isDashing());
    REQUIRE(runner.controller.getStepsSinceDash() == 0);
    // Thirty steps at eight pixels.
    REQUIRE(runner.body.position.x == 100 + 240);
    runner.step(dash(false), 40);
    REQUIRE_FALSE(runner.controller.isDashing());

    Runner tap;
    tap.step(dash(true));
    tap.step({}, 20);
    REQUIRE(tap.body.position.x == 100 + 8 * 8);

    Runner turn;
    turn.step(dash(true));
    turn.step(dash(false, -1));
    REQUIRE_FALSE(turn.controller.isDashing());
    REQUIRE(turn.body.velocity.x == -240);

    MovementSettings slow;
    Runner off(slow);
    off.step(dash(true));
    REQUIRE_FALSE(off.controller.isDashing());
}

TEST_CASE("Dash ends at a wall", "[platformer][moves]") {
    Runner runner;
    runner.body.position.x = 60 * 32 - 30;
    runner.step(dash(true));
    runner.step(dash(false), 5);
    REQUIRE_FALSE(runner.controller.isDashing());
    REQUIRE(runner.body.right() == 60 * 32);
}

TEST_CASE("Jump from a dash keeps its speed until landing", "[platformer][moves]") {
    const auto distance = [](bool withDash) {
        Runner runner;
        if (withDash) runner.step(dash(true, 1));
        const float start = runner.body.position.x;
        runner.step(jump(true, 1));
        REQUIRE_FALSE(runner.controller.isDashing());
        while (!runner.controller.isOnGround()) runner.step(jump(false, 1));
        const float landed = runner.body.position.x;
        runner.step(right());
        REQUIRE(runner.body.velocity.x == 240);
        return landed - start;
    };
    REQUIRE(distance(true) == 2 * distance(false));
}

TEST_CASE("Second jump works once in the air", "[platformer][moves]") {
    Runner runner;
    runner.step(jump(true));
    REQUIRE(runner.controller.hasJumped());
    runner.step(jump(false), 20);
    const float height = runner.body.position.y;
    runner.step(jump(true));
    REQUIRE(runner.controller.hasAirJumped());
    REQUIRE_FALSE(runner.controller.hasJumped());
    runner.step(jump(false), 15);
    REQUIRE(runner.body.position.y < height - 60);
    runner.step(jump(true));
    REQUIRE_FALSE(runner.controller.hasAirJumped());
    while (!runner.controller.isOnGround()) runner.step({});
    // Landing allows it again.
    runner.step(jump(true));
    runner.step(jump(false), 10);
    runner.step(jump(true));
    REQUIRE(runner.controller.hasAirJumped());
}

TEST_CASE("Air dash flies level, once until landing", "[platformer][moves]") {
    Runner runner;
    runner.step(jump(true));
    runner.step(jump(false), 12);
    runner.step({});
    const float height = runner.body.position.y;
    const float start = runner.body.position.x;
    runner.step(dash(true));
    REQUIRE(runner.controller.hasDashed());
    runner.step(dash(false), 19);
    REQUIRE(runner.body.position.y == height);
    REQUIRE(runner.body.position.x == start + 20 * 8);
    runner.step(dash(false), 2);
    REQUIRE_FALSE(runner.controller.isDashing());
    REQUIRE(runner.body.position.y > height);
    REQUIRE(runner.body.velocity.x == 0);
    runner.step(dash(true));
    REQUIRE_FALSE(runner.controller.isDashing());

    // The second jump ends the dash and keeps its speed.
    Runner both;
    both.step(jump(true));
    both.step(jump(false), 12);
    both.step(dash(true, 1));
    auto input = dash(false, 1);
    input.jumpPressed = input.jumpHeld = true;
    both.step(input);
    REQUIRE(both.controller.hasAirJumped());
    REQUIRE_FALSE(both.controller.isDashing());
    both.step(jump(false, 1));
    REQUIRE(both.body.velocity.x == 480);
}

TEST_CASE("Pushing against a wall slows the fall", "[platformer][moves]") {
    Runner runner;
    runner.body.position = {60 * 32 - 10, 60};
    runner.controller.reset();
    runner.step(right(), 20);
    REQUIRE(runner.controller.isWallSliding());
    REQUIRE(runner.controller.getFacing() == 1);
    REQUIRE(runner.controller.getAttackFacing() == -1);
    REQUIRE(runner.body.velocity.y == 130);
    runner.step({}, 5);
    REQUIRE_FALSE(runner.controller.isWallSliding());
    REQUIRE(runner.body.velocity.y > 200);
    runner.step(right(), 200);
    REQUIRE(runner.controller.isOnGround());
    REQUIRE_FALSE(runner.controller.isWallSliding());

    // A single step is no wall, and the module's defaults have no slide.
    Runner low;
    low.grid.set(10, 7, Tile::Solid);
    low.body.position = {310, 236};
    low.controller.reset();
    for (int i = 0; i < 20; ++i) {
        low.step(right());
        REQUIRE_FALSE(low.controller.isWallSliding());
    }
    Runner off{MovementSettings{}};
    off.body.position = {60 * 32 - 10, 60};
    off.controller.reset();
    off.step(right(), 15);
    REQUIRE_FALSE(off.controller.isWallSliding());
}

TEST_CASE("Wall jump kicks away, and the wall can be climbed", "[platformer][moves]") {
    const auto kick = [](bool withDash) {
        Runner runner;
        runner.body.position = {60 * 32 - 10, 100};
        runner.controller.reset();
        runner.step(right(), 10);
        auto input = jump(true, 1);
        input.dashHeld = withDash;
        runner.step(input);
        REQUIRE(runner.controller.hasWallJumped());
        REQUIRE(runner.controller.getFacing() == -1);
        input.jumpPressed = false;
        // Still holding the wall, but the kick decides.
        runner.step(input, 6);
        return 60 * 32 - 10 - runner.body.position.x;
    };
    REQUIRE(kick(false) == 7 * 4);
    REQUIRE(kick(true) == 7 * 8);

    // Near a wall without touching it.
    Runner near;
    near.body.position = {60 * 32 - 14, 100};
    near.controller.reset();
    near.step({});
    near.step(jump(true));
    REQUIRE(near.controller.hasWallJumped());
    // Out of reach it is a double jump.
    Runner away;
    away.body.position = {60 * 32 - 40, 100};
    away.controller.reset();
    away.step({});
    away.step(jump(true));
    REQUIRE(away.controller.hasAirJumped());
}

TEST_CASE("Punch hits only in front and only while stretched out", "[platformer][attack]") {
    auto world = worldFrom(R"(["...........", "PE........X", "###########"])");
    const auto start = world.getEnemies()[0].body.position.x;
    REQUIRE(start == 48);
    int step = 0;
    int defeated = -1;
    for (; step < 20; ++step) {
        const auto events = world.step(step == 0 ? punch() : PlayerInput{});
        if (step == 0) REQUIRE(count(events, EventType::Punched) == 1);
        if (count(events, EventType::Died)) break;
        if (count(events, EventType::EnemyDefeated)) defeated = step;
    }
    REQUIRE(world.getDeaths() == 0);
    REQUIRE(defeated == 7);

    PlayerAttack attack;
    const TileGrid grid(10, 10);
    const Body player{{100, 100}, {0, 0}, 20, 40};
    attack.step(player, -1, grid, punch());
    for (int i = 0; i < 8; ++i) attack.step(player, -1, grid, {});
    REQUIRE(attack.getPunchArea(player, -1)->right() == 100);
    REQUIRE(attack.getPunchArea(player, -1)->left() == 60);
    for (int i = 0; i < 8; ++i) attack.step(player, -1, grid, {});
    REQUIRE(attack.getState() == State::Ready);
}

TEST_CASE("Rocket punch flies out, returns and hits on its way", "[platformer][attack]") {
    auto world = worldFrom(R"(["...............", "P....E........X", "###############"])");
    int launched = -1, defeated = -1, caught = -1;
    float farthest = 0;
    for (int step = 0; step < 150; ++step) {
        const auto events = world.step(step == 0 ? rocket() : punch());
        if (count(events, EventType::RocketLaunched)) launched = step;
        if (count(events, EventType::EnemyDefeated) && defeated < 0) defeated = step;
        if (const auto& fist = world.getAttack().getFist()) farthest = std::max(farthest, fist->position.x);
        // No punch while the glove is away.
        if (caught < 0) REQUIRE(count(events, EventType::Punched) == 0);
        if (count(events, EventType::GloveCaught) && caught < 0) {
            caught = step;
            REQUIRE_FALSE(world.getAttack().getFist());
        }
    }
    REQUIRE(launched == 16);
    REQUIRE(defeated > launched);
    REQUIRE(caught > defeated);
    REQUIRE(caught < 70);
    REQUIRE(farthest > 16 + 25 + 200);
    REQUIRE(farthest <= 16 + 25 + 224);
    REQUIRE(world.getDeaths() == 0);
}

TEST_CASE("Rocket punch stops at walls and finds a moving player", "[platformer][attack]") {
    TileGrid grid(60, 20);
    for (int row = 0; row < 20; ++row) grid.set(6, row, Tile::Solid);
    Body player{{100, 300}, {0, 0}, 20, 40};
    PlayerAttack attack;
    attack.step(player, 1, grid, rocket());
    float farthest = 0;
    int steps = 0;
    for (; steps < 400 && !attack.hasCaught(); ++steps) {
        // Dashing away to the left and falling.
        if (attack.getFist() && player.position.x > 20) player.position = {player.position.x - 8, player.position.y + 5};
        attack.step(player, -1 + 2 * (steps < 17), grid, {});
        if (attack.getFist()) farthest = std::max(farthest, attack.getFist()->position.x);
    }
    REQUIRE(steps < 100);
    REQUIRE(farthest <= 6 * 32 - 10);
}

TEST_CASE("Death takes the fist away", "[platformer][attack]") {
    auto world = worldFrom(R"([".........", "P..^.....", "########X"])");
    world.step(rocket());
    while (!world.getAttack().getFist()) world.step({});
    while (world.getDeaths() == 0) world.step(right());
    REQUIRE_FALSE(world.getAttack().getFist());
    REQUIRE(world.getAttack().getState() == State::Ready);
}

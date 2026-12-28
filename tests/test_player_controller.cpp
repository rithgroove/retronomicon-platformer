#include "test_grid.h"

#include "retronomicon/platformer/player_controller.h"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <string>
#include <vector>

using namespace retronomicon::platformer;
using Catch::Approx;

namespace {

constexpr float tile = 32;

struct Player {
    TileGrid grid;
    Body body;
    PlayerController controller;

    /// Places the player and lets it settle on the ground.
    Player(const std::vector<std::string>& map, float x, float feetRow) : grid(gridFrom(map)) {
        body = {{x, feetRow * tile}, {0, 0}, 20, 40};
        for (int i = 0; i < 5; ++i) step();
        REQUIRE(controller.isOnGround());
    }

    Contacts step(float move = 0, bool pressed = false, bool held = false, bool down = false) {
        return controller.step(body, grid, {move, pressed, held, down});
    }
};

std::vector<std::string> flat() {
    std::vector<std::string> map(14, std::string(60, '.'));
    map.push_back(std::string(60, '#'));
    return map;
}

struct Jump {
    float height;
    int steps;
};

Jump jump(int heldSteps) {
    Player player(flat(), 200, 14);
    const float start = player.body.position.y;
    float highest = start;
    int steps = 0;
    do {
        player.step(0, steps == 0, steps < heldSteps);
        highest = std::min(highest, player.body.position.y);
    } while (++steps < 200 && !player.controller.isOnGround());
    return {start - highest, steps};
}

/// Runs right over a gap and jumps lateSteps after leaving the edge, or just before it for 0.
bool clearsGap(int tiles, int lateSteps = 0) {
    auto map = flat();
    map[14] = std::string(15, '#') + std::string(tiles, '.') + std::string(45 - tiles, '#');
    Player player(map, 100, 14);
    int stepsInAir = 0;
    bool pressed = false;
    for (int i = 0; i < 400; ++i) {
        bool press = false;
        if (!pressed) {
            if (!player.controller.isOnGround()) ++stepsInAir;
            press = lateSteps ? stepsInAir == lateSteps : player.body.left() + 200 * stepSeconds >= 15 * tile;
            pressed = press;
        }
        player.step(1, press, true);
        if (player.body.position.y > 15 * tile) return false;
        if (player.controller.isOnGround() && player.body.left() > (15 + tiles) * tile) return true;
    }
    return false;
}

bool climbsLedge(int tiles) {
    auto map = flat();
    for (int row = 14 - tiles; row < 14; ++row) std::fill(map[row].begin() + 20, map[row].end(), '#');
    Player player(map, 300, 14);
    bool pressed = false;
    for (int i = 0; i < 200; ++i) {
        const bool press = !pressed && player.body.right() == 20 * tile;
        pressed = pressed || press;
        player.step(1, press, true);
        if (player.controller.isOnGround() && player.body.position.y == (14 - tiles) * tile) return true;
    }
    return false;
}

} // namespace

TEST_CASE("Running reaches full speed and stops quickly", "[platformer]") {
    for (const float direction : {1.0f, -1.0f}) {
        Player player(flat(), 900, 14);
        for (int i = 0; i < 7; ++i) player.step(direction);
        REQUIRE(player.body.velocity.x * direction < 200);
        player.step(direction);
        REQUIRE(player.body.velocity.x == direction * 200);
        for (int i = 0; i < 60; ++i) player.step(direction);
        REQUIRE(player.body.velocity.x == direction * 200);
        REQUIRE(player.controller.getFacing() == direction);

        for (int i = 0; i < 6; ++i) player.step();
        REQUIRE(player.body.velocity.x == Approx(0).margin(0.001));
        // The player keeps looking the way they ran.
        REQUIRE(player.controller.getFacing() == direction);
        REQUIRE(player.body.position.y == 14 * tile);
    }
}

TEST_CASE("Holding jump longer jumps higher", "[platformer]") {
    const Jump full = jump(60);
    REQUIRE(full.height == Approx(103.6).margin(0.5));
    REQUIRE(full.steps == 44);
    const Jump tap = jump(1);
    REQUIRE(tap.height == Approx(28.5).margin(0.5));
    REQUIRE(tap.steps == 22);
    const Jump medium = jump(8);
    REQUIRE(medium.height > tap.height + 20);
    REQUIRE(medium.height < full.height - 20);
}

TEST_CASE("Jump reaches the ledges and gaps that levels may ask for", "[platformer]") {
    REQUIRE(climbsLedge(3));
    REQUIRE_FALSE(climbsLedge(4));
    REQUIRE(clearsGap(4));
    REQUIRE(clearsGap(5));
    REQUIRE_FALSE(clearsGap(7));
}

TEST_CASE("Jump works for a few steps after leaving a ledge", "[platformer]") {
    REQUIRE(clearsGap(4, 1));
    REQUIRE(clearsGap(4, 5));
    REQUIRE_FALSE(clearsGap(4, 6));
}

TEST_CASE("Jump pressed shortly before landing happens on landing", "[platformer]") {
    const int air = jump(60).steps;
    for (const int early : {0, 6, 7}) {
        Player player(flat(), 200, 14);
        // The landing is noticed by the step after the one that touches the ground.
        for (int i = 0; i < air; ++i) player.step(0, i == 0 || i == air - early, true);
        REQUIRE(player.controller.isOnGround());
        REQUIRE(player.controller.hasLanded());
        player.step(0, early == 0, true);
        REQUIRE(player.controller.hasJumped() == (early <= 6));
        REQUIRE_FALSE(player.controller.hasLanded());
    }
}

TEST_CASE("One press gives one jump", "[platformer]") {
    Player player(flat(), 200, 14);
    int jumps = 0, landings = 0;
    for (int i = 0; i < 200; ++i) {
        // Held throughout, and pressed again once in the air.
        player.step(0, i == 0 || i == 10, true);
        jumps += player.controller.hasJumped();
        landings += player.controller.hasLanded();
    }
    REQUIRE(jumps == 1);
    REQUIRE(landings == 1);
    REQUIRE(player.controller.isOnGround());

    // The time allowed after a ledge must not turn one jump into two.
    player.step(0, true, true);
    player.step(0, false, true);
    const float speed = player.body.velocity.y;
    player.step(0, true, true);
    REQUIRE_FALSE(player.controller.hasJumped());
    REQUIRE(player.body.velocity.y > speed);
}

TEST_CASE("Down and jump drop through a one-way tile only", "[platformer]") {
    const std::vector<std::string> map{"........", "........", "........", ".====...", ".====...", "........", "########"};
    Player player(map, 80, 3);
    player.step(0, true, true, true);
    REQUIRE_FALSE(player.controller.hasJumped());
    for (int i = 0; i < 30; ++i) player.step(0, false, true, true);
    // The platform directly below still catches the player.
    REQUIRE(player.controller.isOnGround());
    REQUIRE(player.body.position.y == 4 * tile);

    player.step(0, true, true, true);
    for (int i = 0; i < 60; ++i) player.step(0, false, true, true);
    REQUIRE(player.body.position.y == 6 * tile);

    // Solid ground cannot be dropped through, so this is a jump.
    player.step(0, true, true, true);
    REQUIRE(player.controller.hasJumped());

    // One solid tile under either foot is enough to stand on.
    Player edge({"....", "....", ".#=.", "....", "####"}, 64, 2);
    edge.step(0, true, true, true);
    REQUIRE(edge.controller.hasJumped());
}

TEST_CASE("Jump passes up through a one-way tile and lands on it", "[platformer]") {
    Player player({"......", "......", "......", ".====.", "......", "......", "######"}, 80, 6);
    for (int i = 0; i < 60; ++i) player.step(0, i == 0, true);
    REQUIRE(player.controller.isOnGround());
    REQUIRE(player.body.position.y == 3 * tile);
}

TEST_CASE("Falling speed is limited and a ceiling ends a jump", "[platformer]") {
    Player low({"######", "......", "......", "######"}, 80, 3);
    const auto first = low.step(0, true, true);
    REQUIRE_FALSE(first.hitCeiling);
    int steps = 1;
    while (!low.controller.isOnGround() && steps < 100) { low.step(0, false, true); ++steps; }
    REQUIRE(steps < 20);

    std::vector<std::string> shaft(80, "......");
    shaft[2] = "###...";
    Player player(shaft, 40, 2);
    float fastest = 0;
    for (int i = 0; i < 200; ++i) {
        player.step(1);
        fastest = std::max(fastest, player.body.velocity.y);
    }
    REQUIRE(fastest == 600);
}

TEST_CASE("Reset forgets the ground and remembered presses", "[platformer]") {
    Player player(flat(), 200, 14);
    player.step(-1, false, false);
    player.controller.reset();
    player.body.position.y = 5 * tile;
    player.body.velocity = {0, 0};
    REQUIRE(player.controller.getFacing() == 1);
    player.step(0, true, true);
    REQUIRE_FALSE(player.controller.hasJumped());
}

TEST_CASE("The same input always gives the same movement", "[platformer]") {
    const auto play = [] {
        Player player(flat(), 200, 14);
        for (int i = 0; i < 600; ++i) player.step(i % 90 < 60 ? 1.0f : -1.0f, i % 37 == 0, i % 37 < i % 23);
        return player.body.position;
    };
    const auto first = play(), second = play();
    REQUIRE(first.x == second.x);
    REQUIRE(first.y == second.y);
}

#include "test_grid.h"

#include "retronomicon/platformer/collision.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <random>
#include <stdexcept>

using namespace retronomicon::platformer;
using retronomicon::math::Vec2;

namespace {

Body bodyAt(float x, float y, float width = 20, float height = 40) {
    return {{x, y}, {0, 0}, width, height};
}

bool insideSolid(const Body& body, const TileGrid& grid) {
    const float size = static_cast<float>(grid.getTileSize());
    for (int row = 0; row < grid.getRows(); ++row) {
        for (int column = 0; column < grid.getColumns(); ++column) {
            if (grid.at(column, row) != Tile::Solid) continue;
            const float x = std::min(body.right(), (column + 1) * size) - std::max(body.left(), column * size);
            const float y = std::min(body.bottom(), (row + 1) * size) - std::max(body.top(), row * size);
            if (x > 0.02f && y > 0.02f) return true;
        }
    }
    return body.left() < -0.02f || body.right() > grid.getColumns() * size + 0.02f;
}

} // namespace

TEST_CASE("Tile grid treats its sides as walls and its top and bottom as open", "[platformer]") {
    TileGrid grid(3, 2);
    REQUIRE(grid.at(0, 0) == Tile::Empty);
    REQUIRE(grid.at(-1, 0) == Tile::Solid);
    REQUIRE(grid.at(3, 5) == Tile::Solid);
    REQUIRE(grid.at(1, -1) == Tile::Empty);
    REQUIRE(grid.at(1, 2) == Tile::Empty);
    grid.set(2, 1, Tile::Hazard);
    REQUIRE(grid.at(2, 1) == Tile::Hazard);
    REQUIRE_THROWS_AS(grid.set(3, 0, Tile::Solid), std::out_of_range);
    REQUIRE_THROWS_AS(grid.set(0, -1, Tile::Solid), std::out_of_range);
    REQUIRE_THROWS_AS(TileGrid(0, 2), std::invalid_argument);
    REQUIRE_THROWS_AS(TileGrid(2, 2, 0), std::invalid_argument);
}

TEST_CASE("Falling body lands exactly on the floor", "[platformer]") {
    const auto grid = gridFrom({".....", ".....", ".....", "#####"});
    Body body = bodyAt(80, 90);
    body.velocity = {50, 300};

    auto contacts = moveBody(body, grid, {0, 5});
    REQUIRE_FALSE(contacts.onGround);
    REQUIRE(body.position.y == 95);

    contacts = moveBody(body, grid, {0, 5});
    REQUIRE(contacts.onGround);
    REQUIRE(body.position.y == 96);
    REQUIRE(body.velocity.y == 0);
    REQUIRE(body.velocity.x == 50);

    // Gravity keeps reporting the ground, and walking along it is not blocked.
    contacts = moveBody(body, grid, {30, 0.2f});
    REQUIRE(contacts.onGround);
    REQUIRE(contacts.hitWall == 0);
    REQUIRE(body.position.x == 110);
    REQUIRE(body.position.y == 96);
}

TEST_CASE("Walls and level edges stop sideways movement", "[platformer]") {
    const auto grid = gridFrom({"......", "...#..", "...#..", "######"});
    Body body = bodyAt(60, 96);
    body.velocity = {200, 0};
    auto contacts = moveBody(body, grid, {50, 0});
    REQUIRE(contacts.hitWall == 1);
    REQUIRE(body.right() == 96);
    REQUIRE(body.velocity.x == 0);

    // Walking away from the wall is free, and the speed is kept.
    body.velocity = {-200, 0};
    contacts = moveBody(body, grid, {-10, 0});
    REQUIRE(contacts.hitWall == 0);
    REQUIRE(body.position.x == 76);
    REQUIRE(body.velocity.x == -200);

    contacts = moveBody(body, grid, {-500, 0});
    REQUIRE(contacts.hitWall == -1);
    REQUIRE(body.left() == 0);
}

TEST_CASE("Ceilings stop a jump but touching them sideways does not", "[platformer]") {
    const auto grid = gridFrom({"####.", ".....", ".....", "#####"});
    Body body = bodyAt(48, 96);
    body.velocity = {100, -500};
    const auto contacts = moveBody(body, grid, {5, -60});
    REQUIRE(contacts.hitCeiling);
    REQUIRE_FALSE(contacts.onGround);
    REQUIRE(body.top() == 32);
    REQUIRE(body.velocity.y == 0);
    REQUIRE(body.velocity.x == 100);
    REQUIRE(moveBody(body, grid, {20, 0}).hitWall == 0);
}

TEST_CASE("One-way tiles only stop a body that falls onto them", "[platformer]") {
    const auto grid = gridFrom({".....", ".....", ".===.", ".....", "#####"});
    Body body = bodyAt(80, 128);

    // Up through the tile, sideways inside it, and down again without having cleared the top.
    REQUIRE_FALSE(moveBody(body, grid, {0, -50}).hitCeiling);
    REQUIRE(moveBody(body, grid, {10, 0}).hitWall == 0);
    REQUIRE_FALSE(moveBody(body, grid, {0, 10}).onGround);

    moveBody(body, grid, {0, -30});
    REQUIRE(body.bottom() < 64);
    REQUIRE(moveBody(body, grid, {0, 40}).onGround);
    REQUIRE(body.bottom() == 64);

    // Dropping through is a choice, and solid ground ignores it.
    REQUIRE_FALSE(moveBody(body, grid, {0, 1}, true).onGround);
    REQUIRE_FALSE(moveBody(body, grid, {0, 1}).onGround);
    REQUIRE(moveBody(body, grid, {0, 100}, true).onGround);
    REQUIRE(body.bottom() == 128);
}

TEST_CASE("Fast movement cannot skip a thin floor or wall", "[platformer]") {
    const auto grid = gridFrom({"....#...", "....#...", "....#...", "####....", "........", "........"});
    Body body = bodyAt(40, 40);
    REQUIRE(moveBody(body, grid, {5000, 0}).hitWall == 1);
    REQUIRE(body.right() == 128);
    REQUIRE(moveBody(body, grid, {0, 5000}).onGround);
    REQUIRE(body.bottom() == 96);
}

TEST_CASE("Hazards never block and the bottom of the level is open", "[platformer]") {
    const auto grid = gridFrom({"...", ".^.", "..."});
    Body body = bodyAt(48, 32);
    const auto contacts = moveBody(body, grid, {0, 200});
    REQUIRE_FALSE(contacts.onGround);
    REQUIRE(body.position.y == 232);
    // The sides of the level still hold below it.
    REQUIRE(moveBody(body, grid, {500, 0}).hitWall == 1);
}

TEST_CASE("Body falls down a shaft of its own width and past a flush wall", "[platformer]") {
    const auto grid = gridFrom({"#.#", "#.#", "#.#", "###"});
    Body body = bodyAt(48, 40, 32, 40);
    REQUIRE(moveBody(body, grid, {3, 10}).hitWall == 1);
    REQUIRE(body.position.y == 50);
    REQUIRE(moveBody(body, grid, {0, 100}).onGround);
    REQUIRE(body.bottom() == 96);
}

TEST_CASE("Random movement never ends inside a solid tile", "[platformer]") {
    std::mt19937 random(1);
    const auto number = [&](float low, float high) {
        return low + (high - low) * static_cast<float>(random()) / static_cast<float>(std::mt19937::max());
    };
    TileGrid grid(30, 20);
    for (int row = 0; row < 20; ++row) {
        for (int column = 0; column < 30; ++column) {
            if (row == 0 || row == 19 || number(0, 1) < 0.2f) grid.set(column, row, Tile::Solid);
        }
    }
    int overlaps = 0, bodies = 0, stops = 0;
    while (bodies < 200) {
        // Sizes that are not whole numbers bring out rounding errors.
        Body body = bodyAt(number(50, 900), number(80, 600), number(8, 40), number(8, 60));
        if (insideSolid(body, grid)) continue;
        ++bodies;
        for (int i = 0; i < 200; ++i) {
            const auto contacts = moveBody(body, grid, {number(-90, 90), number(-90, 90)});
            stops += contacts.onGround || contacts.hitCeiling || contacts.hitWall != 0;
            overlaps += insideSolid(body, grid);
        }
    }
    REQUIRE(overlaps == 0);
    REQUIRE(stops > 1000);
}

TEST_CASE("Free platforms carry a falling body at any height", "[platformer]") {
    TileGrid grid(10, 10, 32);
    grid.setPlatforms({bodyAt(100, 157.5f, 60, 8)}); // Its top is at 149.5, between two rows.
    Body body = bodyAt(100, 100);
    CHECK(moveBody(body, grid, {0, 80}).onGround);
    CHECK(body.position.y == 149.5f);
    CHECK(moveBody(body, grid, {0, 1}).onGround); // It stays there.
    CHECK(body.position.y == 149.5f);

    CHECK_FALSE(moveBody(body, grid, {0, -30}).hitCeiling); // From below and from the side they are open.
    Body below = bodyAt(100, 200);
    CHECK_FALSE(moveBody(below, grid, {0, -90}).hitCeiling);
    Body through = bodyAt(100, 149.5f);
    CHECK_FALSE(moveBody(through, grid, {0, 20}, true).onGround);
    Body beside = bodyAt(141, 100);
    CHECK_FALSE(moveBody(beside, grid, {0, 80}).onGround);

    grid.set(3, 4, Tile::Solid); // A tile above the platform comes first.
    Body first = bodyAt(100, 100);
    CHECK(moveBody(first, grid, {0, 80}).onGround);
    CHECK(first.position.y == 128);
}

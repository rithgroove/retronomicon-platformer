#include <catch2/catch_test_macros.hpp>

#include "retronomicon/platformer/camera_follow.h"

#include <algorithm>
#include <cmath>

using retronomicon::math::Vec2;
using retronomicon::platformer::CameraFollow;
using retronomicon::platformer::CameraSettings;

namespace {

constexpr float frame = 1 / 60.0f;

CameraSettings small() {
    CameraSettings settings;
    settings.lookAhead = 40;
    settings.verticalFreedom = 28;
    return settings;
}

/// Runs for a while and returns the longest way between two frames.
float run(CameraFollow& camera, const Vec2& target, int frames) {
    float longest = 0;
    for (int i = 0; i < frames; ++i) {
        const auto before = camera.getPosition();
        camera.update(target, 1, frame);
        const auto after = camera.getPosition();
        longest = std::max({longest, std::abs(after.x - before.x), std::abs(after.y - before.y)});
    }
    return longest;
}

} // namespace

TEST_CASE("Camera settings change how far it looks ahead and when it follows upwards", "[platformer][camera]") {
    CameraFollow camera({3200, 960}, {320, 240}, small());
    camera.snap({800, 500}, 1);
    REQUIRE(camera.getPosition().x == 840);
    camera.snap({800, 500}, -1);
    REQUIRE(camera.getPosition().x == 760);
    camera.update({800, 473}, -1, frame);
    REQUIRE(camera.getPosition().y == 500);
    camera.update({800, 460}, -1, frame);
    REQUIRE(camera.getPosition().y == 488);
}

TEST_CASE("Camera moves smoothly into the middle of a room and back", "[platformer][camera]") {
    CameraFollow camera({3200, 960}, {320, 240}, small());
    const Vec2 target(800, 500);
    camera.snap(target, 1);
    REQUIRE_FALSE(camera.isLimited());
    camera.limitTo({800, 400}, {200, 160});
    REQUIRE(camera.isLimited());
    REQUIRE(camera.getPosition().x == 840); // Not at once.
    REQUIRE(run(camera, target, 18) <= 4);
    REQUIRE(camera.getPosition().x == 870); // Half the time is half the way.
    REQUIRE(run(camera, target, 20) <= 4);
    REQUIRE(camera.getPosition().x == 900);
    REQUIRE(camera.getPosition().y == 480);
    // It stays there, wherever the target goes.
    REQUIRE(run(camera, {990, 420}, 10) == 0);

    camera.release();
    REQUIRE_FALSE(camera.isLimited());
    REQUIRE(run(camera, target, 40) <= 4);
    REQUIRE(camera.getPosition().x == 840);
}

TEST_CASE("Camera follows inside an area that is larger than the view", "[platformer][camera]") {
    CameraFollow camera({3200, 960}, {320, 240}, small());
    camera.snap({1000, 500}, 1);
    camera.limitTo({800, 300}, {600, 400});
    run(camera, {1000, 500}, 60);
    REQUIRE(camera.getPosition().x == 1040);
    run(camera, {1390, 690}, 60);
    REQUIRE(camera.getPosition().x == 1240); // 1400 is at its right edge.
    REQUIRE(camera.getPosition().y == 580);
}

TEST_CASE("The same area can be given in every frame", "[platformer][camera]") {
    CameraFollow camera({3200, 960}, {320, 240}, small());
    camera.snap({800, 500}, 1);
    for (int i = 0; i < 40; ++i) {
        camera.limitTo({800, 400}, {200, 160});
        camera.update({800, 500}, 1, frame);
    }
    REQUIRE(camera.getPosition().x == 900);
}

TEST_CASE("Camera does not jump when the area changes on its way", "[platformer][camera]") {
    for (const bool returns : {true, false}) {
        CameraFollow camera({3200, 960}, {320, 240}, small());
        const Vec2 target(800, 500);
        camera.snap(target, 1);
        camera.limitTo({800, 400}, {200, 160});
        run(camera, target, 15);
        const float x = camera.getPosition().x;
        if (returns) camera.release();
        else camera.limitTo({600, 400}, {200, 160});
        REQUIRE(std::abs(camera.getPosition().x - x) <= 1);
        REQUIRE(run(camera, target, 40) <= 10);
        REQUIRE(camera.getPosition().x == (returns ? 840 : 700));
    }
}

TEST_CASE("Snapping ends the move into or out of an area", "[platformer][camera]") {
    CameraFollow camera({3200, 960}, {320, 240}, small());
    camera.snap({800, 500}, 1);
    camera.limitTo({800, 400}, {200, 160});
    camera.snap({800, 500}, 1);
    REQUIRE(camera.getPosition().x == 900);
    camera.release();
    camera.snap({300, 500}, 1);
    REQUIRE(camera.getPosition().x == 340);
}

TEST_CASE("A transition without time happens at once", "[platformer][camera]") {
    auto settings = small();
    settings.transitionSeconds = 0;
    CameraFollow camera({3200, 960}, {320, 240}, settings);
    camera.snap({800, 500}, 1);
    camera.limitTo({800, 400}, {200, 160});
    camera.update({800, 500}, 1, frame);
    REQUIRE(camera.getPosition().x == 900);
}

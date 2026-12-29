#include "retronomicon/platformer/controls.h"
#include "retronomicon/platformer/platformer_scene.h"
#include "test_fakes.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <algorithm>
#include <stdexcept>

using namespace retronomicon::platformer;
using retronomicon::input::InputMap;
using retronomicon::input::Key;
using Keys = std::vector<Key>;

TEST_CASE("Changing a key replaces only those of the same device", "[platformer][controls]") {
    Controls controls;
    REQUIRE(controls.assign(Controls::Dash, Key::PadL1));
    REQUIRE(controls.getKeys(Controls::Dash) == Keys{Key::LeftShift, Key::V, Key::PadL1});
    REQUIRE(controls.assign(Controls::Dash, Key::Q));
    REQUIRE(controls.getKeys(Controls::Dash) == Keys{Key::PadL1, Key::Q});
}

TEST_CASE("A move that loses its only key gets the other one", "[platformer][controls]") {
    Controls controls;
    REQUIRE(controls.assign(Controls::Jump, Key::PadY));
    REQUIRE(controls.getKeys(Controls::Jump) == Keys{Key::Space, Key::Z, Key::PadY});
    REQUIRE(controls.getKeys(Controls::Punch) == Keys{Key::X, Key::PadA});
    // Dash has two buttons and keeps the other one.
    REQUIRE(controls.assign(Controls::Jump, Key::PadB));
    REQUIRE(controls.getKeys(Controls::Dash) == Keys{Key::LeftShift, Key::V, Key::PadR1});
    // The same key again changes nothing.
    const auto before = controls;
    REQUIRE(controls.assign(Controls::Jump, Key::PadB));
    REQUIRE(controls == before);
}

TEST_CASE("Directions and pause cannot be taken", "[platformer][controls]") {
    Controls controls;
    for (const Key key : {Key::Left, Key::D, Key::PadUp, Key::Escape, Key::PadStart, Key::PadMenu, Key::Unknown}) {
        REQUIRE_FALSE(controls.assign(Controls::Jump, key));
    }
    REQUIRE(controls == Controls{});
}

TEST_CASE("Binding again leaves the menu keys alone", "[platformer][controls]") {
    InputMap map;
    bindPlatformerActions(map);
    Controls controls;
    controls.assign(Controls::Jump, Key::PadB);
    controls.bind(map);
    const auto has = [&](Key key, const std::string& action) {
        const auto& actions = map.getActionBindings().at(key);
        return std::count(actions.begin(), actions.end(), action) == 1;
    };
    REQUIRE(has(Key::PadB, "jump"));
    REQUIRE(has(Key::PadB, "cancel"));
    REQUIRE_FALSE(has(Key::PadB, "dash"));
    REQUIRE_FALSE(has(Key::PadA, "jump"));
    REQUIRE(has(Key::PadA, "confirm"));
    REQUIRE(has(Key::PadR1, "dash"));
}

TEST_CASE("Controls can be saved and loaded", "[platformer][controls]") {
    const fakes::Folder folder;
    const auto path = (folder.path / "controls.json").string();
    Controls controls;
    controls.assign(Controls::Rocket, Key::PadR2);
    controls.assign(Controls::Punch, Key::Backslash);
    controls.save(path);
    controls.save(path); // Over the old file
    REQUIRE(Controls::load(path) == controls);
    REQUIRE_FALSE(std::filesystem::exists(path + ".new"));

    using Catch::Matchers::ContainsSubstring;
    const auto refuses = [&](const std::string& text, const std::string& reason) {
        folder.text("controls.json", text);
        REQUIRE_THROWS_WITH(Controls::load(path), ContainsSubstring(reason));
    };
    refuses("{", "not valid JSON");
    refuses("{}", "no keys for jump");
    refuses(R"({"jump": ["Left", "Pad A"]})", "cannot be used");
    refuses(R"({"jump": [7, "Pad A"]})", "cannot be used");
    refuses(R"({"jump": ["Z"]})", "needs a key and a gamepad button");
    refuses(R"({"jump": ["Z", "Pad A"], "dash": ["Z", "Pad B"]})", "used twice");
    REQUIRE_THROWS_AS(Controls::load((folder.path / "missing.json").string()), std::runtime_error);
    REQUIRE_THROWS_AS(controls.save((folder.path / "missing" / "controls.json").string()), std::runtime_error);
}

#include "retronomicon/platformer/level_loader.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <string>

using namespace retronomicon::platformer;
using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::MessageMatches;

namespace {

void requireError(const std::string& json, const std::string& message) {
    INFO(json);
    REQUIRE_THROWS_MATCHES(LevelLoader::loadFromString(json, "test.json"), std::runtime_error,
                           MessageMatches(ContainsSubstring("test.json: ") && ContainsSubstring(message)));
}

std::string withMap(const std::string& map) {
    return R"({"name":"Test","map":)" + map + "}";
}

} // namespace

TEST_CASE("Level loader reads every symbol", "[platformer]") {
    const auto level = LevelLoader::loadFromString(R"({
        "name": "Test", "sprites": "sprites.json", "music": "song.ogg",
        "map": ["......", "PoECX.", "#=^###"]
    })");
    REQUIRE(level.name == "Test");
    REQUIRE(level.sprites == "sprites.json");
    REQUIRE(level.music == "song.ogg");
    REQUIRE(level.grid.getColumns() == 6);
    REQUIRE(level.grid.getRows() == 3);
    REQUIRE(level.grid.at(0, 2) == Tile::Solid);
    REQUIRE(level.grid.at(1, 2) == Tile::OneWay);
    REQUIRE(level.grid.at(2, 2) == Tile::Hazard);
    REQUIRE(level.grid.at(0, 1) == Tile::Empty);
    REQUIRE((level.start.x == 16 && level.start.y == 64));
    REQUIRE((level.exit.x == 144 && level.exit.y == 64));
    REQUIRE(level.coins.size() == 1);
    REQUIRE(level.coins[0].x == 48);
    REQUIRE(level.enemies.size() == 1);
    REQUIRE(level.enemies[0].x == 80);
    REQUIRE(level.checkpoints.size() == 1);
    REQUIRE(level.checkpoints[0].x == 112);
}

TEST_CASE("Level loader explains mistakes", "[platformer]") {
    requireError("{", "parse error");
    requireError("[]", "must be a JSON object");
    requireError(R"({"map":["PX"]})", "\"name\" is missing");
    requireError(R"({"name":3,"map":["PX"]})", "\"name\" must be text");
    requireError(R"({"name":"a","music":[],"map":["PX"]})", "\"music\" must be text");
    requireError(R"({"name":"a"})", "\"map\" must be a list of rows");
    requireError(withMap("[]"), "\"map\" must be a list of rows");
    requireError(withMap(R"(["PX", 5])"), "map row 2 must be text");
    requireError(withMap(R"([""])"), "map row 1 must be text");
    requireError(withMap(R"(["PX", "###"])"), "map row 2 has 3 tiles, but row 1 has 2");
    requireError(withMap(R"(["PX", "#?"])"), "map row 2, column 2: unknown symbol '?'");
    requireError(withMap(R"(["..X"])"), "no start");
    requireError(withMap(R"(["P.."])"), "no exit");
    requireError(withMap(R"(["PXP"])"), "map row 1, column 3: there is already a start");
    requireError(withMap(R"(["PXX"])"), "map row 1, column 3: there is already an exit");
    requireError(withMap(R"(["#.", "PX"])"), "map row 2, column 1: the start needs a free tile above it");
    requireError(withMap(R"(["..#", "PXC"])"), "map row 2, column 3: the checkpoint needs a free tile above it");
    REQUIRE_THROWS_MATCHES(LevelLoader::loadFromFile("/no/such/level.json"), std::runtime_error,
                           MessageMatches(ContainsSubstring("/no/such/level.json: cannot open the level")));
}

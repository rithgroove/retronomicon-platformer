#include "test_fakes.h"
#include "test_grid.h"

#include "retronomicon/platformer/camera_follow.h"
#include "retronomicon/platformer/sprite_catalog.h"
#include "retronomicon/platformer/tilemap_component.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <sstream>

using namespace retronomicon::platformer;
using retronomicon::graphics::renderer::Camera;
using retronomicon::graphics::renderer::RenderingServer;
using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::MessageMatches;

TEST_CASE("Tilemap draws the tiles in view and nothing else", "[platformer][render]") {
    TileGrid grid(100, 50);
    for (int row = 0; row < 50; ++row) {
        for (int column = 0; column < 100; ++column) grid.set(column, row, Tile::Solid);
    }
    TileSheet sheet;
    sheet.solidTop = 0;
    sheet.solid = 1;
    const TilemapComponent tiles(grid, sheet, std::make_shared<fakes::Texture>(128, 32));
    fakes::Renderer renderer;
    RenderingServer server(renderer);
    const auto count = [&](float x, float y) {
        server.beginFrame();
        server.beginView(Camera{{x, y}, 1, {0.5f, 0.5f}});
        tiles.submit(server);
        server.endFrame();
        return renderer.draws.size();
    };
    // 640 x 480 shows 20 x 15 tiles, and one more each way if they are cut off.
    REQUIRE(count(320 + 320, 240 + 320) == 20 * 15);
    REQUIRE(server.statistics().batches == 1);
    REQUIRE(count(320 + 330, 240 + 330) == 21 * 16);
    // Beyond the level there is nothing to draw.
    REQUIRE(count(0, 0) == 10 * 8);
    REQUIRE(count(-2000, 0) == 0);
}

TEST_CASE("Tilemap picks a picture for each kind of tile", "[platformer][render]") {
    TileSheet sheet;
    sheet.solidTop = 0;
    sheet.solid = 1;
    sheet.oneWay = 2;
    sheet.hazard = 3;
    const TilemapComponent tiles(gridFrom({"..=.", "#..^", "#..."}), sheet, std::make_shared<fakes::Texture>(128, 32));
    fakes::Renderer renderer;
    RenderingServer server(renderer);
    server.beginFrame();
    tiles.submit(server);
    server.endFrame();
    REQUIRE(renderer.draws.size() == 4);
    const auto check = [&](int i, float source, float x, float y) {
        REQUIRE(renderer.draws[i].source.getX() == source);
        REQUIRE(renderer.draws[i].destination.getX() == x);
        REQUIRE(renderer.draws[i].destination.getY() == y);
    };
    check(0, 64, 64, 0);
    check(1, 0, 0, 32);
    check(2, 96, 96, 32);
    check(3, 32, 0, 64);
}

TEST_CASE("Background covers the view at every position", "[platformer][render]") {
    fakes::Renderer renderer;
    RenderingServer server(renderer);
    const BackgroundComponent background(std::make_shared<fakes::Texture>(320, 240), 0.5f);
    float previous = 0;
    for (float x : {320.0f, 330.0f, 1000.0f, 1601.0f, 5000.0f, -700.0f}) {
        server.beginFrame();
        server.beginView(Camera{{x, 240}, 1, {0.5f, 0.5f}});
        background.submit(server);
        server.endFrame();
        // The picture is scaled to the height of the view, so it is 640 wide.
        float reached = 0;
        for (const auto& draw : renderer.draws) {
            REQUIRE(draw.destination.getX() <= reached);
            reached = draw.destination.getX() + 640;
            REQUIRE(draw.destination.getHeight() == 480);
        }
        REQUIRE(reached >= 640);
        // Ten pixels of the level move it by five.
        if (x == 320) previous = renderer.draws[0].destination.getX();
        if (x == 330) REQUIRE(renderer.draws[0].destination.getX() == previous - 5);
    }
}

TEST_CASE("Camera stays inside the level and ignores small hops", "[platformer]") {
    CameraFollow camera({3200, 960}, {640, 480});
    camera.snap({10, 900}, 1);
    REQUIRE(camera.getPosition().x == 320);
    REQUIRE(camera.getPosition().y == 720);
    camera.snap({3190, 10}, 1);
    REQUIRE(camera.getPosition().x == 3200 - 320);
    REQUIRE(camera.getPosition().y == 240);

    camera.snap({1000, 500}, 1);
    REQUIRE(camera.getPosition().x == 1080);
    camera.update({1000, 460}, 1, 0.016f);
    REQUIRE(camera.getPosition().y == 500);
    camera.update({1000, 400}, 1, 0.016f);
    REQUIRE(camera.getPosition().y == 456);

    // Turning around moves the view gradually to the other side.
    camera.update({1000, 400}, -1, 0.016f);
    REQUIRE(camera.getPosition().x > 1070);
    for (int i = 0; i < 300; ++i) camera.update({1000, 400}, -1, 0.016f);
    REQUIRE(camera.getPosition().x == 920);

    CameraFollow small({320, 200}, {640, 480});
    small.snap({10, 10}, -1);
    REQUIRE(small.getPosition().x == 160);
    REQUIRE(small.getPosition().y == 100);
}

TEST_CASE("Sprite catalog reads frames and explains mistakes", "[platformer]") {
    const fakes::Folder folder;
    fakes::writeSprites(folder);
    const auto path = (folder.path / "sprites.json").string();
    const auto catalog = SpriteCatalog::loadFromFile(path);
    REQUIRE(catalog.hero.frameWidth == 64);
    REQUIRE(catalog.hero.foot.x == 30);
    REQUIRE(catalog.hero.clips.at("run").row == 1);
    REQUIRE(catalog.hero.clips.at("run").frames == 4);
    REQUIRE(catalog.tiles.hazard == 3);
    REQUIRE(catalog.backgrounds.size() == 1);
    REQUIRE(catalog.backgrounds[0].scroll == 0.5f);
    REQUIRE(catalog.panelBorder == 16);

    std::ostringstream original;
    original << std::ifstream(path).rdbuf();
    const auto requireError = [&](const std::string& from, const std::string& to, const std::string& message) {
        auto text = original.str();
        REQUIRE(text.find(from) != std::string::npos);
        folder.text("sprites.json", text.replace(text.find(from), from.size(), to));
        INFO(message);
        REQUIRE_THROWS_MATCHES(SpriteCatalog::loadFromFile(path), std::runtime_error,
                               MessageMatches(ContainsSubstring("sprites.json: ") && ContainsSubstring(message)));
    };
    requireError("\"coin\"", "\"money\"", "\"coin\" is missing");
    requireError("\"run\"", "\"walk\"", "hero: the clip \"run\" is missing");
    requireError("\"frames\": 4", "\"frames\": 5",
                 "hero run: the image is 256 x 256, but its frames need 320 x 128");
    requireError("\"frames\": 4", "\"frames\": 0", "hero run: \"frames\" must be positive");
    requireError("\"footX\": 30", "\"footX\": \"left\"", "hero: \"footX\" is missing or has the wrong type");
    requireError("hero.ppm", "nobody.ppm", "hero: cannot load nobody.ppm");
    requireError("\"hazard\": 3", "\"hazard\": 4", "tiles: the image is 128 x 32, but its frames need 160 x 32");
    requireError("{", "", "parse error");
    REQUIRE_THROWS_MATCHES(SpriteCatalog::loadFromFile("/no/sprites.json"), std::runtime_error,
                           MessageMatches(ContainsSubstring("cannot open the sprite catalog")));
}

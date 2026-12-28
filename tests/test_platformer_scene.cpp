#include "test_fakes.h"

#include "retronomicon/platformer/level_loader.h"
#include "retronomicon/platformer/platformer_scene.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <set>

using namespace retronomicon;
using namespace retronomicon::platformer;
using input::Key;

namespace {

constexpr float frame = stepSeconds;

struct Game {
    fakes::Folder folder;
    std::shared_ptr<fakes::Renderer> renderer = std::make_shared<fakes::Renderer>();
    std::shared_ptr<fakes::Input> keys = std::make_shared<fakes::Input>();
    std::shared_ptr<fakes::Audio> audio = std::make_shared<fakes::Audio>();
    fakes::Factory factory;
    std::shared_ptr<engine::GameEngine> engine = std::make_shared<engine::GameEngine>(
        std::make_shared<manager::RenderManager>(renderer), std::make_shared<scene::SceneManager>());
    std::shared_ptr<PlatformerScene> scene;
    int closed = 0;

    explicit Game(const std::string& map, bool withAudio = true) {
        fakes::writeSprites(folder);
        engine->setInputModule(std::make_shared<input::InputMap>(), keys);
        bindPlatformerActions(*engine->getInputMap());
        if (withAudio) engine->setAudioPlayer(audio);
        PlatformerStyle style;
        style.font = std::make_shared<fakes::Font>();
        style.sounds = {{EventType::Jumped, "jump.ogg"}, {EventType::CoinCollected, "coin.ogg"},
                        {EventType::Died, "died.ogg"}, {EventType::LevelCompleted, "done.ogg"}};
        scene = std::make_shared<PlatformerScene>(
            engine, std::make_shared<graphics::TextureManager>(factory),
            LevelLoader::loadFromString(R"({"name":"Test","sprites":"sprites.json","music":"song.ogg","map":)" + map + "}"),
            style, folder.path.string());
        scene->setOnClosed([this] { ++closed; });
        engine->registerScene("level", scene);
        engine->changeScene("level");
    }

    const PlatformerWorld& world() const {
        REQUIRE(scene->getWorld());
        return *scene->getWorld();
    }

    void run(int frames, std::unordered_set<Key> held = {}, float dt = frame) {
        keys->pressed = std::move(held);
        for (int i = 0; i < frames; ++i) engine->tick(dt);
    }

    void press(Key key) {
        run(1, {key});
        run(1);
    }

    int sounds(const std::string& name) const {
        return static_cast<int>(std::count(audio->log.begin(), audio->log.end(), name));
    }

    /// The first draw that uses an image of this size.
    const graphics::renderer::DrawCommand* drawn(int width, int height) const {
        for (const auto& draw : renderer->draws) {
            if (draw.texture->getWidth() == width && draw.texture->getHeight() == height) return &draw;
        }
        return nullptr;
    }
    const graphics::renderer::DrawCommand& hero() const {
        const auto* draw = drawn(256, 256);
        REQUIRE(draw);
        return *draw;
    }
    int letters() const {
        return static_cast<int>(std::count_if(renderer->draws.begin(), renderer->draws.end(), [](const auto& draw) {
            return static_cast<const fakes::Texture&>(*draw.texture).name == "font";
        }));
    }
};

const std::string plain = R"(["....................", "....................", "....................",
    "....................", "P..o..............X.", "####################"])";
const std::string danger = R"(["..........", "P.C..^..EX", "##########"])";

} // namespace

TEST_CASE("Keyboard and gamepad move, jump and make sounds", "[platformer][scene]") {
    for (const auto& [right, left, jump] : {std::tuple(Key::Right, Key::Left, Key::Space),
                                             std::tuple(Key::PadRight, Key::PadLeft, Key::PadA)}) {
        Game game(plain);
        game.run(20, {right});
        const float x = game.world().getPlayer().position.x;
        REQUIRE(x > 40);
        REQUIRE_FALSE(game.hero().flipX);
        REQUIRE(game.hero().source.getY() == 64); // run
        game.run(2);
        game.run(1, {jump});
        REQUIRE(game.sounds("jump.ogg") == 1);
        REQUIRE(game.hero().source.getY() == 128); // jump
        game.run(60, {jump});
        REQUIRE(game.sounds("jump.ogg") == 1);
        game.run(20, {left});
        REQUIRE(game.world().getPlayer().position.x < x);
        REQUIRE(game.hero().flipX);
        // A mirrored picture mirrors its foot too: pixel 30 of 64 becomes 34.
        REQUIRE(game.hero().destination.getAnchor().getX() == 34.0f / 64);
        game.run(60);
        REQUIRE(game.hero().source.getY() == 0); // idle
    }
}

TEST_CASE("Frame rate does not change the game", "[platformer][scene]") {
    const auto play = [](float rate) {
        Game game(plain);
        game.keys->pressed = {Key::Right};
        while (game.world().getTime() < 0.5f) game.engine->tick(1 / rate);
        // Compare at the same step, because slow frames run two at a time.
        while (game.world().getTime() < 1.0f) game.engine->tick(1 / rate);
        REQUIRE(game.world().getTime() < 1.02f);
        return game.world().getPlayer().position.x;
    };
    const float x = play(60);
    REQUIRE(play(30) == x);
    REQUIRE(play(144) == x);
    REQUIRE(play(240) == x);
}

TEST_CASE("Jump pressed in a frame without a step is not lost", "[platformer][scene]") {
    Game game(plain);
    game.run(10);
    // Four frames share one step, and the key is down in only one of them.
    int jumps = 0;
    for (int offset = 0; offset < 4; ++offset) {
        game.run(1, {Key::Space}, frame / 4);
        game.run(4, {}, frame / 4);
        jumps += game.sounds("jump.ogg");
        game.audio->log.clear();
        game.run(60);
        game.run(offset, {}, frame / 4);
    }
    REQUIRE(jumps == 4);
}

TEST_CASE("Stall slows the game down instead of skipping ahead", "[platformer][scene]") {
    Game game(plain);
    game.run(1, {}, 10.0f);
    REQUIRE(game.world().getTime() <= 6 * stepSeconds);
}

TEST_CASE("Movement is smooth between steps", "[platformer][scene]") {
    Game game(plain);
    game.run(20, {Key::Right});
    std::set<float> places;
    for (int i = 0; i < 8; ++i) {
        game.run(1, {Key::Right}, frame / 4);
        places.insert(game.hero().destination.getX());
    }
    // Two steps, but the picture moves more often than twice.
    REQUIRE(places.size() > 4);
}

TEST_CASE("Collected coins disappear and are counted", "[platformer][scene]") {
    Game game(plain);
    game.run(1);
    REQUIRE(game.drawn(96, 32));
    game.run(50, {Key::Right});
    REQUIRE(game.world().getCollectedCoins() == 1);
    REQUIRE_FALSE(game.drawn(96, 32));
    REQUIRE(game.sounds("coin.ogg") == 1);
}

TEST_CASE("Checkpoint lights up and a death returns there", "[platformer][scene]") {
    Game game(danger);
    game.run(1);
    REQUIRE(game.drawn(32, 128)->source.getY() == 0);
    while (game.world().getDeaths() == 0) game.run(1, {Key::Right});
    REQUIRE(game.sounds("died.ogg") == 1);
    REQUIRE(game.drawn(32, 128)->source.getY() == 64);
    REQUIRE(game.world().getPlayer().position.x == 80);
    // The enemy faces left at first.
    REQUIRE(game.drawn(64, 32)->flipX);
}

TEST_CASE("Pause stops the game and offers a way back or out", "[platformer][scene]") {
    Game game(plain);
    game.run(20, {Key::Right});
    const int letters = game.letters();
    game.press(Key::PadStart);
    REQUIRE(game.scene->isPaused());
    REQUIRE(game.letters() > letters);
    REQUIRE(game.drawn(48, 48));
    const float time = game.world().getTime();
    game.run(30, {Key::Right});
    REQUIRE(game.world().getTime() == time);

    // The same key continues, and choosing "Continue" with A must not make her jump.
    game.press(Key::PadStart);
    REQUIRE_FALSE(game.scene->isPaused());
    REQUIRE_FALSE(game.drawn(48, 48));
    game.press(Key::Escape);
    game.run(20, {Key::PadA});
    REQUIRE_FALSE(game.scene->isPaused());
    REQUIRE(game.sounds("jump.ogg") == 0);

    // Start again
    game.run(1);
    game.press(Key::Escape);
    game.press(Key::Down);
    game.press(Key::Enter);
    REQUIRE_FALSE(game.scene->isPaused());
    REQUIRE(game.world().getTime() < 0.1f);
    REQUIRE(game.world().getPlayer().position.x == 16);

    // Leave
    game.press(Key::Escape);
    game.press(Key::Up);
    game.press(Key::Enter);
    REQUIRE(game.closed == 1);
    REQUIRE(game.scene->getWorld() == nullptr);
    REQUIRE(game.audio->log.back() == "stop");
    game.run(3);
}

TEST_CASE("End of the level shows the result and then closes once", "[platformer][scene]") {
    for (const bool withAudio : {true, false}) {
        Game game(plain, withAudio);
        while (!game.world().isCompleted()) game.run(1, {Key::Right});
        REQUIRE(game.drawn(48, 48));
        // A jump at the very end must not skip the result.
        game.press(Key::Space);
        REQUIRE(game.closed == 0);
        game.run(40);
        game.press(Key::PadA);
        REQUIRE(game.closed == 1);
        game.press(Key::PadA);
        REQUIRE(game.closed == 1);
        // The level can be played again.
        game.engine->changeScene("level");
        game.run(1);
        REQUIRE_FALSE(game.world().isCompleted());
        REQUIRE(game.world().getCollectedCoins() == 0);
        if (withAudio) REQUIRE(game.sounds("done.ogg") == 1);
    }
}

TEST_CASE("Defeated enemy disappears", "[platformer][scene]") {
    Game game(R"([".......", "P.....X", "##E.###", "#######"])");
    game.run(1);
    REQUIRE(game.drawn(64, 32));
    for (int i = 0; i < 200 && game.world().getEnemies()[0].alive; ++i) game.run(1, {Key::Right});
    REQUIRE_FALSE(game.world().getEnemies()[0].alive);
    REQUIRE(game.world().getDeaths() == 0);
    REQUIRE_FALSE(game.drawn(64, 32));
}

TEST_CASE("Camera returns with the player after a fall", "[platformer][scene]") {
    std::string map = "[";
    for (int row = 0; row < 40; ++row) {
        map += row ? "," : "";
        map += row == 14 ? "\"P.....X\"" : row == 15 ? "\"##...##\"" : "\".......\"";
    }
    Game game(map + "]");
    game.run(1);
    const float height = game.hero().destination.getY();
    while (game.world().getDeaths() == 0) game.run(1, {Key::Right});
    REQUIRE(game.hero().destination.getY() == height);
}

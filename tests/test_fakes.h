#pragma once

#include "retronomicon/asset/font_asset.h"
#include "retronomicon/asset/image_asset.h"
#include "retronomicon/engine/game_engine.h"
#include "retronomicon/graphics/texture/i_texture_factory.h"
#include "retronomicon/graphics/texture/texture_manager.h"

#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <string>
#include <unordered_set>
#include <vector>

// Stand-ins for a window, images, keys and sound.
namespace fakes {
using namespace retronomicon;

class Texture : public graphics::Texture {
public:
    Texture(int width, int height, std::string name = "") : name(std::move(name)), m_width(width), m_height(height) {}
    int getWidth() const override { return m_width; }
    int getHeight() const override { return m_height; }
    void bind() const override {}
    void unbind() const override {}
    std::string name;

private:
    int m_width, m_height;
};

class Renderer : public graphics::renderer::IRenderer {
public:
    std::vector<graphics::renderer::DrawCommand> draws;
    int width = 640, height = 480;
    void init() override {}
    void clear() override { draws.clear(); }
    void show() override {}
    void shutdown() override {}
    int getWidth() const override { return width; }
    int getHeight() const override { return height; }
    void render(graphics::TexturePtr, const math::Vec2&, const math::Vec2&, float, float) override {}
    void renderQuad(graphics::TexturePtr, const math::Rect&, const math::Rect&, float, float,
                    const graphics::Color&) override {}
    void renderBatch(const graphics::renderer::DrawCommand* commands, std::size_t count) override {
        draws.insert(draws.end(), commands, commands + count);
    }
};

/// A folder that is removed again, with images in a format that needs no encoder.
class Folder {
public:
    Folder() : path(std::filesystem::temp_directory_path() /
                    ("retronomicon-platformer-" + std::to_string(std::random_device{}()))) {
        std::filesystem::create_directories(path);
    }
    ~Folder() { std::filesystem::remove_all(path); }
    void image(const std::string& name, int width, int height) const {
        std::ofstream file(path / name, std::ios::binary);
        file << "P6\n" << width << ' ' << height << "\n255\n" << std::string(width * height * 3, 'x');
    }
    void text(const std::string& name, const std::string& content) const { std::ofstream(path / name) << content; }
    const std::filesystem::path path;
};

class Factory : public graphics::ITextureFactory {
public:
    graphics::TexturePtr createTexture(std::shared_ptr<asset::ImageAsset> image) override {
        return std::make_shared<Texture>(image->getWidth(), image->getHeight(), image->getName());
    }
    graphics::TexturePtr createTexture(std::shared_ptr<asset::FontAsset>) override {
        return std::make_shared<Texture>(64, 64, "font");
    }
};

class Font : public asset::FontAsset {
public:
    Font() : FontAsset("test", 20) {
        for (char c = 32; c < 127; ++c) {
            auto& glyph = glyphTable()[c];
            glyph.width = 10;
            glyph.height = 14;
            glyph.bearingY = 11;
            glyph.advanceX = 12;
        }
    }
    bool load() override { return true; }
    void unload() override {}
    bool isLoaded() const noexcept override { return true; }
};

class Input : public input::RawInput {
public:
    std::unordered_set<input::Key> pressed;
    void poll() override {}
    void clear() override {}
    const std::vector<std::string>& getEvents() const override { return m_events; }
    bool isKeyPressed(input::Key key) const override { return pressed.count(key) > 0; }
    int getMouseX() const override { return 0; }
    int getMouseY() const override { return 0; }
    unsigned int getMouseButtons() const override { return 0; }

private:
    std::vector<std::string> m_events;
};

class Audio : public audio::IAudioPlayer {
public:
    std::vector<std::string> log;
    bool init() override { return true; }
    void shutdown() override {}
    void setMasterVolume(float) override {}
    float getMasterVolume() const override { return 1; }
    void update() override {}
    void playMusic(const std::string& path, bool, int) override { log.push_back("music " + path); }
    void stopMusic(int) override { log.push_back("stop"); }
    void setMusicPaused(bool) override {}
    bool isMusicPlaying() const override { return false; }
    void setMusicVolume(float) override {}
    float getMusicVolume() const override { return 1; }
    bool loadSoundEffect(const std::string&, const std::string&) override { return true; }
    void playSoundEffect(const std::string& name, float, bool) override { log.push_back(name); }
    void stopSoundEffect(const std::string&) override {}
    void setSfxVolume(float) override {}
    float getSfxVolume() const override { return 1; }
    void unloadSoundEffect(const std::string&) override {}
    void clearSoundCache() override {}
};

/// Writes a catalog in which every image has its own size, so that draws can be told apart.
inline void writeSprites(const Folder& folder) {
    folder.image("hero.ppm", 256, 256);
    folder.image("enemy.ppm", 64, 32);
    folder.image("coin.ppm", 96, 32);
    folder.image("checkpoint.ppm", 32, 128);
    folder.image("exit.ppm", 65, 64);
    folder.image("tiles.ppm", 128, 32);
    folder.image("sky.ppm", 640, 480);
    folder.image("panel.ppm", 48, 48);
    folder.text("sprites.json", R"({
        "hero": {"image": "hero.ppm", "frameWidth": 64, "frameHeight": 64, "footX": 30, "footY": 60, "clips": {
            "idle": {"row": 0, "frames": 2, "frameSeconds": 0.2}, "run": {"row": 1, "frames": 4, "frameSeconds": 0.1},
            "jump": {"row": 2, "frames": 1, "frameSeconds": 1}, "fall": {"row": 3, "frames": 1, "frameSeconds": 1}}},
        "enemy": {"image": "enemy.ppm", "frameWidth": 32, "frameHeight": 32, "footX": 16, "footY": 32,
                  "clips": {"walk": {"row": 0, "frames": 2, "frameSeconds": 0.2}}},
        "coin": {"image": "coin.ppm", "frameWidth": 32, "frameHeight": 32, "footX": 16, "footY": 16,
                 "clips": {"spin": {"row": 0, "frames": 3, "frameSeconds": 0.1}}},
        "checkpoint": {"image": "checkpoint.ppm", "frameWidth": 32, "frameHeight": 64, "footX": 16, "footY": 64,
                       "clips": {"idle": {"row": 0, "frames": 1, "frameSeconds": 1},
                                 "active": {"row": 1, "frames": 1, "frameSeconds": 1}}},
        "exit": {"image": "exit.ppm", "frameWidth": 64, "frameHeight": 64, "footX": 32, "footY": 64,
                 "clips": {"idle": {"row": 0, "frames": 1, "frameSeconds": 1}}},
        "tiles": {"image": "tiles.ppm", "solidTop": 0, "solid": 1, "oneWay": 2, "hazard": 3},
        "backgrounds": [{"image": "sky.ppm", "scroll": 0.5}],
        "panel": {"image": "panel.ppm", "border": 16}
    })");
}

} // namespace fakes

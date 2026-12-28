#include "retronomicon/platformer/sprite_catalog.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <stdexcept>

namespace retronomicon::platformer {
namespace {

using Json = nlohmann::json;

class Reader {
public:
    explicit Reader(const std::string& path) : m_path(path), m_folder(std::filesystem::path(path).parent_path()) {
        std::ifstream file(path);
        if (!file) fail("cannot open the sprite catalog");
        try {
            m_data = Json::parse(file);
        } catch (const Json::exception& error) {
            fail(error.what());
        }
        if (!m_data.is_object()) fail("a sprite catalog must be a JSON object");
    }

    [[noreturn]] void fail(const std::string& message) const { throw std::runtime_error(m_path + ": " + message); }

    const Json& entry(const char* name) const {
        const auto found = m_data.find(name);
        if (found == m_data.end()) fail(std::string("\"") + name + "\" is missing");
        return *found;
    }

    template <typename T>
    T value(const Json& data, const char* key, const std::string& where) const {
        try {
            return data.at(key).get<T>();
        } catch (const Json::exception&) {
            fail(where + ": \"" + key + "\" is missing or has the wrong type");
        }
    }

    int positive(const Json& data, const char* key, const std::string& where) const {
        const int number = value<int>(data, key, where);
        if (number <= 0) fail(where + ": \"" + key + "\" must be positive");
        return number;
    }

    std::shared_ptr<asset::ImageAsset> image(const Json& data, const std::string& where) const {
        const auto name = value<std::string>(data, "image", where);
        try {
            return std::make_shared<asset::ImageAsset>((m_folder / name).string());
        } catch (const std::exception& error) {
            fail(where + ": cannot load " + name + ": " + error.what());
        }
    }

    void requireSize(const asset::ImageAsset& image, int width, int height, const std::string& where) const {
        if (image.getWidth() >= width && image.getHeight() >= height) return;
        fail(where + ": the image is " + std::to_string(image.getWidth()) + " x " + std::to_string(image.getHeight()) +
             ", but its frames need " + std::to_string(width) + " x " + std::to_string(height));
    }

    SpriteSheet sheet(const char* name, std::initializer_list<const char*> clips) const {
        const Json& data = entry(name);
        SpriteSheet sheet;
        sheet.image = image(data, name);
        sheet.frameWidth = positive(data, "frameWidth", name);
        sheet.frameHeight = positive(data, "frameHeight", name);
        sheet.foot = {value<float>(data, "footX", name), value<float>(data, "footY", name)};
        const auto& all = value<Json>(data, "clips", name);
        for (const char* clipName : clips) {
            const std::string where = std::string(name) + " " + clipName;
            const auto found = all.find(clipName);
            if (found == all.end()) fail(std::string(name) + ": the clip \"" + clipName + "\" is missing");
            SpriteClip clip;
            clip.row = value<int>(*found, "row", where);
            clip.frames = positive(*found, "frames", where);
            clip.frameSeconds = value<float>(*found, "frameSeconds", where);
            if (clip.row < 0 || !(clip.frameSeconds > 0)) fail(where + ": the row or time is not valid");
            requireSize(*sheet.image, clip.frames * sheet.frameWidth, (clip.row + 1) * sheet.frameHeight, where);
            sheet.clips[clipName] = clip;
        }
        return sheet;
    }

private:
    std::string m_path;
    std::filesystem::path m_folder;
    Json m_data;
};

} // namespace

SpriteCatalog SpriteCatalog::loadFromFile(const std::string& path, int tileSize) {
    const Reader reader(path);
    SpriteCatalog catalog;
    catalog.hero = reader.sheet("hero", {"idle", "run", "jump", "fall"});
    catalog.enemy = reader.sheet("enemy", {"walk"});
    catalog.coin = reader.sheet("coin", {"spin"});
    catalog.checkpoint = reader.sheet("checkpoint", {"idle", "active"});
    catalog.exit = reader.sheet("exit", {"idle"});

    const Json& tiles = reader.entry("tiles");
    catalog.tiles.image = reader.image(tiles, "tiles");
    int last = 0;
    const auto tile = [&](const char* key) {
        const int index = reader.value<int>(tiles, key, "tiles");
        if (index < 0) reader.fail(std::string("tiles: \"") + key + "\" must not be negative");
        last = std::max(last, index);
        return index;
    };
    catalog.tiles.solidTop = tile("solidTop");
    catalog.tiles.solid = tile("solid");
    catalog.tiles.oneWay = tile("oneWay");
    catalog.tiles.hazard = tile("hazard");
    reader.requireSize(*catalog.tiles.image, (last + 1) * tileSize, tileSize, "tiles");

    for (const auto& data : reader.entry("backgrounds")) {
        catalog.backgrounds.push_back(
            {reader.image(data, "backgrounds"), reader.value<float>(data, "scroll", "backgrounds")});
    }
    const Json& panel = reader.entry("panel");
    catalog.panel = reader.image(panel, "panel");
    catalog.panelBorder = reader.positive(panel, "border", "panel");
    reader.requireSize(*catalog.panel, 2 * catalog.panelBorder + 1, 2 * catalog.panelBorder + 1, "panel");
    return catalog;
}

} // namespace retronomicon::platformer

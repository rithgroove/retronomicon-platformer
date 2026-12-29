#include "retronomicon/platformer/sprite_catalog.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <stdexcept>
#include <tuple>
#include <utility>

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

    std::string path(const std::string& name) const { return (m_folder / name).string(); }
    const Json& data() const { return m_data; }

    math::Vec2 point(const Json& data, const char* key, const std::string& where) const {
        const auto numbers = value<std::vector<float>>(data, key, where);
        if (numbers.size() != 2) fail(where + ": \"" + key + "\" needs two numbers");
        return {numbers[0], numbers[1]};
    }

    /// Adds frames that follow the steps of the rules as clips of one frame.
    std::vector<int> addFrames(SpriteSheet& sheet, const Json& data, int firstRow, const std::string& prefix,
                               const std::string& where) const {
        const auto ticks = value<std::vector<int>>(data, "ticks", where);
        const int frames = positive(data, "frames", where);
        const int columns = data.contains("columns") ? positive(data, "columns", where) : frames;
        if (int(ticks.size()) != frames) fail(where + ": \"ticks\" needs one number for each frame");
        for (int i = 0; i < frames; ++i) {
            if (ticks[i] <= 0) fail(where + ": \"ticks\" must be positive");
            const int row = firstRow + i / columns, column = i % columns;
            requireSize(*sheet.image, (column + 1) * sheet.frameWidth, (row + 1) * sheet.frameHeight, where);
            sheet.clips[prefix + std::to_string(i)] = {row, 1, 1.0f, column};
        }
        return ticks;
    }

private:
    std::string m_path;
    std::filesystem::path m_folder;
    Json m_data;
};

ActionSprites loadActions(const std::string& path) {
    const Reader reader(path);
    const Json& hero = reader.entry("hero");
    const auto newSheet = [&](const char* name) {
        SpriteSheet sheet;
        sheet.image = reader.image(reader.value<Json>(hero, name, "hero"), name);
        sheet.frameWidth = reader.positive(hero, "frameWidth", "hero");
        sheet.frameHeight = reader.positive(hero, "frameHeight", "hero");
        sheet.foot = {reader.value<float>(hero, "footX", "hero"), reader.value<float>(hero, "footY", "hero")};
        return sheet;
    };
    const auto action = [&](const char* name) {
        ActionSheet result;
        result.sheet = newSheet(name);
        const Json& data = hero[name];
        const int row = data.contains("row") ? reader.value<int>(data, "row", name) : 0;
        result.ticks = reader.addFrames(result.sheet, data, row, "", name);
        return result;
    };
    // A number that names a frame of the action.
    const auto frame = [&](const ActionSheet& sheet, const char* name, const char* key) {
        const int index = reader.value<int>(hero[name], key, name);
        if (index < 0 || index >= int(sheet.ticks.size())) reader.fail(std::string(name) + ": \"" + key + "\" is not a frame");
        return index;
    };
    const auto range = [&](const ActionSheet& sheet, const char* name, const char* key) {
        const auto frames = reader.value<std::vector<int>>(hero[name], key, name);
        if (frames.empty() || frames.front() < 0 || frames.back() < frames.front() ||
            frames.back() >= int(sheet.ticks.size())) {
            reader.fail(std::string(name) + ": \"" + key + "\" is not a row of frames");
        }
        return std::pair(frames.front(), frames.back());
    };

    ActionSprites actions;
    const auto sustained = [&](const char* name, const char* releaseKey) {
        SustainedSheet result;
        static_cast<ActionSheet&>(result) = action(name);
        reader.addFrames(result.sheet, hero[name], reader.value<int>(hero[name], "gloveAwayRow", name), "away", name);
        std::tie(result.sustainFrom, result.sustainTo) = range(result, name, "sustainFrames");
        result.release = frame(result, name, releaseKey);
        return result;
    };
    actions.dash = sustained("dash", "brakeFrame");
    actions.airDash = sustained("airDash", "releaseFrame");
    actions.wallSlide = sustained("wallSlide", "releaseFrame");
    if (hero["wallSlide"].contains("facesAway")) {
        actions.wallFacesAway = reader.value<bool>(hero["wallSlide"], "facesAway", "wallSlide");
    }
    actions.wallOffset = reader.value<float>(hero["wallSlide"], "wallOffsetX", "wallSlide");
    actions.doubleJump = action("doubleJump");
    actions.punch = action("punch");
    std::tie(actions.punchContactFrom, actions.punchContactTo) = range(actions.punch, "punch", "contactFrames");
    actions.rocketPunch = action("rocketPunch");
    if (hero.contains("wallRocketPunch")) {
        actions.wallRocketPunch = newSheet("wallRocketPunch");
        reader.addFrames(*actions.wallRocketPunch, hero["rocketPunch"], actions.rocketPunch.sheet.clips.at("0").row,
                         "", "wallRocketPunch");
    }
    actions.rocketLaunch = frame(actions.rocketPunch, "rocketPunch", "launchFrame");
    actions.rocketWait = range(actions.rocketPunch, "rocketPunch", "waitingFrames").first;
    actions.rocketCatchReady = frame(actions.rocketPunch, "rocketPunch", "catchReadyFrame");
    actions.rocketAttached = frame(actions.rocketPunch, "rocketPunch", "attachedFrame");
    actions.launchOffset = reader.point(hero["rocketPunch"], "launchOffset", "rocketPunch");
    actions.catchOffset = reader.point(hero["rocketPunch"], "catchOffset", "rocketPunch");

    actions.gloveAway = newSheet("gloveAway");
    const auto clips = reader.value<Json>(hero["gloveAway"], "clips", "gloveAway");
    for (const char* name : {"idle", "run", "jump", "fall"}) {
        const std::string where = std::string("gloveAway ") + name;
        const auto data = reader.value<Json>(clips, name, "gloveAway");
        SpriteClip clip{reader.value<int>(data, "row", where), reader.positive(data, "frames", where),
                        reader.value<float>(data, "frameSeconds", where)};
        reader.requireSize(*actions.gloveAway.image, clip.frames * actions.gloveAway.frameWidth,
                           (clip.row + 1) * actions.gloveAway.frameHeight, where);
        actions.gloveAway.clips[name] = clip;
    }
    const auto away = reader.value<Json>(clips, "doubleJump", "gloveAway");
    const auto awayTicks = reader.addFrames(actions.gloveAway, away, reader.value<int>(away, "row", "gloveAway doubleJump"),
                                            "", "gloveAway doubleJump");
    if (awayTicks != actions.doubleJump.ticks) reader.fail("doubleJump and gloveAway doubleJump need the same ticks");

    const Json& fist = reader.entry("projectile");
    actions.fist.image = reader.image(fist, "projectile");
    actions.fist.frameWidth = reader.positive(fist, "frameWidth", "projectile");
    actions.fist.frameHeight = reader.positive(fist, "frameHeight", "projectile");
    actions.fist.foot = {reader.value<float>(fist, "pivotX", "projectile"), reader.value<float>(fist, "pivotY", "projectile")};
    const auto fistClips = reader.value<Json>(fist, "clips", "projectile");
    for (const char* name : {"outbound", "brake", "return"}) {
        const std::string where = std::string("projectile ") + name;
        const auto data = reader.value<Json>(fistClips, name, "projectile");
        SpriteClip clip{reader.value<int>(data, "row", where), reader.positive(data, "frames", where),
                        reader.positive(data, "ticksPerFrame", where) / 60.0f};
        reader.requireSize(*actions.fist.image, clip.frames * actions.fist.frameWidth,
                           (clip.row + 1) * actions.fist.frameHeight, where);
        actions.fist.clips[name] = clip;
    }
    return actions;
}

} // namespace

int ActionSheet::frameAt(int step) const {
    for (std::size_t i = 0; i < ticks.size(); ++i) {
        step -= ticks[i];
        if (step < 0) return int(i);
    }
    return int(ticks.size()) - 1;
}

int ActionSheet::startOf(int frame) const {
    int step = 0;
    for (int i = 0; i < frame && i < int(ticks.size()); ++i) step += ticks[i];
    return step;
}

int SustainedSheet::frameDuring(int step) const {
    const int start = startOf(sustainFrom);
    return frameAt(step < start ? step : start + (step - start) % (startOf(sustainTo + 1) - start));
}

int SustainedSheet::frameAfter(int step) const {
    const int start = startOf(release);
    return step < length() - start ? frameAt(start + step) : -1;
}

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
    if (reader.data().contains("actions")) {
        catalog.actions = loadActions(reader.path(reader.value<std::string>(reader.data(), "actions", "catalog")));
    }
    return catalog;
}

} // namespace retronomicon::platformer

#include "retronomicon/platformer/level_loader.h"

#include <nlohmann/json.hpp>

#include <fstream>
#include <iterator>
#include <optional>
#include <stdexcept>

namespace retronomicon::platformer {
namespace {

[[noreturn]] void fail(const std::string& source, const std::string& message) {
    throw std::runtime_error(source + ": " + message);
}

/// Rows and columns are counted from 1, as text editors do.
std::string place(int column, int row) {
    return "map row " + std::to_string(row + 1) + ", column " + std::to_string(column + 1);
}

std::string readText(const nlohmann::json& data, const char* key, const std::string& source, bool required) {
    const auto found = data.find(key);
    if (found == data.end()) {
        if (required) fail(source, std::string("\"") + key + "\" is missing");
        return "";
    }
    if (!found->is_string()) fail(source, std::string("\"") + key + "\" must be text");
    return found->get<std::string>();
}

std::vector<std::string> readMap(const nlohmann::json& data, const std::string& source) {
    const auto found = data.find("map");
    if (found == data.end() || !found->is_array() || found->empty()) {
        fail(source, "\"map\" must be a list of rows");
    }
    std::vector<std::string> map;
    for (const auto& row : *found) {
        const std::string name = "map row " + std::to_string(map.size() + 1);
        if (!row.is_string() || row.get_ref<const std::string&>().empty()) fail(source, name + " must be text");
        map.push_back(row.get<std::string>());
        if (map.back().size() != map.front().size()) {
            fail(source, name + " has " + std::to_string(map.back().size()) + " tiles, but row 1 has " +
                             std::to_string(map.front().size()));
        }
    }
    return map;
}

} // namespace

Level LevelLoader::loadFromFile(const std::string& path) {
    std::ifstream file(path);
    if (!file) fail(path, "cannot open the level");
    return loadFromString({std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()}, path);
}

Level LevelLoader::loadFromString(const std::string& json, const std::string& source) {
    nlohmann::json data;
    try {
        data = nlohmann::json::parse(json);
    } catch (const nlohmann::json::parse_error& error) {
        fail(source, error.what());
    }
    if (!data.is_object()) fail(source, "a level must be a JSON object");

    Level level;
    level.name = readText(data, "name", source, true);
    level.tileset = readText(data, "tileset", source, false);
    level.music = readText(data, "music", source, false);

    const auto map = readMap(data, source);
    level.grid = TileGrid(static_cast<int>(map[0].size()), static_cast<int>(map.size()));
    const auto size = static_cast<float>(level.grid.getTileSize());
    std::optional<math::Vec2> start, exit;

    for (int row = 0; row < level.grid.getRows(); ++row) {
        for (int column = 0; column < level.grid.getColumns(); ++column) {
            const math::Vec2 feet((column + 0.5f) * size, (row + 1) * size);
            // The player is taller than one tile and appears at the start and at checkpoints.
            const auto needHeadroom = [&](const char* what) {
                if (row > 0 && map[row - 1][column] == '#') {
                    fail(source, place(column, row) + ": the " + what + " needs a free tile above it");
                }
            };
            switch (const char symbol = map[row][column]) {
                case '.': break;
                case '#': level.grid.set(column, row, Tile::Solid); break;
                case '=': level.grid.set(column, row, Tile::OneWay); break;
                case '^': level.grid.set(column, row, Tile::Hazard); break;
                case 'o': level.coins.push_back(feet); break;
                case 'E': level.enemies.push_back(feet); break;
                case 'C':
                    needHeadroom("checkpoint");
                    level.checkpoints.push_back(feet);
                    break;
                case 'P':
                    if (start) fail(source, place(column, row) + ": there is already a start");
                    needHeadroom("start");
                    start = feet;
                    break;
                case 'X':
                    if (exit) fail(source, place(column, row) + ": there is already an exit");
                    exit = feet;
                    break;
                default:
                    fail(source, place(column, row) + ": unknown symbol '" + symbol + "'");
            }
        }
    }
    if (!start) fail(source, "the map has no start (P)");
    if (!exit) fail(source, "the map has no exit (X)");
    level.start = *start;
    level.exit = *exit;
    return level;
}

} // namespace retronomicon::platformer

#pragma once

#include "retronomicon/platformer/level.h"

#include <string>

namespace retronomicon::platformer {

/**
 * Reads a level from JSON. "map" is a list of equally long rows of these symbols:
 *
 *     .  empty       #  solid       =  one-way platform    ^  spikes
 *     P  start       X  exit        C  checkpoint          E  enemy       o  coin
 *
 * "name" is required too. "sprites" and "music" are optional.
 * A mistake throws std::runtime_error, which names the source and the place in the map.
 */
class LevelLoader {
public:
    static Level loadFromFile(const std::string& path);
    static Level loadFromString(const std::string& json, const std::string& source = "level");
};

} // namespace retronomicon::platformer

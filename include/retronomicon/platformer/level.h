#pragma once

#include "retronomicon/math/vec2.h"
#include "retronomicon/platformer/tile_grid.h"

#include <string>
#include <vector>

namespace retronomicon::platformer {

/// A level as it was designed. Playing it does not change it.
struct Level {
    std::string name;
    std::string sprites; ///< Path of the sprite catalog. May be empty.
    std::string music;   ///< Audio path. May be empty.
    TileGrid grid{1, 1};

    // Positions are the bottom centre of a tile, where feet stand.
    math::Vec2 start;
    math::Vec2 exit;
    std::vector<math::Vec2> checkpoints;
    std::vector<math::Vec2> enemies;
    std::vector<math::Vec2> coins;
};

} // namespace retronomicon::platformer

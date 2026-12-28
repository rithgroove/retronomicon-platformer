#pragma once

#include "retronomicon/asset/image_asset.h"
#include "retronomicon/math/vec2.h"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace retronomicon::platformer {

/// One row of a sheet, played from left to right and repeated.
struct SpriteClip {
    int row = 0;
    int frames = 1;
    float frameSeconds = 0.1f;
};

/// Equally sized frames in one image. Every picture faces right.
struct SpriteSheet {
    std::shared_ptr<asset::ImageAsset> image;
    int frameWidth = 0;
    int frameHeight = 0;
    math::Vec2 foot; ///< The pixel of a frame that is placed on the ground.
    std::map<std::string, SpriteClip> clips;
};

/// One row of square tiles. The numbers are positions in that row, from 0.
struct TileSheet {
    std::shared_ptr<asset::ImageAsset> image;
    int solidTop = 0; ///< A solid tile without another above it.
    int solid = 0;
    int oneWay = 0;
    int hazard = 0;
};

struct Background {
    std::shared_ptr<asset::ImageAsset> image;
    float scroll = 0; ///< 0 stays still and 1 moves with the level.
};

/**
 * Every picture that a level needs, read from a JSON file, so that new art needs no code.
 * Image paths start from the folder of that file.
 *
 * Loading throws std::runtime_error for a missing entry or image, and for an image that is
 * too small for the frames described.
 */
struct SpriteCatalog {
    SpriteSheet hero;       ///< Clips: idle, run, jump, fall.
    SpriteSheet enemy;      ///< Clip: walk.
    SpriteSheet coin;       ///< Clip: spin.
    SpriteSheet checkpoint; ///< Clips: idle, active.
    SpriteSheet exit;       ///< Clip: idle.
    TileSheet tiles;
    std::vector<Background> backgrounds; ///< From back to front.
    std::shared_ptr<asset::ImageAsset> panel; ///< Nine-slice image for menus.
    int panelBorder = 0;

    static SpriteCatalog loadFromFile(const std::string& path, int tileSize = 32);
};

} // namespace retronomicon::platformer

#pragma once

#include "retronomicon/asset/image_asset.h"
#include "retronomicon/math/vec2.h"

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace retronomicon::platformer {

/// One row of a sheet, played from left to right and repeated.
struct SpriteClip {
    int row = 0;
    int frames = 1;
    float frameSeconds = 0.1f;
    int column = 0; ///< Of the first frame.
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

/// A move whose frames follow the steps of the rules. Frame n is the clip "n" of the sheet.
struct ActionSheet {
    SpriteSheet sheet;
    std::vector<int> ticks; ///< Steps that each frame lasts.

    /// The frame at a step, counted from 0. The last frame stays.
    int frameAt(int step) const;
    int startOf(int frame) const; ///< The step in which a frame begins.
    int length() const { return startOf(int(ticks.size())); }
};

/// A move that lasts as long as the player likes. Its middle frames repeat.
struct SustainedSheet : ActionSheet {
    int sustainFrom = 0;
    int sustainTo = 0;
    int release = 0; ///< First frame after the move.

    int frameDuring(int step) const;
    int frameAfter(int step) const; ///< -1 once the release is over.
};

/// Pictures of the dashes, the wall slide, the double jump and the punches. Clips named "awayN" lack the glove.
struct ActionSprites {
    SustainedSheet dash;
    SustainedSheet airDash;
    SustainedSheet wallSlide;
    bool wallFacesAway = false; ///< Older sheets face into the wall.
    float wallOffset = 0;     ///< From the feet to the wall.
    ActionSheet doubleJump;
    ActionSheet punch;
    int punchContactFrom = 0;
    int punchContactTo = 0;
    ActionSheet rocketPunch;
    std::optional<SpriteSheet> wallRocketPunch; ///< Same frames and timing as rocketPunch.
    int rocketLaunch = 0;    ///< First frame without the glove.
    int rocketWait = 0;
    int rocketCatchReady = 0;
    int rocketAttached = 0;  ///< First frame with the glove back.
    math::Vec2 launchOffset;
    math::Vec2 catchOffset;
    SpriteSheet gloveAway;   ///< Clips: idle, run, jump, fall and the double jump as "0" to "n".
    SpriteSheet fist;        ///< Clips: outbound, brake, return.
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
    std::optional<ActionSprites> actions; ///< From the file named by "actions", if there is one.

    static SpriteCatalog loadFromFile(const std::string& path, int tileSize = 32);
};

} // namespace retronomicon::platformer

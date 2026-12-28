#pragma once

#include "retronomicon/platformer/body.h"
#include "retronomicon/platformer/tile_grid.h"

namespace retronomicon::platformer {

/// What a body ran into during one move.
struct Contacts {
    bool onGround = false;
    bool hitCeiling = false;
    int hitWall = 0; ///< -1 for a wall on the left, 1 for one on the right.
};

/**
 * Moves the body by delta, sideways first and then vertically, and stops at blocking tiles.
 * The whole path is checked, so a fast body cannot skip a tile. Velocity towards whatever
 * was hit becomes zero. The body must not start inside a solid tile.
 *
 * A body resting on the ground is only reported there if delta moves it down, as gravity does.
 */
Contacts moveBody(Body& body, const TileGrid& grid, const math::Vec2& delta, bool ignoreOneWay = false);

} // namespace retronomicon::platformer

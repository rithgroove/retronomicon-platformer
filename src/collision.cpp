#include "retronomicon/platformer/collision.h"

#include <algorithm>
#include <cmath>

namespace retronomicon::platformer {
namespace {

// A body touching a tile may overlap it by a rounding error. Ignore overlaps this small.
constexpr float tolerance = 0.01f;

struct Span {
    int first;
    int last;
};

/// The tiles covered by the range from low to high. Touching an edge does not count.
Span covered(float low, float high, float size) {
    return {static_cast<int>(std::floor((low + tolerance) / size)),
            static_cast<int>(std::ceil((high - tolerance) / size)) - 1};
}

int moveSideways(Body& body, const TileGrid& grid, float distance) {
    const float size = static_cast<float>(grid.getTileSize());
    const Span rows = covered(body.top(), body.bottom(), size);
    const auto blocked = [&](int column) {
        for (int row = rows.first; row <= rows.last; ++row) {
            if (grid.at(column, row) == Tile::Solid) return true;
        }
        return false;
    };

    // Columns outside the grid are solid, so neither loop runs past its edges.
    if (distance > 0) {
        const float target = body.right() + distance;
        for (int column = covered(body.left(), body.right(), size).last + 1; column * size < target; ++column) {
            if (!blocked(column)) continue;
            body.position.x = column * size - body.width / 2;
            return 1;
        }
    } else {
        const float target = body.left() + distance;
        for (int column = covered(body.left(), body.right(), size).first - 1; (column + 1) * size > target; --column) {
            if (!blocked(column)) continue;
            body.position.x = (column + 1) * size + body.width / 2;
            return -1;
        }
    }
    body.position.x += distance;
    return 0;
}

bool fall(Body& body, const TileGrid& grid, float distance, bool ignoreOneWay) {
    const float size = static_cast<float>(grid.getTileSize());
    const Span columns = covered(body.left(), body.right(), size);
    float target = body.bottom() + distance;
    bool landed = false;
    if (!ignoreOneWay) {
        for (const Body& platform : grid.getPlatforms()) {
            if (body.left() + tolerance >= platform.right() || body.right() - tolerance <= platform.left()) continue;
            if (platform.top() < body.bottom() - tolerance || platform.top() > target) continue;
            target = platform.top(); // A tile above it still comes first.
            landed = true;
        }
    }
    // Start at the first tile whose top is at or below the feet.
    int row = std::max(0, static_cast<int>(std::ceil((body.bottom() - tolerance) / size)));
    for (; row < grid.getRows() && row * size <= target; ++row) {
        for (int column = columns.first; column <= columns.last; ++column) {
            const Tile tile = grid.at(column, row);
            if (tile == Tile::Solid || (tile == Tile::OneWay && !ignoreOneWay)) {
                body.position.y = row * size;
                return true;
            }
        }
    }
    body.position.y = target;
    return landed;
}

bool rise(Body& body, const TileGrid& grid, float distance) {
    const float size = static_cast<float>(grid.getTileSize());
    const Span columns = covered(body.left(), body.right(), size);
    const float target = body.top() + distance;
    int row = std::min(grid.getRows(), covered(body.top(), body.bottom(), size).first) - 1;
    for (; row >= 0 && (row + 1) * size > target; --row) {
        for (int column = columns.first; column <= columns.last; ++column) {
            if (grid.at(column, row) == Tile::Solid) {
                body.position.y = (row + 1) * size + body.height;
                return true;
            }
        }
    }
    body.position.y += distance;
    return false;
}

} // namespace

Contacts moveBody(Body& body, const TileGrid& grid, const math::Vec2& delta, bool ignoreOneWay) {
    Contacts contacts;
    if (delta.x != 0) {
        contacts.hitWall = moveSideways(body, grid, delta.x);
        if (contacts.hitWall * body.velocity.x > 0) body.velocity.x = 0;
    }
    if (delta.y > 0) {
        contacts.onGround = fall(body, grid, delta.y, ignoreOneWay);
        if (contacts.onGround) body.velocity.y = std::min(body.velocity.y, 0.0f);
    } else if (delta.y < 0) {
        contacts.hitCeiling = rise(body, grid, delta.y);
        if (contacts.hitCeiling) body.velocity.y = std::max(body.velocity.y, 0.0f);
    }
    return contacts;
}

} // namespace retronomicon::platformer

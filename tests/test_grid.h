#pragma once

#include "retronomicon/platformer/tile_grid.h"

#include <string>
#include <vector>

/// Builds a grid from text: # solid, = one-way, ^ hazard, anything else empty.
inline retronomicon::platformer::TileGrid gridFrom(const std::vector<std::string>& map) {
    using namespace retronomicon::platformer;
    TileGrid grid(static_cast<int>(map[0].size()), static_cast<int>(map.size()));
    for (int row = 0; row < grid.getRows(); ++row) {
        for (int column = 0; column < grid.getColumns(); ++column) {
            const char symbol = map[row][column];
            grid.set(column, row, symbol == '#' ? Tile::Solid : symbol == '=' ? Tile::OneWay
                                : symbol == '^' ? Tile::Hazard : Tile::Empty);
        }
    }
    return grid;
}

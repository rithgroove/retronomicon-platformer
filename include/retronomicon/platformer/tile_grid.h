#pragma once

#include "retronomicon/platformer/body.h"

#include <utility>
#include <vector>

namespace retronomicon::platformer {

enum class Tile {
    Empty,
    Solid,  ///< Blocks from every side.
    OneWay, ///< Blocks only a body that falls onto its top.
    Hazard  ///< Never blocks. The game decides what touching it does.
};

/// The tiles of a level. Row 0 is the top row, because Y points down.
class TileGrid {
public:
    /// Every tile starts empty. Throws std::invalid_argument unless all sizes are positive.
    TileGrid(int columns, int rows, int tileSize = 32);

    int getColumns() const { return m_columns; }
    int getRows() const { return m_rows; }
    int getTileSize() const { return m_tileSize; }

    /// Tiles left and right of the grid are solid. Tiles above and below it are empty.
    Tile at(int column, int row) const;
    /// Throws std::out_of_range outside the grid.
    void set(int column, int row, Tile tile);

    /// Platforms that need not line up with the tiles, such as lifts. Like a one-way tile, each blocks
    /// only a body that falls onto its top. Moving them and whoever stands on them is up to the game.
    void setPlatforms(std::vector<Body> platforms) { m_platforms = std::move(platforms); }
    const std::vector<Body>& getPlatforms() const { return m_platforms; }

private:
    int m_columns;
    int m_rows;
    int m_tileSize;
    std::vector<Tile> m_tiles;
    std::vector<Body> m_platforms;
};

} // namespace retronomicon::platformer

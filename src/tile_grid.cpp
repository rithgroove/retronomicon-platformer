#include "retronomicon/platformer/tile_grid.h"

#include <stdexcept>
#include <string>

namespace retronomicon::platformer {

TileGrid::TileGrid(int columns, int rows, int tileSize)
    : m_columns(columns), m_rows(rows), m_tileSize(tileSize) {
    if (columns <= 0 || rows <= 0 || tileSize <= 0) {
        throw std::invalid_argument("A tile grid needs positive sizes");
    }
    m_tiles.resize(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows), Tile::Empty);
}

Tile TileGrid::at(int column, int row) const {
    if (column < 0 || column >= m_columns) return Tile::Solid;
    if (row < 0 || row >= m_rows) return Tile::Empty;
    return m_tiles[static_cast<std::size_t>(row) * m_columns + column];
}

void TileGrid::set(int column, int row, Tile tile) {
    if (column < 0 || column >= m_columns || row < 0 || row >= m_rows) {
        throw std::out_of_range("No tile at column " + std::to_string(column) + ", row " + std::to_string(row));
    }
    m_tiles[static_cast<std::size_t>(row) * m_columns + column] = tile;
}

} // namespace retronomicon::platformer

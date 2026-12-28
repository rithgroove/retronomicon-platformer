#include "retronomicon/platformer/tilemap_component.h"

#include <algorithm>
#include <cmath>

namespace retronomicon::platformer {

using math::Rect;

void TilemapComponent::submit(component::RenderingServer& server) const {
    if (!m_texture) return;
    const float size = static_cast<float>(m_grid.getTileSize());
    const Rect area = server.visibleArea();
    const auto first = [&](float low) { return std::max(0, static_cast<int>(std::floor(low / size))); };
    const auto end = [&](float high, int count) { return std::min(count, static_cast<int>(std::ceil(high / size))); };
    const int lastRow = end(area.getY() + area.getHeight(), m_grid.getRows());
    const int lastColumn = end(area.getX() + area.getWidth(), m_grid.getColumns());

    for (int row = first(area.getY()); row < lastRow; ++row) {
        for (int column = first(area.getX()); column < lastColumn; ++column) {
            int index = 0;
            switch (m_grid.at(column, row)) {
                case Tile::Empty: continue;
                case Tile::Solid:
                    index = m_grid.at(column, row - 1) == Tile::Solid ? m_sheet.solid : m_sheet.solidTop;
                    break;
                case Tile::OneWay: index = m_sheet.oneWay; break;
                case Tile::Hazard: index = m_sheet.hazard; break;
            }
            submitQuad(server, m_texture, Rect(index * size, 0, size, size),
                       Rect(column * size, row * size, size, size), 0);
        }
    }
}

void BackgroundComponent::submit(component::RenderingServer& server) const {
    if (!m_texture || m_texture->getWidth() <= 0 || m_texture->getHeight() <= 0) return;
    const Rect area = server.visibleArea();
    const Rect source(0, 0, m_texture->getWidth(), m_texture->getHeight());
    const float width = std::round(source.getWidth() * area.getHeight() / source.getHeight());
    if (width < 1) return;
    float offset = std::fmod(std::round(area.getX() * m_scroll), width);
    if (offset < 0) offset += width;
    for (float x = area.getX() - offset; x < area.getX() + area.getWidth(); x += width) {
        submitQuad(server, m_texture, source, Rect(x, area.getY(), width, area.getHeight()), 0);
    }
}

} // namespace retronomicon::platformer

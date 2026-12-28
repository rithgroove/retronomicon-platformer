#pragma once

#include "retronomicon/component/component.h"
#include "retronomicon/component/renderable.h"
#include "retronomicon/platformer/sprite_catalog.h"
#include "retronomicon/platformer/tile_grid.h"

namespace retronomicon::platformer {

/// Draws the tiles in view, with the top left of the level at the origin.
class TilemapComponent : public component::Component, public component::Renderable {
public:
    TilemapComponent(TileGrid grid, TileSheet sheet, graphics::TexturePtr texture)
        : m_grid(std::move(grid)), m_sheet(std::move(sheet)), m_texture(std::move(texture)) {}

    void submit(component::RenderingServer& server) const override;

private:
    TileGrid m_grid;
    TileSheet m_sheet;
    graphics::TexturePtr m_texture;
};

/// Fills the view with a picture that repeats sideways and scrolls slower than the level.
class BackgroundComponent : public component::Component, public component::Renderable {
public:
    BackgroundComponent(graphics::TexturePtr texture, float scroll)
        : m_texture(std::move(texture)), m_scroll(scroll) {}

    void submit(component::RenderingServer& server) const override;

private:
    graphics::TexturePtr m_texture;
    float m_scroll;
};

} // namespace retronomicon::platformer

#pragma once

#include "retronomicon/math/vec2.h"

namespace retronomicon::platformer {

/// Something that moves through a level. Units are pixels and seconds, and Y points down.
struct Body {
    math::Vec2 position; ///< Centre of the feet.
    math::Vec2 velocity;
    float width = 0;
    float height = 0;

    float left() const { return position.x - width / 2; }
    float right() const { return position.x + width / 2; }
    float top() const { return position.y - height; }
    float bottom() const { return position.y; }
};

} // namespace retronomicon::platformer

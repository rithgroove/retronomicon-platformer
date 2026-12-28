#pragma once

#include "retronomicon/math/vec2.h"

namespace retronomicon::platformer {

/**
 * Decides where the camera looks. It keeps the target in view, shows more of the way ahead,
 * ignores small hops and stops at the edges of the level.
 */
class CameraFollow {
public:
    CameraFollow(const math::Vec2& levelSize, const math::Vec2& viewSize)
        : m_level(levelSize), m_view(viewSize) {}

    /// Looks at the target at once, as at the start and after a death.
    void snap(const math::Vec2& target, int facing);

    void update(const math::Vec2& target, int facing, float dt);

    const math::Vec2& getViewSize() const { return m_view; }

    /// The centre of the view, in whole pixels so that tiles do not shimmer.
    math::Vec2 getPosition() const;

private:
    math::Vec2 m_level;
    math::Vec2 m_view;
    float m_x = 0;
    float m_y = 0;
    float m_lookAhead = 0;
};

} // namespace retronomicon::platformer

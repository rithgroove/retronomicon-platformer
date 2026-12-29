#pragma once

#include "retronomicon/math/vec2.h"

namespace retronomicon::platformer {

/// How the camera follows. The distances suit a view of 640 x 480; halve them for 320 x 240.
struct CameraSettings {
    float lookAhead = 80;         ///< How much more of the way ahead is shown.
    float lookAheadRate = 3;      ///< Share of the remaining way covered per second after a turn.
    float verticalFreedom = 56;   ///< How far the target may leave the middle before the view follows.
    float transitionSeconds = 0.6f; ///< How long it takes to move into an area and out of it.
};

/**
 * Decides where the camera looks. It keeps the target in view, shows more of the way ahead,
 * ignores small hops and stops at the edges of the level.
 *
 * It can also stay inside an area, such as the room of a boss. It moves there and back smoothly.
 */
class CameraFollow {
public:
    CameraFollow(const math::Vec2& levelSize, const math::Vec2& viewSize, const CameraSettings& settings = {})
        : m_level(levelSize), m_view(viewSize), m_settings(settings) {}

    /// Looks at the target at once, as at the start and after a death. It also ends a move into or out of an area.
    void snap(const math::Vec2& target, int facing);

    void update(const math::Vec2& target, int facing, float dt);

    /**
     * The view does not leave this area until release(). It rests on the middle of one that is smaller than itself.
     * The same area can be given again in every frame.
     */
    void limitTo(const math::Vec2& topLeft, const math::Vec2& size);
    /// The view may show the whole level again.
    void release();
    bool isLimited() const { return m_next.kind == Kind::Area; }

    const math::Vec2& getViewSize() const { return m_view; }

    /// The centre of the view, in whole pixels so that tiles do not shimmer.
    math::Vec2 getPosition() const;

private:
    enum class Kind { Level, Area, Point };
    /// Something to look at: the target anywhere in the level, the target inside an area, or a point.
    struct Look {
        Kind kind = Kind::Level;
        math::Vec2 topLeft, size;
    };
    void lookAt(const Look& look);
    math::Vec2 centreOf(const Look& look) const;
    math::Vec2 getCentre() const;

    math::Vec2 m_level;
    math::Vec2 m_view;
    CameraSettings m_settings;
    float m_x = 0;
    float m_y = 0;
    float m_lookAhead = 0;
    Look m_last, m_next;
    float m_progress = 1; ///< 0 looks at m_last and 1 at m_next.
};

} // namespace retronomicon::platformer

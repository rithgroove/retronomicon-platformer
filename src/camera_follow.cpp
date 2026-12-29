#include "retronomicon/platformer/camera_follow.h"

#include <algorithm>
#include <cmath>

namespace retronomicon::platformer {
namespace {

/// Keeps a view inside a range. One that is too short is shown around its middle.
float limit(float position, float start, float length, float view) {
    if (length <= view) return start + length / 2;
    return std::clamp(position, start + view / 2, start + length - view / 2);
}

} // namespace

void CameraFollow::snap(const math::Vec2& target, int facing) {
    m_lookAhead = facing * m_settings.lookAhead;
    m_x = target.x + m_lookAhead;
    m_y = limit(target.y, 0, m_level.y, m_view.y);
    m_progress = 1;
}

void CameraFollow::update(const math::Vec2& target, int facing, float dt) {
    m_lookAhead += (facing * m_settings.lookAhead - m_lookAhead) * (1 - std::exp(-m_settings.lookAheadRate * dt));
    m_x = target.x + m_lookAhead;
    const float freedom = m_settings.verticalFreedom;
    m_y = limit(std::clamp(m_y, target.y - freedom, target.y + freedom), 0, m_level.y, m_view.y);
    m_progress = m_settings.transitionSeconds > 0 ? std::min(1.0f, m_progress + dt / m_settings.transitionSeconds) : 1;
}

void CameraFollow::limitTo(const math::Vec2& topLeft, const math::Vec2& size) {
    lookAt({Kind::Area, topLeft, size});
}

void CameraFollow::release() {
    lookAt({});
}

void CameraFollow::lookAt(const Look& look) {
    const auto isSame = [&](const Look& other) {
        return look.kind == other.kind && look.topLeft.x == other.topLeft.x && look.topLeft.y == other.topLeft.y &&
               look.size.x == other.size.x && look.size.y == other.size.y;
    };
    if (isSame(m_next)) return;
    if (m_progress >= 1) {
        m_last = m_next;
        m_progress = 0;
    } else if (isSame(m_last)) { // Turns around on its way.
        m_last = m_next;
        m_progress = 1 - m_progress;
    } else { // Goes on from where it is.
        m_last = {Kind::Point, getCentre(), {}};
        m_progress = 0;
    }
    m_next = look;
}

math::Vec2 CameraFollow::centreOf(const Look& look) const {
    switch (look.kind) {
        case Kind::Area:
            return {limit(m_x, look.topLeft.x, look.size.x, m_view.x), limit(m_y, look.topLeft.y, look.size.y, m_view.y)};
        case Kind::Point: return look.topLeft;
        case Kind::Level: break;
    }
    return {limit(m_x, 0, m_level.x, m_view.x), m_y};
}

math::Vec2 CameraFollow::getCentre() const {
    const auto to = centreOf(m_next);
    if (m_progress >= 1) return to;
    const auto from = centreOf(m_last);
    const float share = m_progress * m_progress * (3 - 2 * m_progress); // Starts and ends slowly.
    return {from.x + (to.x - from.x) * share, from.y + (to.y - from.y) * share};
}

math::Vec2 CameraFollow::getPosition() const {
    const auto centre = getCentre();
    return {std::round(centre.x), std::round(centre.y)};
}

} // namespace retronomicon::platformer

#include "retronomicon/platformer/camera_follow.h"

#include <algorithm>
#include <cmath>

namespace retronomicon::platformer {
namespace {

constexpr float lookAheadDistance = 80;
constexpr float lookAheadRate = 3;   // Share of the remaining way covered per second
constexpr float verticalFreedom = 56; // How far the target may leave the middle

float limit(float position, float level, float view) {
    if (level <= view) return level / 2;
    return std::clamp(position, view / 2, level - view / 2);
}

} // namespace

void CameraFollow::snap(const math::Vec2& target, int facing) {
    m_lookAhead = facing * lookAheadDistance;
    m_x = target.x + m_lookAhead;
    m_y = limit(target.y, m_level.y, m_view.y);
}

void CameraFollow::update(const math::Vec2& target, int facing, float dt) {
    m_lookAhead += (facing * lookAheadDistance - m_lookAhead) * (1 - std::exp(-lookAheadRate * dt));
    m_x = target.x + m_lookAhead;
    m_y = limit(std::clamp(m_y, target.y - verticalFreedom, target.y + verticalFreedom), m_level.y, m_view.y);
}

math::Vec2 CameraFollow::getPosition() const {
    return {std::round(limit(m_x, m_level.x, m_view.x)), std::round(m_y)};
}

} // namespace retronomicon::platformer

#include "retronomicon/platformer/player_controller.h"

#include <algorithm>
#include <cmath>

namespace retronomicon::platformer {
namespace {

/// True if one-way tiles alone hold the body up.
bool standsOnOneWay(const Body& body, const TileGrid& grid) {
    Body probe = body;
    if (!moveBody(probe, grid, {0, 1}).onGround) return false;
    probe = body;
    return !moveBody(probe, grid, {0, 1}, true).onGround;
}

} // namespace

void PlayerController::reset() {
    *this = PlayerController(m_settings);
}

void PlayerController::bounce(Body& body) {
    body.velocity.y = -m_settings.bounceSpeed;
    m_stepsSinceGround = never;
    m_onGround = m_canCutJump = false;
}

Contacts PlayerController::step(Body& body, const TileGrid& grid, const PlayerInput& input) {
    m_stepsSinceGround = m_onGround ? 0 : std::min(m_stepsSinceGround + 1, never);
    m_stepsSincePress = input.jumpPressed ? 0 : std::min(m_stepsSincePress + 1, never);
    m_jumped = false;

    const float move = std::clamp(input.move, -1.0f, 1.0f);
    if (move != 0) m_facing = move < 0 ? -1 : 1;
    const float rate = !m_onGround ? m_settings.airAcceleration
        : move != 0 ? m_settings.groundAcceleration : m_settings.groundBraking;
    const float change = move * m_settings.runSpeed - body.velocity.x;
    body.velocity.x += std::clamp(change, -rate * stepSeconds, rate * stepSeconds);

    if (m_stepsSincePress <= m_settings.jumpBufferSteps && m_stepsSinceGround <= m_settings.coyoteSteps) {
        if (input.down && m_onGround && standsOnOneWay(body, grid)) {
            m_dropStepsLeft = m_settings.dropSteps;
        } else {
            body.velocity.y = -m_settings.jumpSpeed;
            m_canCutJump = m_jumped = true;
        }
        // Use up the press and the ground, so neither causes a second jump.
        m_stepsSincePress = m_stepsSinceGround = never;
    }
    if (m_canCutJump && body.velocity.y < 0 && !input.jumpHeld) {
        body.velocity.y *= m_settings.earlyReleaseFactor;
        m_canCutJump = false;
    }

    // Moving by the average of both speeds keeps the jump height close to the formula.
    const float before = body.velocity.y;
    body.velocity.y = std::min(before + m_settings.gravity * stepSeconds, m_settings.maxFallSpeed);
    const math::Vec2 delta(body.velocity.x * stepSeconds, (before + body.velocity.y) / 2 * stepSeconds);
    const Contacts contacts = moveBody(body, grid, delta, m_dropStepsLeft > 0);

    if (m_dropStepsLeft > 0) --m_dropStepsLeft;
    m_landed = contacts.onGround && !m_onGround;
    m_onGround = contacts.onGround;
    if (m_onGround) m_canCutJump = false;
    return contacts;
}

} // namespace retronomicon::platformer

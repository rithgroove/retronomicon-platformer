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

/// True if there is wall beside the shoulders, so that a step of one tile does not count.
bool hasWall(const Body& body, const TileGrid& grid, int side, float reach) {
    Body probe{{body.position.x, body.position.y - body.height * 0.8f}, {0, 0}, body.width, body.height * 0.15f};
    return moveBody(probe, grid, {side * reach, 0}, true).hitWall == side;
}

} // namespace

/// The side of a wall within reach: -1, 1 or 0. The one she faces comes first.
int PlayerController::kickableWall(const Body& body, const TileGrid& grid) const {
    if (m_settings.wallSlideSpeed <= 0 || m_onGround) return 0;
    for (const int side : {m_facing, -m_facing}) {
        if (hasWall(body, grid, side, m_settings.wallReach)) return side;
    }
    return 0;
}

void PlayerController::reset() {
    *this = PlayerController(m_settings);
}

void PlayerController::bounce(Body& body) {
    body.velocity.y = -m_settings.bounceSpeed;
    m_stepsSinceGround = never;
    m_onGround = m_canCutJump = m_dashing = false;
    m_airJumpsUsed = m_airDashesUsed = 0;
    m_sliding = false;
}

void PlayerController::endDash() {
    m_dashing = false;
    m_stepsSinceDash = 0;
}

Contacts PlayerController::step(Body& body, const TileGrid& grid, const PlayerInput& input) {
    m_stepsSinceGround = m_onGround ? 0 : std::min(m_stepsSinceGround + 1, never);
    m_stepsSincePress = input.jumpPressed ? 0 : std::min(m_stepsSincePress + 1, never);
    m_stepsSinceAirJump = std::min(m_stepsSinceAirJump + 1, never);
    m_jumped = false;

    m_stepsSinceWallJump = std::min(m_stepsSinceWallJump + 1, never);
    m_stepsSinceSlide = std::min(m_stepsSinceSlide + 1, never);

    // Just after a wall jump the kick decides, so that holding the wall does not cancel it.
    const float move = m_stepsSinceWallJump <= m_settings.wallKickSteps ? float(m_kickDirection)
                                                                         : std::clamp(input.move, -1.0f, 1.0f);
    if (move != 0) m_facing = move < 0 ? -1 : 1;

    m_stepsSinceDashPress = input.dashPressed ? 0 : std::min(m_stepsSinceDashPress + 1, never);
    m_stepsSinceDash = std::min(m_stepsSinceDash + 1, never);
    if (m_dashing) {
        ++m_dashStep;
        const bool letGo = !input.dashHeld && m_dashStep >= m_settings.dashLeastSteps;
        // Holding the other way turns around at once.
        if (letGo || m_dashStep >= (m_airDash ? m_settings.airDashSteps : m_settings.dashSteps) || move * body.velocity.x < 0) endDash();
    }
    if (m_settings.dashSpeed > 0 && m_onGround && !m_dashing &&
        m_stepsSinceDashPress <= m_settings.jumpBufferSteps) {
        m_dashing = true;
        m_airDash = false;
        m_dashStep = 0;
        m_stepsSinceDashPress = never;
    } else if (m_settings.dashSpeed > 0 && input.dashPressed && !m_onGround && !m_dashing &&
               m_airDashesUsed < m_settings.airDashes) {
        // From a wall she can only dash away.
        if (m_sliding) m_facing = -m_facing;
        m_dashing = m_airDash = true;
        ++m_airDashesUsed;
        m_dashStep = 0;
        m_stepsSinceDashPress = never;
        m_canCutJump = m_fastInAir = false;
    }

    const float rate = !m_onGround ? m_settings.airAcceleration
        : move != 0 ? m_settings.groundAcceleration : m_settings.groundBraking;
    if (m_dashing) {
        body.velocity.x = m_facing * m_settings.dashSpeed;
    } else {
        const float speed = m_fastInAir ? m_settings.dashSpeed : m_settings.runSpeed;
        const float change = move * speed - body.velocity.x;
        body.velocity.x += std::clamp(change, -rate * stepSeconds, rate * stepSeconds);
    }

    if (m_stepsSincePress <= m_settings.jumpBufferSteps && m_stepsSinceGround <= m_settings.coyoteSteps) {
        if (input.down && m_onGround && standsOnOneWay(body, grid)) {
            m_dropStepsLeft = m_settings.dropSteps;
        } else {
            body.velocity.y = -m_settings.jumpSpeed;
            m_canCutJump = m_jumped = true;
        }
        // Use up the press and the ground, so neither causes a second jump.
        m_stepsSincePress = m_stepsSinceGround = never;
    } else if (const int wall = m_stepsSincePress <= m_settings.jumpBufferSteps ? kickableWall(body, grid) : 0) {
        m_kickDirection = m_facing = -wall;
        m_dashing = false;
        m_fastInAir = m_settings.dashSpeed > 0 && input.dashHeld;
        body.velocity = {m_kickDirection * (m_fastInAir ? m_settings.dashSpeed : m_settings.runSpeed),
                         -m_settings.wallJumpSpeed};
        m_canCutJump = true;
        m_airJumpsUsed = m_airDashesUsed = 0;
        m_stepsSinceWallJump = 0;
        m_stepsSincePress = never;
    } else if (input.jumpPressed && !m_onGround && m_airJumpsUsed < m_settings.airJumps) {
        body.velocity.y = -m_settings.airJumpSpeed;
        m_canCutJump = true;
        if (m_dashing) {
            m_fastInAir = true;
            endDash();
        }
        ++m_airJumpsUsed;
        m_stepsSinceAirJump = 0;
        m_stepsSincePress = never;
    }
    if (m_canCutJump && body.velocity.y < 0 && !input.jumpHeld) {
        body.velocity.y *= m_settings.earlyReleaseFactor;
        m_canCutJump = false;
    }

    // Moving by the average of both speeds keeps the jump height close to the formula.
    const bool level = m_dashing && m_airDash;
    if (level) body.velocity.y = 0;
    const float fastest = m_sliding ? m_settings.wallSlideSpeed : m_settings.maxFallSpeed;
    const float before = std::min(body.velocity.y, fastest);
    body.velocity.y = level ? 0 : std::min(before + m_settings.gravity * stepSeconds, fastest);
    const math::Vec2 delta(body.velocity.x * stepSeconds, (before + body.velocity.y) / 2 * stepSeconds);
    const Contacts contacts = moveBody(body, grid, delta, m_dropStepsLeft > 0);

    if (m_dropStepsLeft > 0) --m_dropStepsLeft;
    m_landed = contacts.onGround && !m_onGround;
    m_onGround = contacts.onGround;
    if (m_onGround) {
        m_canCutJump = m_fastInAir = false;
        m_airJumpsUsed = m_airDashesUsed = 0;
        if (m_dashing && m_airDash) endDash();
    } else if (m_dashing && !m_airDash) {
        m_fastInAir = true;
        endDash();
    }
    if (contacts.hitWall != 0) {
        m_fastInAir = false;
        if (m_dashing) endDash();
    }

    const bool slides = m_settings.wallSlideSpeed > 0 && !m_onGround && body.velocity.y >= 0 &&
                        contacts.hitWall != 0 && move * contacts.hitWall > 0 &&
                        hasWall(body, grid, contacts.hitWall, 1);
    if (slides) {
        m_wallSide = contacts.hitWall;
        m_slideStep = m_sliding ? m_slideStep + 1 : 0;
        m_airJumpsUsed = m_airDashesUsed = 0;
    } else if (m_sliding) {
        m_stepsSinceSlide = 0;
    }
    m_sliding = slides;
    return contacts;
}

} // namespace retronomicon::platformer

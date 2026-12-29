#pragma once

#include "retronomicon/platformer/collision.h"
#include "retronomicon/platformer/movement_settings.h"

namespace retronomicon::platformer {

/// What the player asks for during one step. Keys and buttons are translated elsewhere.
struct PlayerInput {
    float move = 0;           ///< From -1 for left to 1 for right.
    bool jumpPressed = false; ///< True only in the step in which jump goes down.
    bool jumpHeld = false;
    bool down = false;        ///< Down and jump drop through a one-way tile.
    bool dashPressed = false; ///< The three presses also last for one step only.
    bool dashHeld = false;
    bool punchPressed = false;
    bool rocketPressed = false;
};

/// Runs, jumps, dashes, slides down walls and drops a body. Call step() once per stepSeconds.
class PlayerController {
public:
    explicit PlayerController(const MovementSettings& settings = {}) : m_settings(settings) {}

    /// Applies one step of input and gravity, then moves the body through the grid.
    Contacts step(Body& body, const TileGrid& grid, const PlayerInput& input);

    /// Throws the body upwards, as after landing on an enemy.
    void bounce(Body& body);

    /// Forgets remembered input and ground contact. Call it after placing the body elsewhere.
    void reset();

    bool isOnGround() const { return m_onGround; }
    bool hasJumped() const { return m_jumped; } ///< From the ground, in the last step.
    bool hasAirJumped() const { return m_stepsSinceAirJump == 0; }
    bool hasDashed() const { return m_dashing && m_dashStep == 0; } ///< Started in the last step.
    bool hasWallJumped() const { return m_stepsSinceWallJump == 0; }
    bool isDashing() const { return m_dashing; }
    bool isLastDashInAir() const { return m_airDash; } ///< Also true during an air dash.
    bool isWallSliding() const { return m_sliding; }
    int getWallSide() const { return m_wallSide; } ///< Last slide wall, retained through release. Left is -1.
    int getWallSlideStep() const { return m_slideStep; }
    int getStepsSinceWallSlide() const { return m_stepsSinceSlide; }
    int getStepsSinceWallJump() const { return m_stepsSinceWallJump; }
    /// Where a punch goes: away from the wall while sliding.
    int getAttackFacing() const { return m_sliding ? -m_facing : m_facing; }
    int getDashStep() const { return m_dashStep; }              ///< Steps since the last dash began.
    int getStepsSinceDash() const { return m_stepsSinceDash; }  ///< Steps since it ended.
    int getStepsSinceAirJump() const { return m_stepsSinceAirJump; }
    bool hasLanded() const { return m_landed; } ///< In the last step.
    int getFacing() const { return m_facing; }  ///< -1 for left, 1 for right.

private:
    void endDash();
    int kickableWall(const Body& body, const TileGrid& grid) const;

    static constexpr int never = 1000000;

    MovementSettings m_settings;
    int m_stepsSinceGround = never;
    int m_stepsSincePress = never;
    int m_dropStepsLeft = 0;
    int m_facing = 1;
    int m_airJumpsUsed = 0;
    int m_stepsSinceAirJump = never;
    int m_stepsSinceDashPress = never;
    int m_stepsSinceDash = never;
    int m_dashStep = 0;
    bool m_dashing = false;
    bool m_fastInAir = false; ///< Left the ground in a dash.
    bool m_airDash = false;
    int m_airDashesUsed = 0;
    bool m_sliding = false;
    int m_wallSide = 0;
    int m_slideStep = 0;
    int m_stepsSinceSlide = never;
    int m_stepsSinceWallJump = never;
    int m_kickDirection = 0;
    bool m_onGround = false;
    bool m_canCutJump = false;
    bool m_jumped = false;
    bool m_landed = false;
};

} // namespace retronomicon::platformer

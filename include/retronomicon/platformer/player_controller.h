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
};

/// Runs, jumps and drops a body. Call step() once per stepSeconds.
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
    bool hasJumped() const { return m_jumped; } ///< In the last step.
    bool hasLanded() const { return m_landed; } ///< In the last step.
    int getFacing() const { return m_facing; }  ///< -1 for left, 1 for right.

private:
    static constexpr int never = 1000000;

    MovementSettings m_settings;
    int m_stepsSinceGround = never;
    int m_stepsSincePress = never;
    int m_dropStepsLeft = 0;
    int m_facing = 1;
    bool m_onGround = false;
    bool m_canCutJump = false;
    bool m_jumped = false;
    bool m_landed = false;
};

} // namespace retronomicon::platformer

#pragma once

#include "retronomicon/platformer/player_controller.h"

#include <optional>

namespace retronomicon::platformer {

/// Times are in steps and distances in pixels. The times match the pictures of the hero.
struct AttackSettings {
    int punchSteps = 16;
    int punchHitFrom = 7; ///< First step in which the glove is stretched out.
    int punchHitTo = 12;  ///< First step after that.
    int bufferSteps = 8;  ///< A press this long before the end of an attack still counts.

    int launchSteps = 16; ///< From the press until the fist leaves the hand.
    int recoilSteps = 6;
    int catchSteps = 11;

    math::Vec2 launchOffset{25, -30}; ///< From the feet, when facing right.
    math::Vec2 catchOffset{24, -30};
    float fistSpeed = 600;
    float fistRange = 224;
    int brakeSteps = 8;
    float returnSpeed = 780;
    float fistSize = 20;
};

/// The flying glove.
struct Fist {
    enum class Phase { Outbound, Brake, Return };
    math::Vec2 position; ///< Its centre.
    math::Vec2 previousPosition;
    int direction = 1; ///< Where it was launched to: -1 for left, 1 for right.
    Phase phase = Phase::Outbound;
    int phaseStep = 0;
};

/**
 * Punches and the rocket punch. The fist flies out, stops at a wall or at the end of its
 * range and returns to the hand through everything. Until then no other punch is possible.
 */
class PlayerAttack {
public:
    enum class State {
        Ready,
        Punch,
        Launch, ///< Winding up. The glove is still on the hand.
        Recoil, ///< Just launched.
        Away,   ///< The glove is flying and the player moves normally.
        Catch   ///< The glove is back.
    };

    explicit PlayerAttack(const AttackSettings& settings = {}) : m_settings(settings) {}

    /// Call this after the player has moved.
    void step(const Body& player, int facing, const TileGrid& grid, const PlayerInput& input);
    void reset() { *this = PlayerAttack(m_settings); }

    State getState() const { return m_state; }
    int getStateStep() const { return m_stateStep; } ///< 0 in the step in which the state began.
    const AttackSettings& getSettings() const { return m_settings; }

    const std::optional<Fist>& getFist() const { return m_fist; }
    /// What the fist or the punch hits, if anything.
    std::optional<Body> getFistArea() const;
    std::optional<Body> getPunchArea(const Body& player, int facing) const;

    // What happened in the last step:
    bool hasPunched() const { return m_state == State::Punch && m_stateStep == 0; }
    bool hasLaunched() const { return m_state == State::Recoil && m_stateStep == 0; }
    bool hasCaught() const { return m_state == State::Catch && m_stateStep == 0; }

private:
    void enter(State state);
    void moveFist(const Body& player, int facing, const TileGrid& grid);

    static constexpr int never = 1000000;
    AttackSettings m_settings;
    State m_state = State::Ready;
    int m_stateStep = 0;
    int m_stepsSincePunch = never;
    int m_stepsSinceRocket = never;
    std::optional<Fist> m_fist;
};

} // namespace retronomicon::platformer

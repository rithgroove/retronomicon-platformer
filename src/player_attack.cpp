#include "retronomicon/platformer/player_attack.h"

#include <algorithm>
#include <cmath>

namespace retronomicon::platformer {

void PlayerAttack::enter(State state) {
    m_state = state;
    m_stateStep = 0;
}

void PlayerAttack::step(const Body& player, int facing, const TileGrid& grid, const PlayerInput& input) {
    m_stepsSincePunch = input.punchPressed ? 0 : std::min(m_stepsSincePunch + 1, never);
    m_stepsSinceRocket = input.rocketPressed ? 0 : std::min(m_stepsSinceRocket + 1, never);
    ++m_stateStep;
    if (m_fist) moveFist(player, facing, grid);

    switch (m_state) {
        case State::Punch:
            if (m_stateStep >= m_settings.punchSteps) enter(State::Ready);
            break;
        case State::Launch:
            if (m_stateStep < m_settings.launchSteps) break;
            enter(State::Recoil);
            m_fist = Fist{};
            m_fist->direction = facing;
            m_fist->position = {player.position.x + facing * m_settings.launchOffset.x,
                                player.position.y + m_settings.launchOffset.y};
            m_fist->previousPosition = m_fist->position;
            break;
        case State::Recoil:
            if (m_stateStep >= m_settings.recoilSteps) enter(State::Away);
            break;
        case State::Catch:
            if (m_stateStep >= m_settings.catchSteps) enter(State::Ready);
            break;
        case State::Ready:
        case State::Away: break;
    }
    // Catching the glove does not hold up the next attack.
    if (m_state != State::Ready && m_state != State::Catch) return;
    if (m_state == State::Catch && m_stateStep == 0) return;
    if (m_stepsSinceRocket <= m_settings.bufferSteps) {
        enter(State::Launch);
    } else if (m_stepsSincePunch <= m_settings.bufferSteps) {
        enter(State::Punch);
    } else {
        return;
    }
    m_stepsSincePunch = m_stepsSinceRocket = never;
}

void PlayerAttack::moveFist(const Body& player, int facing, const TileGrid& grid) {
    Fist& fist = *m_fist;
    fist.previousPosition = fist.position;
    ++fist.phaseStep;
    const auto next = [&](Fist::Phase phase) {
        fist.phase = phase;
        fist.phaseStep = 0;
    };
    if (fist.phase == Fist::Phase::Outbound) {
        const float distance = m_settings.fistSpeed * stepSeconds;
        const float half = m_settings.fistSize / 2;
        Body body{{fist.position.x, fist.position.y + half}, {0, 0}, m_settings.fistSize, m_settings.fistSize};
        const auto contacts = moveBody(body, grid, {fist.direction * distance, 0}, true);
        fist.position.x = body.position.x;
        if (contacts.hitWall != 0 || (fist.phaseStep + 1) * distance >= m_settings.fistRange) next(Fist::Phase::Brake);
    } else if (fist.phase == Fist::Phase::Brake) {
        if (fist.phaseStep >= m_settings.brakeSteps) next(Fist::Phase::Return);
    } else {
        const math::Vec2 hand(player.position.x + facing * m_settings.catchOffset.x,
                              player.position.y + m_settings.catchOffset.y);
        const float x = hand.x - fist.position.x, y = hand.y - fist.position.y;
        const float distance = std::sqrt(x * x + y * y);
        // Always faster than the player, however long the chase.
        const float reach = (m_settings.returnSpeed + 10 * fist.phaseStep) * stepSeconds;
        if (distance <= reach) {
            m_fist.reset();
            enter(State::Catch);
        } else {
            fist.position = {fist.position.x + x / distance * reach, fist.position.y + y / distance * reach};
        }
    }
}

std::optional<Body> PlayerAttack::getFistArea() const {
    if (!m_fist) return std::nullopt;
    const float size = m_settings.fistSize;
    // Cover the whole way of the last step, so that nothing is skipped.
    const float width = std::abs(m_fist->position.x - m_fist->previousPosition.x) + size;
    const float height = std::abs(m_fist->position.y - m_fist->previousPosition.y) + size;
    const float x = (m_fist->position.x + m_fist->previousPosition.x) / 2;
    const float y = (m_fist->position.y + m_fist->previousPosition.y) / 2;
    return Body{{x, y + height / 2}, {0, 0}, width, height};
}

std::optional<Body> PlayerAttack::getPunchArea(const Body& player, int facing) const {
    if (m_state != State::Punch || m_stateStep < m_settings.punchHitFrom || m_stateStep >= m_settings.punchHitTo) {
        return std::nullopt;
    }
    // From the body to a little beyond the glove, and low enough for small enemies.
    constexpr float reach = 40, height = 34;
    return Body{{player.position.x + facing * reach / 2, player.position.y - 6}, {0, 0}, reach, height};
}

} // namespace retronomicon::platformer

#include "retronomicon/platformer/platformer_world.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace retronomicon::platformer {
namespace {

constexpr float playerWidth = 20, playerHeight = 40;
constexpr float enemySize = 24, enemySpeed = 60;
constexpr float coinSize = 16;
// Tall enough that a full jump on level ground cannot miss it.
constexpr float checkpointHeight = 128;
constexpr float exitHeight = 64;
// Spikes hurt in a smaller area than they are drawn in, so near misses are forgiven.
constexpr float hazardSideInset = 6, hazardTopInset = 12;

bool overlaps(const Body& a, const Body& b) {
    return a.left() < b.right() && b.left() < a.right() && a.top() < b.bottom() && b.top() < a.bottom();
}

Body area(const math::Vec2& feet, float width, float height) {
    return {feet, {0, 0}, width, height};
}

} // namespace

PlatformerWorld::PlatformerWorld(Level level, const MovementSettings& settings)
    : m_level(std::move(level)), m_settings(settings), m_controller(settings),
      m_player(area(m_level.start, playerWidth, playerHeight)), m_previousPlayer(m_level.start),
      m_checkpointsReached(m_level.checkpoints.size(), false) {
    const float half = m_level.grid.getTileSize() / 2.0f;
    for (const auto& feet : m_level.coins) m_coins.push_back({{feet.x, feet.y - half}});
    placeEnemies();
}

void PlatformerWorld::placeEnemies() {
    m_enemies.clear();
    for (const auto& feet : m_level.enemies) {
        m_enemies.push_back({area(feet, enemySize, enemySize), feet});
    }
}

const std::vector<Event>& PlatformerWorld::step(const PlayerInput& input) {
    m_events.clear();
    if (m_completed) return m_events;
    ++m_steps;

    m_previousPlayer = m_player.position;
    m_controller.step(m_player, m_level.grid, input);
    if (m_controller.hasJumped()) emit(EventType::Jumped, m_previousPlayer);
    if (m_controller.hasAirJumped()) emit(EventType::AirJumped, m_previousPlayer);
    if (m_controller.hasWallJumped()) emit(EventType::WallJumped, m_previousPlayer);
    if (m_controller.hasDashed()) emit(EventType::Dashed, m_previousPlayer);
    if (m_controller.hasLanded()) emit(EventType::Landed, m_player.position);
    for (auto& enemy : m_enemies) {
        if (enemy.alive) moveEnemy(enemy);
    }
    m_attack.step(m_player, m_controller.getAttackFacing(), m_level.grid, input);
    if (m_attack.hasPunched()) emit(EventType::Punched, m_player.position);
    if (m_attack.hasLaunched()) emit(EventType::RocketLaunched, m_attack.getFist()->position);
    if (m_attack.hasCaught()) emit(EventType::GloveCaught, m_player.position);
    hitEnemies();

    // Dangers come first: nobody can die and finish in the same step.
    const float levelBottom = static_cast<float>(m_level.grid.getRows() * m_level.grid.getTileSize());
    if (m_player.top() > levelBottom || touchesHazard() || !meetsEnemies()) {
        die();
        return m_events;
    }

    for (auto& coin : m_coins) {
        const Body body = area({coin.position.x, coin.position.y + coinSize / 2}, coinSize, coinSize);
        if (coin.collected || !overlaps(m_player, body)) continue;
        coin.collected = true;
        ++m_collectedCoins;
        emit(EventType::CoinCollected, coin.position);
    }
    const float tile = static_cast<float>(m_level.grid.getTileSize());
    for (std::size_t i = 0; i < m_level.checkpoints.size(); ++i) {
        const auto& feet = m_level.checkpoints[i];
        if (m_checkpointsReached[i] || !overlaps(m_player, area(feet, tile, checkpointHeight))) continue;
        m_checkpointsReached[i] = true;
        m_checkpoint = static_cast<int>(i);
        emit(EventType::CheckpointReached, feet);
    }
    if (overlaps(m_player, area(m_level.exit, tile, exitHeight))) {
        m_completed = true;
        emit(EventType::LevelCompleted, m_level.exit);
    }
    return m_events;
}

void PlatformerWorld::moveEnemy(Enemy& enemy) {
    Body& body = enemy.body;
    enemy.previousPosition = body.position;
    body.velocity.y = std::min(body.velocity.y + m_settings.gravity * stepSeconds, m_settings.maxFallSpeed);

    const float size = static_cast<float>(m_level.grid.getTileSize());
    // True if the next step in that direction stays on ground and off spikes.
    const auto isSafe = [&](int direction) {
        const float edge = (direction < 0 ? body.left() : body.right()) + direction * enemySpeed * stepSeconds;
        const int column = static_cast<int>(direction < 0 ? std::floor(edge / size) : std::ceil(edge / size) - 1);
        const int row = static_cast<int>(std::floor(body.bottom() / size));
        const Tile floor = m_level.grid.at(column, row);
        return (floor == Tile::Solid || floor == Tile::OneWay) && m_level.grid.at(column, row - 1) != Tile::Hazard;
    };

    // Fall straight down until there is ground to walk on.
    Body probe = body;
    float distance = 0;
    if (moveBody(probe, m_level.grid, {0, 1}).onGround) {
        if (!isSafe(enemy.direction)) enemy.direction = -enemy.direction;
        if (isSafe(enemy.direction)) distance = enemy.direction * enemySpeed * stepSeconds;
    }
    const auto contacts = moveBody(body, m_level.grid, {distance, body.velocity.y * stepSeconds});
    if (contacts.hitWall != 0) enemy.direction = -contacts.hitWall;
    if (body.top() > m_level.grid.getRows() * size) enemy.alive = false;
}

bool PlatformerWorld::touchesHazard() const {
    const float size = static_cast<float>(m_level.grid.getTileSize());
    for (int row = static_cast<int>(std::floor(m_player.top() / size)); row * size < m_player.bottom(); ++row) {
        for (int column = static_cast<int>(std::floor(m_player.left() / size)); column * size < m_player.right(); ++column) {
            if (m_level.grid.at(column, row) != Tile::Hazard) continue;
            const Body spikes = area({(column + 0.5f) * size, (row + 1) * size},
                                     size - 2 * hazardSideInset, size - hazardTopInset);
            if (overlaps(m_player, spikes)) return true;
        }
    }
    return false;
}

void PlatformerWorld::hitEnemies() {
    const auto punch = m_attack.getPunchArea(m_player, m_controller.getAttackFacing());
    const auto fist = m_attack.getFistArea();
    for (auto& enemy : m_enemies) {
        if (!enemy.alive) continue;
        if ((punch && overlaps(*punch, enemy.body)) || (fist && overlaps(*fist, enemy.body))) {
            enemy.alive = false;
            emit(EventType::EnemyDefeated, enemy.body.position);
        }
    }
}

bool PlatformerWorld::meetsEnemies() {
    // Read this first, because defeating an enemy changes the player's speed.
    const bool falling = m_player.position.y > m_previousPlayer.y;
    for (auto& enemy : m_enemies) {
        if (!enemy.alive || !overlaps(m_player, enemy.body)) continue;
        const float middle = enemy.previousPosition.y - enemy.body.height / 2;
        if (!falling || m_previousPlayer.y >= middle) return false;
        enemy.alive = false;
        m_controller.bounce(m_player);
        emit(EventType::EnemyDefeated, enemy.body.position);
    }
    return true;
}

void PlatformerWorld::die() {
    emit(EventType::Died, m_player.position);
    ++m_deaths;
    m_player.position = m_checkpoint < 0 ? m_level.start : m_level.checkpoints[m_checkpoint];
    m_player.velocity = {0, 0};
    m_previousPlayer = m_player.position;
    m_controller.reset();
    m_attack.reset();
    // Enemies return too, so none can wait at the checkpoint. Coins stay collected.
    placeEnemies();
}

} // namespace retronomicon::platformer

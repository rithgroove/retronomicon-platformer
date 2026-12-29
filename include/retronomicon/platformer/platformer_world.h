#pragma once

#include "retronomicon/platformer/level.h"
#include "retronomicon/platformer/player_attack.h"
#include "retronomicon/platformer/player_controller.h"

#include <vector>

namespace retronomicon::platformer {

enum class EventType {
    Jumped, AirJumped, WallJumped, Dashed, Landed, Punched, RocketLaunched, GloveCaught,
    CoinCollected, EnemyDefeated, CheckpointReached, Died, LevelCompleted
};

/// Something that happened in a step, for sounds and effects.
struct Event {
    EventType type;
    math::Vec2 position;
};

struct Enemy {
    Body body;
    math::Vec2 previousPosition; ///< Before the last step.
    int direction = -1;          ///< -1 for left, 1 for right.
    bool alive = true;
};

struct Coin {
    math::Vec2 position; ///< Centre of the coin.
    bool collected = false;
};

/**
 * The rules of one level: the player, enemies, coins, checkpoints and exit.
 * It knows nothing about images, sound or keys. The same input always gives the same result.
 */
class PlatformerWorld {
public:
    explicit PlatformerWorld(Level level, const MovementSettings& settings = {});

    /// Advances by stepSeconds and returns what happened. Does nothing once completed.
    const std::vector<Event>& step(const PlayerInput& input);

    const Level& getLevel() const { return m_level; }
    const Body& getPlayer() const { return m_player; }
    /// Before the last step. Equal to the current position after returning to a checkpoint.
    const math::Vec2& getPreviousPlayerPosition() const { return m_previousPlayer; }
    const PlayerController& getController() const { return m_controller; }
    const PlayerAttack& getAttack() const { return m_attack; }

    /// Collected coins and defeated enemies stay in these lists, so indices never change.
    const std::vector<Coin>& getCoins() const { return m_coins; }
    const std::vector<Enemy>& getEnemies() const { return m_enemies; }

    int getCollectedCoins() const { return m_collectedCoins; }
    int getDeaths() const { return m_deaths; }
    /// Index of the last checkpoint reached, or -1.
    int getCheckpoint() const { return m_checkpoint; }
    float getTime() const { return static_cast<float>(m_steps) * stepSeconds; }
    bool isCompleted() const { return m_completed; }

private:
    void emit(EventType type, const math::Vec2& position) { m_events.push_back({type, position}); }
    void placeEnemies();
    void moveEnemy(Enemy& enemy);
    bool touchesHazard() const;
    void hitEnemies();
    bool meetsEnemies(); ///< Returns false if an enemy got the player.
    void die();

    Level m_level;
    MovementSettings m_settings;
    PlayerController m_controller;
    PlayerAttack m_attack;
    Body m_player;
    math::Vec2 m_previousPlayer;
    std::vector<Enemy> m_enemies;
    std::vector<Coin> m_coins;
    std::vector<bool> m_checkpointsReached;
    std::vector<Event> m_events;
    int m_checkpoint = -1;
    int m_collectedCoins = 0;
    int m_deaths = 0;
    int m_steps = 0;
    bool m_completed = false;
};

} // namespace retronomicon::platformer

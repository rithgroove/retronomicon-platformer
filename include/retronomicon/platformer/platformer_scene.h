#pragma once

#include "retronomicon/platformer/camera_follow.h"
#include "retronomicon/platformer/platformer_world.h"
#include "retronomicon/platformer/sprite_catalog.h"

#include "retronomicon/asset/font_asset.h"
#include "retronomicon/component/animation_component.h"
#include "retronomicon/component/menu_list_component.h"
#include "retronomicon/component/sprite_component.h"
#include "retronomicon/component/text_label_component.h"
#include "retronomicon/component/transform_component.h"
#include "retronomicon/engine/game_engine.h"
#include "retronomicon/graphics/color.h"
#include "retronomicon/manager/texture_manager.h"
#include "retronomicon/scene/scene.h"

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace retronomicon::platformer {

struct PlatformerStyle {
    std::shared_ptr<asset::FontAsset> font;
    std::map<EventType, std::string> sounds; ///< Sound files. Events without one are silent.
    MovementSettings movement;
    int margin = 16;  ///< Gap between the counters and the screen.
    int padding = 22; ///< Gap between the text and its panel.
    graphics::Color textColor = graphics::Color::White();
    graphics::Color selectedColor = graphics::Color(1.0f, 0.85f, 0.4f, 1.0f);
};

/// Binds the actions of PlatformerScene and its menus to the keyboard and a gamepad.
/// Controls changes the keys of the moves afterwards.
void bindPlatformerActions(input::InputMap& map);

/**
 * Plays a level on screen. The rules are in PlatformerWorld, which this scene advances in
 * fixed steps, so the game plays the same at every frame rate.
 *
 * The punches need the action pictures of the sprite catalog and are off without them.
 * Every start begins the level again. A missing sound prints a diagnostic and is skipped.
 */
class PlatformerScene : public scene::Scene {
public:
    /**
     * @param root Folder that the paths of the level and the sounds start from.
     *
     * Throws std::runtime_error if the sprite catalog or one of its images cannot be used.
     */
    PlatformerScene(std::shared_ptr<engine::GameEngine> engine,
                    std::shared_ptr<manager::TextureManager> textures,
                    Level level, PlatformerStyle style, std::string root = ".");

    /// Called once per visit, after the end of the level or when the player leaves.
    void setOnClosed(std::function<void()> callback) { m_onClosed = std::move(callback); }

    void start() override;
    void update(float dt) override;
    void shutdown() override;

    /// The level in play, or nullptr when the scene is not running.
    const PlatformerWorld* getWorld() const { return m_world ? &*m_world : nullptr; }
    bool isPaused() const { return m_pauseMenu != nullptr; }

private:
    using EntityPtr = std::shared_ptr<entity::Entity>;

    /// An entity that shows frames of a sheet.
    struct Actor {
        EntityPtr entity;
        std::shared_ptr<component::TransformComponent> transform;
        std::shared_ptr<component::AnimationComponent> animation;
        std::shared_ptr<component::SpriteComponent> sprite;
        math::Vec2 foot; ///< As a share of the frame size.

        void place(const math::Vec2& position, bool faceLeft = false);
        void show(const std::string& clip);
    };

    Actor addActor(const SpriteSheet& sheet, const std::string& clip);
    void advance(float dt, const input::InputState& input);
    void handleEvents(const std::vector<Event>& events);
    void placeActors(float progress);
    void placeHero(float progress);
    void showHero(Actor& pose, const std::string& clip);
    void updateCounters();
    void showPauseMenu();
    void showResult();
    void hideOverlay();
    void close();

    /// Shows a centered panel with one label for each line and returns the labels.
    std::vector<std::shared_ptr<component::TextLabelComponent>> addPanel(const std::vector<std::string>& lines);
    std::shared_ptr<component::TextLabelComponent> addLabel(const EntityPtr& parent, float x, float y);
    std::string resolve(const std::string& path) const;

    std::weak_ptr<engine::GameEngine> m_engine; // The engine owns the scenes.
    std::shared_ptr<manager::TextureManager> m_textures;
    Level m_level;
    PlatformerStyle m_style;
    std::string m_root;
    SpriteCatalog m_sprites;
    std::function<void()> m_onClosed;

    std::optional<PlatformerWorld> m_world;
    std::optional<CameraFollow> m_follow;
    float m_unusedTime = 0;      // Not yet covered by a step
    float m_resultTime = 0;      // Since the end of the level
    PlayerInput m_pressed;       // Presses are remembered until a step has used them

    Actor m_hero;
    /// The other sheets of the hero, of which one or none is visible instead of m_hero.
    struct ActionActors {
        Actor dash, airDash, wallSlide, doubleJump, punch, rocketPunch, gloveAway, fist;
        std::optional<Actor> wallRocketPunch;
    };
    std::optional<ActionActors> m_actions;
    std::vector<Actor*> heroPoses(); ///< Every sheet of the hero except the first.
    std::vector<Actor> m_enemies;
    std::vector<Actor> m_coins;
    std::vector<Actor> m_checkpoints;
    std::shared_ptr<component::TransformComponent> m_camera;
    std::shared_ptr<component::TextLabelComponent> m_coinLabel;
    std::shared_ptr<component::TextLabelComponent> m_timeLabel;
    EntityPtr m_overlay;
    std::shared_ptr<component::MenuListComponent> m_pauseMenu;
};

} // namespace retronomicon::platformer

#include "retronomicon/platformer/platformer_scene.h"

#include "retronomicon/platformer/controls.h"
#include "retronomicon/animation/animation_clip.h"
#include "retronomicon/asset/text_layout.h"
#include "retronomicon/component/bound_component.h"
#include "retronomicon/component/camera_component.h"
#include "retronomicon/component/nine_slice_panel_component.h"
#include "retronomicon/component/screen_space_component.h"
#include "retronomicon/platformer/tilemap_component.h"
#include "retronomicon/system/animation_system.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <utility>

namespace retronomicon::platformer {
namespace {

using namespace retronomicon::component;
using retronomicon::entity::Entity;

constexpr int maxStepsPerFrame = 5;
constexpr float resultDelay = 0.5f; // So that the last jump does not dismiss the result
constexpr float rowSpacing = 1.6f;  // Rows of a panel, in line heights

std::string clock(float seconds) {
    const int whole = static_cast<int>(seconds);
    const std::string rest = std::to_string(whole % 60);
    return std::to_string(whole / 60) + (rest.size() == 1 ? ":0" : ":") + rest;
}

math::Vec2 between(const math::Vec2& from, const math::Vec2& to, float progress) {
    // Whole pixels, like the camera, so that both move together.
    return {std::round(from.x + (to.x - from.x) * progress), std::round(from.y + (to.y - from.y) * progress)};
}

} // namespace

void bindPlatformerActions(input::InputMap& map) {
    using input::Key;
    map.bindMenuActions(); // Also binds "down", which drops through platforms.
    for (const Key key : {Key::Left, Key::A, Key::PadLeft}) map.bindAction(key, "left");
    for (const Key key : {Key::Right, Key::D, Key::PadRight}) map.bindAction(key, "right");
    for (const Key key : {Key::Escape, Key::PadStart}) map.bindAction(key, "pause");
    Controls{}.bind(map);
}

PlatformerScene::PlatformerScene(std::shared_ptr<engine::GameEngine> engine,
                                 std::shared_ptr<manager::TextureManager> textures,
                                 Level level, PlatformerStyle style, std::string root)
    : Scene("PlatformerScene")
    , m_engine(engine)
    , m_textures(std::move(textures))
    , m_level(std::move(level))
    , m_style(std::move(style))
    , m_root(std::move(root))
    , m_sprites(SpriteCatalog::loadFromFile(resolve(m_level.sprites), m_level.grid.getTileSize())) {
    if (!m_style.font) throw std::runtime_error("PlatformerScene needs a font");
}

void PlatformerScene::start() {
    const auto engine = m_engine.lock();
    if (!engine) return;
    const auto* server = engine->getRenderingServer();
    const math::Vec2 view(server->getWidth(), server->getHeight());
    m_world.emplace(m_level, m_style.movement);
    m_unusedTime = m_resultTime = 0;
    m_pressed = {};

    // Children draw in this order.
    for (const auto& background : m_sprites.backgrounds) {
        auto entity = std::make_shared<Entity>("background");
        addChildEntity(entity);
        entity->addComponent<BackgroundComponent>(m_textures->createTexture(background.image), background.scroll);
    }
    auto tiles = std::make_shared<Entity>("tiles");
    addChildEntity(tiles);
    tiles->addComponent<TilemapComponent>(m_level.grid, m_sprites.tiles,
                                          m_textures->createTexture(m_sprites.tiles.image));
    addActor(m_sprites.exit, "idle").place(m_level.exit);
    for (const auto& position : m_level.checkpoints) {
        m_checkpoints.push_back(addActor(m_sprites.checkpoint, "idle"));
        m_checkpoints.back().place(position);
    }
    for (const auto& coin : m_world->getCoins()) {
        m_coins.push_back(addActor(m_sprites.coin, "spin"));
        m_coins.back().place(coin.position);
    }
    for (std::size_t i = 0; i < m_world->getEnemies().size(); ++i) {
        m_enemies.push_back(addActor(m_sprites.enemy, "walk"));
    }
    m_hero = addActor(m_sprites.hero, "idle");
    if (const auto& sprites = m_sprites.actions) {
        m_actions = ActionActors{addActor(sprites->dash.sheet, "0"), addActor(sprites->airDash.sheet, "0"),
                                 addActor(sprites->wallSlide.sheet, "0"), addActor(sprites->doubleJump.sheet, "0"),
                                 addActor(sprites->punch.sheet, "0"), addActor(sprites->rocketPunch.sheet, "0"),
                                 addActor(sprites->gloveAway, "idle"), addActor(sprites->fist, "outbound"), std::nullopt};
        if (sprites->wallRocketPunch) m_actions->wallRocketPunch = addActor(*sprites->wallRocketPunch, "0");
    }

    auto camera = std::make_shared<Entity>("camera");
    addChildEntity(camera);
    m_camera = camera->addComponent<TransformComponent>();
    camera->addComponent<CameraComponent>();
    const float tile = static_cast<float>(m_level.grid.getTileSize());
    m_follow.emplace(math::Vec2(m_level.grid.getColumns() * tile, m_level.grid.getRows() * tile), view);

    auto screen = std::make_shared<Entity>("screen");
    addChildEntity(screen);
    screen->addComponent<ScreenSpaceComponent>();
    m_coinLabel = addLabel(screen, m_style.margin, m_style.margin);
    m_timeLabel = addLabel(screen, view.x - m_style.margin, m_style.margin);
    m_overlay = std::make_shared<Entity>("overlay");
    screen->addChildEntity(m_overlay);

    addSystem(std::make_unique<system::AnimationSystem>());
    Scene::start();
    m_isActive = true;
    m_follow->snap(m_world->getPlayer().position, m_world->getController().getFacing());
    placeActors(1);
    const auto look = m_follow->getPosition();
    m_camera->setPosition(look.x, look.y);
    updateCounters();

    if (const auto audio = engine->getAudioPlayer()) {
        for (const auto& [event, path] : m_style.sounds) {
            if (!audio->loadSoundEffect(path, resolve(path))) {
                std::cerr << "[PlatformerScene] Cannot load " << resolve(path) << '\n';
            }
        }
        if (!m_level.music.empty()) audio->playMusic(resolve(m_level.music));
    }
}

void PlatformerScene::shutdown() {
    if (m_world && !m_level.music.empty()) {
        if (const auto engine = m_engine.lock(); engine && engine->getAudioPlayer()) {
            engine->getAudioPlayer()->stopMusic();
        }
    }
    m_world.reset();
    m_follow.reset();
    m_hero = {};
    m_actions.reset();
    m_enemies.clear();
    m_coins.clear();
    m_checkpoints.clear();
    m_camera.reset();
    m_coinLabel.reset();
    m_timeLabel.reset();
    m_pauseMenu.reset();
    m_overlay.reset();
    Scene::shutdown();
}

void PlatformerScene::update(float dt) {
    const auto engine = m_engine.lock();
    if (!engine || !m_world) return;
    if (const auto audio = engine->getAudioPlayer()) audio->update();
    const auto input = engine->getInputState();
    const auto pressed = [&](const char* action) { return input->wasActionJustPressed(action); };

    if (const auto menu = m_pauseMenu) {
        if (pressed("up")) menu->selectPrevious();
        if (pressed("down")) menu->selectNext();
        if (pressed("pause") || pressed("cancel")) {
            hideOverlay();
        } else if (pressed("confirm")) {
            switch (menu->getSelected()) {
                case 0: hideOverlay(); break;
                case 1: reset(); break;
                default: close(); break;
            }
        }
        return;
    }
    if (m_world->isCompleted()) {
        Scene::update(dt);
        m_resultTime += dt;
        if (m_resultTime > resultDelay && (pressed("confirm") || pressed("jump"))) close();
        return;
    }
    if (pressed("pause")) {
        showPauseMenu();
        return;
    }
    advance(dt, *input);
    Scene::update(dt);
    placeActors(m_unusedTime / stepSeconds);
    const auto& player = *m_hero.transform;
    m_follow->update({player.getX(), player.getY()}, m_world->getController().getFacing(), dt);
    const auto look = m_follow->getPosition();
    m_camera->setPosition(look.x, look.y);
    updateCounters();
    if (m_world->isCompleted()) showResult();
}

void PlatformerScene::advance(float dt, const input::InputState& state) {
    const auto remember = [&](bool& press, const char* action) {
        press = press || state.wasActionJustPressed(action);
    };
    remember(m_pressed.jumpPressed, "jump");
    remember(m_pressed.dashPressed, "dash");
    if (m_actions) {
        remember(m_pressed.punchPressed, "punch");
        remember(m_pressed.rocketPressed, "rocket");
    }
    PlayerInput input = m_pressed;
    input.move = float(state.isActionActive("right")) - float(state.isActionActive("left"));
    input.jumpHeld = state.isActionActive("jump");
    input.dashHeld = state.isActionActive("dash");
    input.down = state.isActionActive("down");

    m_unusedTime += std::max(dt, 0.0f);
    int steps = static_cast<int>(m_unusedTime / stepSeconds);
    if (steps > maxStepsPerFrame) {
        // After a stall the game continues where it was instead of catching up.
        steps = maxStepsPerFrame;
        m_unusedTime = steps * stepSeconds;
    }
    for (int i = 0; i < steps; ++i) {
        handleEvents(m_world->step(input));
        input.jumpPressed = input.dashPressed = input.punchPressed = input.rocketPressed = false;
        m_pressed = {};
    }
    m_unusedTime = std::max(0.0f, m_unusedTime - steps * stepSeconds);
}

void PlatformerScene::handleEvents(const std::vector<Event>& events) {
    const auto engine = m_engine.lock();
    const auto audio = engine ? engine->getAudioPlayer() : nullptr;
    for (const auto& event : events) {
        if (event.type == EventType::Died) {
            m_follow->snap(m_world->getPlayer().position, m_world->getController().getFacing());
        }
        const auto sound = m_style.sounds.find(event.type);
        if (audio && sound != m_style.sounds.end()) audio->playSoundEffect(sound->second);
    }
}

void PlatformerScene::placeActors(float progress) {
    placeHero(progress);

    const auto& enemies = m_world->getEnemies();
    for (std::size_t i = 0; i < enemies.size(); ++i) {
        const auto& enemy = enemies[i];
        m_enemies[i].place(between(enemy.previousPosition, enemy.body.position, progress), enemy.direction < 0);
        enemy.alive ? m_enemies[i].entity->setVisible() : m_enemies[i].entity->setInvisible();
    }
    const auto& coins = m_world->getCoins();
    for (std::size_t i = 0; i < coins.size(); ++i) {
        if (coins[i].collected) m_coins[i].entity->setInvisible();
    }
    for (std::size_t i = 0; i < m_checkpoints.size(); ++i) {
        m_checkpoints[i].show(static_cast<int>(i) == m_world->getCheckpoint() ? "active" : "idle");
    }
}

void PlatformerScene::placeHero(float progress) {
    const auto& body = m_world->getPlayer();
    const auto& controller = m_world->getController();
    const auto position = between(m_world->getPreviousPlayerPosition(), body.position, progress);
    const bool left = controller.getFacing() < 0;
    m_hero.place(position, left);
    const bool still = std::abs(body.velocity.x) <= 10;
    const char* clip = !controller.isOnGround() ? (body.velocity.y < 0 ? "jump" : "fall") : still ? "idle" : "run";
    if (!m_actions) {
        m_hero.show(clip);
        return;
    }

    const auto& sprites = *m_sprites.actions;
    const auto& attack = m_world->getAttack();
    const auto& fist = attack.getFist();
    for (Actor* pose : heroPoses()) pose->place(position, left);
    // Keep the bracing side fixed during release, even if the stick has already turned.
    const int wallSide = controller.getWallSide();
    m_actions->wallSlide.place(position, sprites.wallFacesAway ? wallSide > 0 : wallSide < 0);
    // Punches go away from a wall.
    const bool attackLeft = controller.getAttackFacing() < 0;
    m_actions->punch.place(position, attackLeft);
    m_actions->rocketPunch.place(position, attackLeft);
    const bool wallShot = controller.isWallSliding() && m_actions->wallRocketPunch.has_value();
    if (wallShot) m_actions->wallRocketPunch->place(position, attackLeft);
    if (fist) {
        m_actions->fist.entity->setVisible();
        m_actions->fist.place(between(fist->previousPosition, fist->position, progress), fist->direction < 0);
        m_actions->fist.show(fist->phase == Fist::Phase::Outbound ? "outbound"
                             : fist->phase == Fist::Phase::Brake  ? "brake" : "return");
    } else {
        m_actions->fist.entity->setInvisible();
    }

    using State = PlayerAttack::State;
    const int step = attack.getStateStep();
    const bool standing = controller.isOnGround() && still;
    const auto rocket = [&](int frame) {
        showHero(wallShot ? *m_actions->wallRocketPunch : m_actions->rocketPunch, std::to_string(frame));
    };
    switch (attack.getState()) {
        case State::Punch: return showHero(m_actions->punch, std::to_string(sprites.punch.frameAt(step)));
        case State::Launch: return rocket(std::min(sprites.rocketPunch.frameAt(step), sprites.rocketLaunch - 1));
        case State::Recoil:
            return rocket(std::min(sprites.rocketPunch.frameAt(sprites.rocketPunch.startOf(sprites.rocketLaunch) + step),
                                   sprites.rocketWait - 1));
        case State::Catch:
            if (standing || wallShot) {
                return rocket(sprites.rocketPunch.frameAt(sprites.rocketPunch.startOf(sprites.rocketAttached) + step));
            }
            break;
        case State::Away:
            if ((standing || wallShot) && fist) {
                const bool near = std::abs(fist->position.x - body.position.x) < 90 && fist->phase == Fist::Phase::Return;
                // Keep the glove-free slide moving until she reaches for the returning fist.
                if (wallShot && !near && step >= sprites.rocketPunch.ticks[sprites.rocketWait]) break;
                return rocket(near ? sprites.rocketCatchReady : sprites.rocketWait);
            }
            break;
        case State::Ready: break;
    }

    // The newest move wins where the end of one overlaps the next.
    const std::string glove = fist ? "away" : "";
    const auto show = [&](Actor& pose, int frame) { showHero(pose, glove + std::to_string(frame)); };
    const bool inAir = !controller.isOnGround();
    if (controller.isWallSliding()) {
        return show(m_actions->wallSlide, sprites.wallSlide.frameDuring(controller.getWallSlideStep()));
    }
    const bool airDash = controller.isLastDashInAir();
    const auto& dash = airDash ? sprites.airDash : sprites.dash;
    Actor& dashPose = airDash ? m_actions->airDash : m_actions->dash;
    if (controller.isDashing()) return show(dashPose, dash.frameDuring(controller.getDashStep()));
    const int sinceJump = std::min(controller.getStepsSinceAirJump(), controller.getStepsSinceWallJump());
    if (airDash ? inAir && controller.getStepsSinceDash() < sinceJump : standing) {
        const int frame = dash.frameAfter(controller.getStepsSinceDash());
        if (frame >= 0) return show(dashPose, frame);
    }
    if (inAir && controller.getStepsSinceWallSlide() < sinceJump) {
        const int frame = sprites.wallSlide.frameAfter(controller.getStepsSinceWallSlide());
        if (frame >= 0) return show(m_actions->wallSlide, frame);
    }

    const int airStep = controller.getStepsSinceAirJump();
    if (!controller.isOnGround() && airStep < controller.getStepsSinceWallJump() && airStep < sprites.doubleJump.length()) {
        return showHero(fist ? m_actions->gloveAway : m_actions->doubleJump,
                        std::to_string(sprites.doubleJump.frameAt(airStep)));
    }
    showHero(fist ? m_actions->gloveAway : m_hero, clip);
}

std::vector<PlatformerScene::Actor*> PlatformerScene::heroPoses() {
    auto& a = *m_actions;
    std::vector<Actor*> poses{&a.dash, &a.airDash, &a.wallSlide, &a.doubleJump, &a.punch,
                              &a.rocketPunch, &a.gloveAway, a.wallRocketPunch ? &*a.wallRocketPunch : nullptr};
    if (!a.wallRocketPunch) poses.pop_back();
    return poses;
}

void PlatformerScene::showHero(Actor& pose, const std::string& clip) {
    m_hero.entity->setInvisible();
    for (Actor* other : heroPoses()) other->entity->setInvisible();
    pose.entity->setVisible();
    pose.show(clip);
}

void PlatformerScene::updateCounters() {
    const auto set = [](TextLabelComponent& label, const std::string& text) {
        if (label.getText() != text) label.setText(text);
    };
    set(*m_coinLabel, "Coins " + std::to_string(m_world->getCollectedCoins()) + "/" +
                          std::to_string(m_world->getCoins().size()));
    set(*m_timeLabel, clock(m_world->getTime()));
    m_timeLabel->getOwner()->getComponent<TransformComponent>()->setPosition(
        m_follow->getViewSize().x - m_style.margin -
            asset::layoutText(*m_style.font, m_timeLabel->getText(), 0, 0).width,
        m_style.margin);
    m_timeLabel->getOwner()->getComponent<TransformComponent>()->setAnchor(0, 0);
}

void PlatformerScene::showPauseMenu() {
    m_pressed = {};
    const auto labels = addPanel({"Continue", "Start again", "Leave"});
    // The menu of an earlier pause is still there.
    m_pauseMenu = m_overlay->getComponent<MenuListComponent>();
    if (!m_pauseMenu) m_pauseMenu = m_overlay->addComponent<MenuListComponent>();
    m_pauseMenu->clear();
    m_pauseMenu->setColors(std::make_shared<graphics::Color>(m_style.textColor),
                           std::make_shared<graphics::Color>(m_style.selectedColor));
    for (const auto& label : labels) m_pauseMenu->addItem(label);
    m_pauseMenu->select(0);
}

void PlatformerScene::showResult() {
    addPanel({"Level complete!",
              "Coins  " + std::to_string(m_world->getCollectedCoins()) + "/" + std::to_string(m_world->getCoins().size()),
              "Falls  " + std::to_string(m_world->getDeaths()),
              "Time   " + clock(m_world->getTime())});
}

void PlatformerScene::hideOverlay() {
    m_pauseMenu.reset();
    for (const auto& child : m_overlay->getChildren()) m_overlay->removeChildEntity(child);
}

void PlatformerScene::close() {
    hideOverlay();
    // Copy the callback, because it may replace itself.
    const auto callback = m_onClosed;
    shutdown();
    if (callback) callback();
}

PlatformerScene::Actor PlatformerScene::addActor(const SpriteSheet& sheet, const std::string& clip) {
    Actor actor;
    actor.entity = std::make_shared<Entity>("actor");
    addChildEntity(actor.entity);
    actor.foot = {sheet.foot.x / sheet.frameWidth, sheet.foot.y / sheet.frameHeight};
    actor.transform = actor.entity->addComponent<TransformComponent>();
    // A clip counts its own frames, so every actor needs its own.
    std::map<std::string, std::shared_ptr<animation::AnimationClip>> clips;
    for (const auto& [name, row] : sheet.clips) {
        std::vector<animation::AnimationFrame> frames;
        for (int i = 0; i < row.frames; ++i) {
            frames.emplace_back((row.column + i) * sheet.frameWidth, row.row * sheet.frameHeight,
                                sheet.frameWidth, sheet.frameHeight, row.frameSeconds);
        }
        clips[name] = std::make_shared<animation::AnimationClip>(frames, name, true);
    }
    actor.animation = actor.entity->addComponent<AnimationComponent>(clips.at(clip));
    for (const auto& [name, frames] : clips) actor.animation->addClip(frames);
    actor.sprite = actor.entity->addComponent<SpriteComponent>(sheet.image);
    actor.sprite->generateTexture(m_textures);
    return actor;
}

void PlatformerScene::Actor::place(const math::Vec2& position, bool faceLeft) {
    transform->setPosition(position.x, position.y);
    // The foot moves to the other side of a mirrored picture.
    transform->setAnchor(faceLeft ? 1 - foot.x : foot.x, foot.y);
    sprite->setFlipX(faceLeft);
}

void PlatformerScene::Actor::show(const std::string& clip) {
    if (animation->getCurrentStateName() != clip) animation->restartClip(clip);
}

std::vector<std::shared_ptr<TextLabelComponent>> PlatformerScene::addPanel(const std::vector<std::string>& lines) {
    hideOverlay();
    float textWidth = 0;
    for (const auto& line : lines) {
        textWidth = std::max(textWidth, asset::layoutText(*m_style.font, line, 0, 0).width);
    }
    const float row = asset::layoutText(*m_style.font, " ", 0, 0).height * rowSpacing;
    const int width = static_cast<int>(std::ceil(textWidth)) + 2 * m_style.padding;
    const int height = static_cast<int>(std::ceil(row * lines.size())) + 2 * m_style.padding;
    const auto view = m_follow->getViewSize();

    auto panel = std::make_shared<Entity>("panel");
    m_overlay->addChildEntity(panel);
    panel->addComponent<TransformComponent>(std::round((view.x - width) / 2), std::round((view.y - height) / 2))
        ->setAnchor(0, 0);
    panel->addComponent<BoundComponent>(width, height);
    auto image = panel->addComponent<NineSlicePanelComponent>(m_sprites.panel);
    const int border = m_sprites.panelBorder;
    image->setSlices(border, border, border, border);
    image->setSize(width, height);
    image->generateTexture(m_textures);

    std::vector<std::shared_ptr<TextLabelComponent>> labels;
    for (const auto& line : lines) {
        labels.push_back(addLabel(panel, m_style.padding, m_style.padding + row * labels.size()));
        labels.back()->setText(line);
    }
    panel->start();
    return labels;
}

std::shared_ptr<TextLabelComponent> PlatformerScene::addLabel(const EntityPtr& parent, float x, float y) {
    auto entity = std::make_shared<Entity>("label");
    parent->addChildEntity(entity);
    entity->addComponent<TransformComponent>(x, y)->setAnchor(0, 0);
    auto label = entity->addComponent<TextLabelComponent>(m_style.font,
                                                          std::make_shared<graphics::Color>(m_style.textColor));
    label->generateTexture(m_textures);
    return label;
}

std::string PlatformerScene::resolve(const std::string& path) const {
    return (std::filesystem::path(m_root) / path).string();
}

} // namespace retronomicon::platformer

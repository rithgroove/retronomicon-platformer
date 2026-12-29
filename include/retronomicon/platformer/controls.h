#pragma once

#include "retronomicon/input/input_map.h"
#include "retronomicon/input/key.h"

#include <array>
#include <cstddef>
#include <string>
#include <vector>

namespace retronomicon::platformer {

/**
 * The keys and gamepad buttons of the moves, which the player may change.
 *
 * Directions, pause and the menus stay as they are, so no choice can lock the player out.
 * Every move always has at least one key and one button.
 */
class Controls {
public:
    enum Move : std::size_t { Jump, Dash, Punch, Rocket, moveCount };

    Controls(); ///< The usual keys.

    const std::vector<input::Key>& getKeys(Move move) const { return m_keys[move]; }

    /// Whether a move can use this key: not a direction, a pause key or a mouse button.
    static bool isAllowed(input::Key key);

    /**
     * Give a move this key instead of its others on the same device, keyboard or gamepad.
     * A move that loses its only key to it gets the old one in exchange.
     *
     * @return False if the key is not allowed.
     */
    bool assign(Move move, input::Key key);

    /// Replace the keys of the moves in a map.
    void bind(input::InputMap& map) const;

    /// Both throw std::runtime_error. Loading refuses a file that would leave a move without keys.
    static Controls load(const std::string& path);
    void save(const std::string& path) const;

    bool operator==(const Controls& other) const { return m_keys == other.m_keys; }

private:
    std::array<std::vector<input::Key>, moveCount> m_keys;
};

} // namespace retronomicon::platformer

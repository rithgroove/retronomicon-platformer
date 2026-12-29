#include "retronomicon/platformer/controls.h"

#include "retronomicon/input/key_name.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <set>
#include <stdexcept>

namespace retronomicon::platformer {
using input::Key;

namespace {
// Names of the actions in the input map and of the entries in the file.
constexpr std::array<const char*, Controls::moveCount> actions{"jump", "dash", "punch", "rocket"};

bool hasKeyFor(const std::vector<Key>& keys, bool gamepad) {
    return std::any_of(keys.begin(), keys.end(), [&](Key key) { return input::isGamepadKey(key) == gamepad; });
}
} // namespace

Controls::Controls()
    : m_keys{{{Key::Space, Key::Z, Key::PadA},
              {Key::LeftShift, Key::V, Key::PadB, Key::PadR1},
              {Key::X, Key::PadY},
              {Key::C, Key::PadX}}} {}

bool Controls::isAllowed(Key key) {
    switch (key) {
        case Key::Unknown: case Key::Count:
        case Key::Up: case Key::Down: case Key::Left: case Key::Right: case Key::A: case Key::D:
        case Key::PadUp: case Key::PadDown: case Key::PadLeft: case Key::PadRight:
        case Key::Escape: case Key::PadStart: case Key::PadMenu:
        case Key::MouseLeft: case Key::MouseRight: case Key::MouseMiddle:
            return false;
        default:
            return true;
    }
}

bool Controls::assign(Move move, Key key) {
    if (!isAllowed(key)) return false;
    const bool gamepad = input::isGamepadKey(key);
    auto& keys = m_keys[move];
    const Key old = *std::find_if(keys.begin(), keys.end(),
                                  [&](Key each) { return input::isGamepadKey(each) == gamepad; });
    for (auto& other : m_keys) {
        const auto taken = std::find(other.begin(), other.end(), key);
        if (&other == &keys || taken == other.end()) continue;
        other.erase(taken);
        if (!hasKeyFor(other, gamepad)) other.push_back(old);
    }
    keys.erase(std::remove_if(keys.begin(), keys.end(),
                              [&](Key each) { return input::isGamepadKey(each) == gamepad; }), keys.end());
    keys.push_back(key);
    return true;
}

void Controls::bind(input::InputMap& map) const {
    for (std::size_t move = 0; move < moveCount; ++move) {
        map.unbindAction(actions[move]);
        for (const Key key : m_keys[move]) map.bindAction(key, actions[move]);
    }
}

Controls Controls::load(const std::string& path) {
    const auto fail = [&](const std::string& message) { throw std::runtime_error(path + ": " + message); };
    std::ifstream file(path);
    if (!file) fail("cannot be read");
    const auto data = nlohmann::json::parse(file, nullptr, false);
    if (!data.is_object()) fail("is not valid JSON");

    Controls controls;
    std::set<Key> used;
    for (std::size_t move = 0; move < moveCount; ++move) {
        auto& keys = controls.m_keys[move];
        keys.clear();
        const auto names = data.find(actions[move]);
        if (names == data.end() || !names->is_array()) fail(std::string("has no keys for ") + actions[move]);
        for (const auto& name : *names) {
            const Key key = name.is_string() ? input::keyFromName(name.get<std::string>()) : Key::Unknown;
            if (!isAllowed(key)) fail(name.dump() + " cannot be used");
            if (!used.insert(key).second) fail(name.dump() + " is used twice");
            keys.push_back(key);
        }
        if (!hasKeyFor(keys, false) || !hasKeyFor(keys, true)) {
            fail(std::string(actions[move]) + " needs a key and a gamepad button");
        }
    }
    return controls;
}

void Controls::save(const std::string& path) const {
    auto data = nlohmann::ordered_json::object();
    for (std::size_t move = 0; move < moveCount; ++move) {
        for (const Key key : m_keys[move]) data[actions[move]].push_back(input::keyName(key));
    }
    // Written beside the old file first, so that a crash cannot leave half of one.
    const std::string next = path + ".new";
    {
        std::ofstream file(next);
        file << data.dump(4) << '\n';
        file.close();
        if (!file) throw std::runtime_error(path + ": cannot be written");
    }
    std::error_code error;
    std::filesystem::rename(next, path, error);
    if (error) throw std::runtime_error(path + ": " + error.message());
}

} // namespace retronomicon::platformer

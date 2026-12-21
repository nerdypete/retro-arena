/// @file BootScript.cpp
/// @brief Boot-script CSV parsing.
#include "BootScript.hpp"

#include <exception>
#include <utility>

#include "libretro.h"

namespace {
    /// Strips leading and trailing whitespace.
    std::string trim(const std::string& s) {
        const auto first = s.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return "";
        const auto last = s.find_last_not_of(" \t\r\n");
        return s.substr(first, last - first + 1);
    }

    /// Parses a positive frame count; rejects trailing junk like `"5x"`.
    bool parse_frames(const std::string& text, int& frames) {
        try {
            size_t used = 0;
            const int value = std::stoi(text, &used);
            if (used != text.size() || value <= 0) return false;
            frames = value;
            return true;
        } catch (const std::exception&) {  // not a number, or too big for int
            return false;
        }
    }
}  // namespace

bool parse_buttons(const std::string& text, uint16_t& mask) {
    static const std::pair<const char*, unsigned> names[] = {
        {"B", RETRO_DEVICE_ID_JOYPAD_B},           {"Y", RETRO_DEVICE_ID_JOYPAD_Y},
        {"SELECT", RETRO_DEVICE_ID_JOYPAD_SELECT}, {"START", RETRO_DEVICE_ID_JOYPAD_START},
        {"UP", RETRO_DEVICE_ID_JOYPAD_UP},         {"DOWN", RETRO_DEVICE_ID_JOYPAD_DOWN},
        {"LEFT", RETRO_DEVICE_ID_JOYPAD_LEFT},     {"RIGHT", RETRO_DEVICE_ID_JOYPAD_RIGHT},
        {"A", RETRO_DEVICE_ID_JOYPAD_A},           {"X", RETRO_DEVICE_ID_JOYPAD_X},
        {"L", RETRO_DEVICE_ID_JOYPAD_L},           {"R", RETRO_DEVICE_ID_JOYPAD_R},
    };

    uint16_t result = 0;
    size_t start = 0;
    while (true) {
        // Split by hand (not getline) so an empty last name, as in "A+", is caught.
        const size_t plus = text.find('+', start);
        const std::string name = trim(text.substr(start, plus - start));

        if (name != "NONE") {
            bool found = false;
            for (const auto& [n, id] : names) {
                if (name == n) { result |= 1u << id; found = true; break; }
            }
            if (!found) return false;
        }

        if (plus == std::string::npos) break;
        start = plus + 1;
    }
    mask = result;
    return true;
}

bool parse_boot_script(std::istream& in, std::vector<ButtonPress>& out, std::string& error) {
    std::vector<ButtonPress> presses;
    std::string line;
    int line_no = 0;
    while (std::getline(in, line)) {
        ++line_no;
        line = trim(line);
        if (line.empty() || line[0] == '#' || line == "buttons,frames") continue;

        const auto comma = line.find(',');
        ButtonPress p;
        const bool ok = comma != std::string::npos &&
                        parse_buttons(line.substr(0, comma), p.buttons) &&
                        parse_frames(trim(line.substr(comma + 1)), p.frames);
        if (!ok) {
            error = "line " + std::to_string(line_no) + ": bad row '" + line +
                    "' (expected buttons,frames)";
            return false;
        }
        presses.push_back(p);
    }
    out = std::move(presses);
    return true;
}

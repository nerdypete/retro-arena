/// @file BootScript.hpp
/// @brief Parses boot-sequence CSV files (rows of `buttons,frames`).
///
/// Pure functions with no emulator, so they can be tested with plain strings.
/// The file format is described in data/zelda_boot.csv.
#pragma once
#include <cstdint>
#include <istream>
#include <string>
#include <vector>

/// @brief One row of a boot script: hold @ref buttons for @ref frames frames.
struct ButtonPress {
    uint16_t buttons = 0;  ///< Bitmask of `1 << RETRO_DEVICE_ID_JOYPAD_*`; 0 = no buttons.
    int frames = 0;        ///< How many frames to hold them (> 0).

    /// Field-by-field comparison (lets tests use EXPECT_EQ).
    bool operator==(const ButtonPress& o) const {
        return buttons == o.buttons && frames == o.frames;
    }
};

/// @brief Parses a '+'-joined list of button names into a button mask.
///
/// Names: `B Y SELECT START UP DOWN LEFT RIGHT A X L R`, plus `NONE` (no
/// buttons). Case-sensitive; whitespace around each name is ignored.
/// @param text  For example `"A+B"`, `"START"` or `"NONE"`.
/// @param[out] mask The bitmask, set only on success.
/// @return false on an unknown or empty name (e.g. `"JUMP"`, `"A+"`).
bool parse_buttons(const std::string& text, uint16_t& mask);

/// @brief Parses a whole boot script.
///
/// Each data row is `buttons,frames`. Blank lines, lines starting with `#`
/// and the header row `buttons,frames` are skipped. Every row is checked, so
/// a bad file never yields a partial result.
/// @param in        The CSV text.
/// @param[out] out  The presses in order; replaced only on success.
/// @param[out] error On failure, `line N: bad row '...' (expected buttons,frames)`.
/// @return false on the first malformed row.
bool parse_boot_script(std::istream& in, std::vector<ButtonPress>& out, std::string& error);

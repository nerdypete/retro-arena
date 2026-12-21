/// @file RamField.hpp
/// @brief A named address in NES system RAM.
#pragma once
#include <cstdint>

/// @brief A named byte of NES RAM (e.g. ZeldaRam::LEVEL), or a table of
/// @ref count bytes, one per slot (e.g. ZeldaRam::OBJ_TYPE).
///
/// Used as a constexpr constant, so addresses live in one place and carry a
/// name (for debugging, RAM watchers, feature vectors). Read with
/// ZeldaGame::read(), which rejects a slot outside 0..count-1.
struct RamField {
    const char* name;   ///< Short identifier, e.g. `"level"`.
    uint16_t address;   ///< Address in system RAM (0x0000..0x07FF) of slot 0.
    uint8_t count = 1;  ///< Number of slots; valid slots are 0..count-1.
};

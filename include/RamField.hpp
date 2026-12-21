/// @file RamField.hpp
/// @brief A named address in NES system RAM.
#pragma once
#include <cstdint>

/// @brief One named byte of NES RAM, e.g. ZeldaRam::LEVEL.
///
/// Used as a constexpr constant, so addresses live in one place and carry a
/// name (for debugging, RAM watchers, feature vectors). Read with
/// ZeldaGame::read() or NesCore::peek_ram(field.address).
struct RamField {
    const char* name;  ///< Short identifier, e.g. `"level"`.
    uint16_t address;  ///< Address in system RAM (0x0000..0x07FF).
};

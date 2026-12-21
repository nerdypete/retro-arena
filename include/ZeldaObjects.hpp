/// @file ZeldaObjects.hpp
/// @brief Names and categories for Zelda object type IDs.
#pragma once
#include <cstdint>

/// @brief Names and categories for the object type IDs in ZeldaRam::OBJ_TYPE.
namespace ZeldaObjects {
    /// @param id Object type ID from ZeldaRam::OBJ_TYPE.
    /// @return Display name for an enemy ID, or nullptr for unknown / non-enemy IDs.
    /// @note Names from 0x0D on are unverified; see docs/zelda-ram-map.md.
    const char* enemy_name(uint8_t id);
    /// @param id Object type ID from ZeldaRam::OBJ_TYPE.
    /// @return Display name for a projectile ID, or nullptr if unknown.
    const char* projectile_name(uint8_t id);

    /// @param id Object type ID from ZeldaRam::OBJ_TYPE.
    /// @return true if @p id is a known enemy (enemy_name() isn't nullptr).
    bool is_enemy(uint8_t id);
    /// @param id Object type ID from ZeldaRam::OBJ_TYPE.
    /// @return true if @p id is a projectile: a named one, or any ID in 0x3A..0x5F.
    bool is_projectile(uint8_t id);
}

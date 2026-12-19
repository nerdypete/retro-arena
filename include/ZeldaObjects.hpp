#pragma once
#include <cstdint>

/// @brief Names and categories for the object type IDs in ZeldaRam::OBJ_TYPE.
namespace ZeldaObjects {
    /// @return Display name for an enemy ID, or nullptr for unknown / non-enemy IDs.
    const char* enemy_name(uint8_t id);
    /// @return Display name for a projectile ID, or nullptr if unknown.
    const char* projectile_name(uint8_t id);

    /// @return true if @p id is a known enemy.
    bool is_enemy(uint8_t id);
    /// @return true if @p id is a projectile: a named one, or any ID in 0x3A..0x5F.
    bool is_projectile(uint8_t id);
}

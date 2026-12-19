#pragma once
#include "RamField.hpp"
namespace ZeldaRam {
    /// @name Zelda RAM addresses
    /// Verified against this ROM by playing until death.
    /// @{
    constexpr RamField LEVEL        = {"level",      0x0010};  ///< 0 = overworld, 1..9 = dungeon
    constexpr RamField GAME_MODE    = {"game_mode",  0x0012};  ///< 0x05 = normal play, 0x11 = dying
    constexpr RamField SCREEN       = {"screen",     0x00EB};  ///< Current screen within the level
    constexpr RamField HEARTS       = {"hearts",     0x066F};  ///< hi nibble: containers-1, lo nibble: full hearts
    constexpr RamField PARTIAL      = {"partial",           0x0670};  ///< 0x00 empty, 0x01-0x7F half, 0x80-0xF
    constexpr RamField X            = {"x",          0x0070};  ///< Link's X coordinate on screen
    constexpr RamField Y            = {"y",          0x0084};  ///< Link's Y coordinate on screen
    constexpr RamField DIR          = {"dir",        0x0098};  ///< Link's Direction on screen
    constexpr RamField SWORD        = {"sword",      0x0657};  ///< Link's Sword ??? 
    constexpr RamField BOMBS        = {"bombs",      0x0658};  ///< Link's BOMB(s) count
    constexpr RamField RUPEES       = {"rupees",     0x066D};  ///< Link's RUPEE(s) count
    constexpr RamField KEYS         = {"keys",       0x066E};  ///< Link's KEY(s) count
    /// @}

    /// @name Object tables
    /// One byte per object slot: read address + slot. Slot 0 is Link, so
    /// OBJ_X / OBJ_Y / OBJ_DIR at slot 0 are the same bytes as X / Y / DIR.
    /// @{
    constexpr RamField OBJ_TYPE     = {"obj_type",   0x034F};  ///< Object type ID; 0 = empty slot
    constexpr RamField OBJ_X        = {"obj_x",      0x0070};  ///< Object X coordinate on screen
    constexpr RamField OBJ_Y        = {"obj_y",      0x0084};  ///< Object Y coordinate on screen
    constexpr RamField OBJ_DIR      = {"obj_dir",    0x0098};  ///< Object direction
    constexpr uint8_t  FIRST_OBJ_SLOT = 1;   ///< First enemy/projectile slot
    constexpr uint8_t  LAST_OBJ_SLOT  = 10;  ///< Last enemy/projectile slot
    /// @}
}

struct ModeField {
    const char *name;
    uint8_t mode;
};

namespace ZeldaMode {
    constexpr ModeField    NORMAL      = {"normal",0x05};   ///< NORMAL value while Link is fine
    constexpr ModeField    DYING  = {"dying",0x11};    ///< GAME_MODE value while Link dies
}

const uint8_t PARTIAL_HEART = 0x7F;
const uint8_t FULL_HEART    = 0xFF;
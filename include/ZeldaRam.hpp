#pragma once
#include "RamField.hpp"
namespace ZeldaRam {
    /// @name Zelda RAM addresses
    /// Verified against this ROM by playing until death.
    /// @{
    static constexpr RamField LEVEL        = {"level",      0x0010};  ///< 0 = overworld, 1..9 = dungeon
    static constexpr RamField GAME_MODE    = {"game_mode",  0x0012};  ///< 0x05 = normal play, 0x11 = dying
    static constexpr RamField SCREEN       = {"screen",     0x00EB};  ///< Current screen within the level
    static constexpr RamField HEARTS       = {"hearts",     0x066F};  ///< hi nibble: containers-1, lo nibble: full hearts
    static constexpr RamField PARTIAL      = {"partial",           0x0670};  ///< 0x00 empty, 0x01-0x7F half, 0x80-0xFF full

    static constexpr RamField X            = {"x",          0x0070};  ///< Link's X coordinate on screen
    static constexpr RamField Y            = {"y",          0x0084};  ///< Link's Y coordinate on screen
    static constexpr RamField DIR          = {"dir",        0x0098};  ///< Link's Direction on screen
    static constexpr RamField SWORD        = {"sword",      0x0657};  ///< Link's Sword ??? 
    static constexpr RamField BOMBS        = {"bombs",      0x0658};  ///< Link's BOMB(s) count
    static constexpr RamField RUPEES       = {"rubees",     0x066D};  ///< Link's RUPEE(s) count
    static constexpr RamField KEYS         = {"keys",       0x066E};  ///< Link's KEY(s) count
    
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
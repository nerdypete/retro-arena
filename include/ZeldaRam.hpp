/// @file ZeldaRam.hpp
/// @brief The Zelda RAM addresses, game-mode values and health constants.
/// @see docs/zelda-ram-map.md for how well each address is verified.
#pragma once
#include "RamField.hpp"
#include <cstdint>

/// @brief RAM addresses that ZeldaGame reads, as RamField constants.
namespace ZeldaRam {
    /// @name Zelda RAM addresses
    /// Only GAME_MODE, HEARTS and PARTIAL are verified against this ROM (by
    /// playing until death); the rest are observed or unverified.
    /// @{
    constexpr RamField LEVEL        = {"level",      0x0010};  ///< 0 = overworld, 1..9 = dungeon
    constexpr RamField GAME_MODE    = {"game_mode",  0x0012};  ///< 0x05 = normal play, 0x11 = dying
    constexpr RamField SCREEN       = {"screen",     0x00EB};  ///< Current screen within the level
    constexpr RamField HEARTS       = {"hearts",     0x066F};  ///< hi nibble: containers-1, lo nibble: full hearts
    constexpr RamField PARTIAL      = {"partial",    0x0670};  ///< Extra heart: 0x00 empty, 0x01-0x7F half, 0x80-0xFF full
    constexpr RamField X            = {"x",          0x0070};  ///< Link's X coordinate on screen
    constexpr RamField Y            = {"y",          0x0084};  ///< Link's Y coordinate on screen
    constexpr RamField DIR          = {"dir",        0x0098};  ///< Link's facing direction (1 right, 2 left, 4 down, 8 up)
    constexpr RamField SWORD        = {"sword",      0x0657};  ///< Sword level (unverified)
    constexpr RamField BOMBS        = {"bombs",      0x0658};  ///< Bomb count
    constexpr RamField RUPEES       = {"rupees",     0x066D};  ///< Rupee count
    constexpr RamField KEYS         = {"keys",       0x066E};  ///< Key count
    /// @}

    /// @name Object tables
    /// One byte per object slot: read address + slot. Slot 0 is Link, so
    /// OBJ_X / OBJ_Y / OBJ_DIR at slot 0 are the same bytes as X / Y / DIR.
    /// Each table has OBJ_SLOTS entries: slot 0 (Link) plus slots 1..10.
    /// @{
    constexpr uint8_t  FIRST_OBJ_SLOT = 1;   ///< First enemy/projectile slot
    constexpr uint8_t  LAST_OBJ_SLOT  = 10;  ///< Last enemy/projectile slot
    constexpr uint8_t  OBJ_SLOTS = LAST_OBJ_SLOT + 1;  ///< Slots per table, counting Link's slot 0 (= 11)

    constexpr RamField OBJ_TYPE     = {"obj_type",   0x034F, OBJ_SLOTS};  ///< Object type ID; 0 = empty slot
    constexpr RamField OBJ_X        = {"obj_x",      0x0070, OBJ_SLOTS};  ///< Object X coordinate on screen
    constexpr RamField OBJ_Y        = {"obj_y",      0x0084, OBJ_SLOTS};  ///< Object Y coordinate on screen
    constexpr RamField OBJ_DIR      = {"obj_dir",    0x0098, OBJ_SLOTS};  ///< Object direction
    /// @}
}

/// @brief A named value of ZeldaRam::GAME_MODE.
struct ModeField {
    const char *name;  ///< Short identifier, e.g. `"dying"`.
    uint8_t mode;      ///< The GAME_MODE byte.
};

/// @brief Known values of ZeldaRam::GAME_MODE.
namespace ZeldaMode {
    constexpr ModeField    NORMAL      = {"normal",0x05};   ///< GAME_MODE value during normal play
    constexpr ModeField    DYING  = {"dying",0x11};    ///< GAME_MODE value while Link dies
}

/// @name ZeldaRam::PARTIAL values written by ZeldaGame::encode_health()
/// @{
const uint8_t PARTIAL_HEART = 0x7F;  ///< Extra heart is half full.
const uint8_t FULL_HEART    = 0xFF;  ///< Extra heart is full.
/// @}
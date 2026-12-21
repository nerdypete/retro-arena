/// @file ZeldaObjects.cpp
/// @brief The enemy and projectile name tables.
#include "../include/ZeldaObjects.hpp"

//TODO: Move this to a map
const char* ZeldaObjects::enemy_name(uint8_t id) {
    switch (id) {
        case 0x01: return "Lynel (Blue)";
        case 0x02: return "Lynel (Red)";
        case 0x03: return "Moblin (Blue)";
        case 0x04: return "Moblin (Red)";
        case 0x05: return "Goriya (Blue)";
        case 0x06: return "Goriya (Red)";
        case 0x07:
        case 0x08: return "Octorok (Red)";
        case 0x09:
        case 0x0A: return "Octorok (Blue)";
        case 0x0B: return "Darknut (Red)";
        case 0x0C: return "Darknut (Blue)";
        case 0x0D:
        case 0x0E: return "Vire";
        case 0x0F: return "River Zora";
        case 0x10: return "Zol";
        case 0x11: return "Gel";
        case 0x12: return "Leever (Red)";
        case 0x13: return "Leever (Blue)";
        case 0x14: return "Wizzrobe (Red)";
        case 0x15: return "Wizzrobe (Blue)";
        case 0x16: return "Like Like";
        case 0x18: return "Peahat";
        case 0x19: return "Bubble";
        case 0x1A: return "Rope";
        case 0x1B: return "Tektite (Red)";
        case 0x1C: return "Tektite (Blue)";
        case 0x1D: return "Gibdo";
        case 0x1E: return "Pols Voice";
        case 0x1F: return "Stalfos";
        case 0x20: return "Keese";
        case 0x23: return "Wallmaster";
        case 0x24: return "Blade Trap";
        default:   return nullptr; // Non-enemy or unknown ID
    }
}

// Make this its own thing like with ZeldaRam
const char* ZeldaObjects::projectile_name(uint8_t id) {
    
    switch (id) {
        case 0x3A: return "Bomb";
        case 0x3B: return "Arrow";
        case 0x3C: return "Boomerang";
        case 0x3D: return "Magic Boomerang";
        case 0x3E: return "Octorok Rock";
        case 0x3F: return "Moblin Spear";
        case 0x40: return "Enemy Boomerang";
        case 0x41: return "Fireball";
        case 0x42: return "Magic Wave";
        case 0x43: return "Sword Beam";
        case 0x58:
        case 0x59: return "Octorok Rock";
        case 0x64: return "Link Sword";
        default:   return nullptr; // Falls back to "Obj 0xXX" in on_tick()
    }
}

bool ZeldaObjects::is_enemy(uint8_t id) {
    return enemy_name(id) != nullptr;
}

bool ZeldaObjects::is_projectile(uint8_t id) {
    return projectile_name(id) != nullptr || (id >= 0x3A && id <= 0x5F);
}

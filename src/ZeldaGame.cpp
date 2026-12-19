#include "ZeldaGame.hpp"
#include "NesCore.hpp"
#include "ZeldaRam.hpp"
#include "libretro.h"

#include <cstdint>
#include <fstream>
#include <iostream>
#include <algorithm>

//TODO: Move this to a map
const char* ZeldaGame::enemy_name(uint8_t id) {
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
//TODO: Clean this up
ZeldaGame::ZeldaHudState ZeldaGame::hud_state() const {

    ZeldaHudState s{};
    const uint8_t* ram = core_.system_ram();
    if (!ram || core_.system_ram_size() < 0x0700) return s;

    s.mode       = ram[ZeldaRam::GAME_MODE.address]; //ram[RAM_GAME_MODE];
    s.screen     = ram[ZeldaRam::SCREEN.address];
    s.level      = ram[ZeldaRam::LEVEL.address];
    s.x          = ram[ZeldaRam::X.address];
    s.y          = ram[ZeldaRam::Y.address];
    s.dir        = ram[ZeldaRam::DIR.address];
    s.sword      = ram[ZeldaRam::SWORD.address];
    s.bombs      = ram[ZeldaRam::BOMBS.address];
    s.rubees     = ram[ZeldaRam::RUPEES.address];
    s.keys       = ram[ZeldaRam::KEYS.address];

    const HealthInfo hi = get_health();
    s.health_halves = hi.current_halves;
    s.max_health_halves = hi.max_halves;

    s.in_dungeon = (ram[ZeldaRam::LEVEL.address] != 0);


    s.enemy_count = 0;
    s.proj_count = 0;
    //TODO: make these simple lookups. not magic masks here
    for (uint8_t i = 1; i <= 10; ++i) {
        uint8_t id = ram[0x034F + i];
        if (id == 0) continue;

        if (enemy_name(id) != nullptr) {
            if (s.enemy_count < static_cast<int>(s.enemies.size())) {
                s.enemies[s.enemy_count++] = {
                    i, id, ram[0x0070 + i], ram[0x0084 + i], ram[0x0098 + i]
                };
            }
        } else if (proj_name(id) != nullptr || (id >= 0x3A && id <= 0x5F)) {
            if (s.proj_count < static_cast<int>(s.projectiles.size())) {
                s.projectiles[s.proj_count++] = {
                    i, id, ram[0x0070 + i], ram[0x0084 + i], ram[0x0098 + i]
                };
            }
        }
    }

    
    
    return s;
}

// Make this its own thing like with ZeldaRam
const char* ZeldaGame::proj_name(uint8_t id) {
    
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

// TODO: I'm sure there is some refactoring for this init 
bool ZeldaGame::init(const std::string& core_path,
                     const std::string& rom_path,
                     const std::string& state_path) {
    if (!core_.init(core_path)) {
        return false;
    }

    std::ifstream file(rom_path, std::ios::binary | std::ios::ate);
    if (!file) {
        std::cerr << "Cannot open ROM: " << rom_path << "\n";
        return false;
    }
    rom_data_.resize(file.tellg());
    file.seekg(0);
    file.read(reinterpret_cast<char*>(rom_data_.data()), rom_data_.size());

    retro_game_info info{rom_path.c_str(), rom_data_.data(), rom_data_.size(), nullptr};
    if (!core_.load_game(&info)) {
        std::cerr << "Failed to load ROM\n";
        return false;
    }

    std::ifstream state_in(state_path, std::ios::binary | std::ios::ate);
    if (state_in) {
        start_state_.resize(state_in.tellg());
        state_in.seekg(0);
        state_in.read(reinterpret_cast<char*>(start_state_.data()), start_state_.size());
        if (!core_.unserialize(start_state_.data(), start_state_.size())) {
            std::cerr << "Save state " << state_path << " is invalid; re-running boot sequence\n";
            start_state_.clear();
        }
    }

    if (start_state_.empty()) {
        run_boot_sequence();
        start_state_.resize(core_.serialize_size());
        if (!core_.serialize(start_state_.data(), start_state_.size())) {
            std::cerr << "Failed to serialize start state\n";
            return false;
        }
        std::ofstream(state_path, std::ios::binary)
            .write(reinterpret_cast<const char*>(start_state_.data()), start_state_.size());
    }

    reset();
    return true;
}



float ZeldaGame::compute_reward() {
    float reward = 0.0f;

    const int health = get_health_halves();
    reward += static_cast<float>(health - prev_health_);
    prev_health_ = health;

    // Only count a screen once play has resumed there Normal Mode, so the
    // scroll transition between screens doesn't count as a visit.
    
    if (get_game_mode() == ZeldaMode::NORMAL.mode) {
        const size_t key = screen_key(); 
        if (!visited_.test(key)) {
            visited_.set(key);
            reward += 1.0f;
        }
    }

    return reward;
}

bool ZeldaGame::is_done() const {
    return (get_game_mode() == ZeldaMode::DYING.mode); 
}

void ZeldaGame::run_boot_sequence() {
    // Fast-forward boot sequence (realtime = false)
    core_.run_frames(0, 180, false);
    core_.run_frames(1 << RETRO_DEVICE_ID_JOYPAD_START, 5, false);
    core_.run_frames(0, 60, false);

    core_.run_frames(1 << RETRO_DEVICE_ID_JOYPAD_START, 5, false);
    core_.run_frames(0, 45, false);
    core_.run_frames(1 << RETRO_DEVICE_ID_JOYPAD_A, 5, false);
    core_.run_frames(0, 15, false);
    core_.run_frames(1 << RETRO_DEVICE_ID_JOYPAD_START, 5, false);
    core_.run_frames(0, 45, false);

    for (int i = 0; i < 3; ++i) {
        core_.run_frames(1 << RETRO_DEVICE_ID_JOYPAD_SELECT, 5, false);
        core_.run_frames(0, 45, false);
    }

    core_.run_frames(1 << RETRO_DEVICE_ID_JOYPAD_START, 5, false);
    core_.run_frames(0, 120, false);
    core_.run_frames(1 << RETRO_DEVICE_ID_JOYPAD_START, 5, false);
    core_.run_frames(0, 120, false);
}


void ZeldaGame::reset() {
    core_.unserialize(start_state_.data(), start_state_.size());
    // Run 1 frame so width(), height(), and frame() are populated
    core_.set_render(true);
    core_.run_frames(0, 1, false);

    visited_.reset();
    
    prev_health_ = get_health_halves();

    visited_.set(screen_key());
}

std::size_t ZeldaGame::screen_key() const {
    return static_cast<std::size_t>(get_level() % 10) * 256 + get_screen();
}

ZeldaGame::StepResult ZeldaGame::step(uint16_t buttons, int frames) {
    StepResult r;
    core_.set_buttons(buttons);
    for (int i = 0; i < frames; ++i) {
        core_.set_render(render_ && i == frames - 1);
        core_.run();
        r.reward += compute_reward();
        if (is_done()) {
            r.done = true;
            break;
        }
    }
    return r;
}

int ZeldaGame::get_health_halves() const {
    return get_health().current_halves;
}

int ZeldaGame::get_max_health_halves() const {
    return get_health().max_halves;
}

int ZeldaGame::partial_to_halves(uint8_t partial){
    if(partial == 0x00) return 0;       // empty
    if(partial < 0x80)  return 1;       // half
    else return 2;                      // full
}

ZeldaGame::HealthInfo ZeldaGame::decode_health(uint8_t hearts, uint8_t partial) {
    const int containers  = high_nibble(hearts) + 1;
    const int full_hearts = low_nibble(hearts);
                             
    return {
        full_hearts * 2 + partial_to_halves(partial), 
        containers * 2
    };
}
static uint8_t halves_to_partial(int halves_in_heart) {
    if (halves_in_heart <= 0) return 0x00;
    if (halves_in_heart == 1) return PARTIAL_HEART;   // 0x7F
    return FULL_HEART;                                // 0xFF
}

ZeldaGame::RawHealthBytes ZeldaGame::encode_health(int halves) {
    if (halves <= 0) {
        return {0x00, 0x00};
    }

    // The game stores the last heart in the partial byte, even when that heart
    // is full. So 3 full hearts are stored as 2 full + one heart with 0xFF.
    const int full_hearts   = (halves - 1) / 2;
    const int current_heart = halves - full_hearts * 2;   // always 1 or 2

    return {
        .hearts_low = static_cast<uint8_t>(full_hearts),
        .partial    = halves_to_partial(current_heart),
    };
}


// Utility Functions
int ZeldaGame::high_nibble(uint8_t value){
        
    return ((value >> 4) & 0x0F);
}

int ZeldaGame::low_nibble(uint8_t value) {
    return value & 0x0F;
}


//‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡
//‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡                                               ‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡
//‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡   TOUCHES MEMORY THERE BE DRAGONS BELOW HERE  ‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡
//‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡                                               ‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡
//‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡‡

int ZeldaGame::get_level() const{
    return core_.peek_ram(ZeldaRam::LEVEL.address);
}

int ZeldaGame::get_screen() const{
    return core_.peek_ram(ZeldaRam::SCREEN.address);
}

int ZeldaGame::get_game_mode() const {
    return core_.peek_ram(ZeldaRam::GAME_MODE.address);
}

ZeldaGame::HealthInfo ZeldaGame::get_health() const {
    return decode_health(
        core_.peek_ram(ZeldaRam::HEARTS.address),
        core_.peek_ram(ZeldaRam::PARTIAL.address)
    );
}

int ZeldaGame::set_health_halves(int halves) {

    // Ensure safety
    halves = std::clamp(
        halves, 
        0, 
        get_max_health_halves() 
    );
    
    // Get the encoded hearts
    const RawHealthBytes encoded = encode_health(halves);

    core_.poke_ram(
        ZeldaRam::HEARTS.address, 
        (core_.peek_ram(ZeldaRam::HEARTS.address) & 0xF0) | (encoded.hearts_low & 0x0F)
    );

    core_.poke_ram(
        ZeldaRam::PARTIAL.address,
        encoded.partial
    );
  
    return 0;
}

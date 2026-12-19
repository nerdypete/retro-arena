#include "ZeldaGame.hpp"
#include "NesCore.hpp"
#include "libretro.h"

#include <cstdint>
#include <exception>
#include <fstream>
#include <iostream>
#include <algorithm>
#include <stdexcept>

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

ZeldaGame::ZeldaHudState ZeldaGame::hud_state() const {

    ZeldaHudState s{};
    const uint8_t* ram = core_.system_ram();
    if (!ram || core_.system_ram_size() < 0x0700) return s;

    s.mode       = ram[RAM_GAME_MODE];
    s.screen     = ram[RAM_SCREEN];
    s.level      = ram[RAM_LEVEL];
    s.x          = ram[0x0070];
    s.y          = ram[0x0084];
    s.dir        = ram[0x0098];
    s.sword      = ram[0x0657];
    s.bombs      = ram[0x0658];
    s.rupees     = ram[0x066D];
    s.keys       = ram[0x066E];

    ZeldaGame::HealthInfo hi = ZeldaGame::decode_health(ram[RAM_HEARTS], ram[RAM_PARTIAL]); 
    s.health_halves = hi.current_halves;
    s.max_health_halves = hi.max_halves;

    s.in_dungeon = (ram[RAM_LEVEL] != 0);


    s.enemy_count = 0;
    s.proj_count = 0;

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

void ZeldaGame::reset() {
    core_.unserialize(start_state_.data(), start_state_.size());
    // Run 1 frame so width(), height(), and frame() are populated
    core_.set_render(true);
    core_.run_frames(0, 1, false);

    visited_.reset();
    const uint8_t* ram = core_.system_ram();
    
    prev_health_ = decode_health(ram[RAM_HEARTS], ram[RAM_PARTIAL]).current_halves;
    visited_.set((ram[RAM_LEVEL] % 10) * 256 + ram[RAM_SCREEN]);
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

float ZeldaGame::compute_reward() {
    const uint8_t* ram = core_.system_ram();
    float reward = 0.0f;

    const int health = decode_health(ram[RAM_HEARTS], ram[RAM_PARTIAL]).current_halves; 
    reward += static_cast<float>(health - prev_health_);
    prev_health_ = health;

    // Only count a screen once play has resumed there (mode 0x05), so the
    // scroll transition between screens doesn't count as a visit.
    if (ram[RAM_GAME_MODE] == 0x05) {
        const size_t key = (ram[RAM_LEVEL] % 10) * 256 + ram[RAM_SCREEN];
        if (!visited_.test(key)) {
            visited_.set(key);
            reward += 1.0f;
        }
    }
    return reward;
}

bool ZeldaGame::is_done() const {
    const uint8_t* ram = core_.system_ram();
    return ram && ram[RAM_GAME_MODE] == MODE_DYING;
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


ZeldaGame::HealthInfo ZeldaGame::decode_health(uint8_t hearts, uint8_t partial){
    ZeldaGame::HealthInfo healthReturn = {0,0};

    healthReturn.max_halves = 2 *  ( ((hearts >> 4) & 0x0F) + 1 );
    const int full_hearts = hearts & 0x0f;
    healthReturn.current_halves = full_hearts *2;

    if(partial == 0){
        healthReturn.current_halves += 0;
    } else if( partial < 0x80){
        healthReturn.current_halves +=  1;
    }
    else {
        healthReturn.current_halves +=  2;
    }

    return healthReturn;

}

ZeldaGame::RawHealthBytes ZeldaGame::encode_health(int halves) {
    if (halves <= 0) {
        return {0x00, 0x00};
    }

    const uint8_t low_nibble = static_cast<uint8_t>((halves - 1) / 2);
    const uint8_t partial    = (halves % 2 == 1) ? 0x7F : 0xFF;
    return {low_nibble, partial};
}

int ZeldaGame::get_health_halves() const {
    const uint8_t* ram = core_.system_ram();
    return ram ? decode_health(ram[RAM_HEARTS], ram[RAM_PARTIAL]).current_halves : 0;
}

int ZeldaGame::get_max_health_halves() const {
    const uint8_t* ram = core_.system_ram();
    if (ram)
        return decode_health(ram[RAM_HEARTS], ram[RAM_PARTIAL]).max_halves;
    else
        return 0; 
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

    try{
        core_.poke_ram(
            RAM_HEARTS, 
            (core_.system_ram()[RAM_HEARTS] & 0xF0) | (encoded.hearts_low & core_.peek_ram(0x0F))
        );
    }catch (const std::out_of_range &e){
        std::cerr << "Address error: " << e.what() << "\n";
    }catch(const std::runtime_error &e){
        std::cerr << "RAM error: " << e.what() << "\n";
    }catch(const std::bad_exception &e){
        std::cerr << "Unexpected error: " << e.what() << "\n";
    }

    try{
        core_.poke_ram(
            RAM_PARTIAL,
            encoded.partial
        );
    }catch (const std::out_of_range &e){
        std::cerr << "Address error: " << e.what() << "\n";
    }catch(const std::runtime_error &e){
        std::cerr << "poke_ram: RAM error: " << e.what() << "\n";
    }catch(const std::bad_exception &e){
        std::cerr << "Unexpected error: " << e.what() << "\n";
    }
    return 0;
}

/// @file ZeldaGame.cpp
/// @brief ZeldaGame implementation: init, boot sequence, RL loop, reward and RAM getters.
#include "ZeldaGame.hpp"

#include <fstream>
#include <iostream>
#include <algorithm>
#include <sstream>

#include "NesCore.hpp"
#include "RamField.hpp"
#include "ZeldaObjects.hpp"
#include "ZeldaRam.hpp"
#include "libretro.h"


namespace {
    /// Reads a whole binary file into @p out. @return false if it can't be opened.
    bool read_file(const std::string& path, std::vector<uint8_t>& out) {
        std::ifstream in(path, std::ios::binary | std::ios::ate);
        if (!in) return false;
        out.resize(in.tellg());
        in.seekg(0);
        in.read(reinterpret_cast<char*>(out.data()), out.size());
        return static_cast<bool>(in);
    }

    /// Writes @p data to a binary file. @return false on failure.
    bool write_file(const std::string& path, const std::vector<uint8_t>& data) {
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(data.data()), data.size());
        return static_cast<bool>(out);
    }

    /// Strips leading and trailing whitespace.
    std::string trim(const std::string& s) {
        const auto first = s.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) return "";
        const auto last = s.find_last_not_of(" \t\r\n");
        return s.substr(first, last - first + 1);
    }

    /// Parses a '+'-joined list of button names (e.g. "A+B", "NONE") into a
    /// RETRO_DEVICE_ID_JOYPAD_* bitmask. @return false on an unknown name.
    bool parse_buttons(const std::string& text, uint16_t& mask) {
        static const std::pair<const char*, unsigned> names[] = {
            {"B", RETRO_DEVICE_ID_JOYPAD_B},           {"Y", RETRO_DEVICE_ID_JOYPAD_Y},
            {"SELECT", RETRO_DEVICE_ID_JOYPAD_SELECT}, {"START", RETRO_DEVICE_ID_JOYPAD_START},
            {"UP", RETRO_DEVICE_ID_JOYPAD_UP},         {"DOWN", RETRO_DEVICE_ID_JOYPAD_DOWN},
            {"LEFT", RETRO_DEVICE_ID_JOYPAD_LEFT},     {"RIGHT", RETRO_DEVICE_ID_JOYPAD_RIGHT},
            {"A", RETRO_DEVICE_ID_JOYPAD_A},           {"X", RETRO_DEVICE_ID_JOYPAD_X},
            {"L", RETRO_DEVICE_ID_JOYPAD_L},          {"R", RETRO_DEVICE_ID_JOYPAD_R},
        };
        mask = 0;
        std::stringstream ss(text);
        std::string name;
        while (std::getline(ss, name, '+')) {
            name = trim(name);
            if (name == "NONE") continue;
            bool found = false;
            for (const auto& [n, id] : names) {
                if (name == n) { mask |= 1u << id; found = true; break; }
            }
            if (!found) return false;
        }
        return true;
    }
}  // namespace


/*—————————————————————————————————————————————————————————————————————————————*/
/*                               Emulator Control                              */
/*—————————————————————————————————————————————————————————————————————————————*/

bool ZeldaGame::init(const std::string& core_path,
                     const std::string& rom_path,
                     const std::string& state_path,
                     const std::string& boot_path) {
    if (!core_.init(core_path)) return false;
    if (!load_rom(rom_path))    return false;
    if (!load_start_state(state_path, boot_path)) return false;

    reset();
    return true;
}

bool ZeldaGame::load_rom(const std::string& rom_path) {
    if (!read_file(rom_path, rom_data_)) {
        std::cerr << "Cannot open ROM: " << rom_path << "\n";
        return false;
    }

    // The core keeps pointers into rom_data_, so it must outlive the game.
    retro_game_info info{rom_path.c_str(), rom_data_.data(), rom_data_.size(), nullptr};
    if (!core_.load_game(&info)) {
        std::cerr << "Failed to load ROM\n";
        return false;
    }
    return true;
}

bool ZeldaGame::load_start_state(const std::string& state_path,
                                 const std::string& boot_path) {
    if (read_file(state_path, start_state_)) {
        if (core_.unserialize(start_state_.data(), start_state_.size())) return true;
        std::cerr << "Save state " << state_path << " is invalid; re-running boot sequence\n";
    }
    return create_start_state(state_path, boot_path);
}

bool ZeldaGame::create_start_state(const std::string& state_path,
                                   const std::string& boot_path) {
    if (!run_boot_sequence(boot_path)) return false;

    start_state_.resize(core_.serialize_size());
    if (!core_.serialize(start_state_.data(), start_state_.size())) {
        std::cerr << "Failed to serialize start state\n";
        start_state_.clear();
        return false;
    }

    // Saving is only a cache for the next run, so a failure isn't fatal.
    if (!write_file(state_path, start_state_)) {
        std::cerr << "Warning: could not save start state to " << state_path << "\n";
    }
    return true;
}

bool ZeldaGame::run_boot_sequence(const std::string& boot_path) {
    std::ifstream in(boot_path);
    if (!in) {
        std::cerr << "Cannot open boot sequence: " << boot_path << "\n";
        return false;
    }

    // Parse every row before running any, so a bad file doesn't half-boot the game.
    struct Press { uint16_t buttons; int frames; };
    std::vector<Press> presses;
    std::string line;
    int line_no = 0;
    while (std::getline(in, line)) {
        ++line_no;
        line = trim(line);
        if (line.empty() || line[0] == '#' || line == "buttons,frames") continue;

        const auto comma = line.find(',');
        Press p{};
        bool ok = comma != std::string::npos &&
                  parse_buttons(line.substr(0, comma), p.buttons);
        if (ok) {
            try {
                size_t used = 0;
                const std::string frames = trim(line.substr(comma + 1));
                p.frames = std::stoi(frames, &used);
                ok = used == frames.size() && p.frames > 0;
            } catch (const std::exception&) {
                ok = false;
            }
        }
        if (!ok) {
            std::cerr << boot_path << ":" << line_no << ": bad row '" << line
                      << "' (expected buttons,frames)\n";
            return false;
        }
        presses.push_back(p);
    }

    // Fast-forward (realtime = false)
    for (const Press& p : presses) core_.run_frames(p.buttons, p.frames, false);
    return true;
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

/*—————————————————————————————————————————————————————————————————————————————*/
/*                               Game Logic                                    */
/*—————————————————————————————————————————————————————————————————————————————*/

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

std::size_t ZeldaGame::screen_key() const {
    return static_cast<std::size_t>(get_level() % 10) * 256 + get_screen();
}

ZeldaGame::ZeldaHudState ZeldaGame::hud_state() const {
    ZeldaHudState s{};
    if (!core_.system_ram()) return s;  // No game loaded yet

    s.mode   = get_game_mode();
    s.screen = get_screen();
    s.level  = get_level();
    s.x      = get_x();
    s.y      = get_y();
    s.dir    = get_dir();
    s.sword  = get_sword();
    s.bombs  = get_bombs();
    s.rupees = get_rupees();
    s.keys   = get_keys();
    s.in_dungeon = (s.level != 0);
    

    const HealthInfo health = get_health();
    s.health_halves     = health.current_halves;
    s.max_health_halves = health.max_halves;

    for (uint8_t slot = ZeldaRam::FIRST_OBJ_SLOT; slot <= ZeldaRam::LAST_OBJ_SLOT; ++slot) {
        const ObjectInfo obj = get_object(slot);
        if (obj.id == 0) continue;  // Empty slot

        if (ZeldaObjects::is_enemy(obj.id)) {
            if (s.enemy_count < static_cast<int>(s.enemies.size()))
                s.enemies[s.enemy_count++] = obj;
        } else if (ZeldaObjects::is_projectile(obj.id)) {
            if (s.proj_count < static_cast<int>(s.projectiles.size()))
                s.projectiles[s.proj_count++] = obj;
        }
    }
    return s;
}

/*—————————————————————————————————————————————————————————————————————————————*/
/*                                   Decoders                                  */
/*—————————————————————————————————————————————————————————————————————————————*/
ZeldaGame::HealthInfo ZeldaGame::decode_health(uint8_t hearts, uint8_t partial) {
    const int containers  = high_nibble(hearts) + 1;
    const int full_hearts = low_nibble(hearts);
                             
    return {
        full_hearts * 2 + partial_to_halves(partial), 
        containers * 2
    };
}

uint8_t ZeldaGame::halves_to_partial(int halves_in_heart) {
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

int ZeldaGame::partial_to_halves(uint8_t partial){
    if(partial == 0x00) return 0;       // empty
    if(partial < 0x80)  return 1;       // half
    else return 2;                      // full
}

// Utility Functions
int ZeldaGame::high_nibble(uint8_t value){
        
    return ((value >> 4) & 0x0F);
}

int ZeldaGame::low_nibble(uint8_t value) {
    return value & 0x0F;
}

/*—————————————————————————————————————————————————————————————————————————————*/
/*                               Memory Access                                 */
/*—————————————————————————————————————————————————————————————————————————————*/

/*
*    Core Memory function. 
*    Allows for every memory write to go through a single function
*/
void ZeldaGame::write(const RamField& field, uint8_t value, uint8_t slot) {
    core_.poke_ram(field.address + slot,  value);
}

/*
*    Core Memory function. 
*    Allows for every memory read to go through a single function
*/
uint8_t ZeldaGame::read(const RamField& field, uint8_t slot) const {
    return core_.peek_ram(field.address + slot);
}

ZeldaGame::ObjectInfo ZeldaGame::get_object(uint8_t slot) const {
    return {
        slot,
        read( ZeldaRam::OBJ_TYPE, slot),
        read(  ZeldaRam::OBJ_X,    slot),
        read(  ZeldaRam::OBJ_Y,    slot),
        read(ZeldaRam::OBJ_DIR,  slot),
    };
}

ZeldaGame::HealthInfo ZeldaGame::get_health() const {
    return decode_health(
                read(ZeldaRam::HEARTS), 
                read(ZeldaRam::PARTIAL)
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

    write(
        ZeldaRam::HEARTS,
        (read(ZeldaRam::HEARTS) & 0xF0) | (encoded.hearts_low & 0x0F) );

    write(
        ZeldaRam::PARTIAL,
        encoded.partial        
    );
    return 0;
}



int ZeldaGame::get_health_halves() const {
    return get_health().current_halves;
}

int ZeldaGame::get_max_health_halves() const {
    return get_health().max_halves;
}

int ZeldaGame::get_game_mode()  const { return read(ZeldaRam::GAME_MODE); }
int ZeldaGame::get_level()      const { return read(ZeldaRam::LEVEL); }
int ZeldaGame::get_screen()     const { return read(ZeldaRam::SCREEN); }
int ZeldaGame::get_x()          const { return read(ZeldaRam::X); }
int ZeldaGame::get_y()          const { return read(ZeldaRam::Y); }
int ZeldaGame::get_dir()        const { return read(ZeldaRam::DIR); }
int ZeldaGame::get_sword()      const { return read(ZeldaRam::SWORD); }
int ZeldaGame::get_bombs()      const { return read(ZeldaRam::BOMBS); }
int ZeldaGame::get_rupees()     const { return read(ZeldaRam::RUPEES); }
int ZeldaGame::get_keys()       const { return read(ZeldaRam::KEYS); }


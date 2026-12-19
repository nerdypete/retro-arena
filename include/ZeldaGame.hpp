#pragma once

#include <array>
#include <bitset>
#include <cstdint>
#include <string>
#include <vector>
#include "NesCore.hpp"

class ZeldaGame {
public:
    ZeldaGame() = default;

    bool init(const std::string& core_path = "./lib/fceumm_libretro.so",
              const std::string& rom_path  = "./roms/LegendofZelda.nes",
              const std::string& state_path = "zelda_start.state");


    // Zelda RAM addresses (verified against this ROM by playing until death)
    static constexpr uint16_t RAM_LEVEL        = 0x0010;  // 0 = overworld, 1..9 = dungeon
    static constexpr uint16_t RAM_GAME_MODE    = 0x0012;  // 0x05 = normal play, 0x11 = dying
    static constexpr uint16_t RAM_SCREEN       = 0x00EB;
    static constexpr uint16_t RAM_HEARTS       = 0x066F;  // hi nibble: containers-1, lo nibble: full hearts
    static constexpr uint16_t RAM_PARTIAL      = 0x0670;  // 0x00 empty, 0x01-0x7F half, 0x80-0xFF full
    static constexpr uint8_t  MODE_DYING       = 0x11;

    struct EnemyInfo {
        uint8_t slot = 0;
        uint8_t id = 0;
        uint8_t x = 0;
        uint8_t y = 0;
        uint8_t dir = 0;
    };

    struct ProjInfo {
        uint8_t slot = 0;
        uint8_t id = 0;
        uint8_t x = 0;
        uint8_t y = 0;
        uint8_t dir = 0;
    };

    struct StepResult {
        float reward = 0.0f;
        bool done = false;   // Link died (game mode 0x11)
    };
    
    struct HealthInfo {
       int current_halves;
       int max_halves;
    };

    struct RawHealthBytes {
        uint8_t hearts_low;  // Low nibble (0..15) for 0x066F
        uint8_t partial;     // Byte (0x00, 0x7F, or 0xFF) for 0x0670
    };

    struct ZeldaHudState {
        uint8_t mode = 0;
        uint8_t screen = 0;
        uint8_t level = 0;          // 0 = overworld, 1..9 = dungeon
        uint8_t x = 0;
        uint8_t y = 0;
        uint8_t dir = 0;
        uint8_t sword = 0;
        int health_halves = 0;      // derived from $066F / $0670
        int max_health_halves = 0;
        uint8_t rupees = 0;
        uint8_t keys = 0;
        uint8_t bombs = 0;
        bool in_dungeon = false;
        int enemy_count = 0;
        std::array<EnemyInfo, 11> enemies{};
        int proj_count = 0;
        std::array<ProjInfo, 6> projectiles{};
    };

 

    // Restores the start state (kept in memory, so this is cheap) and runs one
    // frame so frame() is valid. Clears per-episode tracking used by the reward.
    void reset();

    // Holds `buttons` for `frames` frames (frame skip) and returns the summed
    // reward. Stops early if Link dies. Only the last frame is rendered.
    StepResult step(uint16_t buttons, int frames = 1);

    // When false, no frames are converted to RGB at all (fastest; use when the
    // model only reads RAM). frame() then keeps returning the last rendered image.
    void set_render(bool enabled) { render_ = enabled; }

    bool is_done() const;
    int get_health_halves() const;      // current health in half-hearts (3 hearts = 6)
    int get_max_health_halves() const;  // heart containers * 2
    static HealthInfo decode_health(uint8_t hearts, uint8_t partial);
    RawHealthBytes encode_health(int halves);

    void set_health_halves(int halves);

    // ---- Observation access -------------------------------------------------

    // Direct access to the latest RGB24 framebuffer (256x240 for NES)
    const std::vector<uint8_t>& frame() const { return core_.screen_rgb_; }
    unsigned width() const { return core_.width_; }
    unsigned height() const { return core_.height_; }
    const uint8_t* ram() const { return core_.system_ram(); }


    static const char* enemy_name(uint8_t id);
    static const char* proj_name(uint8_t id);
    ZeldaHudState hud_state() const;

    /// ---- Change Game  --------------------------------------------------------

   int set_health_havles(int halves);

private:
    void run_boot_sequence();

    // Placeholder reward: +/- health change (in half-hearts) and +1 for each
    // screen visited for the first time this episode. Replace with your own.
    float compute_reward();

    NesCore core_{nullptr};  // No IFrameSink needed; FLTK reads screen_rgb_ directly
    std::vector<uint8_t> rom_data_;
    std::vector<uint8_t> start_state_;
    bool render_ = true;

    // Per-episode tracking for compute_reward()
    int prev_health_ = 0;
    std::bitset<256 * 10> visited_;  // (level * 256 + screen)
};

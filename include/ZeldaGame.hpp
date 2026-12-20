/// @file ZeldaGame.hpp
/// @brief The Legend of Zelda as a reinforcement-learning environment.
#pragma once

#include <array>
#include <bitset>
#include <cstdint>
#include <string>
#include <vector>
#include "NesCore.hpp"
#include "RamField.hpp"

/// @brief Gives Zelda meaning to raw emulator state, and exposes an RL interface.
///
/// Owns a NesCore (composition, not inheritance). Typical loop:
/// @code
/// ZeldaGame game;
/// game.init();
/// game.reset();
/// while (!game.is_done()) {
///     auto r = game.step(buttons, 4);
/// }
/// @endcode
/// @see docs/rl-interface.md, docs/zelda-ram-map.md
class ZeldaGame {
public:
    ZeldaGame() = default;

    /// @brief Loads the core and ROM, then the start state.
    ///
    /// If @p state_path is missing or invalid, runs the boot sequence read from
    /// @p boot_path (a CSV of button presses) and saves a new start state there.
    /// Ends by calling reset().
    /// @return false if the core or ROM could not be loaded, or the start state
    ///         had to be created and the boot sequence file could not be read.
    bool init(const std::string& core_path = "./lib/fceumm_libretro.so",
              const std::string& rom_path  = "./roms/LegendofZelda.nes",
              const std::string& state_path = "zelda_start.state",
              const std::string& boot_path = "./data/zelda_boot.csv");

     
    /// One object slot, read from the object tables (see ZeldaRam::OBJ_TYPE).
    struct ObjectInfo {
        uint8_t slot = 0;  ///< Object slot index.
        uint8_t id = 0;    ///< Object type; see ZeldaObjects.
        uint8_t x = 0;     ///< Screen X.
        uint8_t y = 0;     ///< Screen Y.
        uint8_t dir = 0;   ///< Facing direction / direction of travel.
    };
    using EnemyInfo = ObjectInfo;  ///< An object whose id is an enemy.
    using ProjInfo  = ObjectInfo;  ///< An object whose id is a projectile.

    /// Result of step().
    struct StepResult {
        float reward = 0.0f; ///< Reward summed over the skipped frames.
        bool done = false;   ///< Link died (game mode 0x11).
    };
    
    /// Health in half-hearts, as returned by decode_health().
    struct HealthInfo {
       int current_halves;  ///< Current health (3 hearts = 6).
       int max_halves;      ///< Heart containers * 2.
    };

    /// RAM bytes for a health value, as returned by encode_health().
    struct RawHealthBytes {
        uint8_t hearts_low;  ///< Low nibble (0..15) for 0x066F
        uint8_t partial;     ///< Byte (0x00, 0x7F, or 0xFF) for 0x0670
    };

    /// Snapshot of everything the HUD panel shows; built by hud_state().
    struct ZeldaHudState {
        uint8_t mode = 0;           ///< Game mode (ZeldaRam::GAME_MODE).
        uint8_t screen = 0;         ///< Current screen (ZeldaRam::SCREEN).
        uint8_t level = 0;          ///< 0 = overworld, 1..9 = dungeon
        uint8_t x = 0;              ///< Link's X.
        uint8_t y = 0;              ///< Link's Y.
        uint8_t dir = 0;            ///< Link's facing direction.
        uint8_t sword = 0;          ///< Sword level.
        int health_halves = 0;      ///< Derived from $066F / $0670.
        int max_health_halves = 0;  ///< Heart containers * 2.
        uint8_t rupees = 0;         ///< Rupee count.
        uint8_t keys = 0;           ///< Key count.
        uint8_t bombs = 0;          ///< Bomb count.
        bool in_dungeon = false;    ///< level != 0.
        int enemy_count = 0;        ///< Valid entries in #enemies.
        std::array<EnemyInfo, 11> enemies{};   ///< Active enemies.
        int proj_count = 0;         ///< Valid entries in #projectiles.
        std::array<ProjInfo, 6> projectiles{}; ///< Active projectiles.
    };

 

    /// @name RL interface
    /// @{

    /// @brief Starts a new episode.
    ///
    /// Restores the start state (kept in memory, so this is cheap) and runs one
    /// frame so frame() is valid. Clears per-episode tracking used by the reward.
    void reset();

    /// @brief Advances the game.
    ///
    /// Holds @p buttons for @p frames frames (frame skip) and returns the summed
    /// reward. Stops early if Link dies. Only the last frame is rendered.
    /// @param buttons Bitmask of `1 << RETRO_DEVICE_ID_JOYPAD_*`.
    /// @param frames  Number of frames to hold the buttons (>= 1).
    StepResult step(uint16_t buttons, int frames = 1);

    /// @brief Enables or disables rendering.
    ///
    /// When false, no frames are converted to RGB at all (fastest; use when the
    /// model only reads RAM). frame() then keeps returning the last rendered image.
    void set_render(bool enabled) { render_ = enabled; }

    /// @return true while Link is dying (game mode == #MODE_DYING).
    bool is_done() const;
    /// @}

    /// @name Health
    /// @{
    HealthInfo get_health() const;      ///< Current and max health, decoded from RAM.
    int get_health_halves() const;      ///< Current health in half-hearts (3 hearts = 6).
    int get_max_health_halves() const;  ///< Heart containers * 2.
    /// @brief Converts RAM bytes 0x066F / 0x0670 to half-hearts. Pure function.
    static HealthInfo decode_health(uint8_t hearts, uint8_t partial);
    /// @brief Converts half-hearts to the RAM bytes for 0x066F (low nibble) / 0x0670. Pure function.
    static RawHealthBytes encode_health(int halves);
    /// @}


    /// @name Observation access
    /// @{
        /// Direct access to the latest RGB24 framebuffer (256x240 for NES).
        const std::vector<uint8_t>& frame() const { return core_.screen_rgb_; }
        unsigned width() const { return core_.width_; }    ///< Frame width in pixels.
        unsigned height() const { return core_.height_; }  ///< Frame height in pixels.
        const uint8_t* ram() const { return core_.system_ram(); }  ///< Read-only system RAM.

        /// @brief Gathers Link's state, inventory, enemies and projectiles from RAM.
        ZeldaHudState hud_state() const;
    /// @}

    /// @name Game state getters
    /// Each reads one RAM field from ZeldaRam.
    /// @{
    int get_game_mode() const;
    int get_level() const;
    int get_screen() const;
    int get_x() const;       ///< Link's X.
    int get_y() const;       ///< Link's Y.
    int get_dir() const;     ///< Link's facing direction.
    int get_sword() const;
    int get_bombs() const;
    int get_rupees() const;
    int get_keys() const;
    /// @brief Reads one object slot (ZeldaRam::FIRST_OBJ_SLOT..LAST_OBJ_SLOT).
    ObjectInfo get_object(uint8_t slot) const;
    /// @}

    /// @name Changing the game
    /// @{

    /// @brief Sets Link's health (a "cheat"), clamped to [0, max].
    /// @return Currently always 0.
    int set_health_halves(int halves);
    /// @}
    


private:
    /// @name init() steps
    /// @{
    /// Reads the ROM file into rom_data_ and loads it into the core.
    bool load_rom(const std::string& rom_path);
    /// Restores the start state from @p state_path, or creates it if missing/invalid.
    bool load_start_state(const std::string& state_path, const std::string& boot_path);
    /// Runs the boot sequence, keeps the result in start_state_ and saves it to @p state_path.
    bool create_start_state(const std::string& state_path, const std::string& boot_path);
    /// @brief Presses through the title and file-select screens to reach gameplay.
    ///
    /// Reads `buttons,frames` rows from the CSV at @p boot_path (see
    /// data/zelda_boot.csv) and runs each one.
    /// @return false if the file can't be opened or has a malformed row.
    bool run_boot_sequence(const std::string& boot_path);
    /// @}

    /// @brief Placeholder reward.
    ///
    /// +/- health change (in half-hearts) and +1 for each
    /// screen visited for the first time this episode. Replace with your own.
    float compute_reward();

    NesCore core_{nullptr};  ///< The emulator. No IFrameSink needed; FLTK reads screen_rgb_ directly.
    std::vector<uint8_t> rom_data_;     ///< ROM bytes (must outlive the loaded game).
    std::vector<uint8_t> start_state_;  ///< Save state restored by reset().
    bool render_ = true;                ///< See set_render().

    int prev_health_ = 0;            ///< Health at the previous frame, for compute_reward().
    std::bitset<256 * 10> visited_;  ///< Screens visited this episode, indexed level * 256 + screen.
    std::size_t screen_key() const;
    /// Reads @p field, offset by @p slot for the object tables.
    uint8_t read(const RamField& field, uint8_t slot = 0) const;
    
    static int partial_to_halves(uint8_t partial);
    static int high_nibble(uint8_t hearts);
    static int low_nibble(uint8_t hearts);

};

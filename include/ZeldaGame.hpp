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
///
/// @warning Only one ZeldaGame can exist per process, because it owns a NesCore.
/// @see docs/rl-interface.md, docs/zelda-ram-map.md
class ZeldaGame {
public:
    ZeldaGame() = default;

    /// @brief Loads the core and ROM, then the start state.
    ///
    /// If @p state_path is missing or invalid, runs the boot sequence read from
    /// @p boot_path (a CSV of button presses) and saves a new start state there.
    /// Ends by calling reset().
    /// @param core_path  Path to the libretro core `.so`.
    /// @param rom_path   Path to the Zelda ROM.
    /// @param state_path Start-state cache: loaded if valid, otherwise (re)written.
    /// @param boot_path  CSV of `buttons,frames` rows; only read when the start
    ///                   state has to be created (see data/zelda_boot.csv).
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
    /// @throws std::runtime_error if the start state can't be restored
    ///         (e.g. init() wasn't called or failed).
    void reset();

    /// @brief Advances the game.
    ///
    /// Holds @p buttons for @p frames frames (frame skip) and returns the summed
    /// reward. Stops early if Link dies. Only the last frame is rendered.
    /// @param buttons Bitmask of `1 << RETRO_DEVICE_ID_JOYPAD_*`.
    /// @param frames  Number of frames to hold the buttons (>= 1).
    /// @return The summed reward, and whether Link died.
    StepResult step(uint16_t buttons, int frames = 1);

    /// @brief Enables or disables rendering.
    ///
    /// When false, no frames are converted to RGB at all (fastest; use when the
    /// model only reads RAM). frame() then keeps returning the last rendered image.
    /// @param enabled Whether step() renders its last frame.
    void set_render(bool enabled) { render_ = enabled; }

    /// @return true while Link is dying (ZeldaRam::GAME_MODE == ZeldaMode::DYING).
    bool is_done() const;
    /// @}

    /// @name Health
    /// @{

    /// @brief Reads and decodes ZeldaRam::HEARTS and ZeldaRam::PARTIAL.
    /// @return Current and max health in half-hearts.
    HealthInfo get_health() const;
    /// @return Current health in half-hearts (3 hearts = 6).
    int get_health_halves() const;
    /// @return Heart containers * 2.
    int get_max_health_halves() const;
    /// @brief Converts RAM bytes 0x066F / 0x0670 to half-hearts. Pure function.
    /// @param hearts  Byte at ZeldaRam::HEARTS (hi nibble: containers - 1, lo nibble: full hearts).
    /// @param partial Byte at ZeldaRam::PARTIAL (the extra heart).
    /// @return Current and max health in half-hearts.
    /// @see docs/zelda-ram-map.md, "Health encoding".
    static HealthInfo decode_health(uint8_t hearts, uint8_t partial);
    /// @brief Converts half-hearts to the RAM bytes for 0x066F (low nibble) / 0x0670. Pure function.
    /// @param halves Health in half-hearts; 0 or less gives {0x00, 0x00}.
    /// @return The low nibble for ZeldaRam::HEARTS and the byte for ZeldaRam::PARTIAL.
    ///         The caller must keep the high nibble (container count) of HEARTS.
    static RawHealthBytes encode_health(int halves);
    /// @}


    /// @name Observation access
    /// @{
        /// @return The latest RGB24 framebuffer (256x240 for NES), row-major.
        const std::vector<uint8_t>& frame() const { return core_.screen_rgb_; }
        /// @return Frame width in pixels.
        unsigned width() const { return core_.width_; }
        /// @return Frame height in pixels.
        unsigned height() const { return core_.height_; }
        /// @return Read-only pointer to the 2 KB of system RAM, or nullptr before a game is loaded.
        const uint8_t* ram() const { return core_.system_ram(); }

        /// @brief Gathers Link's state, inventory, enemies and projectiles from RAM.
        /// @return The snapshot, or a zeroed one if no game is loaded.
        ZeldaHudState hud_state() const;
    /// @}

    /// @name Game state getters
    /// Each reads one RAM field from ZeldaRam.
    /// @{
    int get_game_mode() const;  ///< @return ZeldaRam::GAME_MODE; compare with ZeldaMode values.
    int get_level() const;      ///< @return ZeldaRam::LEVEL: 0 = overworld, 1..9 = dungeon.
    int get_screen() const;     ///< @return ZeldaRam::SCREEN: screen within the level.
    int get_x() const;          ///< @return ZeldaRam::X: Link's X.
    int get_y() const;          ///< @return ZeldaRam::Y: Link's Y.
    int get_dir() const;        ///< @return ZeldaRam::DIR: Link's facing direction.
    int get_sword() const;      ///< @return ZeldaRam::SWORD: sword level.
    int get_bombs() const;      ///< @return ZeldaRam::BOMBS: bomb count.
    int get_rupees() const;     ///< @return ZeldaRam::RUPEES: rupee count.
    int get_keys() const;       ///< @return ZeldaRam::KEYS: key count.
    /// @brief Reads one object slot from the ZeldaRam::OBJ_* tables.
    /// @param slot ZeldaRam::FIRST_OBJ_SLOT..LAST_OBJ_SLOT (0 is Link).
    /// @return The slot's type, position and direction; id 0 means empty.
    /// @throws std::out_of_range if @p slot > ZeldaRam::LAST_OBJ_SLOT.
    ObjectInfo get_object(uint8_t slot) const;
    /// @}

    /// @name Changing the game
    /// @{

    /// @brief Sets Link's health (a "cheat"), clamped to [0, max].
    ///
    /// Writes through NesCore::poke_ram() and keeps the heart-container count.
    /// @param halves New health in half-hearts.
    /// @return The health actually set, after clamping.
    int set_health_halves(int halves);
    /// @}
    


private:
    /// @name init() steps
    /// @{

    /// @brief Reads the ROM file into rom_data_ and loads it into the core.
    /// @return false if the file can't be read or the core rejects it.
    bool load_rom(const std::string& rom_path);
    /// @brief Restores the start state from @p state_path, or creates it if missing/invalid.
    /// @param state_path Save-state file to load (or create).
    /// @param boot_path  Boot sequence CSV, passed on to create_start_state().
    /// @return false only if a new start state was needed and couldn't be made.
    bool load_start_state(const std::string& state_path, const std::string& boot_path);
    /// @brief Runs the boot sequence, keeps the result in start_state_ and saves it to @p state_path.
    ///
    /// Failing to save the file is only a warning: the state is still in memory.
    /// @param state_path Where to save the new start state.
    /// @param boot_path  Boot sequence CSV for run_boot_sequence().
    /// @return false if the boot sequence or serializing failed.
    bool create_start_state(const std::string& state_path, const std::string& boot_path);
    /// @brief Presses through the title and file-select screens to reach gameplay.
    ///
    /// Parses the CSV at @p boot_path with parse_boot_script() (see
    /// data/zelda_boot.csv) and runs each row in fast-forward. Every row is
    /// checked before any is run.
    /// @param boot_path Path to the CSV.
    /// @return false if the file can't be opened or has a malformed row.
    bool run_boot_sequence(const std::string& boot_path);
    /// @}

    /// @brief Placeholder reward.
    ///
    /// +/- health change (in half-hearts) and +1 for each
    /// screen visited for the first time this episode (counted only in
    /// ZeldaMode::NORMAL, so scroll transitions don't count). Replace with your own.
    /// Called once per emulated frame by step().
    /// @return This frame's reward.
    float compute_reward();

    NesCore core_{nullptr};  ///< The emulator. No IFrameSink needed; FLTK reads screen_rgb_ directly.
    std::vector<uint8_t> rom_data_;     ///< ROM bytes (must outlive the loaded game).
    std::vector<uint8_t> start_state_;  ///< Save state restored by reset().
    bool render_ = true;                ///< See set_render().

    int prev_health_ = 0;            ///< Health at the previous frame, for compute_reward().
    std::bitset<256 * 10> visited_;  ///< Screens visited this episode, indexed by screen_key().
    /// @return Index into visited_ for the current screen: (level % 10) * 256 + screen.
    std::size_t screen_key() const;
    /// @brief Reads @p field, offset by @p slot for the object tables.
    /// @return The byte at `field.address + slot`.
    /// @throws std::out_of_range if @p slot >= field.count, or as NesCore::peek_ram().
    uint8_t read(const RamField& field, uint8_t slot = 0) const;
    /// @brief Writes @p value to @p field, offset by @p slot for the object tables.
    /// @throws std::out_of_range if @p slot >= field.count, or as NesCore::poke_ram().
    void write(const RamField& field, uint8_t value, uint8_t slot = 0);
    /// @throws std::out_of_range if @p slot isn't one of @p field's 0..count-1 slots.
    static void check_slot(const RamField& field, uint8_t slot);
    /// @name Health decoding helpers
    /// @{

    /// @brief Half-hearts stored in a ZeldaRam::PARTIAL byte.
    /// @return Half-hearts in the extra heart: 0 (0x00), 1 (0x01..0x7F) or 2 (0x80..0xFF).
    static int partial_to_halves(uint8_t partial);
    /// @return Bits 4..7 of @p hearts.
    static int high_nibble(uint8_t hearts);
    /// @return Bits 0..3 of @p hearts.
    static int low_nibble(uint8_t hearts);
    /// @return @p byte with its low 4 bits replaced by @p nibble (high 4 bits kept).
    static uint8_t with_low_nibble(uint8_t byte, int nibble);
    
    /// @brief Byte for ZeldaRam::PARTIAL holding @p halves_in_heart half-hearts.
    /// @return 0x00 (0 or less), PARTIAL_HEART (1) or FULL_HEART (2 or more).
    static uint8_t halves_to_partial(int halves_in_heart);
    /// @}

};

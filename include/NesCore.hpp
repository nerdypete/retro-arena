/// @file NesCore.hpp
/// @brief Thin C++ wrapper around a dynamically loaded libretro emulator core.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "IFrameSink.hpp"
#include "libretro.h"

/// @brief Wraps one libretro core loaded with dlopen().
///
/// Typical use: init() -> load_game() -> run() / run_frames() each frame.
///
/// @warning Only ONE NesCore can exist per process: libretro callbacks are plain C
/// function pointers with no user-data argument, and dlopen() of the same .so
/// path returns the same handle (shared emulator state). Constructing a second
/// instance while one is alive throws std::logic_error. For parallel RL
/// environments, run one environment per process.
///
/// @see ZeldaGame, which owns a NesCore by composition.
class NesCore {
public:
    unsigned width_ = 0;               ///< Width of the last frame in pixels.
    unsigned height_ = 0;              ///< Height of the last frame in pixels.
    std::vector<uint8_t> screen_rgb_;  ///< Last rendered frame, RGB24 (3 bytes/pixel).
    uint16_t buttons_ = 0;             ///< Buttons reported to the core (`1 << RETRO_DEVICE_ID_JOYPAD_*`).

    /// @brief Registers this instance as the process-wide active core.
    /// @param sink Optional frame observer (not owned); may be nullptr.
    /// @throws std::logic_error if another NesCore is alive.
    explicit NesCore(IFrameSink* sink = nullptr);
    /// Unloads the game, deinitialises the core and closes the dlopen() handle.
    ~NesCore();

    /// @name Non-copyable, non-movable
    /// Owns a dlopen() handle and is referenced by a static pointer: never copy or move.
    /// @{
    NesCore(const NesCore&) = delete;
    NesCore& operator=(const NesCore&) = delete;
    NesCore(NesCore&&) = delete;
    NesCore& operator=(NesCore&&) = delete;
    /// @}

    /// @brief dlopen()s the core, resolves every libretro symbol and calls `retro_init`.
    /// @param core_path Path to the libretro `.so`.
    /// @return false if the library or a required symbol could not be loaded.
    bool init(const std::string& core_path = "./lib/fceumm_libretro.so");

    /// @name Driving the core
    /// @{

    /// @brief Hands a ROM to the core.
    /// @param info ROM data (the bytes must outlive the call).
    /// @return true if the core accepted the game.
    bool load_game(const retro_game_info* info);
    /// @brief Emulates exactly one frame (fires the input and video callbacks).
    void run();
    /// @return Bytes needed for a save state.
    size_t serialize_size();
    /// @brief Writes a save state into @p data (at least serialize_size() bytes).
    bool serialize(void* data, size_t size);
    /// @brief Restores a save state previously produced by serialize().
    bool unserialize(const void* data, size_t size);

    /// @brief Sets the buttons held for the following frames.
    /// @param mask Bitmask of `1 << RETRO_DEVICE_ID_JOYPAD_*`.
    void set_buttons(uint16_t mask) { buttons_ = mask; }
    /// @brief Holds @p mask for @p frames frames.
    /// @param mask     Buttons to hold.
    /// @param frames   Number of frames to run.
    /// @param realtime If true, sleeps between frames to keep ~60 fps.
    void run_frames(uint16_t mask, int frames, bool realtime = true);

    /// @brief Enables or disables frame conversion.
    ///
    /// When false, video_cb skips the XRGB8888 -> RGB24 conversion (and the sink),
    /// leaving screen_rgb_ holding the last rendered frame. Saves time on frames
    /// nobody looks at (e.g. skipped frames during RL training).
    void set_render(bool enabled) { render_ = enabled; }
    /// @return Whether frames are currently being converted.
    bool render() const { return render_; }
    /// @}

    /// @name Memory access
    /// @{

    /// @return Read-only pointer to the 2 KB of NES system RAM, or nullptr if unavailable.

    const uint8_t* system_ram() const {
        return retro_get_memory_data_
            ? static_cast<const uint8_t*>(retro_get_memory_data_(RETRO_MEMORY_SYSTEM_RAM))
            : nullptr;
    }

    /// @brief Writable pointer to system RAM.
    /// @warning VERY DANGEROUS: no bounds or state checks. Prefer poke_ram().
    uint8_t* writeable_system_ram() {
        return retro_get_memory_data_
            ? static_cast<uint8_t*>(retro_get_memory_data_(RETRO_MEMORY_SYSTEM_RAM))
            : nullptr;
    }
    /// @brief Writes one byte of system RAM, with checks.
    /// @param memLocation Address in 0x0000..0x07FF.
    /// @param newValue    Value to write.
    /// @throws std::out_of_range if the address is past the end of RAM.
    /// @throws std::runtime_error if no game is loaded.
    void poke_ram(uint16_t memLocation, uint8_t newValue); 
    /// @brief Reads one byte of system RAM, with checks.
    /// @param memLocation Address in 0x0000..0x07FF.
    /// @throws std::out_of_range if the address is past the end of RAM.
    /// @throws std::runtime_error if no game is loaded.
    uint8_t peek_ram(uint16_t memLocation) const;

    /// @return Size of system RAM in bytes (0 if unavailable).
    size_t system_ram_size() const {
        return retro_get_memory_size_ ? retro_get_memory_size_(RETRO_MEMORY_SYSTEM_RAM) : 0;
    }

    /// @return Read-only pointer to battery-backed save RAM, or nullptr.
    const uint8_t* save_ram() const {
        return retro_get_memory_data_
            ? static_cast<const uint8_t*>(retro_get_memory_data_(RETRO_MEMORY_SAVE_RAM))
            : nullptr;
    }
    /// @return Size of save RAM in bytes (0 if unavailable).
    size_t save_ram_size() const {
        return retro_get_memory_size_ ? retro_get_memory_size_(RETRO_MEMORY_SAVE_RAM) : 0;
    }
    /// @}

private:
    static inline NesCore* s_active_instance = nullptr;  ///< Target of the static C trampolines.
    IFrameSink* sink_ = nullptr;      ///< Optional frame observer (not owned).
    void* core_ = nullptr;            ///< dlopen() handle.
    bool core_initialized_ = false;   ///< retro_init() has been called.
    bool game_loaded_ = false;        ///< A ROM is loaded (required for RAM access).
    bool render_ = true;              ///< See set_render().

    void* (*retro_get_memory_data_)(unsigned) = nullptr;
    size_t (*retro_get_memory_size_)(unsigned) = nullptr;

    /// @name libretro entry points resolved with dlsym()
    /// Stored as members so they persist after init() returns.
    /// @{
    void (*retro_init_)() = nullptr;
    void (*retro_deinit_)() = nullptr;
    void (*retro_set_environment_)(retro_environment_t) = nullptr;
    void (*retro_set_video_refresh_)(retro_video_refresh_t) = nullptr;
    void (*retro_set_audio_sample_)(retro_audio_sample_t) = nullptr;
    void (*retro_set_audio_batch_)(retro_audio_sample_batch_t) = nullptr;
    void (*retro_set_input_poll_)(retro_input_poll_t) = nullptr;
    void (*retro_set_input_state_)(retro_input_state_t) = nullptr;
    bool (*retro_load_game_)(const retro_game_info*) = nullptr;
    void (*retro_unload_game_)() = nullptr;
    void (*retro_run_)() = nullptr;
    size_t (*retro_serialize_size_)() = nullptr;
    bool (*retro_serialize_)(void*, size_t) = nullptr;
    bool (*retro_unserialize_)(const void*, size_t) = nullptr;
    /// @}

    /// @name Static C-compatible trampolines
    /// Registered with the core; each forwards to s_active_instance.
    /// @{
    static bool env_cb_static(unsigned cmd, void* data);
    static void video_cb_static(const void* data, unsigned width, unsigned height, size_t pitch);
    static void audio_sample_cb_static(int16_t left, int16_t right);
    static size_t audio_batch_cb_static(const int16_t* data, size_t frames);
    static void input_poll_cb_static();
    static int16_t input_state_cb_static(unsigned port, unsigned device, unsigned index, unsigned id);
    /// @}

    /// @name Callback implementations
    /// @{
    bool env_cb(unsigned cmd, void* data);
    void video_cb(const void* data, unsigned width, unsigned height, size_t pitch);
    void audio_sample_cb(int16_t, int16_t);
    size_t audio_batch_cb(const int16_t*, size_t frames);
    void input_poll_cb();
    int16_t input_state_cb(unsigned port, unsigned device, unsigned, unsigned id) const;
    /// @}
};

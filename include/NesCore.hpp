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
    /// @return Bytes needed for a save state (0 before init()).
    size_t serialize_size();
    /// @brief Writes a save state into @p data.
    /// @param data Buffer of at least serialize_size() bytes.
    /// @param size Size of @p data.
    /// @return false if the core failed (or isn't initialised).
    bool serialize(void* data, size_t size);
    /// @brief Restores a save state previously produced by serialize().
    /// @param data Save-state bytes.
    /// @param size Size of @p data.
    /// @return false if the core rejected the state (e.g. a corrupt file).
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
    /// @param enabled Whether to convert the following frames.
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
    /// @return Pointer to the 2 KB of system RAM, or nullptr if unavailable.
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
    /// @return The byte at @p memLocation.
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

    /// @name libretro entry points resolved with dlsym()
    /// Stored as members so they persist after init() returns. Each is nullptr
    /// until init() succeeds, and points at the core function of the same name.
    /// @{
    void* (*retro_get_memory_data_)(unsigned) = nullptr;                  ///< `retro_get_memory_data`
    size_t (*retro_get_memory_size_)(unsigned) = nullptr;                 ///< `retro_get_memory_size`
    void (*retro_init_)() = nullptr;                                      ///< `retro_init`
    void (*retro_deinit_)() = nullptr;                                    ///< `retro_deinit`
    void (*retro_set_environment_)(retro_environment_t) = nullptr;        ///< `retro_set_environment`
    void (*retro_set_video_refresh_)(retro_video_refresh_t) = nullptr;    ///< `retro_set_video_refresh`
    void (*retro_set_audio_sample_)(retro_audio_sample_t) = nullptr;      ///< `retro_set_audio_sample`
    void (*retro_set_audio_batch_)(retro_audio_sample_batch_t) = nullptr; ///< `retro_set_audio_sample_batch`
    void (*retro_set_input_poll_)(retro_input_poll_t) = nullptr;          ///< `retro_set_input_poll`
    void (*retro_set_input_state_)(retro_input_state_t) = nullptr;        ///< `retro_set_input_state`
    bool (*retro_load_game_)(const retro_game_info*) = nullptr;           ///< `retro_load_game`
    void (*retro_unload_game_)() = nullptr;                               ///< `retro_unload_game`
    void (*retro_run_)() = nullptr;                                       ///< `retro_run`
    size_t (*retro_serialize_size_)() = nullptr;                          ///< `retro_serialize_size`
    bool (*retro_serialize_)(void*, size_t) = nullptr;                    ///< `retro_serialize`
    bool (*retro_unserialize_)(const void*, size_t) = nullptr;            ///< `retro_unserialize`
    /// @}

    /// @name Static C-compatible trampolines
    /// Registered with the core in init(); each forwards to the matching member
    /// callback on s_active_instance (and does nothing if there is none).
    /// @{
    static bool env_cb_static(unsigned cmd, void* data);       ///< Forwards to env_cb().
    static void video_cb_static(const void* data, unsigned width, unsigned height, size_t pitch);  ///< Forwards to video_cb().
    static void audio_sample_cb_static(int16_t left, int16_t right);       ///< Forwards to audio_sample_cb().
    static size_t audio_batch_cb_static(const int16_t* data, size_t frames); ///< Forwards to audio_batch_cb().
    static void input_poll_cb_static();                         ///< Forwards to input_poll_cb().
    static int16_t input_state_cb_static(unsigned port, unsigned device, unsigned index, unsigned id);  ///< Forwards to input_state_cb().
    /// @}

    /// @name Callback implementations
    /// @{

    /// @brief Answers the core's environment requests.
    ///
    /// Only RETRO_ENVIRONMENT_SET_PIXEL_FORMAT is handled: XRGB8888 is accepted,
    /// anything else is refused so the core falls back to a format video_cb() can read.
    /// @return true if the request was handled.
    bool env_cb(unsigned cmd, void* data);
    /// @brief Receives a finished frame (XRGB8888).
    ///
    /// If rendering is on, converts it into screen_rgb_ and passes it to the sink.
    /// @param data   Pixels, or nullptr for a duplicate frame (ignored).
    /// @param width  Frame width in pixels.
    /// @param height Frame height in pixels.
    /// @param pitch  Bytes per row in @p data.
    void video_cb(const void* data, unsigned width, unsigned height, size_t pitch);
    /// Audio is discarded.
    void audio_sample_cb(int16_t, int16_t);
    /// Audio is discarded. @return @p frames, so the core treats them as consumed.
    size_t audio_batch_cb(const int16_t*, size_t frames);
    /// Nothing to poll: buttons_ is set directly by set_buttons().
    void input_poll_cb();
    /// @brief Reports buttons_ for joypad port 0.
    ///
    /// Supports both a single button (@p id < 16) and RETRO_DEVICE_ID_JOYPAD_MASK.
    /// @return The button state, or 0 for any other port or device.
    int16_t input_state_cb(unsigned port, unsigned device, unsigned, unsigned id) const;
    /// @}
};

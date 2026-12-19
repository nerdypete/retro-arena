#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "IFrameSink.hpp"
#include "libretro.h"

// Wraps one libretro core loaded with dlopen().
//
// Only ONE NesCore can exist per process: libretro callbacks are plain C
// function pointers with no user-data argument, and dlopen() of the same .so
// path returns the same handle (shared emulator state). Constructing a second
// instance while one is alive throws std::logic_error. For parallel RL
// environments, run one environment per process.
class NesCore {
public:
    unsigned width_ = 0;
    unsigned height_ = 0;
    std::vector<uint8_t> screen_rgb_;
    uint16_t buttons_ = 0;

    explicit NesCore(IFrameSink* sink = nullptr);
    ~NesCore();

    // Owns a dlopen() handle and is referenced by a static pointer: never copy or move.
    NesCore(const NesCore&) = delete;
    NesCore& operator=(const NesCore&) = delete;
    NesCore(NesCore&&) = delete;
    NesCore& operator=(NesCore&&) = delete;

    bool init(const std::string& core_path = "./lib/fceumm_libretro.so");

    // Public wrappers so main() / tests can drive the core
    bool load_game(const retro_game_info* info);
    void run();
    size_t serialize_size();
    bool serialize(void* data, size_t size);
    bool unserialize(const void* data, size_t size);

    void set_buttons(uint16_t mask) { buttons_ = mask; }
    void run_frames(uint16_t mask, int frames, bool realtime = true);

    // When false, video_cb skips the XRGB8888 -> RGB24 conversion (and the sink),
    // leaving screen_rgb_ holding the last rendered frame. Saves time on frames
    // nobody looks at (e.g. skipped frames during RL training).
    void set_render(bool enabled) { render_ = enabled; }
    bool render() const { return render_; }

    const uint8_t* system_ram() const {
        return retro_get_memory_data_
            ? static_cast<const uint8_t*>(retro_get_memory_data_(RETRO_MEMORY_SYSTEM_RAM))
            : nullptr;
    }

    /*
    *  VERY DANGEROUS FUNCTION.
    *  Do not use unless you are sure. 
    *
    */
    uint8_t* writeable_system_ram() {
        return retro_get_memory_data_
            ? static_cast<uint8_t*>(retro_get_memory_data_(RETRO_MEMORY_SYSTEM_RAM))
            : nullptr;
    }
    void poke_ram(uint16_t memLocation, uint8_t newValue); 
    uint8_t peek_ram(uint16_t memLocation) const;

    size_t system_ram_size() const {
        return retro_get_memory_size_ ? retro_get_memory_size_(RETRO_MEMORY_SYSTEM_RAM) : 0;
    }

    const uint8_t* save_ram() const {
        return retro_get_memory_data_
            ? static_cast<const uint8_t*>(retro_get_memory_data_(RETRO_MEMORY_SAVE_RAM))
            : nullptr;
    }
    size_t save_ram_size() const {
        return retro_get_memory_size_ ? retro_get_memory_size_(RETRO_MEMORY_SAVE_RAM) : 0;
    }

private:
    static inline NesCore* s_active_instance = nullptr;
    IFrameSink* sink_ = nullptr;
    void* core_ = nullptr;
    bool core_initialized_ = false;
    bool game_loaded_ = false;
    bool render_ = true;

    void* (*retro_get_memory_data_)(unsigned) = nullptr;
    size_t (*retro_get_memory_size_)(unsigned) = nullptr;

    // Member function pointers (so they persist after init() returns)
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

    // --- Static C-compatible trampolines ---
    static bool env_cb_static(unsigned cmd, void* data);
    static void video_cb_static(const void* data, unsigned width, unsigned height, size_t pitch);
    static void audio_sample_cb_static(int16_t left, int16_t right);
    static size_t audio_batch_cb_static(const int16_t* data, size_t frames);
    static void input_poll_cb_static();
    static int16_t input_state_cb_static(unsigned port, unsigned device, unsigned index, unsigned id);

    // --- Member implementations ---
    bool env_cb(unsigned cmd, void* data);
    void video_cb(const void* data, unsigned width, unsigned height, size_t pitch);
    void audio_sample_cb(int16_t, int16_t);
    size_t audio_batch_cb(const int16_t*, size_t frames);
    void input_poll_cb();
    int16_t input_state_cb(unsigned port, unsigned device, unsigned, unsigned id) const;
};

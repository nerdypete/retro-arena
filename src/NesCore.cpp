/// @file NesCore.cpp
/// @brief NesCore implementation: dlopen()/dlsym() loading and the libretro callbacks.
#include "../include/NesCore.hpp"

#include <cstddef>
#include <cstdint>
#include <dlfcn.h>
#include <iostream>
#include <stdexcept>
#include <chrono>
#include <thread>

namespace {
/// @brief Looks up @p name in the core and casts it to function-pointer type @p T.
/// @throws std::runtime_error if the symbol is missing.
template <typename T>
T load_sym(void* handle, const char* name) {
    void* sym = dlsym(handle, name);
    if (!sym) throw std::runtime_error(std::string("Missing symbol: ") + name);
    return reinterpret_cast<T>(sym);
}
}  // namespace

NesCore::NesCore(IFrameSink* sink) : sink_(sink) {
    if (s_active_instance != nullptr) {
        throw std::logic_error(
            "NesCore: only one instance per process is supported "
            "(libretro callbacks and the dlopen'd core are global)");
    }
    s_active_instance = this;
}

NesCore::~NesCore() {
    if (game_loaded_ && retro_unload_game_) {
        retro_unload_game_();
    }
    if (core_initialized_ && retro_deinit_) {
        retro_deinit_();
    }
    if (core_) {
        dlclose(core_);
    }
    if (s_active_instance == this) {
        s_active_instance = nullptr;
    }
}

bool NesCore::init(const std::string& core_path) {
    core_ = dlopen(core_path.c_str(), RTLD_LAZY);
    if (!core_) {
        std::cerr << dlerror() << "\n";
        return false;
    }

    retro_init_              = load_sym<void(*)()>(core_, "retro_init");
    retro_deinit_            = load_sym<void(*)()>(core_, "retro_deinit");
    retro_set_environment_   = load_sym<void(*)(retro_environment_t)>(core_, "retro_set_environment");
    retro_set_video_refresh_ = load_sym<void(*)(retro_video_refresh_t)>(core_, "retro_set_video_refresh");
    retro_set_audio_sample_  = load_sym<void(*)(retro_audio_sample_t)>(core_, "retro_set_audio_sample");
    retro_set_audio_batch_   = load_sym<void(*)(retro_audio_sample_batch_t)>(core_, "retro_set_audio_sample_batch");
    retro_set_input_poll_    = load_sym<void(*)(retro_input_poll_t)>(core_, "retro_set_input_poll");
    retro_set_input_state_   = load_sym<void(*)(retro_input_state_t)>(core_, "retro_set_input_state");
    retro_load_game_         = load_sym<bool(*)(const retro_game_info*)>(core_, "retro_load_game");
    retro_unload_game_       = load_sym<void(*)()>(core_, "retro_unload_game");
    retro_run_               = load_sym<void(*)()>(core_, "retro_run");
    retro_serialize_size_    = load_sym<size_t(*)()>(core_, "retro_serialize_size");
    retro_serialize_         = load_sym<bool(*)(void*, size_t)>(core_, "retro_serialize");
    retro_unserialize_       = load_sym<bool(*)(const void*, size_t)>(core_, "retro_unserialize");
    retro_get_memory_data_   = load_sym<void*(*)(unsigned)>(core_, "retro_get_memory_data");
    retro_get_memory_size_   = load_sym<size_t(*)(unsigned)>(core_, "retro_get_memory_size");

    retro_set_environment_(&NesCore::env_cb_static);
    retro_set_video_refresh_(&NesCore::video_cb_static);
    retro_set_audio_sample_(&NesCore::audio_sample_cb_static);
    retro_set_audio_batch_(&NesCore::audio_batch_cb_static);
    retro_set_input_poll_(&NesCore::input_poll_cb_static);
    retro_set_input_state_(&NesCore::input_state_cb_static);
    retro_init_();
    core_initialized_ = true;

    return true;
}

bool NesCore::load_game(const retro_game_info* info) {
    game_loaded_ = retro_load_game_ ? retro_load_game_(info) : false;
    return game_loaded_;
}

void NesCore::run() {  
    if (retro_run_) retro_run_();
}

size_t NesCore::serialize_size() { 
    return retro_serialize_size_ ? retro_serialize_size_() : 0; 
}

bool NesCore::serialize(void* data, size_t size) { 
    return retro_serialize_ ? retro_serialize_(data, size) : false;
 }
bool NesCore::unserialize(const void* data, size_t size) { 
    return retro_unserialize_ ? retro_unserialize_(data, size) : false;
}

void NesCore::poke_ram(uint16_t memLocation, uint8_t newValue){
    
    if(memLocation > 0x7FF){
        throw std::out_of_range("poke_ram: address out of NES RAM range (0x000-0x7FF)");
    }

    uint8_t* ram = this->writeable_system_ram();

    if(!game_loaded_ || ram==nullptr){  // the core gives a pointer even before load_game()
        throw std::runtime_error("poke_ram: No Game Loaded!");
    }

    ram[memLocation] = newValue;

}

uint8_t NesCore::peek_ram(uint16_t memLocation) const{
    if(memLocation > 0x7FF){
        throw std::out_of_range("peek_ram: address out of NES RAM range (0x000-0x7FF)");
    }

    const uint8_t * ram = this->system_ram();

    if(!game_loaded_ || ram==nullptr){  // the core gives a pointer even before load_game()
        throw std::runtime_error("peek_ram: No Game Loaded!");
    }

    return ram[memLocation];
    
}



// --- Static C-compatible trampolines (no `static` keyword here) ---
bool NesCore::env_cb_static(unsigned cmd, void* data) {
    return s_active_instance ? s_active_instance->env_cb(cmd, data) : false;
}

void NesCore::video_cb_static(const void* data, unsigned width, unsigned height, size_t pitch) {
    if (s_active_instance) {
        s_active_instance->video_cb(data, width, height, pitch);
    }
}

void NesCore::audio_sample_cb_static(int16_t left, int16_t right) {
    if (s_active_instance) {
        s_active_instance->audio_sample_cb(left, right);
    }
}

size_t NesCore::audio_batch_cb_static(const int16_t* data, size_t frames) {
    return s_active_instance ? s_active_instance->audio_batch_cb(data, frames) : frames;
}

void NesCore::input_poll_cb_static() {
    if (s_active_instance) {
        s_active_instance->input_poll_cb();
    }
}

int16_t NesCore::input_state_cb_static(unsigned port, unsigned device, unsigned index, unsigned id) {
    return s_active_instance ? s_active_instance->input_state_cb(port, device, index, id) : 0;
}

// --- Member implementations ---
bool NesCore::env_cb(unsigned cmd, void* data) {
    if (cmd == RETRO_ENVIRONMENT_SET_PIXEL_FORMAT) {
        // The core is *telling* us which format it wants to output. Accept only
        // the one video_cb() knows how to decode; refusing makes the core fall back.
        const auto fmt = *static_cast<const retro_pixel_format*>(data);
        return fmt == RETRO_PIXEL_FORMAT_XRGB8888;
    }
    return false;
}

void NesCore::video_cb(const void* data, unsigned width, unsigned height, size_t pitch) {
    if (!data || !render_) return;
    width_ = width;
    height_ = height;
    screen_rgb_.resize(width * height * 3);

    const auto* pixels = static_cast<const uint8_t*>(data);
    for (unsigned y = 0; y < height; ++y) {
        for (unsigned x = 0; x < width; ++x) {
            const uint8_t* p = pixels + y * pitch + x * 4;
            size_t idx = (y * width + x) * 3;
            screen_rgb_[idx + 0] = p[2];
            screen_rgb_[idx + 1] = p[1];
            screen_rgb_[idx + 2] = p[0];
        }
    }

    if (sink_) {
        sink_->onFrame(screen_rgb_, width, height);
    }
}

void NesCore::audio_sample_cb(int16_t, int16_t) {}

size_t NesCore::audio_batch_cb(const int16_t*, size_t frames) {
    return frames;
}

void NesCore::input_poll_cb() {}

int16_t NesCore::input_state_cb(unsigned port, unsigned device, unsigned, unsigned id) const {
    if (port == 0 && device == RETRO_DEVICE_JOYPAD) {
        if (id == RETRO_DEVICE_ID_JOYPAD_MASK) {
            return static_cast<int16_t>(buttons_);
        }
        if (id < 16) {
            return (buttons_ >> id) & 1;
        }
    }
    return 0;
}



void NesCore::run_frames(uint16_t mask, int frames, bool realtime) {
    constexpr auto frame_time = std::chrono::microseconds(16667);
    buttons_ = mask;

    for (int i = 0; i < frames; ++i) {
        auto t0 = std::chrono::steady_clock::now();
        run();
        if (realtime) {
            auto dt = std::chrono::steady_clock::now() - t0;
            if (dt < frame_time) {
                std::this_thread::sleep_for(frame_time - dt);
            }
        }
    }
}


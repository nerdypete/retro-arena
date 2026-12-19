// include/term.hpp
#pragma once

#include <cstdint>
#include <termios.h>
#include <unordered_map>

class RawTerminalGuard {
public:
    RawTerminalGuard();
    ~RawTerminalGuard();

    // Reads pending kernel key-down/key-up events and returns the current NES button bitmask
    uint16_t poll_nes_buttons();
    bool is_quit_requested() const { return quit_requested_; }

private:
    bool active_ = false;
    bool quit_requested_ = false;
    termios orig_{};
    int evdev_fd_ = -1;
    std::unordered_map<uint16_t, bool> key_down_;
};

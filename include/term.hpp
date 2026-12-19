/// @file term.hpp
/// @brief Raw-terminal / evdev keyboard input for headless play.
#pragma once

#include <cstdint>
#include <termios.h>
#include <unordered_map>

/// @brief RAII guard that puts the terminal in raw mode and reads the keyboard via evdev.
///
/// The constructor switches the terminal to raw mode and opens a keyboard
/// evdev device; the destructor restores the terminal and closes the device.
class RawTerminalGuard {
public:
    RawTerminalGuard();
    ~RawTerminalGuard();

    /// @brief Reads pending kernel key-down/key-up events.
    /// @return The current NES button bitmask.
    uint16_t poll_nes_buttons();
    /// @return true once the user pressed the quit key.
    bool is_quit_requested() const { return quit_requested_; }

private:
    bool active_ = false;          ///< True if raw mode was entered (and must be restored).
    bool quit_requested_ = false;  ///< Set by poll_nes_buttons() when quit is pressed.
    termios orig_{};               ///< Terminal settings to restore on destruction.
    int evdev_fd_ = -1;            ///< Keyboard evdev file descriptor, or -1.
    std::unordered_map<uint16_t, bool> key_down_;  ///< Key code -> currently pressed.
};

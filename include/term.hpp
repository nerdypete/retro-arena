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
///
/// Key mapping: arrows or WASD = D-pad, Z/K = B, X/L = A, Enter = Start,
/// right Shift = Select, Esc or Q = quit.
///
/// @note Reading `/dev/input` usually needs the user to be in the `input` group.
/// src/term.cpp isn't built by CMake at the moment; nes_live uses NesCanvas instead.
class RawTerminalGuard {
public:
    /// Enters raw mode (if stdin is a terminal) and opens the keyboard device.
    RawTerminalGuard();
    /// Restores the terminal settings and closes the keyboard device.
    ~RawTerminalGuard();

    /// @brief Reads pending kernel key-down/key-up events.
    ///
    /// Retries opening the keyboard device if it wasn't found earlier.
    /// @return The current NES button bitmask (`1 << RETRO_DEVICE_ID_JOYPAD_*`),
    ///         or 0 if no keyboard device is open.
    uint16_t poll_nes_buttons();
    /// @return true once the user pressed Esc or Q.
    bool is_quit_requested() const { return quit_requested_; }

private:
    bool active_ = false;          ///< True if raw mode was entered (and must be restored).
    bool quit_requested_ = false;  ///< Set by poll_nes_buttons() when quit is pressed.
    termios orig_{};               ///< Terminal settings to restore on destruction.
    int evdev_fd_ = -1;            ///< Keyboard evdev file descriptor, or -1.
    std::unordered_map<uint16_t, bool> key_down_;  ///< Key code -> currently pressed.
};

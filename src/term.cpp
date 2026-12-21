/// @file term.cpp
/// @brief RawTerminalGuard implementation (Linux evdev keyboard input).
#include "../include/term.hpp"
#include "../lib/libretro.h"

#include <fcntl.h>
#include <filesystem>
#include <linux/input.h>
#include <string>
#include <unistd.h>

namespace {
/// @brief Finds a keyboard among `/dev/input/event*`.
///
/// Picks the first device that reports EV_KEY events and has an Up-arrow key.
/// @return A non-blocking read-only file descriptor, or -1 if none was found.
int open_keyboard_evdev() {
    for (const auto& entry : std::filesystem::directory_iterator("/dev/input")) {
        std::string path = entry.path().string();
        if (path.find("event") == std::string::npos) continue;

        int fd = ::open(path.c_str(), O_RDONLY | O_NONBLOCK);
        if (fd < 0) continue;

        unsigned long ev_bits = 0;
        if (::ioctl(fd, EVIOCGBIT(0, sizeof(ev_bits)), &ev_bits) >= 0 &&
            (ev_bits & (1 << EV_KEY))) {
            unsigned long key_bits[(KEY_MAX / (sizeof(unsigned long) * 8)) + 1] = {};
            if (::ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(key_bits)), key_bits) >= 0) {
                if (key_bits[KEY_UP / (sizeof(unsigned long) * 8)] &
                    (1UL << (KEY_UP % (sizeof(unsigned long) * 8)))) {
                    return fd;
                }
            }
        }
        ::close(fd);
    }
    return -1;
}
}  // namespace

RawTerminalGuard::RawTerminalGuard() : active_(false) {
    if (::isatty(STDIN_FILENO) && ::tcgetattr(STDIN_FILENO, &orig_) == 0) {
        termios raw = orig_;
        raw.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO));
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;
        if (::tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == 0) {
            active_ = true;
        }
    }
    evdev_fd_ = open_keyboard_evdev();
}

RawTerminalGuard::~RawTerminalGuard() {
    if (evdev_fd_ >= 0) {
        ::close(evdev_fd_);
    }
    if (active_) {
        ::tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_);
    }
}

uint16_t RawTerminalGuard::poll_nes_buttons() {
    if (evdev_fd_ < 0) {
        evdev_fd_ = open_keyboard_evdev();
    }
    if (evdev_fd_ < 0) return 0;
    
    input_event ev{};
    while (::read(evdev_fd_, &ev, sizeof(ev)) == sizeof(ev)) {
        if (ev.type == EV_KEY) {
            if (ev.value == 1) key_down_[ev.code] = true;       // Key DOWN
            else if (ev.value == 0) key_down_[ev.code] = false; // Key UP
        }
    }

    if (key_down_[KEY_ESC] || key_down_[KEY_Q]) {
        quit_requested_ = true;
    }

    uint16_t mask = 0;
    if (key_down_[KEY_UP]    || key_down_[KEY_W]) mask |= (1 << RETRO_DEVICE_ID_JOYPAD_UP);
    if (key_down_[KEY_DOWN]  || key_down_[KEY_S]) mask |= (1 << RETRO_DEVICE_ID_JOYPAD_DOWN);
    if (key_down_[KEY_LEFT]  || key_down_[KEY_A]) mask |= (1 << RETRO_DEVICE_ID_JOYPAD_LEFT);
    if (key_down_[KEY_RIGHT] || key_down_[KEY_D]) mask |= (1 << RETRO_DEVICE_ID_JOYPAD_RIGHT);
    if (key_down_[KEY_Z]     || key_down_[KEY_K]) mask |= (1 << RETRO_DEVICE_ID_JOYPAD_B);
    if (key_down_[KEY_X]     || key_down_[KEY_L]) mask |= (1 << RETRO_DEVICE_ID_JOYPAD_A);
    if (key_down_[KEY_ENTER])                     mask |= (1 << RETRO_DEVICE_ID_JOYPAD_START);
    if (key_down_[KEY_RIGHTSHIFT])                mask |= (1 << RETRO_DEVICE_ID_JOYPAD_SELECT);
    return mask;
}

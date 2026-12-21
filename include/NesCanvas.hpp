/// @file NesCanvas.hpp
/// @brief FLTK widget that turns keyboard input into an NES button mask.
#pragma once
#include "libretro.h"
#include <FL/Enumerations.H>
#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <cctype>
#include <cstdint>

/// @brief Game display area that also tracks keyboard input as NES buttons.
///
/// Key mapping: arrows = D-pad, Enter = Start, Shift = Select,
/// Z/K = B, X/L = A.
///
/// Presses are "latched": a key tapped and released between two frames
/// still shows up in the next consume_buttons() call.
class NesCanvas : public Fl_Box {
public:
    /// @brief Returns whether a RAM dump was requested, and clears the request.
    /// @return true if a dump was requested since the last call. Nothing sets
    ///         the request yet, so this is currently always false.
    bool consume_dump_request() {
        bool req = dump_requested_;
        dump_requested_ = false;
        return req;
    }

    /// @brief Creates the canvas and lets it take keyboard focus.
    /// @param x, y Position in the parent window.
    /// @param w, h Size in pixels.
    NesCanvas(int x, int y, int w, int h) : Fl_Box(x, y, w, h) {
        set_visible_focus();
    }

    /// @brief Returns the buttons to apply this frame and clears the latch.
    ///
    /// Call exactly once per frame (from on_tick()).
    /// @return Bitmask of `1 << RETRO_DEVICE_ID_JOYPAD_*` bits.
    uint16_t consume_buttons() {
        uint16_t out = held_buttons_ | latched_buttons_;
        latched_buttons_ = 0;
        return out;
    }

    /// @brief FLTK event handler: updates held/latched buttons on key events.
    ///
    /// Losing focus releases all buttons. X11 auto-repeat key-ups are ignored.
    /// Clicking the canvas gives it focus.
    /// @param event FLTK event type (FL_KEYDOWN, FL_KEYUP, ...).
    /// @return 1 if the event was handled here, otherwise Fl_Box's result.
    int handle(int event) override {
        switch (event) {
            case FL_FOCUS:
                return 1;
            case FL_UNFOCUS:
                held_buttons_ = 0;
                latched_buttons_ = 0;
                return 1;
            case FL_PUSH:
                take_focus();
                return 1;
            case FL_KEYDOWN: {
                int key = Fl::event_key();
                uint16_t bit = map_key(key, Fl::event_text());
                if (bit != 0) {
                    held_buttons_ |= bit;
                    latched_buttons_ |= bit;
                }
                return 1;
            }
            case FL_KEYUP: {
                int key = Fl::event_key();
                if (Fl::get_key(key) != 0) {
                    return 1;  // Ignore X11 auto-repeat synthetic key-up
                }
                uint16_t bit = map_key(key, Fl::event_text());
                if (bit != 0) {
                    held_buttons_ &= ~bit;
                }
                return 1;
            }
            case FL_SHORTCUT:
                take_focus();
                return 1;
            default:
                return Fl_Box::handle(event);
        }
    }

private:
    bool dump_requested_ = false;  ///< RAM dump request flag (nothing sets it yet).

    /// @brief Maps an FLTK key to one NES button bit.
    /// @param key  FLTK key code from Fl::event_key().
    /// @param text Fl::event_text(), used as a fallback for non-ASCII key codes.
    /// @return The button bit, or 0 if the key isn't mapped.
    static uint16_t map_key(int key, const char* text) {
        switch (key) {
            case FL_Up:       return (1 << RETRO_DEVICE_ID_JOYPAD_UP);
            case FL_Down:     return (1 << RETRO_DEVICE_ID_JOYPAD_DOWN);
            case FL_Left:     return (1 << RETRO_DEVICE_ID_JOYPAD_LEFT);
            case FL_Right:    return (1 << RETRO_DEVICE_ID_JOYPAD_RIGHT);
            case FL_Enter:
            case FL_KP_Enter: return (1 << RETRO_DEVICE_ID_JOYPAD_START);
            case FL_Shift_R:
            case FL_Shift_L:  return (1 << RETRO_DEVICE_ID_JOYPAD_SELECT);
            default:          break;
        }

        int ch = 0;
        if (key > 0 && key < 128) {
            ch = std::tolower(static_cast<unsigned char>(key));
        } else if (text && text[0] != '\0') {
            ch = std::tolower(static_cast<unsigned char>(text[0]));
        }

        switch (ch) {
            case 'z':
            case 'k': return (1 << RETRO_DEVICE_ID_JOYPAD_B);
            case 'x':
            case 'l': return (1 << RETRO_DEVICE_ID_JOYPAD_A);
            default:  return 0;
        }
    }

    uint16_t held_buttons_ = 0;     ///< Buttons currently held down.
    uint16_t latched_buttons_ = 0;  ///< Buttons pressed since the last consume_buttons().
};

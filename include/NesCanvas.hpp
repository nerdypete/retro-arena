#pragma once
#include "libretro.h"
#include <FL/Enumerations.H>
#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <cctype>
#include <cstdint>

class NesCanvas : public Fl_Box {
public:
   bool consume_dump_request() {
        bool req = dump_requested_;
        dump_requested_ = false;
        return req;
    }

    NesCanvas(int x, int y, int w, int h) : Fl_Box(x, y, w, h) {
        set_visible_focus();
    }

    // Call this once per frame in on_tick()
    uint16_t consume_buttons() {
        uint16_t out = held_buttons_ | latched_buttons_;
        latched_buttons_ = 0;
        return out;
    }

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
                // if (std::tolower(static_cast<unsigned char>(key)) == 'd') {
                //     dump_requested_ = true;
                // }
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
    bool dump_requested_ = false;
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
            // case 'w': return (1 << RETRO_DEVICE_ID_JOYPAD_UP);
            // case 's': return (1 << RETRO_DEVICE_ID_JOYPAD_DOWN);
            // case 'a': return (1 << RETRO_DEVICE_ID_JOYPAD_LEFT);
            // case 'd': return (1 << RETRO_DEVICE_ID_JOYPAD_RIGHT);
            case 'z':
            case 'k': return (1 << RETRO_DEVICE_ID_JOYPAD_B);
            case 'x':
            case 'l': return (1 << RETRO_DEVICE_ID_JOYPAD_A);
            default:  return 0;
        }
    }

    uint16_t held_buttons_ = 0;
    uint16_t latched_buttons_ = 0;
};

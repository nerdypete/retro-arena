/// @file GameWindow.hpp
/// @brief Top-level FLTK window for nes_live.
#pragma once
#include <FL/Fl_Double_Window.H>
#include "../include/NesCanvas.hpp"

/// @brief Main window; forwards every key event to the NesCanvas.
///
/// FLTK delivers keys to the focused widget; forwarding them here means
/// the game still gets input when another widget (e.g. the HUD) has focus.
class GameWindow : public Fl_Double_Window {
public:
    /// @param w, h   Window size in pixels.
    /// @param title  Window title.
    /// @param canvas Canvas that receives key events (not owned).
    GameWindow(int w, int h, const char* title, NesCanvas* canvas)
        : Fl_Double_Window(w, h, title), canvas_(canvas) {}

    /// @brief Sends FL_KEYDOWN / FL_KEYUP to the canvas; everything else goes to the window.
    /// @param event FLTK event type.
    /// @return Nonzero if the event was handled.
    int handle(int event) override {
        if (event == FL_KEYDOWN || event == FL_KEYUP) {
            return canvas_->handle(event);
        }
        return Fl_Double_Window::handle(event);
    }

private:
    NesCanvas* canvas_;  ///< Key event target (not owned).
};
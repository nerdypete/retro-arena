#include <FL/Fl_Double_Window.H>
#include "../include/NesCanvas.hpp"

class GameWindow : public Fl_Double_Window {
public:
    GameWindow(int w, int h, const char* title, NesCanvas* canvas)
        : Fl_Double_Window(w, h, title), canvas_(canvas) {}

    int handle(int event) override {
        if (event == FL_KEYDOWN || event == FL_KEYUP) {
            return canvas_->handle(event);
        }
        return Fl_Double_Window::handle(event);
    }

private:
    NesCanvas* canvas_;
};
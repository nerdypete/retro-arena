#include <FL/Enumerations.H>
#include <FL/Fl.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_RGB_Image.H>
#include <FL/Fl_Multiline_Output.H>
#include <FL/Fl_Text_Buffer.H>
#include <FL/Fl_Text_Display.H>

#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>

#include "../include/GameWindow.hpp"
#include "../include/NesCanvas.hpp"
#include "../include/ZeldaGame.hpp"
#include "../include/ZeldaObjects.hpp"

constexpr int VIEW_W = 512;  // 2x NES native 256
constexpr int VIEW_H = 480;  // 2x NES native 240
constexpr double FRAME_DT = 1.0 / 60.0;

struct AppState {
    ZeldaGame game;
    NesCanvas* canvas = nullptr;
    Fl_Multiline_Output* hud = nullptr;
    std::unique_ptr<Fl_RGB_Image> base_img;
    std::unique_ptr<Fl_Image> scaled_img;
};

const char* dir_name(uint8_t dir) {
    switch (dir) {
        case 0x01: return "RIGHT";
        case 0x02: return "LEFT";
        case 0x04: return "DOWN";
        case 0x08: return "UP";
        default:   return "-";
    }
}

void on_tick(void* userdata) {
    auto* app = static_cast<AppState*>(userdata);

    uint16_t btns = app->canvas->consume_buttons();

    app->game.step(btns);
    // Update HUD text at 60 FPS
    ZeldaGame::ZeldaHudState s = app->game.hud_state();
    char buf[768];
    int offset = std::snprintf(buf, sizeof(buf),
        "=== ZELDA STATE ===\n"
        "Area:    %s\n"
        "Screen:  0x%02X\n"
        "Mode:    0x%02X\n"
        "Pos:     (%3u, %3u)\n"
        "Facing:  %s (0x%02X)\n\n"
        "=== INVENTORY ===\n"
        "Sword:   %u\n"
        "Rupees:  %u\n"
        "Keys:    %u\n"
        "Bombs:   %u\n"
        "Health:  %d/%d (half-hearts)\n\n"
        "=== INPUT ===\n"
        "Buttons: 0x%04X\n\n"
        "=== ENEMIES (%d) ===\n",
        s.in_dungeon ? "Dungeon" : "Overworld",
        s.screen, s.mode, s.x, s.y,
        dir_name(s.dir), s.dir,
        s.sword, s.rupees, s.keys, s.bombs, s.health_halves, s.max_health_halves,
        btns, s.enemy_count
    );

    for (int i = 0; i < s.enemy_count && offset < static_cast<int>(sizeof(buf)); ++i) {
        const auto& e = s.enemies[i];
        const char* name = ZeldaObjects::enemy_name(e.id);
        if (name == nullptr) {
            offset += std::snprintf(buf + offset, sizeof(buf) - offset,
                "#%u Obj 0x%02X       (%3u,%3u)\n", e.slot, e.id, e.x, e.y);
        } else {
            offset += std::snprintf(buf + offset, sizeof(buf) - offset,
                "#%u %-14s (%3u,%3u)\n", e.slot, name, e.x, e.y);
        }
    }

    if (offset < static_cast<int>(sizeof(buf))) {
        offset += std::snprintf(buf + offset, sizeof(buf) - offset,
            "\n=== PROJECTILES (%d) ===\n", s.proj_count);
    }

    for (int i = 0; i < s.proj_count && offset < static_cast<int>(sizeof(buf)); ++i) {
        const auto& p = s.projectiles[i];
        const char* name = ZeldaObjects::projectile_name(p.id);
        if (name) {
            offset += std::snprintf(buf + offset, sizeof(buf) - offset,
                "#%u %-10s (%3u,%3u) d:%X\n", p.slot, name, p.x, p.y, p.dir);
        } else {
            offset += std::snprintf(buf + offset, sizeof(buf) - offset,
                "#%u Obj 0x%02X   (%3u,%3u) d:%X\n", p.slot, p.id, p.x, p.y, p.dir);
        }
    }


    app->hud->value(buf);
    // Rebuild the wrapper each frame so it never points at a stale buffer
    // (Fl_RGB_Image doesn't copy the pixels; it just keeps the pointer).
    app->base_img = std::make_unique<Fl_RGB_Image>(
        app->game.frame().data(),
        static_cast<int>(app->game.width()),
        static_cast<int>(app->game.height()),
        3);
    app->scaled_img.reset(app->base_img->copy(VIEW_W, VIEW_H));
    app->canvas->image(app->scaled_img.get());
    app->canvas->redraw();

    Fl::repeat_timeout(FRAME_DT, on_tick, userdata);
}

int main(int argc, char** argv) {
    // Usage: nes_live [rom_path] [state_path]   (run from the project root)
    const std::string rom_path   = argc > 1 ? argv[1] : "./roms/LegendofZelda.nes";
    const std::string state_path = argc > 2 ? argv[2] : "zelda_start.state";

    AppState app;
    if (!app.game.init("./lib/fceumm_libretro.so", rom_path, state_path)) {
        return 1;
    }

    app.canvas = new NesCanvas(20, 20, VIEW_W, VIEW_H);
    auto* win = new GameWindow(800, 600, "Zelda Live (FLTK)", app.canvas);
    win->add(app.canvas);

    // Initialize app.hud and add it to the window
    app.hud = new Fl_Multiline_Output(545, 20, 235, 480);
    app.hud->textfont(FL_COURIER);
    app.hud->textsize(14);
    app.hud->clear_visible_focus();
    win->add(app.hud);

    
    app.base_img = std::make_unique<Fl_RGB_Image>(
        app.game.frame().data(),
        static_cast<int>(app.game.width()),
        static_cast<int>(app.game.height()),
        3
    );

    app.scaled_img.reset(app.base_img->copy(VIEW_W, VIEW_H));
    app.canvas->image(app.scaled_img.get());

    win->end();
    win->show();
    app.canvas->take_focus();

    Fl::add_timeout(FRAME_DT, on_tick, &app);
    return Fl::run();
}

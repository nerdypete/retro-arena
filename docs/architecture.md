# Architecture

## The layers

```
┌──────────────────────────────┐   ┌──────────────────────────┐
│  nes_live (FLTK window)      │   │  your AI / training code │
└──────────────┬───────────────┘   └────────────┬─────────────┘
               │ step(), hud_state(), frame()   │ reset(), step()
               ▼                                ▼
┌──────────────────────────────────────────────────────────────┐
│  ZeldaGame: what the game means                              │
│  RAM addresses, health encoding, reward, "done", cheats      │
└──────────────────────────────┬───────────────────────────────┘
                               │ has a NesCore (composition)
                               ▼
┌──────────────────────────────────────────────────────────────┐
│  NesCore: running an emulator                                │
│  load core and ROM, run frames, buttons, save states,        │
│  video conversion, checked RAM access (peek_ram / poke_ram)  │
└──────────────────────────────┬───────────────────────────────┘
                               │ dlopen() + C function pointers
                               ▼
┌──────────────────────────────────────────────────────────────┐
│  fceumm_libretro.so: the actual NES emulator                 │
└──────────────────────────────────────────────────────────────┘
```

Each layer only knows about the one below it. `NesCore` knows nothing about Zelda. `ZeldaGame` never calls the libretro API directly.

## The classes

### `NesCore` (`include/NesCore.hpp`, `src/NesCore.cpp`)

Wraps one libretro core.

- **Loading:** `init()` opens the `.so` with `dlopen()` and looks up each libretro function with `dlsym()`. `load_game()` hands the ROM bytes to the core.
- **Running:** `run()` emulates one frame. `run_frames(mask, n, realtime)` holds a button mask for `n` frames, optionally sleeping to keep 60 fps.
- **Input:** `set_buttons(mask)` sets which buttons are held. The core asks for them through the input callback during `run()`.
- **Video:** the core calls back with each frame in XRGB8888 format, and `NesCore` converts it into `screen_rgb_` (RGB, 3 bytes per pixel). `set_render(false)` skips that conversion for speed.
- **Save states:** `serialize()` / `unserialize()` save and restore the whole emulator.
- **RAM:**
  - `peek_ram(addr)` reads one byte and `poke_ram(addr, value)` writes one. Both throw `std::out_of_range` for addresses past `0x7FF`, and `std::runtime_error` if no game is loaded.
  - `system_ram()` returns a read-only pointer to all 2 KB.
  - Prefer the checked functions for anything that writes.

### `ZeldaGame` (`include/ZeldaGame.hpp`, `src/ZeldaGame.cpp`)

Turns raw emulator state into Zelda concepts, and provides the RL interface.

- `init()` loads the core, the ROM and the start state, and runs the boot sequence if there's no saved state.
- `reset()`, `step()`, `is_done()`, `set_render()`: the RL interface. See [rl-interface.md](rl-interface.md).
- **Health:**
  - `get_health_halves()` and `get_max_health_halves()` read it.
  - `decode_health()` and `encode_health()` convert between RAM bytes and half-hearts. They're static pure functions, so they can be tested without the emulator.
  - `set_health_halves()` writes health. It clamps the value to the valid range and writes through `poke_ram`.
- **Inspection:** `hud_state()` gathers Link's position, inventory, health, enemies and projectiles into one struct, which the window's side panel uses.

### `GameStreamer` (`include/GameStreamer.hpp`)

An optional `IFrameSink` that pipes frames into `ffmpeg` and streams them as video over UDP. `start_catch_stream.sh` plays the stream with `ffplay`. The opener and closer functions are passed in (dependency injection), so tests can use a temp file instead of ffmpeg. It isn't connected in `nes_live` at the moment.

### Window classes (`include/NesCanvas.hpp`, `include/GameWindow.hpp`, `src/nes_live.cpp`)

`NesCanvas` turns keyboard events into a button mask. It "latches" key presses, so a tap shorter than one frame still registers. `GameWindow` forwards key events to the canvas. `nes_live.cpp` runs a 60 Hz timer: read the buttons, `step()`, update the image and the HUD text.

## One frame, step by step

1. Your code calls `ZeldaGame::step(buttons, frames)`.
2. `ZeldaGame` calls `NesCore::set_buttons()`, then `NesCore::run()` once per frame.
3. Inside `run()`, the core calls back into `NesCore`:
   - **input callback:** "which buttons are held?" `NesCore` returns the mask.
   - **video callback:** the finished frame. `NesCore` converts it to RGB if rendering is on.
4. After each frame, `ZeldaGame` reads RAM to update the reward and check for death.
5. `step()` returns `{reward, done}`.

## Design decisions

**Only one `NesCore` per process.** Libretro callbacks are plain C function pointers with no "user data" argument, so they reach the C++ object through one static pointer. Also, `dlopen()` on the same file returns the same handle, so two instances would share the same emulator state. The constructor throws `std::logic_error` if an instance already exists. To run environments in parallel, use one process per environment.

**`NesCore` can't be copied or moved.** It owns the `dlopen()` handle, and a copy would close it twice.

**Composition, not inheritance.** A Zelda game *has an* emulator; it isn't one. So `ZeldaGame` holds a `NesCore` member instead of inheriting from it. That keeps `NesCore`'s low-level functions out of `ZeldaGame`'s public interface.

**Checked memory access.** All writes go through `poke_ram`, which checks the address and that a game is loaded. Game code like `set_health_halves` builds on that, so the checks live in one place.

**The start state is kept in memory.** `reset()` restores a byte buffer instead of reading a file, which makes resets cheap enough to do thousands of times.

**The emulator is deterministic.** The same start state and the same inputs give exactly the same frames. Tests check this, because RL experiments depend on it.

## Planned

- **A RAM map:** a list of named RAM fields (`RamField { name, address }`) that a game fills in, with generic, bounds-checked `read` / `poke` built on it. It could also produce a feature vector for models.
- **A `NesGame` base class:** once a second game exists (Spy vs Spy is the likely candidate), move the game-independent parts of `ZeldaGame` (`init`, `reset`, `step`, render control) into a base class. Each game would then override `compute_reward()` and `is_done()`.

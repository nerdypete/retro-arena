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

- `init()` loads the core, the ROM and the start state. If there's no valid saved state, it runs the boot sequence from `data/zelda_boot.csv` (rows of `buttons,frames`, e.g. `START,5`) and saves the result.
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

**Rule for what may touch `core_`.** `ZeldaGame`'s functions fall into four groups:

| Group | Touches `core_`? | Examples |
|---|---|---|
| Pure decoders | never | `decode_health`, `encode_health` |
| Memory access | only through `peek_ram` / `poke_ram` | `get_health`, `get_game_mode`, `get_level`, `set_health_halves` |
| Emulator control | runs frames, sets buttons, loads states | `init`, `reset`, `step` |
| Game logic | never; asks the memory-access functions | `compute_reward`, `is_done` |

New code should follow the same split. It's also how `ZeldaGame` will be divided in step 2 of the roadmap.

## Roadmap

Each step makes the next one easier. Keep the tests passing after every change.

### Done so far

- Named RAM fields: `RamField` (`include/RamField.hpp`), the `ZeldaRam` addresses and `ZeldaMode` values (`include/ZeldaRam.hpp`).
- Checked memory access (`peek_ram` / `poke_ram`), and getters so that game logic doesn't read RAM directly (`reset`, `compute_reward`, `is_done`).
- Enemy and projectile name tables moved out of `ZeldaGame` into `ZeldaObjects` (`include/ZeldaObjects.hpp`).
- All RAM access goes through `read()` / `write()`, which reject a slot outside the field's `RamField::count` (so `read(HEARTS, 3)` throws instead of reading another byte).
- Boot-script parsing is a pure function (`parse_boot_script()`, `include/BootScript.hpp`), tested without the emulator.
- `hud_state()` reads RAM only through getters, including the object-slot tables (`ZeldaRam::OBJ_*`, `get_object()`). Characterization tests (`HudStateTest`) pin its output.

### 1. Fill the test gaps ✅ done

- `NesCore`: `peek_ram` / `poke_ram` throw `std::out_of_range` at `0x800`, and `std::runtime_error` when no game is loaded (`NesCoreTest`). Writing these found a bug: the core hands out a RAM pointer right after `init()`, so the "no game" check now also uses `game_loaded_`.
- `encode_health`: hand-derived values and the round trip `decode(encode(x)) == x` (`EncodeHealthTest`).
- `set_health_halves`: clamps above the max and below 0, and keeps the container count (`SetHealthReturnsClampedValue`).
- Start-state getters: game mode `0x05`, screen `0x77`, level `0` (`HudStateTest.StartState`).

### 2. Extract `ZeldaMemory`

Move the memory-access group into its own class, which holds a reference to the `NesCore`. `ZeldaGame` keeps the game logic and emulator control. This is Fowler's *Extract Class*: `ZeldaGame` currently changes for two unrelated reasons (RAM layout and reward design).

### 3. Tools for verifying RAM

- **A RAM watcher:** log or highlight every byte that changes, labeled with `RamField` names where known.
- **A save-state hotkey in `nes_live`:** save the current moment to a file, to use as a test fixture.

### 4. Verify the rest of the RAM map

Prioritized by value to an agent:

1. Link: position, direction, invincibility/"just hit" timer
2. Enemies: slot types, positions, how many are left on the screen. Check the ID names one type at a time, each with a saved state and a test.
3. The sword. Getting it is a natural first training goal.
4. Level and screen
5. Rupees, keys, bombs, other items

Update [zelda-ram-map.md](zelda-ram-map.md) as each address is confirmed.

### Later

- **A `NesGame` base class:** once a second game exists (Spy vs Spy is the likely candidate), move the game-independent parts of `ZeldaGame` (`init`, `reset`, `step`, render control) into a base class. Each game would then override `compute_reward()` and `is_done()`.
- **A feature vector for models,** built by looping over a game's list of `RamField`s.

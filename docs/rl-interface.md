# Using retro-arena as an RL environment

`ZeldaGame` follows the usual reset/step pattern of RL environments.

## A minimal loop

```cpp
#include "ZeldaGame.hpp"
#include <random>

int main() {
    ZeldaGame game;
    if (!game.init()) return 1;      // run from the project root
    game.set_render(false);          // skip image conversion if your model only reads RAM

    std::mt19937 rng(0);
    for (int episode = 0; episode < 10; ++episode) {
        game.reset();
        float total = 0;
        for (int t = 0; t < 5000; ++t) {
            uint16_t action = pick_action(game, rng);     // your policy
            ZeldaGame::StepResult r = game.step(action, 4);
            total += r.reward;
            if (r.done) break;
        }
    }
}
```

To compile against the library, link `build/libnes_core.a` and `-ldl`, and add `include/` and `lib/` to the include path. The simplest approach is to add your program as another target in `CMakeLists.txt` that links `nes_core`.

## Lifecycle

| Call | What it does |
|---|---|
| `init(core, rom, state, boot)` | Loads everything. Call once. Returns `false` on failure. All arguments have defaults. `boot` is the CSV of button presses (`data/zelda_boot.csv`) used to create the start state when `state` is missing or invalid. |
| `reset()` | Restores the start state from memory and runs one frame. Clears the reward's tracking (visited screens, previous health). |
| `step(buttons, frames = 1)` | Holds `buttons` for `frames` frames and returns `StepResult { float reward; bool done; }`. Stops early if Link dies. |
| `is_done()` | True while the game is in its death sequence (game mode `0x11`). |

**Only one `ZeldaGame` per process.** Creating a second one throws `std::logic_error`. For parallel environments, run several processes.

## Actions

An action is a 16-bit mask of held buttons, with bit numbers from `libretro.h`:

| Button | Bit | Mask |
|---|---|---|
| B (Zelda: use item) | 0 | `0x001` |
| Select | 2 | `0x004` |
| Start (Zelda: pause menu) | 3 | `0x008` |
| Up | 4 | `0x010` |
| Down | 5 | `0x020` |
| Left | 6 | `0x040` |
| Right | 7 | `0x080` |
| A (Zelda: sword) | 8 | `0x100` |

Combine buttons with `|`, for example `(1 << RETRO_DEVICE_ID_JOYPAD_UP) | (1 << RETRO_DEVICE_ID_JOYPAD_A)`.

Zelda doesn't need all 512 combinations. A small fixed list is easier to learn: the 4 directions, A, B, "nothing", and maybe each direction combined with A.

## Frame skip

`step(action, 4)` holds the action for 4 frames and returns the summed reward. Most game-playing agents act every 4 frames: it's 4× fewer decisions, and the game barely changes in one frame. Only the last of those frames is converted to an image.

## Observations

| Source | What you get |
|---|---|
| `frame()`, `width()`, `height()` | The last rendered image: RGB, 3 bytes per pixel, 256×240, row by row. |
| `ram()` | A read-only pointer to all 2 KB of NES RAM. |
| `hud_state()` | Decoded state: Link's position and direction, screen, level, health, inventory, up to 11 enemies and 6 projectiles with positions. |
| `get_health_halves()`, `get_max_health_halves()` | Health in half-hearts (3 full hearts = 6). |

Reading RAM is more reliable and much cheaper than reading pixels. With rendering off, a model can work entirely from RAM values. See [zelda-ram-map.md](zelda-ram-map.md) for what each address means.

## Reward

The current reward is a **placeholder** in `ZeldaGame::compute_reward()`, so replace it with your own design:

- **health change:** `+1` per half-heart gained, `-1` per half-heart lost
- **exploration:** `+1` the first time Link stands on each screen during an episode (it counts only once normal play resumes there, so screen-scroll transitions don't count)

A death therefore costs about −6 for a 3-heart Link.

## Setting up situations ("cheats")

`set_health_halves(n)` sets Link's health and clamps `n` to the range 0 to max. Use it to start episodes in particular situations, for example training with low health. The general building blocks are `NesCore::peek_ram` and `poke_ram`, which check the address and that a game is loaded.

## Performance

On the development machine (one CPU core), it runs about **5,700 frames/sec** with rendering on and about **6,000** with it off. That's roughly 100× real time. The emulator itself is the slow part, so for more throughput run more processes, not fewer images.

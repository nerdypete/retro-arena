# retro-arena

A small C++ front end for NES games, built to be used as a **reinforcement-learning environment**. It runs a game through a [libretro](https://www.libretro.com/) emulator core (fceumm), reads the game's RAM to work out rewards and when an episode ends, and lets an AI agent press buttons one step at a time.

The first supported game is *The Legend of Zelda*. You can also play it yourself in a window, with a live panel showing what the code reads from RAM.

This is a personal learning project.

## Status

| Works | Not yet |
|---|---|
| Loading and running a ROM through libretro | More than one emulator per process |
| Playable window with a live RAM panel (`nes_live`) | A generic base class for other games |
| `reset()` / `step()` interface with frame skip | Verified enemy ID names (see the [RAM map](docs/zelda-ram-map.md)) |
| Health, game mode and death detection from RAM (checked against the real game) | Python bindings |
| Safe RAM access (`peek_ram` / `poke_ram`) and a health "cheat" (`set_health_halves`) | |
| Deterministic replays, about 5,000–6,000 emulated frames/sec | |

## Requirements

Developed on Fedora Linux. You need:

- a C++17 compiler (GCC), CMake 3.16+
- [FLTK](https://www.fltk.org/) 1.4 (for the window)
- [GoogleTest](https://github.com/google/googletest) (optional, for the tests)

On Fedora:
```bash
sudo dnf install gcc-c++ cmake fltk-devel gtest-devel
```

## Setup

The repository does **not** include the emulator core or any game ROMs, so you need to add two files yourself.

1. **The fceumm libretro core**, saved as `lib/fceumm_libretro.so`. Download a prebuilt Linux build from the libretro buildbot (`fceumm_libretro.so.zip`), or build it from source at [libretro/libretro-fceumm](https://github.com/libretro/libretro-fceumm).
2. **A ROM you own**, saved as `roms/LegendofZelda.nes`.

The first run plays through the title and file-select screens automatically, using the button presses listed in `data/zelda_boot.csv`, and saves the result as `zelda_start.state`. Later runs, and every `reset()`, start from that save. If you edit the CSV, delete `zelda_start.state` so it's rebuilt.

## Build

```bash
cmake -S . -B build
cmake --build build -j
```

This builds:

- `build/nes_live`: the playable window
- `build/nes_tests`: the test suite, only if GoogleTest is installed

## Run

Run from the project root, because the core, ROM and state paths are relative:

```bash
./build/nes_live                                  # default ROM and state
./build/nes_live roms/other.nes other.state       # optional: ROM path, state path
```

| Key | NES button |
|---|---|
| Arrow keys | D-pad |
| `X` or `L` | A |
| `Z` or `K` | B |
| Enter | Start |
| Shift | Select |

## Tests

```bash
./build/nes_tests                                 # everything
./build/nes_tests --gtest_filter='DecodeHealth*'  # one group
```

Tests that need the ROM and core skip themselves if those files are missing. See [docs/testing.md](docs/testing.md), which also covers code coverage.

## Documentation

- [Architecture](docs/architecture.md): how the pieces fit together, and why
- [Using it as an RL environment](docs/rl-interface.md): `reset`, `step`, observations, actions, rewards
- [Zelda RAM map](docs/zelda-ram-map.md): the memory addresses the code reads, and how sure we are of each
- [Testing](docs/testing.md): how the tests are organized and how to write new ones
- [Diagrams](docs/diagrams.md): component and sequence diagrams (rendered by Doxygen)

### API reference and UML diagrams

The headers have Doxygen comments. With `doxygen` and `graphviz` installed (`sudo dnf install doxygen graphviz`):

```bash
cmake --build build --target docs   # or just: doxygen
xdg-open build/docs/html/index.html
```

Each class page has a UML class diagram, a collaboration ("has-a") graph, include graphs, and call/caller graphs for every function.

## Project layout

```
include/      headers (NesCore, ZeldaGame, GameStreamer, window classes)
src/          implementation, plus nes_live.cpp (the window program)
tests/        GoogleTest tests, one file per class
lib/          libretro.h (included); fceumm_libretro.so (you supply it)
data/         zelda_boot.csv (the boot sequence's button presses)
roms/         your ROMs (ignored by git)
docs/         documentation
```

## Legal

ROMs, save states and the core binary are excluded by `.gitignore`. Don't commit them. Use only ROMs you own. The fceumm core is GPL-licensed, and `libretro.h` is MIT-licensed.

# Testing

The tests use [GoogleTest](https://github.com/google/googletest). They build into one program, `build/nes_tests`.

## Running

```bash
cmake --build build && ./build/nes_tests
./build/nes_tests --gtest_filter='GameStreamer*'    # tests whose name matches
./build/nes_tests --gtest_list_tests                # list without running
cd build && ctest                                   # the same tests, through CMake
```

Run `nes_tests` from the project root. Tests that need the emulator find the core, ROM and state by relative path. (`ctest` sets the working directory itself.)

In VS Code, the TestMate and CMake Tools extensions show the same tests in the Testing panel.

## Where tests live

One test file per class:

| File | Tests | Needs ROM/core? |
|---|---|---|
| `tests/BootScript_test.cpp` | `ParseButtonsTest`, `BootScriptTest`: boot CSV parsing from plain strings (bad rows, comments, line numbers) | no |
| `tests/GameStreamer_test.cpp` | streaming with a fake pipe, error when the pipe fails | no |
| `tests/NesCore_test.cpp` | `peek_ram` / `poke_ram`: `std::runtime_error` with no game (before `init()`, and after `init()` but before `load_game()`), `std::out_of_range` at `0x800`, the `0x7FF` boundary | not for the before-`init()` and bad-address cases |
| `tests/ZeldaGame_test.cpp` | `ZeldaGameTest`: start state, reset determinism, frame skip, one-instance rule, setting health (and its clamping), object-slot range check, missing/invalid state file, missing boot CSV, missing ROM | yes |
| | `DecodeHealthTest`: health decoding at each boundary | no |
| | `EncodeHealthTest`: hand-derived bytes, and the `decode(encode(x)) == x` round trip for 0–32 | no |
| | `HudStateTest`: characterization tests that pin `hud_state()`'s output | yes |

**Adding a new test file?** List it in `add_executable(nes_tests ...)` in `CMakeLists.txt`, or it won't be compiled. Adding a `TEST` to an existing file needs no CMake change.

## Code coverage

The CMake option `ENABLE_COVERAGE` (on in `.vscode/settings.json`) builds with `--coverage`. In VSCodium, run the task **Coverage (lcov)**: it builds, runs `nes_tests`, and writes `build/lcov.info` for your `src/` and `include/` files. The Coverage Gutters extension then marks covered and missed lines (click **Watch** in the status bar).

From a terminal, the same steps are:

```bash
lcov --zerocounters --directory build
./build/nes_tests
lcov --capture --directory build --output-file build/lcov.info --ignore-errors mismatch,inconsistent,unused
lcov --extract build/lcov.info "$PWD/src/*" "$PWD/include/*" --output-file build/lcov.info
lcov --summary build/lcov.info
```

## Tests that need the game

Tests that load the real ROM start with `REQUIRE_ASSETS();`. If the ROM or core is missing, for example on a fresh clone, the test is **skipped** instead of failing.

Because only one `NesCore` can exist at a time, create each `ZeldaGame` as a local variable inside the test. It's destroyed at the end of the test, before the next one starts.

## Anatomy of a test

```cpp
TEST(DecodeHealthTest, TookOneHit) {
    // Arrange: inputs whose correct answer you know
    // Act: call the code being tested
    ZeldaGame::HealthInfo h = ZeldaGame::decode_health(0x22, 0x7F);

    // Assert: check the result
    EXPECT_EQ(h.current_halves, 5);
    EXPECT_EQ(h.max_halves, 6);
}
```

| Macro | Use |
|---|---|
| `EXPECT_EQ(a, b)` | equal; the test continues if it fails |
| `ASSERT_EQ(a, b)` / `ASSERT_TRUE(x)` | stops the test if it fails; use when later lines depend on it (e.g. `ASSERT_TRUE(g.init())`) |
| `EXPECT_THROW(stmt, Type)` | `stmt` throws that exception type |
| `EXPECT_EQ(a, b) << "msg"` | adds a message to the failure output; useful inside loops |

## Guidelines from this project

- **Work out expected values by hand**, from how the thing should behave, not by running the code and copying its output. A test that copies the output only proves the code agrees with itself. Hand-derived values caught a real misunderstanding of the health encoding here.
- **Check that a test can fail.** Break the expected value or exception type once, and watch it go red.
- **Test the boundaries.** Off-by-one bugs live where an `if` switches: `0x7F` vs `0x80`, the last valid address `0x7FF` vs the first invalid `0x800`.
- **Keep testable logic in pure functions.** `decode_health` and `encode_health` take bytes and return values, so they're tested in microseconds without the emulator. Moving logic into a static function to make it testable is a normal refactor.
- **Use a round trip for encode/decode pairs:** `decode(encode(x)) == x` for every valid `x`.
- **Don't `try/catch` inside tests.** GoogleTest already fails a test on an unexpected exception. Catching it hides the failure.
- **Fake what's slow or external.** `GameStreamer` takes its pipe opener as a parameter, so the test passes a lambda that returns a temp file instead of starting ffmpeg (dependency injection).
- **Write a failing test for a bug before fixing it.** It proves the bug is real, and stops it from coming back.
- **Run the tests before every commit.**

## Ideas for tests to add

- `set_health_halves`: every value from 0 to max reads back correctly (clamping is covered by `SetHealthReturnsClampedValue`).
- `set_health_halves` with `0x00` poked into RAM address `0x0F`, which guards against a bug that was fixed.

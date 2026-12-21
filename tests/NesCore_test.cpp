#include <gtest/gtest.h>
#include "NesCore.hpp"

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>

// peek_ram / poke_ram checks. The NesCore in each test is a local, so it's
// destroyed before the next test (only one may exist per process).

namespace {
    constexpr const char* CORE_PATH = "./lib/fceumm_libretro.so";
    constexpr const char* ROM_PATH  = "./roms/LegendofZelda.nes";

    constexpr uint16_t LAST_ADDR  = 0x07FF;  // last byte of the 2 KB of RAM
    constexpr uint16_t FIRST_BAD  = 0x0800;  // first address past it

    /// Loads the core and the ROM into @p core. @p rom must outlive the game.
    bool load_zelda(NesCore& core, std::vector<uint8_t>& rom) {
        std::ifstream in(ROM_PATH, std::ios::binary);
        rom.assign(std::istreambuf_iterator<char>(in), {});
        if (rom.empty() || !core.init(CORE_PATH)) return false;
        retro_game_info info{ROM_PATH, rom.data(), rom.size(), nullptr};
        return core.load_game(&info);
    }
}  // namespace

#define REQUIRE_CORE()                                                       \
    if (!std::filesystem::exists(CORE_PATH)) {                               \
        GTEST_SKIP() << "core not found (run from the project root)";        \
    }

#define REQUIRE_CORE_AND_ROM()                                               \
    REQUIRE_CORE();                                                          \
    if (!std::filesystem::exists(ROM_PATH)) {                                \
        GTEST_SKIP() << "ROM not found (run from the project root)";         \
    }

// --- No game loaded: need nothing, or only the core ------------------------

TEST(NesCoreTest, PeekBeforeInitThrowsRuntimeError) {
    NesCore core;
    EXPECT_THROW(core.peek_ram(0x0000), std::runtime_error);
}

TEST(NesCoreTest, PokeBeforeInitThrowsRuntimeError) {
    NesCore core;
    EXPECT_THROW(core.poke_ram(0x0000, 0x42), std::runtime_error);
}

// fceumm hands out a RAM pointer as soon as it's initialised, before any ROM
// is loaded, so "pointer is null" alone doesn't mean "no game".
TEST(NesCoreTest, PeekAfterInitWithoutGameThrowsRuntimeError) {
    REQUIRE_CORE();
    NesCore core;
    ASSERT_TRUE(core.init(CORE_PATH));
    EXPECT_THROW(core.peek_ram(0x0000), std::runtime_error);
}

TEST(NesCoreTest, PokeAfterInitWithoutGameThrowsRuntimeError) {
    REQUIRE_CORE();
    NesCore core;
    ASSERT_TRUE(core.init(CORE_PATH));
    EXPECT_THROW(core.poke_ram(0x0000, 0x42), std::runtime_error);
}

// The address is checked first, so a bad address is out_of_range even with no game.
TEST(NesCoreTest, AddressPastRamThrowsOutOfRangeEvenWithoutGame) {
    NesCore core;
    EXPECT_THROW(core.peek_ram(FIRST_BAD), std::out_of_range);
    EXPECT_THROW(core.poke_ram(FIRST_BAD, 0x42), std::out_of_range);
}

// --- Game loaded: the boundary at 0x7FF / 0x800 -----------------------------

TEST(NesCoreTest, LastAddressReadsAndWrites) {
    REQUIRE_CORE_AND_ROM();
    NesCore core;
    std::vector<uint8_t> rom;
    ASSERT_TRUE(load_zelda(core, rom));

    EXPECT_NO_THROW(core.peek_ram(0x0000));
    core.poke_ram(LAST_ADDR, 0xA5);
    EXPECT_EQ(core.peek_ram(LAST_ADDR), 0xA5);
    core.poke_ram(LAST_ADDR, 0x5A);
    EXPECT_EQ(core.peek_ram(LAST_ADDR), 0x5A);
}

TEST(NesCoreTest, FirstAddressPastRamThrowsOutOfRange) {
    REQUIRE_CORE_AND_ROM();
    NesCore core;
    std::vector<uint8_t> rom;
    ASSERT_TRUE(load_zelda(core, rom));

    EXPECT_THROW(core.peek_ram(FIRST_BAD), std::out_of_range);
    EXPECT_THROW(core.poke_ram(FIRST_BAD, 0x42), std::out_of_range);
    EXPECT_THROW(core.peek_ram(0xFFFF), std::out_of_range);
}

TEST(NesCoreTest, FailedPokeLeavesRamUnchanged) {
    REQUIRE_CORE_AND_ROM();
    NesCore core;
    std::vector<uint8_t> rom;
    ASSERT_TRUE(load_zelda(core, rom));

    const std::vector<uint8_t> before(core.system_ram(), core.system_ram() + 0x800);
    EXPECT_THROW(core.poke_ram(FIRST_BAD, 0x42), std::out_of_range);
    const std::vector<uint8_t> after(core.system_ram(), core.system_ram() + 0x800);
    EXPECT_EQ(before, after);
}

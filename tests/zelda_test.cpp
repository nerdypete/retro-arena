#include <gtest/gtest.h>
#include "ZeldaGame.hpp"

#include <filesystem>
#include <stdexcept>

// These tests need the real core + ROM and must run from the project root.
#define REQUIRE_ASSETS()                                                     \
    if (!std::filesystem::exists("./roms/LegendofZelda.nes") ||              \
        !std::filesystem::exists("./lib/fceumm_libretro.so")) {              \
        GTEST_SKIP() << "ROM/core not found (run from the project root)";    \
    }

namespace {
    constexpr uint16_t RIGHT = 1 << RETRO_DEVICE_ID_JOYPAD_RIGHT;
    constexpr uint16_t UP    = 1 << RETRO_DEVICE_ID_JOYPAD_UP;

    size_t hash_frame(const std::vector<uint8_t>& f) {
        size_t h = 0;
        for (uint8_t b : f) h = h * 131 + b;
        return h;
    }


    // Zelda RAM addresses (verified against this ROM by playing until death)
    constexpr uint16_t RAM_LEVEL        = 0x0010;  // 0 = overworld, 1..9 = dungeon
    constexpr uint16_t RAM_GAME_MODE    = 0x0012;  // 0x05 = normal play, 0x11 = dying
    constexpr uint16_t RAM_SCREEN       = 0x00EB;
    constexpr uint16_t RAM_HEARTS       = 0x066F;  // hi nibble: containers-1, lo nibble: full hearts
    constexpr uint16_t RAM_PARTIAL      = 0x0670;  // 0x00 empty, 0x01-0x7F half, 0x80-0xFF full
    constexpr uint8_t  MODE_DYING       = 0x11;

}  // namespace




TEST(ZeldaGameTest, StartStateHasFullHealth) {
    REQUIRE_ASSETS();
    ZeldaGame g;
    ASSERT_TRUE(g.init());
    EXPECT_EQ(g.width(), 256u);
    EXPECT_EQ(g.height(), 240u);
    EXPECT_EQ(g.health_halves(), 6);      // 3 full hearts
    EXPECT_EQ(g.max_health_halves(), 6);  // 3 containers
    EXPECT_FALSE(g.is_done());
}

TEST(ZeldaGameTest, TakeOneHitHealthCheck){
    REQUIRE_ASSETS();
    ZeldaGame g;
    /// Take a hit
    ASSERT_TRUE(g.init());
    EXPECT_EQ(g.width(), 256u);
    EXPECT_EQ(g.height(), 240u);
    g.poke_ram(RAM_PARTIAL, 0x7f);
    EXPECT_EQ(g.health_halves(), 5);      // 3 full hearts // expect 
    EXPECT_EQ(g.max_health_halves(), 6);  // 3 containers
    EXPECT_FALSE(g.is_done());
}

TEST(ZeldaGameTest, ResetIsDeterministic) {
    REQUIRE_ASSETS();
    ZeldaGame g;
    ASSERT_TRUE(g.init());

    size_t hashes[2];
    for (size_t& h : hashes) {
        g.reset();
        for (int i = 0; i < 150; ++i) g.step(i % 2 ? RIGHT : UP, 4);
        h = hash_frame(g.frame());
    }
    EXPECT_EQ(hashes[0], hashes[1]);
}

TEST(ZeldaGameTest, FrameSkipMatchesSingleSteps) {
    REQUIRE_ASSETS();
    ZeldaGame g;
    ASSERT_TRUE(g.init());

    g.reset();
    for (int i = 0; i < 100; ++i) g.step(RIGHT, 4);
    const size_t skipped = hash_frame(g.frame());

    g.reset();
    for (int i = 0; i < 400; ++i) g.step(RIGHT, 1);
    EXPECT_EQ(hash_frame(g.frame()), skipped);
}

TEST(ZeldaGameTest, SecondInstanceThrows) {
    REQUIRE_ASSETS();
    ZeldaGame g;
    EXPECT_THROW({ ZeldaGame other; }, std::logic_error);
}

TEST(DecodeHealthTest, FullHealthAtStart){
    ZeldaGame::HealthInfo h = ZeldaGame::decode_health(0x22, 0xff);
    EXPECT_EQ(h.current_halves, 6);
    EXPECT_EQ(h.max_halves, 6);
}

TEST(DecodeHealthTest, TookOneHit){
    ZeldaGame::HealthInfo h = ZeldaGame::decode_health(0x22, 0x7F);
    EXPECT_EQ(h.current_halves, 5);
    EXPECT_EQ(h.max_halves, 6);
}


TEST(DecodeHealthTest, Dead){
    ZeldaGame::HealthInfo h = ZeldaGame::decode_health(0x20, 0x00);
    EXPECT_EQ(h.current_halves, 0);
    EXPECT_EQ(h.max_halves, 6);
}


TEST(DecodeHealthTest, HalfHeartLeft){
    ZeldaGame::HealthInfo h = ZeldaGame::decode_health(0x20, 0x01);
    EXPECT_EQ(h.current_halves, 1);
    EXPECT_EQ(h.max_halves, 6);
}


TEST(DecodeHealthTest, FullHeartLeft){
    ZeldaGame::HealthInfo h = ZeldaGame::decode_health(0x20, 0x80);
    EXPECT_EQ(h.current_halves, 2);
    EXPECT_EQ(h.max_halves, 6);
}


TEST(DecodeHealthTest, MaxFull){
    ZeldaGame::HealthInfo h = ZeldaGame::decode_health(0xFF, 0xFF);
    EXPECT_EQ(h.current_halves, 32);
    EXPECT_EQ(h.max_halves, 32);
}
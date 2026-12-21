#include <gtest/gtest.h>
#include "ZeldaGame.hpp"
#include "ZeldaRam.hpp"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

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

}  // namespace




TEST(ZeldaGameTest, StartStateHasFullHealth) {
    REQUIRE_ASSETS();
    ZeldaGame g;
    ASSERT_TRUE(g.init());
    EXPECT_EQ(g.width(), 256u);
    EXPECT_EQ(g.height(), 240u);
    EXPECT_EQ(g.get_health_halves(), 6);      // 3 full hearts
    EXPECT_EQ(g.get_max_health_halves(), 6);  // 3 containers
    EXPECT_FALSE(g.is_done());
}

TEST(ZeldaGameTest, TakeOneHitHealthCheck){
    REQUIRE_ASSETS();
    ZeldaGame g;
    
    ASSERT_TRUE(g.init());
    EXPECT_EQ(g.width(), 256u);
    EXPECT_EQ(g.height(), 240u);
    
    //take a hit
    
    g.set_health_halves(g.get_max_health_halves() - 1); 

    EXPECT_EQ(g.get_health_halves(), 5);      // 6 - 1 = 5
    EXPECT_EQ(g.get_max_health_halves(), 6);  // 3 containers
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

TEST(ZeldaGameTest, MissingStateFileIsCreatedByBootSequence) {
    REQUIRE_ASSETS();
    const auto path = std::filesystem::temp_directory_path() / "nes_test_missing.state";
    std::filesystem::remove(path);

    ZeldaGame g;
    ASSERT_TRUE(g.init("./lib/fceumm_libretro.so", "./roms/LegendofZelda.nes", path.string()));
    EXPECT_TRUE(std::filesystem::exists(path));
    EXPECT_GT(std::filesystem::file_size(path), 0u);
    EXPECT_EQ(g.get_game_mode(), 0x05);  // Boot sequence reached normal play
    EXPECT_EQ(g.get_health_halves(), 6);
    std::filesystem::remove(path);
}

TEST(ZeldaGameTest, InvalidStateFileIsReplaced) {
    REQUIRE_ASSETS();
    const auto path = std::filesystem::temp_directory_path() / "nes_test_invalid.state";
    std::ofstream(path, std::ios::binary) << "not a save state";

    ZeldaGame g;
    ASSERT_TRUE(g.init("./lib/fceumm_libretro.so", "./roms/LegendofZelda.nes", path.string()));
    EXPECT_GT(std::filesystem::file_size(path), 16u);  // Overwritten with a real state
    EXPECT_EQ(g.get_game_mode(), 0x05);
    std::filesystem::remove(path);
}

TEST(ZeldaGameTest, MissingBootFileFailsWhenStateMustBeCreated) {
    REQUIRE_ASSETS();
    const auto path = std::filesystem::temp_directory_path() / "nes_test_noboot.state";
    std::filesystem::remove(path);

    ZeldaGame g;
    EXPECT_FALSE(g.init("./lib/fceumm_libretro.so", "./roms/LegendofZelda.nes",
                        path.string(), "./data/does_not_exist.csv"));
    EXPECT_FALSE(std::filesystem::exists(path));
}

TEST(ZeldaGameTest, MissingRomFails) {
    REQUIRE_ASSETS();
    ZeldaGame g;
    EXPECT_FALSE(g.init("./lib/fceumm_libretro.so", "./roms/does_not_exist.nes"));
}

TEST(ZeldaGameTest, SecondInstanceThrows) {
    REQUIRE_ASSETS();
    ZeldaGame g;
    EXPECT_THROW({ ZeldaGame other; }, std::logic_error);
}

TEST(ZeldaGameTest, ObjectSlotPastTableThrows) {
    REQUIRE_ASSETS();
    ZeldaGame g;
    ASSERT_TRUE(g.init());
    EXPECT_NO_THROW(g.get_object(ZeldaRam::LAST_OBJ_SLOT));
    EXPECT_NO_THROW(g.get_object(0));  // Link's slot
    // One past the table would silently read the next table's byte without the check.
    EXPECT_THROW(g.get_object(ZeldaRam::LAST_OBJ_SLOT + 1), std::out_of_range);

    // The message names the field, so the failing read is easy to find.
    try {
        g.get_object(ZeldaRam::LAST_OBJ_SLOT + 1);
        FAIL() << "expected std::out_of_range";
    } catch (const std::out_of_range& e) {
        EXPECT_STREQ(e.what(), "ZeldaGame: slot 11 out of range for obj_type (11 slots)");
    }
}

TEST(ZeldaGameTest, SetHealthReturnsClampedValue) {
    REQUIRE_ASSETS();
    ZeldaGame g;
    ASSERT_TRUE(g.init());
    const int max = g.get_max_health_halves();

    EXPECT_EQ(g.set_health_halves(100), max);
    EXPECT_EQ(g.get_health_halves(), max);

    EXPECT_EQ(g.set_health_halves(-5), 0);
    EXPECT_EQ(g.get_health_halves(), 0);

    EXPECT_EQ(g.set_health_halves(3), 3);
    EXPECT_EQ(g.get_health_halves(), 3);
    EXPECT_EQ(g.get_max_health_halves(), max) << "containers must not change";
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

// Expected bytes come from the hit-by-hit table in docs/zelda-ram-map.md
// (e.g. 3 hearts = 22/FF, 2.5 = 22/7F), not from running encode_health.
TEST(EncodeHealthTest, HandDerivedValues) {
    struct Case { int halves; uint8_t low; uint8_t partial; };
    const Case cases[] = {
        {0,  0x0, 0x00},  // dead: both empty
        {1,  0x0, 0x7F},  // half a heart
        {2,  0x0, 0xFF},  // one full heart, held in the partial byte
        {5,  0x2, 0x7F},  // 2.5 hearts
        {6,  0x2, 0xFF},  // 3 hearts (the start)
        {32, 0xF, 0xFF},  // 16 hearts, the most the nibble can hold
    };
    for (const Case& c : cases) {
        const ZeldaGame::RawHealthBytes b = ZeldaGame::encode_health(c.halves);
        EXPECT_EQ(b.hearts_low, c.low)    << "halves=" << c.halves;
        EXPECT_EQ(b.partial,    c.partial) << "halves=" << c.halves;
    }
}

TEST(EncodeHealthTest, NegativeIsDead) {
    const ZeldaGame::RawHealthBytes b = ZeldaGame::encode_health(-3);
    EXPECT_EQ(b.hearts_low, 0x0);
    EXPECT_EQ(b.partial, 0x00);
}

TEST(EncodeHealthTest, RoundTripsThroughDecode) {
    for (int halves = 0; halves <= 32; ++halves) {
        const ZeldaGame::RawHealthBytes b = ZeldaGame::encode_health(halves);
        // High nibble 0xF = 16 containers, so every value fits.
        const ZeldaGame::HealthInfo h =
            ZeldaGame::decode_health(static_cast<uint8_t>(0xF0 | b.hearts_low), b.partial);
        EXPECT_EQ(h.current_halves, halves);
    }
}

// ---------------------------------------------------------------------------
// hud_state() characterization tests: they record what hud_state() returned
// before its refactor, so a later change can't alter it unnoticed.
// ---------------------------------------------------------------------------
namespace {
    std::string dump_hud(const ZeldaGame::ZeldaHudState& s) {
        std::string out;
        char buf[128];
        std::snprintf(buf, sizeof buf,
            "mode=%02X screen=%02X level=%u x=%u y=%u dir=%u sword=%u "
            "hp=%d/%d rupees=%u keys=%u bombs=%u dungeon=%d\n",
            s.mode, s.screen, s.level, s.x, s.y, s.dir, s.sword,
            s.health_halves, s.max_health_halves, s.rupees, s.keys, s.bombs,
            s.in_dungeon);
        out += buf;
        for (int i = 0; i < s.enemy_count; ++i) {
            const auto& e = s.enemies[i];
            std::snprintf(buf, sizeof buf, "E slot=%u id=%02X x=%u y=%u dir=%u\n",
                          e.slot, e.id, e.x, e.y, e.dir);
            out += buf;
        }
        for (int i = 0; i < s.proj_count; ++i) {
            const auto& p = s.projectiles[i];
            std::snprintf(buf, sizeof buf, "P slot=%u id=%02X x=%u y=%u dir=%u\n",
                          p.slot, p.id, p.x, p.y, p.dir);
            out += buf;
        }
        return out;
    }

    // Same input script for every test below: walk up to screen 0x67, then
    // alternate right/up among the Octoroks until Link dies (~step 340).
    uint16_t hud_script(int i) { return i < 60 ? UP : (i % 2 ? RIGHT : UP); }

    uint64_t fnv1a(const std::string& s) {
        uint64_t h = 1469598103934665603ull;
        for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; }
        return h;
    }
}  // namespace

TEST(HudStateTest, StartState) {
    REQUIRE_ASSETS();
    ZeldaGame g;
    ASSERT_TRUE(g.init());
    EXPECT_EQ(dump_hud(g.hud_state()),
        "mode=05 screen=77 level=0 x=120 y=141 dir=8 sword=0 "
        "hp=6/6 rupees=0 keys=0 bombs=0 dungeon=0\n");
}

TEST(HudStateTest, EnemiesAndProjectiles) {
    REQUIRE_ASSETS();
    ZeldaGame g;
    ASSERT_TRUE(g.init());
    for (int i = 0; i <= 100; ++i) g.step(hud_script(i), 4);
    EXPECT_EQ(dump_hud(g.hud_state()),
        "mode=05 screen=67 level=0 x=128 y=85 dir=8 sword=0 "
        "hp=6/6 rupees=0 keys=0 bombs=0 dungeon=0\n"
        "E slot=1 id=07 x=106 y=173 dir=1\n"
        "E slot=2 id=07 x=128 y=152 dir=8\n"
        "E slot=3 id=07 x=128 y=108 dir=8\n"
        "E slot=4 id=07 x=128 y=96 dir=8\n"
        "P slot=9 id=53 x=128 y=102 dir=8\n"
        "P slot=10 id=53 x=128 y=122 dir=8\n");
}

// Every step of the script, hashed: catches any change anywhere in the run.
TEST(HudStateTest, WholeRunUnchanged) {
    REQUIRE_ASSETS();
    ZeldaGame g;
    ASSERT_TRUE(g.init());
    std::string all = dump_hud(g.hud_state());
    for (int i = 0; i < 400; ++i) {
        g.step(hud_script(i), 4);
        all += dump_hud(g.hud_state());
    }
    EXPECT_EQ(fnv1a(all), 1787790198320469916ull);
}

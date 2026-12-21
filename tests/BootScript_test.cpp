#include <gtest/gtest.h>
#include "BootScript.hpp"
#include "libretro.h"

#include <fstream>
#include <sstream>
#include <string>
#include <vector>

// Pure parsing tests: plain strings, no emulator or ROM needed.

namespace {
    constexpr uint16_t A      = 1 << RETRO_DEVICE_ID_JOYPAD_A;
    constexpr uint16_t B      = 1 << RETRO_DEVICE_ID_JOYPAD_B;
    constexpr uint16_t START  = 1 << RETRO_DEVICE_ID_JOYPAD_START;
    constexpr uint16_t SELECT = 1 << RETRO_DEVICE_ID_JOYPAD_SELECT;

    /// Parses @p text; returns the presses (and sets @p ok / @p error).
    std::vector<ButtonPress> parse(const std::string& text, bool& ok, std::string& error) {
        std::istringstream in(text);
        std::vector<ButtonPress> out;
        ok = parse_boot_script(in, out, error);
        return out;
    }

    /// Expects @p text to fail on line @p line.
    void expect_bad(const std::string& text, int line) {
        bool ok = true;
        std::string error;
        parse(text, ok, error);
        EXPECT_FALSE(ok) << "should reject: " << text;
        EXPECT_EQ(error.rfind("line " + std::to_string(line) + ":", 0), 0u)
            << "error was: " << error;
    }
}  // namespace

// --- parse_buttons ----------------------------------------------------------

TEST(ParseButtonsTest, SingleButton) {
    uint16_t mask = 0;
    ASSERT_TRUE(parse_buttons("START", mask));
    EXPECT_EQ(mask, START);
}

TEST(ParseButtonsTest, CombinedButtonsWithSpaces) {
    uint16_t mask = 0;
    ASSERT_TRUE(parse_buttons(" A + B ", mask));
    EXPECT_EQ(mask, A | B);
}

TEST(ParseButtonsTest, NoneIsZero) {
    uint16_t mask = 0xFFFF;
    ASSERT_TRUE(parse_buttons("NONE", mask));
    EXPECT_EQ(mask, 0);
}

TEST(ParseButtonsTest, RejectsUnknownEmptyAndLowercase) {
    uint16_t mask = 0x1234;
    EXPECT_FALSE(parse_buttons("JUMP", mask));
    EXPECT_FALSE(parse_buttons("", mask));
    EXPECT_FALSE(parse_buttons("A+", mask));    // empty last name
    EXPECT_FALSE(parse_buttons("A++B", mask));  // empty middle name
    EXPECT_FALSE(parse_buttons("start", mask)); // names are case-sensitive
    EXPECT_EQ(mask, 0x1234) << "mask must be untouched on failure";
}

// --- parse_boot_script: valid input -------------------------------------------

TEST(BootScriptTest, ParsesRowsInOrder) {
    bool ok = false;
    std::string error;
    const auto presses = parse("NONE,180\nSTART,5\nA+B,3\n", ok, error);
    ASSERT_TRUE(ok) << error;
    const std::vector<ButtonPress> expected = {{0, 180}, {START, 5}, {A | B, 3}};
    EXPECT_EQ(presses, expected);
}

TEST(BootScriptTest, SkipsCommentsBlankLinesAndHeader) {
    bool ok = false;
    std::string error;
    const auto presses = parse(
        "# a comment\n"
        "buttons,frames\n"
        "\n"
        "   \n"
        "SELECT,5\n"
        "  # indented comment\n",
        ok, error);
    ASSERT_TRUE(ok) << error;
    ASSERT_EQ(presses.size(), 1u);
    EXPECT_EQ(presses[0], (ButtonPress{SELECT, 5}));
}

TEST(BootScriptTest, AcceptsWindowsLineEndingsAndSpaces) {
    bool ok = false;
    std::string error;
    const auto presses = parse("START , 5\r\nNONE,  60 \r\n", ok, error);
    ASSERT_TRUE(ok) << error;
    const std::vector<ButtonPress> expected = {{START, 5}, {0, 60}};
    EXPECT_EQ(presses, expected);
}

TEST(BootScriptTest, EmptyInputGivesNoPresses) {
    bool ok = false;
    std::string error;
    EXPECT_TRUE(parse("", ok, error).empty());
    EXPECT_TRUE(ok);
}

// --- parse_boot_script: bad rows ----------------------------------------------

TEST(BootScriptTest, RejectsUnknownButton)   { expect_bad("JUMP,5\n", 1); }
TEST(BootScriptTest, RejectsMissingComma)    { expect_bad("START 5\n", 1); }
TEST(BootScriptTest, RejectsZeroFrames)      { expect_bad("START,0\n", 1); }
TEST(BootScriptTest, RejectsNegativeFrames)  { expect_bad("START,-3\n", 1); }
TEST(BootScriptTest, RejectsTrailingJunk)    { expect_bad("START,5x\n", 1); }
TEST(BootScriptTest, RejectsMissingFrames)   { expect_bad("START,\n", 1); }
TEST(BootScriptTest, RejectsHugeFrames)      { expect_bad("START,99999999999\n", 1); }

TEST(BootScriptTest, ErrorNamesTheRightLineAndKeepsOutput) {
    std::istringstream in("# header comment\nNONE,10\nSTART,5x\n");
    std::vector<ButtonPress> out = {{A, 1}};
    std::string error;
    EXPECT_FALSE(parse_boot_script(in, out, error));
    EXPECT_EQ(error, "line 3: bad row 'START,5x' (expected buttons,frames)");
    ASSERT_EQ(out.size(), 1u) << "output must be untouched on failure";
    EXPECT_EQ(out[0], (ButtonPress{A, 1}));
}

// --- the real file ------------------------------------------------------------

TEST(BootScriptTest, ShippedZeldaScriptParses) {
    std::ifstream in("./data/zelda_boot.csv");
    if (!in) GTEST_SKIP() << "data/zelda_boot.csv not found (run from the project root)";
    std::vector<ButtonPress> out;
    std::string error;
    ASSERT_TRUE(parse_boot_script(in, out, error)) << error;
    EXPECT_EQ(out.size(), 19u);
    EXPECT_EQ(out.front(), (ButtonPress{0, 180}));
}

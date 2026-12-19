#include <gtest/gtest.h>
#include "GameStreamer.hpp"
#include <cstdio>
#include <vector>
#include <stdexcept>

TEST(GameStreamerTest, InitializesOnceAndWritesExactFrameBytes) {
    int open_count = 0;
    int close_count = 0;
    FILE* fake_pipe = tmpfile(); // Real in-memory/temp FILE* we can read back from
    ASSERT_NE(fake_pipe, nullptr);

    {
        GameStreamer streamer(
            "udp://127.0.0.1:1234",
            [&](const std::string&) -> FILE* {
                ++open_count;
                return fake_pipe;
            },
            [&](FILE* f) -> int {
                ++close_count;
                return fclose(f);
            }
        );

        // 1. Should NOT open pipe on construction
        EXPECT_EQ(open_count, 0);

        std::vector<uint8_t> frame1 = {255, 0, 128, 64, 32, 16}; // 2x1 RGB pixels
        std::vector<uint8_t> frame2 = {10, 20, 30, 40, 50, 60};

        // 2. First frame opens pipe once; second frame reuses it
        streamer.onFrame(frame1, 2, 1);
        streamer.onFrame(frame2, 2, 1);
        EXPECT_EQ(open_count, 1);

        // 3. Verify command includes resolution and URL
        EXPECT_NE(streamer.lastCommand().find("-video_size 2x1"), std::string::npos);
        EXPECT_NE(streamer.lastCommand().find("udp://127.0.0.1:1234"), std::string::npos);

        // 4. Rewind fake_pipe and verify all 12 bytes were written
        rewind(fake_pipe);
        std::vector<uint8_t> written(12);
        size_t bytes_read = fread(written.data(), 1, written.size(), fake_pipe);
        EXPECT_EQ(bytes_read, 12u);
        EXPECT_EQ(written, (std::vector<uint8_t>{255, 0, 128, 64, 32, 16, 10, 20, 30, 40, 50, 60}));
    }

    // 5. Destructor should have closed the pipe automatically
    EXPECT_EQ(close_count, 1);
}


TEST(GameStreamerTest, ThrowsWhenPipeFailsToOpen) {
    // Arrange: a GameStreamer whose opener returns nullptr
    //          (the closer can just return 0)
    
    GameStreamer streamer(
        "udp://127.0.0.1:1234",
        [](const std::string&) -> FILE* {
            return nullptr;
        },
        [](FILE*) -> int {
            return 0;
        }
    );

    const std::vector<uint8_t> rgb;

    EXPECT_THROW(streamer.onFrame(rgb, 0, 0), std::runtime_error);
}

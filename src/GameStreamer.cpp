/// @file GameStreamer.cpp
/// @brief GameStreamer implementation.
#include "GameStreamer.hpp"
#include <stdexcept>
#include <utility>

GameStreamer::GameStreamer(std::string url)
    : GameStreamer(
          std::move(url),
          [](const std::string& cmd) { return popen(cmd.c_str(), "w"); },
          [](FILE* f) { return pclose(f); }) {}

GameStreamer::GameStreamer(std::string url, PipeOpener opener, PipeCloser closer)
    : url_(std::move(url)), opener_(std::move(opener)), closer_(std::move(closer)) {}

GameStreamer::~GameStreamer() {
    if (pipe_ && closer_) {
        closer_(pipe_);
    }
}

void GameStreamer::init(unsigned width, unsigned height) {
    last_cmd_ =
        "ffmpeg -y -f rawvideo -pixel_format rgb24 "
        "-video_size " + std::to_string(width) + "x" + std::to_string(height) + " "
        "-framerate 60 -i - "
        "-vf scale=512:480:flags=neighbor "
        "-c:v libx264 -pix_fmt yuv420p -preset ultrafast -tune zerolatency -g 30 "
        "-f mpegts " + url_ + " 2>/dev/null";

    pipe_ = opener_(last_cmd_);
    if (!pipe_) {
        throw std::runtime_error("GameStreamer: failed to start: " + last_cmd_);
    }
}

void GameStreamer::onFrame(const std::vector<uint8_t>& rgb, unsigned width, unsigned height) {
    if (!pipe_) {
        init(width, height);
    }
    fwrite(rgb.data(), 1, rgb.size(), pipe_);
    fflush(pipe_);
}

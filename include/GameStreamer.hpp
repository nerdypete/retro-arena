/// @file GameStreamer.hpp
/// @brief IFrameSink that pipes frames to ffmpeg for UDP video streaming.
#pragma once
#include "IFrameSink.hpp"
#include <cstdio>
#include <functional>
#include <string>

/// @brief Streams frames over UDP by piping raw RGB24 into an `ffmpeg` process.
///
/// The pipe is opened lazily on the first frame, once the frame size is known.
/// The pipe opener/closer are injectable so tests can avoid launching ffmpeg.
/// @see start_catch_stream.sh to watch the stream with ffplay.
class GameStreamer : public IFrameSink {
public:
    /// Opens a write pipe for a shell command (default: `popen`).
    using PipeOpener = std::function<FILE*(const std::string& cmd)>;
    /// Closes a pipe returned by PipeOpener (default: `pclose`).
    using PipeCloser = std::function<int(FILE*)>;

private:
    FILE* pipe_ = nullptr;   ///< Open ffmpeg pipe, or nullptr before the first frame.
    std::string url_;        ///< Destination URL, e.g. `udp://127.0.0.1:1234`.
    std::string last_cmd_;   ///< Last command passed to the opener (for tests).
    PipeOpener opener_;      ///< Injected pipe opener.
    PipeCloser closer_;      ///< Injected pipe closer.

    /// @brief Builds the ffmpeg command for this frame size and opens the pipe.
    ///
    /// ffmpeg scales to 512x480 (nearest neighbour), encodes H.264 and sends MPEG-TS to url_.
    /// @param width, height Size of the incoming frames.
    /// @throws std::runtime_error if the opener returns nullptr.
    void init(unsigned width, unsigned height);

public:
    /// @brief Production constructor: uses the real `popen` / `pclose`.
    /// @param url Destination URL for ffmpeg's output.
    explicit GameStreamer(std::string url);

    /// @brief Testable constructor: injects a custom pipe opener and closer.
    /// @param url    Destination URL for ffmpeg's output.
    /// @param opener Called with the ffmpeg command line; returns the pipe.
    /// @param closer Called with the pipe on destruction.
    GameStreamer(std::string url, PipeOpener opener, PipeCloser closer);

    /// Closes the pipe if it was opened.
    ~GameStreamer() override;

    /// @brief Writes one frame to the pipe, opening it on the first call.
    /// @param rgb           RGB24 pixels (width * height * 3 bytes).
    /// @param width, height Frame size; only used to open the pipe on the first call.
    /// @throws std::runtime_error if the pipe can't be opened.
    void onFrame(const std::vector<uint8_t>& rgb, unsigned width, unsigned height) override;
    /// @return The last command line given to the opener (empty if none yet).
    const std::string& lastCommand() const { return last_cmd_; }
};

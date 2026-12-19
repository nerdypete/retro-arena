/// @file IFrameSink.hpp
/// @brief Observer interface for receiving rendered frames.
#pragma once
#include <cstdint>
#include <vector>

/// @brief Receives each rendered frame from NesCore (observer pattern).
///
/// Implement this to stream, record or display frames. NesCore calls
/// onFrame() from its video callback whenever rendering is enabled.
/// @see GameStreamer, NesCore::set_render()
class IFrameSink {
public:
    virtual ~IFrameSink() = default;
    /// @brief Called once per rendered frame.
    /// @param rgb    RGB24 pixels, row-major, 3 bytes per pixel (size = width*height*3).
    /// @param width  Frame width in pixels.
    /// @param height Frame height in pixels.
    virtual void onFrame(const std::vector<uint8_t>& rgb, unsigned width, unsigned height) = 0;
};

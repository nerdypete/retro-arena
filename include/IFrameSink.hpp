#pragma once
#include <cstdint>
#include <vector>

class IFrameSink {
public:
    virtual ~IFrameSink() = default;
    virtual void onFrame(const std::vector<uint8_t>& rgb, unsigned width, unsigned height) = 0;
};

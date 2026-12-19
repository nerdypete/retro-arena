#pragma once
#include "IFrameSink.hpp"
#include <cstdio>
#include <functional>
#include <string>

class GameStreamer : public IFrameSink {
public:
    using PipeOpener = std::function<FILE*(const std::string& cmd)>;
    using PipeCloser = std::function<int(FILE*)>;

private:
    FILE* pipe_ = nullptr;
    std::string url_;
    std::string last_cmd_;
    PipeOpener opener_;
    PipeCloser closer_;

    void init(unsigned width, unsigned height);

public:
    // Production constructor (uses real popen/pclose)
    explicit GameStreamer(std::string url);

    // Testable constructor (injects custom opener/closer)
    GameStreamer(std::string url, PipeOpener opener, PipeCloser closer);

    ~GameStreamer() override;

    void onFrame(const std::vector<uint8_t>& rgb, unsigned width, unsigned height) override;
    const std::string& lastCommand() const { return last_cmd_; }
};

#pragma once

#include "Audio/StereoFrame.h"
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace samplesurf
{
struct Preview
{
    std::vector<StereoFrame> frames;
    double sampleRate = 0.0;
    bool loop = false;
};

class PreviewEngine
{
public:
    // All control calls are made by one thread. render() has a single real-time caller.
    void play(Preview preview);
    void stop();
    void render(float* left, float* right, std::size_t frames, double outputRate) noexcept;
    [[nodiscard]] bool isPlaying() const noexcept { return playing.load(std::memory_order_acquire); }

private:
    struct Clip
    {
        Preview preview;
        std::uint64_t id;
    };

    void publish(std::unique_ptr<Clip> clip);

    static_assert(std::atomic<const Clip*>::is_always_lock_free);
    static_assert(std::atomic<bool>::is_always_lock_free);

    std::atomic<const Clip*> published { nullptr };
    std::atomic<const Clip*> reading { nullptr };
    std::atomic<bool> playing { false };
    std::unique_ptr<Clip> current;
    std::unique_ptr<Clip> retired;
    std::uint64_t nextId = 0;
    std::uint64_t renderedId = 0;
    double position = 0.0;
};
}

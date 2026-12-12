#pragma once

#include "Audio/AudioRingBuffer.h"

namespace samplesurf
{
// The capture worker supplies browser PCM at a fixed rate. The DAW callback
// consumes and mixes it without locks, allocations, or Windows calls.
class BrowserMonitor
{
public:
    static constexpr unsigned int sourceRate = 48000;

    void push(std::span<const StereoFrame> frames) noexcept;
    void reset() noexcept { flush.store(true, std::memory_order_release); }
    void mix(float* left, float* right, std::size_t count, double hostRate) noexcept;

private:
    bool nextFrame(StereoFrame& frame) noexcept { return queue.read(std::span(&frame, 1)) == 1; }

    AudioRingBuffer queue { 8192 };
    std::atomic<bool> flush { false };
    StereoFrame current, next;
    double phase = 0.0;
    bool playing = false;
};
}

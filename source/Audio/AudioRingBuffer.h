#pragma once

#include "Audio/StereoFrame.h"
#include <atomic>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <span>

namespace samplesurf
{
// A bounded queue of stereo frames. Exactly one producer may call write and exactly one
// consumer may call read. Allocate before capture. Neither operation waits or allocates.
class AudioRingBuffer
{
public:
    explicit AudioRingBuffer(std::size_t capacity) : frames(capacity) {}

    std::size_t write(std::span<const StereoFrame> input) noexcept
    {
        const auto head = writeHead.load(std::memory_order_relaxed);
        const auto tail = readHead.load(std::memory_order_acquire);
        const auto count = std::min(input.size(), frames.size() - static_cast<std::size_t>(head - tail));
        if (count == 0)
            return 0;

        const auto index = writeIndex;
        const auto first = std::min(count, frames.size() - index);
        std::copy_n(input.data(), first, frames.data() + index);
        std::copy_n(input.data() + first, count - first, frames.data());
        writeIndex = (index + count) % frames.size();
        writeHead.store(head + count, std::memory_order_release);
        return count;
    }

    std::size_t read(std::span<StereoFrame> output) noexcept
    {
        const auto tail = readHead.load(std::memory_order_relaxed);
        const auto head = writeHead.load(std::memory_order_acquire);
        const auto count = std::min(output.size(), static_cast<std::size_t>(head - tail));
        if (count == 0)
            return 0;

        const auto index = readIndex;
        const auto first = std::min(count, frames.size() - index);
        std::copy_n(frames.data() + index, first, output.data());
        std::copy_n(frames.data(), count - first, output.data() + first);
        readIndex = (index + count) % frames.size();
        readHead.store(tail + count, std::memory_order_release);
        return count;
    }

    // Consumer-only helpers for playback buffering and discontinuities.
    std::size_t available() const noexcept
    {
        const auto tail = readHead.load(std::memory_order_relaxed);
        return static_cast<std::size_t>(writeHead.load(std::memory_order_acquire) - tail);
    }

    void discard() noexcept
    {
        const auto tail = readHead.load(std::memory_order_relaxed);
        const auto head = writeHead.load(std::memory_order_acquire);
        if (!frames.empty())
            readIndex = (readIndex + static_cast<std::size_t>(head - tail)) % frames.size();
        readHead.store(head, std::memory_order_release);
    }

private:
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    std::vector<StereoFrame> frames;
    alignas(64) std::atomic<std::uint64_t> writeHead { 0 };
    std::size_t writeIndex = 0;
    alignas(64) std::atomic<std::uint64_t> readHead { 0 };
    std::size_t readIndex = 0;
};
}

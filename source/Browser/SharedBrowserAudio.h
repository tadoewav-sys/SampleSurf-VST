#pragma once

#include "Audio/StereoFrame.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>

namespace samplesurf
{
enum class BrowserAudioState : std::int64_t { idle, streaming, failed };

// Anonymous mapping with one CEF producer and one reader in the host process.
class SharedBrowserAudio
{
public:
    static constexpr unsigned int sampleRate = 48000;
    static constexpr std::size_t capacity = 32768;

    static std::shared_ptr<SharedBrowserAudio> create();
    static std::shared_ptr<SharedBrowserAudio> attach(void* inheritedHandle);
    ~SharedBrowserAudio();

    SharedBrowserAudio(const SharedBrowserAudio&) = delete;
    SharedBrowserAudio& operator=(const SharedBrowserAudio&) = delete;

    void* handle() const noexcept { return mapping; }
    void write(const float* left, const float* right, std::size_t count) noexcept;
    std::size_t read(std::span<StereoFrame> output) noexcept;
    std::uint64_t dropped() const noexcept;
    BrowserAudioState state() const noexcept;
    void setState(BrowserAudioState) noexcept;

private:
    struct Layout;
    SharedBrowserAudio(void* mapping, Layout* layout) : mapping(mapping), layout(layout) {}

    void* mapping;
    Layout* layout;
};
}

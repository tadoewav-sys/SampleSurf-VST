#include "SharedBrowserAudio.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include <algorithm>
#include <new>

namespace samplesurf
{
namespace
{
constexpr std::uint32_t formatVersion = 1;
constexpr std::uint32_t formatMagic = 0x53534155;

LONG64 load(volatile LONG64& value) noexcept
{
    return InterlockedCompareExchange64(&value, 0, 0);
}
}

struct SharedBrowserAudio::Layout
{
    std::uint32_t magic = formatMagic;
    std::uint32_t version = formatVersion;
    std::uint32_t rate = sampleRate;
    std::uint32_t frameCapacity = static_cast<std::uint32_t>(capacity);
    alignas(64) volatile LONG64 writePosition = 0;
    volatile LONG64 droppedFrames = 0;
    volatile LONG64 streamState = 0;
    alignas(64) volatile LONG64 readPosition = 0;
    StereoFrame frames[capacity] {};
};

std::shared_ptr<SharedBrowserAudio> SharedBrowserAudio::create()
{
    SECURITY_ATTRIBUTES inheritance { sizeof(inheritance), nullptr, TRUE };
    const auto mapping = CreateFileMappingW(INVALID_HANDLE_VALUE, &inheritance, PAGE_READWRITE,
                                            0, static_cast<DWORD>(sizeof(Layout)), nullptr);
    if (mapping == nullptr)
        return {};

    const auto view = MapViewOfFile(mapping, FILE_MAP_WRITE, 0, 0, sizeof(Layout));
    if (view == nullptr)
    {
        CloseHandle(mapping);
        return {};
    }

    return std::shared_ptr<SharedBrowserAudio>(new SharedBrowserAudio(mapping, new (view) Layout()));
}

std::shared_ptr<SharedBrowserAudio> SharedBrowserAudio::attach(void* inheritedHandle)
{
    if (inheritedHandle == nullptr)
        return {};

    const auto view = static_cast<Layout*>(MapViewOfFile(inheritedHandle, FILE_MAP_WRITE, 0, 0, sizeof(Layout)));
    CloseHandle(inheritedHandle);
    if (view == nullptr)
        return {};
    if (view->magic != formatMagic || view->version != formatVersion || view->rate != sampleRate
        || view->frameCapacity != capacity)
    {
        UnmapViewOfFile(view);
        return {};
    }
    return std::shared_ptr<SharedBrowserAudio>(new SharedBrowserAudio(nullptr, view));
}

SharedBrowserAudio::~SharedBrowserAudio()
{
    UnmapViewOfFile(layout);
    if (mapping != nullptr)
        CloseHandle(mapping);
}

void SharedBrowserAudio::write(const float* left, const float* right, std::size_t count) noexcept
{
    const auto head = load(layout->writePosition);
    const auto tail = load(layout->readPosition);
    if (tail < 0 || head < tail || head - tail > static_cast<LONG64>(capacity))
        return;
    const auto free = capacity - static_cast<std::size_t>(head - tail);
    const auto accepted = std::min(count, free);
    for (std::size_t i = 0; i < accepted; ++i)
        layout->frames[(static_cast<std::size_t>(head) + i) % capacity] = { left[i], right[i] };
    InterlockedExchange64(&layout->writePosition, head + static_cast<LONG64>(accepted));
    if (accepted < count)
        InterlockedAdd64(&layout->droppedFrames, static_cast<LONG64>(count - accepted));
}

std::size_t SharedBrowserAudio::read(std::span<StereoFrame> output) noexcept
{
    const auto head = load(layout->writePosition);
    const auto tail = load(layout->readPosition);
    if (tail < 0 || head < tail || head - tail > static_cast<LONG64>(capacity))
    {
        setState(BrowserAudioState::failed);
        return 0;
    }
    const auto count = std::min(output.size(), static_cast<std::size_t>(head - tail));
    for (std::size_t i = 0; i < count; ++i)
        output[i] = layout->frames[(static_cast<std::size_t>(tail) + i) % capacity];
    InterlockedExchange64(&layout->readPosition, tail + static_cast<LONG64>(count));
    return count;
}

std::uint64_t SharedBrowserAudio::dropped() const noexcept
{
    return static_cast<std::uint64_t>(load(layout->droppedFrames));
}

BrowserAudioState SharedBrowserAudio::state() const noexcept
{
    return static_cast<BrowserAudioState>(load(layout->streamState));
}

void SharedBrowserAudio::setState(BrowserAudioState state) noexcept
{
    InterlockedExchange64(&layout->streamState, static_cast<LONG64>(state));
}
}

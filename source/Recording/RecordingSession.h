#pragma once

#include "Audio/AudioRingBuffer.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <thread>

namespace samplesurf
{
// Owned by one capture source/control thread, independent of host transport.
// The caller serializes start, pause, append and finish on that thread.
// Only append is suitable for a latency-sensitive capture callback.
class RecordingSession final
{
public:
    RecordingSession() = default;
    ~RecordingSession();

    RecordingSession(const RecordingSession&) = delete;
    RecordingSession& operator=(const RecordingSession&) = delete;

    juce::Result start(const juce::File& destination, unsigned int sampleRate);
    void setPaused(bool shouldPause) noexcept { paused = shouldPause; }
    std::size_t append(std::span<const StereoFrame>) noexcept;
    juce::Result finish();
    void cancel();

private:
    void writeOnWorker();
    void clear();

    static constexpr auto capacity = 32768u;
    static constexpr std::uint64_t maxFrames = (0xffffffffULL - 4096) / (2 * sizeof(float));

    std::unique_ptr<AudioRingBuffer> queue;
    std::unique_ptr<juce::TemporaryFile> temporary;
    std::unique_ptr<juce::AudioFormatWriter> writer;
    std::thread worker;
    std::atomic<bool> stopRequested { false };
    std::atomic<bool> writerFailed { false };
    std::uint64_t framesAccepted = 0;
    bool paused = false;
    bool incomplete = false;
};
}

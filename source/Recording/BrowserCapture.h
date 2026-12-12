#pragma once

#include "Audio/BrowserMonitor.h"
#include "Browser/SharedBrowserAudio.h"
#include "Recording/RecordingSession.h"
#include <functional>
#include <optional>

namespace samplesurf
{
class BrowserCapture final : private juce::Thread
{
public:
    using Completion = std::function<void(juce::Result, juce::File)>;
    enum class State { idle, starting, recording, stopping };

    BrowserCapture(std::shared_ptr<SharedBrowserAudio>, BrowserMonitor&, Completion);
    ~BrowserCapture() override;

    bool start(const juce::File& destination);
    bool finish();
    bool isAvailable() const noexcept { return online; }
    State state() const noexcept { return recordingState.load(); }
    std::uint64_t recordedFrames() const noexcept { return framesRecorded.load(); }
    void setMonitorEnabled(bool enabled) noexcept { monitorEnabled.store(enabled); }
    bool audioFailed() const noexcept { return source->state() == BrowserAudioState::failed; }

private:
    void run() override;

    std::shared_ptr<SharedBrowserAudio> source;
    BrowserMonitor& monitor;
    Completion completed;
    std::atomic<bool> monitorEnabled { true };
    std::atomic<State> recordingState { State::idle };
    std::atomic<std::uint64_t> framesRecorded { 0 };
    juce::CriticalSection requestLock;
    std::optional<juce::File> requestedFile;
    const bool online;
};
}

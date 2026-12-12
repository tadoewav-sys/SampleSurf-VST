#include "Recording/BrowserCapture.h"

#include <array>

namespace samplesurf
{
static_assert(BrowserMonitor::sourceRate == SharedBrowserAudio::sampleRate);

BrowserCapture::BrowserCapture(std::shared_ptr<SharedBrowserAudio> mapping,
                               BrowserMonitor& playback, Completion completion)
    : Thread("Browser audio"), source(std::move(mapping)), monitor(playback),
      completed(std::move(completion)), online(startThread())
{
}

BrowserCapture::~BrowserCapture()
{
    signalThreadShouldExit();
    notify();
    waitForThreadToExit(-1);
}

bool BrowserCapture::start(const juce::File& destination)
{
    if (!online || state() != State::idle || audioFailed())
        return false;

    {
        const juce::ScopedLock lock(requestLock);
        requestedFile = destination;
        framesRecorded.store(0);
        recordingState.store(State::starting);
    }
    notify();
    return true;
}

bool BrowserCapture::finish()
{
    auto expected = State::recording;
    if (!recordingState.compare_exchange_strong(expected, State::stopping))
        return false;
    notify();
    return true;
}

void BrowserCapture::run()
{
    RecordingSession take;
    juce::File destination;
    std::uint64_t initialDrops = 0;
    bool monitoring = false;
    std::array<StereoFrame, 2048> buffer {};

    auto complete = [this, &destination](juce::Result result)
    {
        recordingState.store(State::idle);
        if (completed)
            completed(result, result.wasOk() ? destination : juce::File{});
    };

    for (;;)
    {
        const auto exit = threadShouldExit();
        const auto shouldMonitor = monitorEnabled.load();
        if (monitoring != shouldMonitor)
        {
            if (!shouldMonitor)
                monitor.reset();
            monitoring = shouldMonitor;
        }

        // Bound each pass so control requests cannot starve if the producer is busy.
        for (int block = 0; block < 16; ++block)
        {
            const auto count = source->read(buffer);
            if (count == 0)
                break;
            const auto frames = std::span(buffer).first(count);
            if (monitoring && !exit)
                monitor.push(frames);
            if (destination != juce::File{})
            {
                const auto accepted = take.append(frames);
                framesRecorded.fetch_add(accepted, std::memory_order_relaxed);
                if (accepted != count)
                {
                    take.cancel();
                    complete(juce::Result::fail("The recording writer stopped. Check disk space or shorten the take."));
                    destination = juce::File{};
                }
            }
        }

        if (destination != juce::File{})
        {
            if (source->dropped() != initialDrops || audioFailed())
            {
                take.cancel();
                complete(juce::Result::fail("Browser audio was interrupted. Start a new recording."));
                destination = juce::File{};
            }
            else if (exit || state() == State::stopping)
            {
                complete(take.finish());
                destination = juce::File{};
            }
        }

        if (exit)
            break;

        if (state() == State::starting)
        {
            {
                const juce::ScopedLock lock(requestLock);
                destination = std::exchange(requestedFile, std::nullopt).value_or(juce::File{});
            }
            initialDrops = source->dropped();
            const auto result = audioFailed() ? juce::Result::fail("Browser audio capture is unavailable.")
                                              : take.start(destination, SharedBrowserAudio::sampleRate);
            if (result.wasOk())
                recordingState.store(State::recording);
            else
            {
                complete(result);
                destination = juce::File{};
            }
        }

        wait(4);
    }
    monitor.reset();
}
}

#include "Recording/RecordingSession.h"
#include "Editor/SampleEditor.h"

#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <system_error>

namespace samplesurf
{
RecordingSession::~RecordingSession()
{
    cancel();
}

juce::Result RecordingSession::start(const juce::File& destination, unsigned int sampleRate)
{
    if (worker.joinable())
        return juce::Result::fail("A recording is already active.");
    if (sampleRate < 8000 || sampleRate > 192000)
        return juce::Result::fail("The capture sample rate is unsupported.");
    if (destination == juce::File{} || destination.exists())
        return juce::Result::fail("Choose a new recording file.");

    const auto directory = destination.getParentDirectory().createDirectory();
    if (directory.failed())
        return directory;

    auto temporaryFile = std::make_unique<juce::TemporaryFile>(destination);
    std::unique_ptr<juce::OutputStream> stream = temporaryFile->getFile().createOutputStream();
    if (stream == nullptr)
        return juce::Result::fail("Could not open the recording file.");

    juce::WavAudioFormat wav;
    auto waveWriter = wav.createWriterFor(stream, juce::AudioFormatWriterOptions()
        .withNumChannels(2).withSampleRate(sampleRate).withBitsPerSample(32)
        .withSampleFormat(juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
    if (waveWriter == nullptr)
        return juce::Result::fail("Could not create the recording WAV header.");

    auto buffer = std::make_unique<AudioRingBuffer>(capacity);
    stopRequested.store(false, std::memory_order_relaxed);
    writerFailed.store(false, std::memory_order_relaxed);
    framesAccepted = 0;
    paused = false;
    incomplete = false;
    temporary = std::move(temporaryFile);
    writer = std::move(waveWriter);
    queue = std::move(buffer);

    try
    {
        worker = std::thread([this] { writeOnWorker(); });
    }
    catch (const std::system_error&)
    {
        clear();
        return juce::Result::fail("Could not start the recording writer.");
    }

    return juce::Result::ok();
}

std::size_t RecordingSession::append(std::span<const StereoFrame> input) noexcept
{
    if (queue == nullptr || paused || incomplete || writerFailed.load(std::memory_order_relaxed))
        return 0;

    if (input.size() > maxFrames - framesAccepted)
    {
        incomplete = true;
        return 0;
    }

    const auto count = queue->write(input);
    framesAccepted += count;
    incomplete = count != input.size();
    return count;
}

juce::Result RecordingSession::finish()
{
    if (!worker.joinable())
        return juce::Result::fail("No recording is active.");

    stopRequested.store(true, std::memory_order_release);
    worker.join();
    const auto sampleRate = writer->getSampleRate();
    writer.reset();

    juce::Result result = juce::Result::ok();
    if (writerFailed.load(std::memory_order_relaxed))
        result = juce::Result::fail("The recording could not be written. Check disk space and permissions.");
    else if (incomplete)
        result = juce::Result::fail("The recording exceeded the capture queue or WAV size limit.");
    else if (framesAccepted == 0)
        result = juce::Result::fail("No audio was recorded.");
    else if (temporary->getFile().getSize() < static_cast<juce::int64>(framesAccepted * 2 * sizeof(float)))
        result = juce::Result::fail("The recording file was incomplete.");
    else
    {
        const auto verified = openAudio(temporary->getFile());
        if (verified == nullptr || verified->sampleRate != sampleRate || verified->numChannels != 2
            || verified->lengthInSamples != static_cast<juce::int64>(framesAccepted) || !verified->usesFloatingPointData)
            result = juce::Result::fail("The recording did not pass WAV verification.");
        else
        {
            // Publish without replacing any file another session may have created.
            std::error_code error;
            const auto pathOf = [](const juce::File& file)
            {
                const auto utf8 = file.getFullPathName().toStdString();
                return std::filesystem::path(std::u8string(utf8.begin(), utf8.end()));
            };
            std::filesystem::create_hard_link(pathOf(temporary->getFile()), pathOf(temporary->getTargetFile()), error);
            if (error)
                result = juce::Result::fail("Could not publish the recording. Choose an unused file on a volume that supports hard links.");
        }
    }

    clear();
    return result;
}

void RecordingSession::cancel()
{
    if (!worker.joinable())
        return;
    stopRequested.store(true, std::memory_order_release);
    worker.join();
    clear();
}

void RecordingSession::clear()
{
    writer.reset();
    temporary.reset();
    queue.reset();
}

void RecordingSession::writeOnWorker()
{
    std::array<StereoFrame, 2048> buffer {};
    std::array<float, buffer.size()> left {};
    std::array<float, buffer.size()> right {};
    float* channels[] { left.data(), right.data() };
    const juce::AudioBuffer<float> planar(channels, 2, static_cast<int>(buffer.size()));

    for (;;)
    {
        // Observe the stop request before checking for emptiness so the final
        // producer writes are visible to this drain.
        const auto done = stopRequested.load(std::memory_order_acquire);
        const auto count = queue->read(buffer);
        if (count == 0)
        {
            if (done)
                return;
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
            continue;
        }

        for (std::size_t i = 0; i < count; ++i)
        {
            left[i] = std::isfinite(buffer[i].left) ? buffer[i].left : 0.0f;
            right[i] = std::isfinite(buffer[i].right) ? buffer[i].right : 0.0f;
        }

        if (!writer->writeFromAudioSampleBuffer(planar, 0, static_cast<int>(count)))
        {
            writerFailed.store(true, std::memory_order_release);
            return;
        }
    }
}
}

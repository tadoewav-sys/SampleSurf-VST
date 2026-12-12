#include "Browser/BrowserProcess.h"
#include "Export/WaveExport.h"
#include "Recording/BrowserCapture.h"
#include <juce_events/juce_events.h>
#include <array>
#include <chrono>
#include <cmath>
#include <iostream>

namespace
{
using namespace std::chrono_literals;

template<typename Predicate>
bool poll(Predicate predicate, std::chrono::seconds timeout = 20s)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    do
    {
        MSG message {};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (predicate())
            return true;
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 15, QS_ALLINPUT);
    }
    while (std::chrono::steady_clock::now() < deadline);
    return false;
}

int fail(const char* message)
{
    std::cerr << message << '\n';
    return 1;
}

double toneFrequency(const float* samples, int start, int frames)
{
    int crossings = 0;
    for (int i = start + 1; i < start + frames; ++i)
        if (samples[i - 1] <= 0.0f && samples[i] > 0.0f)
            ++crossings;
    return static_cast<double>(crossings) * samplesurf::SharedBrowserAudio::sampleRate / frames;
}
}

int wmain(int argc, wchar_t* argv[])
{
    if (argc != 2 || !std::filesystem::is_regular_file(argv[1]))
        return fail("Build the packaged helper before testing browser audio.");

    juce::ScopedJuceInitialiser_GUI gui;
    const auto host = CreateWindowExW(0, L"STATIC", L"Browser PCM test",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, 20, 50, 600, 400,
        nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!host)
        return fail("Could not create the native test host.");

    const juce::TemporaryFile output(".wav");
    samplesurf::BrowserProcess browser;
    if (!browser.start(argv[1], host, samplesurf::BrowserTestMode::audio))
        return fail("Could not start the browser audio fixture.");

    samplesurf::BrowserMonitor monitor;
    std::atomic<bool> completed { false };
    auto result = juce::Result::ok();
    samplesurf::BrowserCapture capture(browser.audio(), monitor, [&](juce::Result status, juce::File)
    {
        result = std::move(status);
        completed.store(true, std::memory_order_release);
    });
    if (!capture.start(output.getFile()))
        return fail("Could not arm the browser recorder.");

    // Run a simulated 48 kHz host callback, independently of the recording worker.
    bool heardStereo = false;
    auto nextBlock = std::chrono::steady_clock::now();
    const auto flowing = poll([&]
    {
        while (std::chrono::steady_clock::now() >= nextBlock)
        {
            std::array<float, 480> left {}, right {};
            monitor.mix(left.data(), right.data(), left.size(), 48000.0);
            heardStereo |= std::abs(left[120]) > 0.01f && std::abs(right[120]) > 0.01f
                        && std::abs(left[120] - right[120]) > 0.01f;
            nextBlock += 10ms;
        }
        return capture.recordedFrames() >= 96000 || !browser.isRunning() || capture.audioFailed();
    });
    if (!flowing || capture.recordedFrames() < 90000 || !heardStereo)
    {
        std::cerr << "Recorded frames: " << capture.recordedFrames() << ", browser exit: " << browser.exitCode()
                  << ", capture state: " << static_cast<int>(browser.audio()->state()) << '\n';
        if (browser.exitCode() == samplesurf::BrowserProcess::autoDeElevatedExitCode)
            std::cerr << "Run CTest in a PowerShell window opened without Run as administrator.\n";
        return fail("The fixture did not produce enough audible stereo PCM.");
    }

    if (!capture.finish() || !poll([&] { return completed.load(std::memory_order_acquire); })
        || result.failed())
    {
        std::cerr << result.getErrorMessage().toStdString() << '\n';
        return fail("The recording did not publish a WAV.");
    }
    browser.requestStop();
    DestroyWindow(host);
    if (!poll([&] { return !browser.isRunning(); }, 10s) || browser.exitCode() != 0)
        return fail("Browser audio test helper did not shut down cleanly.");

    auto file = samplesurf::openAudio(output.getFile());
    if (!file || file->numChannels != 2 || file->sampleRate != 48000.0 || !file->usesFloatingPointData
        || file->lengthInSamples < 96000 || file->lengthInSamples > 120000)
        return fail("Recorded WAV has the wrong channel layout, rate or duration.");

    const auto count = static_cast<int>(file->lengthInSamples);
    juce::AudioBuffer<float> samples(2, count);
    if (!file->read(&samples, 0, count, 0, true, true))
        return fail("Could not read the captured WAV.");

    const auto left = samples.getReadPointer(0);
    const auto right = samples.getReadPointer(1);
    int start = 0;
    while (start < count && std::abs(left[start]) < 0.01f)
        ++start;
    constexpr int measurement = 72000;
    if (start + measurement >= count
        || std::abs(toneFrequency(left, start, measurement) - 440.0) > 4.0
        || std::abs(toneFrequency(right, start, measurement) - 997.0) > 4.0
        || std::abs(samples.getMagnitude(0, start, measurement) - 0.25f) > 0.04f
        || std::abs(samples.getMagnitude(1, start, measurement) - 0.5f) > 0.06f)
        return fail("Captured channel frequencies or peak levels differ from the stereo fixture.");

    const juce::TemporaryFile exported(".wav");
    samplesurf::SampleDocument recording;
    if (samplesurf::inspectSample(output.getFile(), recording).failed()
        || samplesurf::exportWave(recording, { start, start + 48000 }, exported.getFile(),
                                  [] { return false; }).failed())
        return fail("Could not trim and export a section of the browser recording.");

    const auto selected = samplesurf::openAudio(exported.getFile());
    if (!selected || selected->bitsPerSample != 24 || selected->numChannels != 2
        || selected->sampleRate != 48000.0 || selected->lengthInSamples != 48000)
        return fail("The exported browser selection was not a one-second stereo PCM WAV.");

    return 0;
}

#include "Audio/PreviewEngine.h"
#include "Audio/AudioRingBuffer.h"
#include "Audio/BrowserMonitor.h"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string_view>
#include <thread>

namespace
{
void check(bool condition, std::string_view description)
{
    if (!condition)
    {
        std::cerr << description << '\n';
        std::exit(EXIT_FAILURE);
    }
}
}

void testPreview()
{
    samplesurf::PreviewEngine engine;
    std::array<float, 7> left {}, right {};
    engine.render(left.data(), right.data(), left.size(), 48000.0);
    check(left[0] == 0 && right.back() == 0, "Empty preview must be silent");

    engine.play({ { { 0.0f, 0.5f }, { 0.5f, -0.5f }, { 1.0f, 0.25f } }, 24000.0, false });
    engine.render(left.data(), right.data(), left.size(), 48000.0);
    check(left == std::array<float, 7> { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f, 1.0f, 0.0f },
          "Preview resampling and final frame");
    check(right == std::array<float, 7> { 0.5f, 0.0f, -0.5f, -0.125f, 0.25f, 0.25f, 0.0f },
          "Stereo preview must preserve channel order");
    check(!engine.isPlaying(), "Preview ends after one pass");

    engine.play({ { { 0.5f, -0.25f }, { -0.5f, 0.25f } }, 48000.0, true });
    engine.render(left.data(), nullptr, left.size(), 48000.0);
    check(left[0] == 0.125f && left[1] == -0.125f && left[6] == 0.125f && engine.isPlaying(),
          "Looping preview should wrap and downmix both channels in mono");
    engine.stop();
    engine.render(left.data(), right.data(), left.size(), 48000.0);
    check(left[0] == 0 && !engine.isPlaying(), "Stopped preview must be silent");

    std::jthread reader([&engine]
    {
        std::array<float, 32> block {};
        for (int i = 0; i < 10000; ++i)
        {
            engine.render(block.data(), nullptr, block.size(), 192000.0);
            for (auto sample : block)
                check(std::isfinite(sample) && sample >= 0.0f && sample <= 0.75f,
                      "Concurrent preview swaps must leave valid samples");
        }
    });

    for (int i = 0; i < 2500; ++i)
    {
        engine.play({ { { 0.5f, 0.75f }, { 0.5f, 0.25f } }, 44100.0, true });
        if (i % 3 == 0)
            engine.stop();
    }
}

void testRingBuffer()
{
    samplesurf::AudioRingBuffer queue(3);
    const std::array<samplesurf::StereoFrame, 4> input {
        samplesurf::StereoFrame{ 1, -1 }, { 2, -2 }, { 3, -3 }, { 4, -4 }
    };
    std::array<samplesurf::StereoFrame, 4> result {};
    check(queue.read(result) == 0, "Empty queue");
    check(queue.write(input) == 3 && queue.write(input) == 0, "Bounded queue and backpressure");
    check(queue.read(std::span(result).first(2)) == 2 && result[1].right == -2, "Read partial block");
    check(queue.write(std::span(input).subspan(2)) == 2, "Wrapped write");
    check(queue.read(result) == 3 && result[0].left == 3 && result[1].left == 3 && result[2].right == -4,
          "Wrapped read order and stereo integrity");

    samplesurf::AudioRingBuffer concurrent(71);
    std::jthread producer([&concurrent]
    {
        for (int i = 0; i < 100000; ++i)
        {
            const samplesurf::StereoFrame frame { static_cast<float>(i), -static_cast<float>(i) };
            while (concurrent.write(std::span(&frame, 1)) == 0)
                std::this_thread::yield();
        }
    });
    for (int i = 0; i < 100000; ++i)
    {
        samplesurf::StereoFrame frame;
        while (concurrent.read(std::span(&frame, 1)) == 0)
            std::this_thread::yield();
        check(frame.left == static_cast<float>(i) && frame.right == -frame.left, "Concurrent queue order");
    }
}

void testBrowserMonitor()
{
    samplesurf::BrowserMonitor monitor;
    std::array<samplesurf::StereoFrame, 2400> frames;
    frames.fill({ 0.25f, -0.5f });
    std::array<float, 512> left {}, right {};
    monitor.mix(left.data(), right.data(), left.size(), 48000);
    check(left[0] == 0.0f && right.back() == 0.0f, "Browser monitor is silent without PCM");
    monitor.push(frames);
    monitor.mix(left.data(), right.data(), left.size(), 44100);
    check(left[0] == 0.25f && left.back() == 0.25f && right.back() == -0.5f,
          "Browser monitor preserves stereo at a different host sample rate");
    left.fill(0.0f);
    monitor.mix(left.data(), nullptr, left.size(), 96000);
    check(left[0] == -0.125f && left.back() == -0.125f, "Browser monitor mixes mono output");
    monitor.reset();
    left.fill(0.0f);
    monitor.mix(left.data(), nullptr, left.size(), 48000);
    check(left.back() == 0.0f, "Browser monitor discards stale audio after reset");
}

int main()
{
    testPreview();
    testRingBuffer();
    testBrowserMonitor();
}

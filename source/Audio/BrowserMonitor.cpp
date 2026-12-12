#include "Audio/BrowserMonitor.h"
#include <cmath>

namespace samplesurf
{
void BrowserMonitor::push(std::span<const StereoFrame> frames) noexcept
{
    if (queue.write(frames) != frames.size())
        reset();
}

void BrowserMonitor::mix(float* left, float* right, std::size_t count, double hostRate) noexcept
{
    if (flush.exchange(false, std::memory_order_acq_rel))
    {
        queue.discard();
        playing = false;
    }

    if (!std::isfinite(hostRate) || hostRate < 8000.0)
        return;

    constexpr auto preRoll = 1920;
    const auto queued = queue.available();
    if (!playing)
    {
        if (queued < preRoll || !nextFrame(current) || !nextFrame(next))
            return;
        phase = 0.0;
        playing = true;
    }

    // Small changes to the resampler ratio keep the independent browser and
    // host clocks close without dropping frames during normal playback.
    const auto correction = std::clamp((static_cast<double>(queued) - preRoll) / 1000000.0, -0.002, 0.002);
    const auto step = static_cast<double>(sourceRate) / hostRate * (1.0 + correction);
    for (std::size_t i = 0; i < count && playing; ++i)
    {
        const auto weight = static_cast<float>(phase);
        const auto l = std::lerp(current.left, next.left, weight);
        const auto r = std::lerp(current.right, next.right, weight);
        if (right != nullptr)
        {
            left[i] += std::isfinite(l) ? l : 0.0f;
            right[i] += std::isfinite(r) ? r : 0.0f;
        }
        else if (std::isfinite(l) && std::isfinite(r))
        {
            left[i] += (l + r) * 0.5f;
        }

        phase += step;
        while (phase >= 1.0 && playing)
        {
            current = next;
            playing = nextFrame(next);
            phase -= 1.0;
        }
    }
}
}

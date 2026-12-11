#include "Audio/PreviewEngine.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace samplesurf
{
void PreviewEngine::play(Preview preview)
{
    if (preview.frames.empty() || !std::isfinite(preview.sampleRate) || preview.sampleRate <= 0.0)
    {
        stop();
        return;
    }

    publish(std::make_unique<Clip>(Clip { std::move(preview), ++nextId }));
}

void PreviewEngine::stop()
{
    publish(nullptr);
}

void PreviewEngine::publish(std::unique_ptr<Clip> clip)
{
    auto old = std::exchange(current, std::move(clip));
    published.store(current.get());
    const auto* protectedClip = reading.load();

    // The audio callback verifies its hazard pointer before accessing a clip.
    // One reader can pin at most one retired clip.
    if (retired.get() != protectedClip)
        retired.reset();
    if (old.get() == protectedClip && old != nullptr)
        retired = std::move(old);
}

void PreviewEngine::render(float* left, float* right, std::size_t frames, double outputRate) noexcept
{
    auto* clip = published.load();
    reading.store(clip);

    if (clip != nullptr && clip == published.load() && std::isfinite(outputRate) && outputRate > 0.0)
    {
        if (renderedId != clip->id)
        {
            position = 0.0;
            renderedId = clip->id;
        }

        const auto& source = clip->preview;
        const auto size = static_cast<double>(source.frames.size());
        const auto step = source.sampleRate / outputRate;
        std::size_t output = 0;
        for (; output < frames && position < size; ++output)
        {
            const auto index = static_cast<std::size_t>(position);
            const auto after = index + 1 < source.frames.size() ? index + 1 : (source.loop ? 0 : index);
            const auto mix = static_cast<float>(position - static_cast<double>(index));
            const auto l = std::lerp(source.frames[index].left, source.frames[after].left, mix);
            const auto r = std::lerp(source.frames[index].right, source.frames[after].right, mix);
            left[output] = right != nullptr ? l : (l + r) * 0.5f;
            if (right != nullptr)
                right[output] = r;
            position += step;
            if (source.loop && position >= size)
                position = std::fmod(position, size);
        }

        std::fill(left + output, left + frames, 0.0f);
        if (right != nullptr)
            std::fill(right + output, right + frames, 0.0f);
        playing.store(position < size, std::memory_order_release);
    }
    else
    {
        std::fill_n(left, frames, 0.0f);
        if (right != nullptr)
            std::fill_n(right, frames, 0.0f);
        playing.store(false, std::memory_order_release);
    }

    reading.store(nullptr);
}
}

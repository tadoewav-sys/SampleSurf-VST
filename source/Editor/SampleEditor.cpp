#include "Editor/SampleEditor.h"

#include <cmath>

namespace samplesurf
{
std::unique_ptr<juce::AudioFormatReader> openAudio(const juce::File& file)
{
    if (!file.existsAsFile())
        return {};

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    return std::unique_ptr<juce::AudioFormatReader>(formats.createReaderFor(file));
}

juce::Result inspectSample(const juce::File& file, SampleDocument& result)
{
    auto reader = openAudio(file);
    if (reader == nullptr || reader->lengthInSamples <= 0 || !std::isfinite(reader->sampleRate)
        || reader->sampleRate <= 0.0 || reader->numChannels < 1 || reader->numChannels > 2)
        return juce::Result::fail("Choose a readable mono or stereo audio file.");

    result = { file, reader->lengthInSamples, reader->sampleRate, reader->numChannels };
    return juce::Result::ok();
}

FrameRange resolveSelection(const SampleDocument& document, FrameRange selection) noexcept
{
    const FrameRange entireFile(0, document.frames);
    const auto range = entireFile.getIntersectionWith(selection);
    return range.isEmpty() ? entireFile : range;
}

juce::Result loadPreview(const SampleDocument& document, FrameRange range, bool loop,
                         Preview& result, const CancelCheck& cancelled)
{
    constexpr auto maxPreviewFrames = (64 * 1024 * 1024) / sizeof(StereoFrame);
    constexpr auto blockSize = 8192;
    auto reader = openAudio(document.file);
    if (reader == nullptr || reader->lengthInSamples != document.frames
        || reader->sampleRate != document.sampleRate || reader->numChannels != document.channels)
        return juce::Result::fail("The audio file changed or is unavailable. Open it again.");

    range = resolveSelection(document, range);
    if (range.getLength() > maxPreviewFrames)
        return juce::Result::fail("Select a shorter region to preview. You can still export the full file.");

    Preview preview { {}, document.sampleRate, loop };
    preview.frames.resize(static_cast<std::size_t>(range.getLength()));
    juce::AudioBuffer<float> block(static_cast<int>(document.channels), blockSize);
    for (juce::int64 offset = 0; offset < range.getLength(); offset += blockSize)
    {
        if (cancelled())
            return juce::Result::fail("Preview cancelled.");

        const auto count = static_cast<int>(juce::jmin<juce::int64>(blockSize, range.getLength() - offset));
        if (!reader->read(&block, 0, count, range.getStart() + offset, true, true))
            return juce::Result::fail("Could not read the preview.");
        const auto* left = block.getReadPointer(0);
        const auto* right = block.getReadPointer(static_cast<int>(document.channels - 1));
        for (int i = 0; i < count; ++i)
        {
            preview.frames[static_cast<std::size_t>(offset + i)] = {
                std::isfinite(left[i]) ? left[i] : 0.0f,
                std::isfinite(right[i]) ? right[i] : 0.0f
            };
        }
    }
    result = std::move(preview);
    return juce::Result::ok();
}
}

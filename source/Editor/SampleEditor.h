#pragma once

#include "Audio/PreviewEngine.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <functional>

namespace samplesurf
{
struct SampleDocument
{
    juce::File file;
    juce::int64 frames = 0;
    double sampleRate = 0.0;
    unsigned int channels = 0;
};

using FrameRange = juce::Range<juce::int64>;
using CancelCheck = std::function<bool()>;

std::unique_ptr<juce::AudioFormatReader> openAudio(const juce::File& file);
juce::Result inspectSample(const juce::File& file, SampleDocument& result);
FrameRange resolveSelection(const SampleDocument& document, FrameRange selection) noexcept;
juce::Result loadPreview(const SampleDocument&, FrameRange, bool loop, Preview&, const CancelCheck&);
}

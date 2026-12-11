#pragma once

#include "Editor/SampleEditor.h"

namespace samplesurf
{
[[nodiscard]] juce::File defaultExportDirectory();

// Writes a source-rate, 24-bit PCM wave file from a non-destructive frame range.
juce::Result exportWave(const SampleDocument&, FrameRange, const juce::File&, const CancelCheck&);
}

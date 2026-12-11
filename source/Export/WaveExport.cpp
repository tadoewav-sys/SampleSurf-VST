#include "Export/WaveExport.h"

namespace samplesurf
{
juce::File defaultExportDirectory()
{
    const auto configured = juce::SystemStats::getEnvironmentVariable("SAMPLESURF_EXPORT_DIR", {});
    if (juce::File::isAbsolutePath(configured))
        return juce::File(configured);

    return juce::File::getSpecialLocation(juce::File::userMusicDirectory)
        .getChildFile("SampleSurf").getChildFile("Exports");
}

juce::Result exportWave(const SampleDocument& document, FrameRange range,
                        const juce::File& destination, const CancelCheck& cancelled)
{
    if (destination == document.file)
        return juce::Result::fail("Choose a different file to preserve the original.");

    auto reader = openAudio(document.file);
    if (reader == nullptr || reader->lengthInSamples != document.frames
        || reader->sampleRate != document.sampleRate || reader->numChannels != document.channels)
        return juce::Result::fail("The audio file changed or is unavailable. Open it again.");

    range = resolveSelection(document, range);
    const auto bytesPerFrame = document.channels * 3u;
    if (range.getLength() > (0xffffffffLL - 4096) / bytesPerFrame)
        return juce::Result::fail("The selection exceeds the WAV size limit. Export a shorter region.");

    const auto directory = destination.getParentDirectory().createDirectory();
    if (directory.failed())
        return directory;

    juce::TemporaryFile temporary(destination);
    auto fileStream = temporary.getFile().createOutputStream();
    if (fileStream == nullptr || !fileStream->openedOk())
        return juce::Result::fail("Could not open the export folder for writing.");

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream = std::move(fileStream);
    auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions()
        .withSampleRate(document.sampleRate).withNumChannels(document.channels).withBitsPerSample(24));
    if (writer == nullptr)
        return juce::Result::fail("The source format could not be written as a WAV file.");

    constexpr auto blockSize = 8192;
    juce::AudioBuffer<float> block(static_cast<int>(document.channels), blockSize);
    for (juce::int64 offset = 0; offset < range.getLength(); offset += blockSize)
    {
        if (cancelled())
            return juce::Result::fail("Export cancelled.");

        const auto count = static_cast<int>(juce::jmin<juce::int64>(blockSize, range.getLength() - offset));
        if (!reader->read(&block, 0, count, range.getStart() + offset, true, true)
            || !writer->writeFromAudioSampleBuffer(block, 0, count))
            return juce::Result::fail("Could not finish writing the WAV file.");
    }
    writer.reset();

    auto verified = openAudio(temporary.getFile());
    if (verified == nullptr || verified->lengthInSamples != range.getLength()
        || verified->numChannels != document.channels || verified->sampleRate != document.sampleRate
        || verified->bitsPerSample != 24 || temporary.getFile().getSize() < range.getLength() * bytesPerFrame)
        return juce::Result::fail("The WAV file did not pass verification.");

    // Close the verification stream before replacing the destination on Windows.
    verified.reset();
    if (cancelled())
        return juce::Result::fail("Export cancelled.");
    return temporary.overwriteTargetFileWithTemporary()
        ? juce::Result::ok() : juce::Result::fail("Could not place the WAV file in the export folder.");
}
}

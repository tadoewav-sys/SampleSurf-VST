#include "Export/WaveExport.h"
#include "Plugin/PluginProcessor.h"
#include "Recording/RecordingSession.h"
#include <array>

#include <cmath>
#include <cstdlib>
#include <iostream>

namespace
{
void check(bool condition, const char* description)
{
    if (!condition)
    {
        std::cerr << description << '\n';
        std::exit(EXIT_FAILURE);
    }
}
}

void testRecording()
{
    const juce::TemporaryFile recorded(".wav"), partial(".wav"), overflow(".wav"), competing(".wav");
    samplesurf::RecordingSession session;
    check(session.start(recorded.getFile(), 96000).wasOk(), "Start stereo recording");
    std::array<samplesurf::StereoFrame, 4096> block;
    block.fill({ 0.25f, -0.75f });
    check(session.append(block) == block.size(), "Queue source audio");
    session.setPaused(true);
    check(session.append(block) == 0, "Exclude paused frames");
    session.setPaused(false);
    block.fill({ -0.5f, 0.125f });
    check(session.append(block) == block.size(), "Resume recording");
    check(session.finish().wasOk(), "Drain and finalize recording");

    auto reader = samplesurf::openAudio(recorded.getFile());
    check(reader != nullptr && reader->lengthInSamples == 8192 && reader->sampleRate == 96000.0
        && reader->usesFloatingPointData && reader->bitsPerSample == 32 && reader->numChannels == 2,
          "Recording duration and float WAV format");
    juce::AudioBuffer<float> read(2, 2);
    check(reader->read(&read, 0, 2, 4095, true, true)
        && read.getSample(0, 0) == 0.25f && read.getSample(1, 0) == -0.75f
        && read.getSample(0, 1) == -0.5f && read.getSample(1, 1) == 0.125f,
          "Recording preserves channel order and skips paused frames");

    check(session.start(partial.getFile(), 44100).wasOk(), "Start reusable recording session");
    session.append(block);
    session.cancel();
    check(!partial.getFile().exists(), "Cancellation must not publish output");

    const std::vector<samplesurf::StereoFrame> oversized(65536);
    check(session.start(overflow.getFile(), 48000).wasOk(), "Start overflow test recording");
    check(session.append(oversized) < oversized.size() && session.finish().failed() && !overflow.getFile().exists(),
          "Overflow must fail explicitly instead of saving audio with missing frames");

    check(session.start(competing.getFile(), 48000).wasOk(), "Start recording before output conflict");
    check(competing.getFile().replaceWithText("unrelated file"), "Create competing output");
    session.append(block);
    check(session.finish().failed() && competing.getFile().loadFileAsString() == "unrelated file",
          "Finalization preserves existing output");
}

int main()
{
    const juce::ScopedJuceInitialiser_GUI initializer;
    const juce::TemporaryFile fixture(".wav"), exported(".wav"), cancelled(".wav");
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = fixture.getFile().createOutputStream();
        auto writer = wav.createWriterFor(stream, juce::AudioFormatWriterOptions()
            .withSampleRate(44100).withNumChannels(2).withBitsPerSample(24));
        check(writer != nullptr, "Create WAV fixture");

        juce::AudioBuffer<float> pattern(2, 22050);
        for (int i = 0; i < pattern.getNumSamples(); ++i)
        {
            pattern.setSample(0, i, static_cast<float>(i) / 44100.0f);
            pattern.setSample(1, i, -static_cast<float>(i) / 44100.0f);
        }
        check(writer->writeFromAudioSampleBuffer(pattern, 0, pattern.getNumSamples()), "Write WAV fixture");
    }

    samplesurf::SampleDocument document;
    check(samplesurf::inspectSample(fixture.getFile(), document).wasOk(), "Open valid file");
    check(document.frames == 22050 && document.sampleRate == 44100.0 && document.channels == 2,
          "Read source rate, length and channels");
    const auto noCancel = [] { return false; };
    const samplesurf::FrameRange range(4410, 13230);
    check(samplesurf::resolveSelection(document, {}) == samplesurf::FrameRange(0, 22050),
          "No range selects the full file");

    samplesurf::Preview preview;
    check(samplesurf::loadPreview(document, range, false, preview, noCancel).wasOk()
        && preview.frames.size() == 8820 && std::abs(preview.frames.front().right + 0.1f) < 1e-6f,
          "Preview selected frames");
    check(samplesurf::exportWave(document, range, fixture.getFile(), noCancel).failed(),
          "Reject overwriting the source");
    check(samplesurf::exportWave(document, range, cancelled.getFile(), [] { return true; }).failed()
        && !cancelled.getFile().existsAsFile(), "Cancelled export must leave no final file");
    check(samplesurf::exportWave(document, range, exported.getFile(), noCancel).wasOk(), "Export selected frames");

    auto wav = samplesurf::openAudio(exported.getFile());
    check(wav != nullptr && wav->lengthInSamples == 8820 && wav->numChannels == 2
        && wav->sampleRate == 44100.0 && wav->bitsPerSample == 24, "Read exported WAV metadata");
    juce::AudioBuffer<float> audio(2, 3);
    check(wav->read(&audio, 0, 3, 0, true, true)
        && std::abs(audio.getSample(0, 0) - 0.1f) < 1e-6f
        && std::abs(audio.getSample(1, 0) + 0.1f) < 1e-6f, "Export preserves channel ordering and exact start");
    check(wav->read(&audio, 0, 1, 8819, true, true)
        && std::abs(audio.getSample(0, 0) - 13229.0f / 44100.0f) < 1e-6f, "Export preserves final frame");

    samplesurf::PluginProcessor original, restored;
    original.setEditorState({ fixture.getFile(), range, true });
    juce::MemoryBlock state;
    original.getStateInformation(state);
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    restored.setStateInformation("broken", 6);
    const auto saved = restored.getEditorState();
    check(saved.sample == fixture.getFile() && saved.selection == range && saved.loop,
          "Versioned state round trip, invalid state ignored");

    restored.prepareToPlay(48000.0, 3);
    juce::MidiBuffer midi;
    restored.audition().play(std::move(preview));
    restored.processBlock(audio, midi);
    check(std::abs(audio.getSample(0, 0) - 0.1f) < 1e-6f && std::abs(audio.getSample(1, 0) + 0.1f) < 1e-6f,
          "Processing produces stereo preview at a different host sample rate");
    restored.releaseResources();
    testRecording();
}

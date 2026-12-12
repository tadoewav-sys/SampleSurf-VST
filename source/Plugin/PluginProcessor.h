#pragma once

#include "Audio/PreviewEngine.h"
#if SAMPLESURF_EMBEDDED_BROWSER
#include "Audio/BrowserMonitor.h"
#endif
#include "Editor/SampleEditor.h"
#include <juce_audio_processors/juce_audio_processors.h>

namespace samplesurf
{
struct EditorState
{
    juce::File sample;
    FrameRange selection;
    bool loop = false;
};

class PluginProcessor final : public juce::AudioProcessor
{
public:
    PluginProcessor();

    const juce::String getName() const override { return "SampleSurf"; }
    void prepareToPlay(double sampleRate, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
    EditorState getEditorState() const;
    void setEditorState(EditorState);
    PreviewEngine& audition() noexcept { return preview; }
#if SAMPLESURF_EMBEDDED_BROWSER
    BrowserMonitor& browserAudio() noexcept { return browserMonitor; }
#endif

private:
    mutable juce::CriticalSection stateLock;
    EditorState editorState;
    PreviewEngine preview;
#if SAMPLESURF_EMBEDDED_BROWSER
    BrowserMonitor browserMonitor;
#endif
    double renderRate = 0.0;
};
}

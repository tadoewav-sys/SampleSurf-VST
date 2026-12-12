#pragma once

#include "Plugin/PluginProcessor.h"
#if SAMPLESURF_EMBEDDED_BROWSER
#include "UI/BrowserPane.h"
#endif
#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include <functional>

namespace samplesurf
{
class WaveformView final : public juce::Component, private juce::ChangeListener
{
public:
    explicit WaveformView(juce::AudioFormatManager&);
    ~WaveformView() override;
    void setDocument(const SampleDocument&, FrameRange);
    void selectAll();
    FrameRange getSelection() const noexcept { return selection; }
    std::function<void(FrameRange)> onSelection;

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;

private:
    void selectTo(int x);
    juce::Rectangle<int> plotBounds() const;
    juce::AudioThumbnailCache cache { 8 };
    juce::AudioThumbnail thumbnail;
    SampleDocument document;
    FrameRange selection;
    juce::int64 anchor = 0;
    void changeListenerCallback(juce::ChangeBroadcaster*) override { repaint(); }
};

class FileDragButton final : public juce::TextButton
{
public:
    FileDragButton();
    void setFile(juce::File);
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

private:
    juce::File file;
    bool started = false;
};

class PluginEditor final : public juce::AudioProcessorEditor, private juce::FileDragAndDropTarget
{
public:
    explicit PluginEditor(PluginProcessor&);
    ~PluginEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    enum class ExportKind { save, prepareDrag };

    void browse();
    void openFile(const juce::File&, EditorState);
    void previewSelection();
    void chooseExport();
    void exportSelection(const juce::File&, ExportKind);
    void setBusy(bool);
    void updateControls();
    void updateDetails();
    void rememberSelection();
    bool isInterestedInFileDrag(const juce::StringArray&) override;
    void filesDropped(const juce::StringArray&, int, int) override;

    PluginProcessor& processor;
    juce::LookAndFeel_V4 colours;
    juce::AudioFormatManager formats;
    WaveformView waveform { formats };
    juce::ThreadPool worker { 1 };
    std::atomic<bool> closing { false };
    std::unique_ptr<juce::FileChooser> chooser;
    SampleDocument document;
    juce::TextButton open { "Open audio" }, play { "Play" }, stop { "Stop" }, all { "Select all" };
    juce::ToggleButton loop { "Loop" };
    juce::TextButton save { "Export WAV" }, prepare { "Prepare drag" };
    FileDragButton drag;
    juce::Label title, details, status;
    bool busy = false;
#if SAMPLESURF_EMBEDDED_BROWSER
    BrowserPane browser { processor.browserAudio() };
    juce::TextButton browserTab { "Browser" };
#endif
};
}

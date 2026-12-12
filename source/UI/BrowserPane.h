#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "Browser/BrowserProcess.h"
#include "Recording/BrowserCapture.h"

namespace samplesurf
{
class BrowserPane final : public juce::Component, private juce::Timer
{
public:
    explicit BrowserPane(BrowserMonitor&);
    std::function<void(juce::File)> onRecordingSaved;
    ~BrowserPane() override;

    void resized() override;
    void visibilityChanged() override;

private:
    void timerCallback() override;
    void launch();
    void showFailure(juce::String text, bool canRestart = true);
    void toggleRecording();
    void updateCaptureControls();

    BrowserMonitor& monitor;
    juce::HWNDComponent surface;
    juce::Label status;
    juce::TextButton retry { "Restart browser" };
    juce::TextButton record { "Record browser" };
    juce::ToggleButton listen { "Monitor" };
    juce::Label recordingTime;
    BrowserProcess browser;
    std::unique_ptr<BrowserCapture> capture;
    juce::String recordingMessage;
    std::uint32_t startedAt = 0;
};
}

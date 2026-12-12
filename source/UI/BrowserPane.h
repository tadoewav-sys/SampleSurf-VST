#pragma once

#include <juce_gui_extra/juce_gui_extra.h>
#include "Browser/BrowserProcess.h"

namespace samplesurf
{
class BrowserPane final : public juce::Component, private juce::Timer
{
public:
    BrowserPane();
    ~BrowserPane() override;

    void resized() override;
    void visibilityChanged() override;

private:
    void timerCallback() override;
    void launch();
    void showFailure(juce::String text);

    juce::HWNDComponent surface;
    juce::Label status;
    juce::TextButton retry { "Restart browser" };
    BrowserProcess browser;
    std::uint32_t startedAt = 0;
};
}

#include "UI/BrowserPane.h"

namespace samplesurf
{
namespace
{
juce::File browserExecutable()
{
    const auto module = juce::File::getSpecialLocation(juce::File::currentApplicationFile);
    auto directory = module.getParentDirectory();
    if (module.hasFileExtension("vst3") && directory.getParentDirectory().getFileName() == "Contents")
        directory = directory.getParentDirectory().getChildFile("Resources");
    return directory.getChildFile("SampleSurfBrowser").getChildFile("SampleSurfBrowser.exe");
}
}

BrowserPane::BrowserPane()
{
    status.setJustificationType(juce::Justification::centred);
    retry.onClick = [this] { launch(); };
    addChildComponent(surface);
    addAndMakeVisible(status);
    addChildComponent(retry);
}

BrowserPane::~BrowserPane()
{
    stopTimer();
    browser.requestStop();
}

void BrowserPane::resized()
{
    auto area = getLocalBounds();
    if (surface.isVisible())
    {
        if (status.isVisible())
            status.setBounds(area.removeFromTop(26));
        surface.setBounds(area);
    }
    else
    {
        auto message = area.withSizeKeepingCentre(getWidth(), 76);
        status.setBounds(message.removeFromTop(34));
        retry.setBounds(message.withSizeKeepingCentre(148, 32));
    }
}

void BrowserPane::visibilityChanged()
{
    if (isVisible() && !isTimerRunning() && !retry.isVisible())
        startTimer(50);
}

void BrowserPane::launch()
{
    if (!isShowing() || browser.isRunning())
        return;

    retry.setVisible(false);
    status.setText("Starting browser...", juce::dontSendNotification);
    status.setVisible(true);
    const auto helper = browserExecutable();
    if (!helper.existsAsFile())
    {
        showFailure("The browser runtime is missing from this build.");
        return;
    }

    if (surface.getHWND() == nullptr)
    {
        const auto native = CreateWindowExW(WS_EX_NOPARENTNOTIFY, L"STATIC", L"",
            WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS, 0, 0, 0, 0,
            nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (native == nullptr)
        {
            showFailure("SampleSurf could not create the browser pane.");
            return;
        }
        surface.setHWND(native);
    }

    surface.setVisible(true);
    resized();
    const auto helperPath = std::filesystem::path(helper.getFullPathName().toWideCharPointer());
    if (!browser.start(helperPath, static_cast<HWND>(surface.getHWND())))
    {
        showFailure("SampleSurf could not start the browser helper.");
        return;
    }
    startedAt = juce::Time::getMillisecondCounter();
    startTimer(100);
}

void BrowserPane::timerCallback()
{
    if (surface.getHWND() == nullptr)
    {
        if (isShowing())
            launch();
        return;
    }

    if (!browser.isRunning())
    {
        showFailure("The browser stopped (exit code " + juce::String(static_cast<juce::int64>(browser.exitCode()))
                    + "). You can restart it here.");
        return;
    }

    if (browser.isReady())
    {
        if (status.isVisible())
        {
            status.setVisible(false);
            resized();
        }
        return;
    }

    if (juce::Time::getMillisecondCounter() - startedAt > 15000)
    {
        browser.requestStop();
        showFailure("The browser is taking too long to start.");
    }
}

void BrowserPane::showFailure(juce::String text)
{
    surface.setVisible(false);
    status.setText(std::move(text), juce::dontSendNotification);
    status.setVisible(true);
    retry.setVisible(!browser.isRunning());
    resized();
    if (browser.isRunning())
        startTimer(100);
    else
        stopTimer();
}
}

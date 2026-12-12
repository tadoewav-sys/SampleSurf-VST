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

BrowserPane::BrowserPane(BrowserMonitor& playback) : monitor(playback)
{
    status.setJustificationType(juce::Justification::centred);
    retry.onClick = [this] { launch(); };
    listen.setToggleState(true, juce::dontSendNotification);
    listen.setTooltip("Hear browser audio through SampleSurf.");
    listen.onClick = [this]
    {
        if (capture)
            capture->setMonitorEnabled(listen.getToggleState());
    };
    record.setTooltip("Record decoded audio from this browser.");
    record.onClick = [this] { toggleRecording(); };
    recordingTime.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(record);
    addAndMakeVisible(listen);
    addAndMakeVisible(recordingTime);
    updateCaptureControls();
    addChildComponent(surface);
    addAndMakeVisible(status);
    addChildComponent(retry);
}

BrowserPane::~BrowserPane()
{
    stopTimer();
    browser.requestStop();
    capture.reset();
}

void BrowserPane::resized()
{
    auto area = getLocalBounds();
    auto controls = area.removeFromTop(38);
    record.setBounds(controls.removeFromLeft(128).reduced(2, 4));
    listen.setBounds(controls.removeFromLeft(94).reduced(5, 0));
    recordingTime.setBounds(controls.reduced(3, 0));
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
    recordingMessage.clear();
    capture = std::make_unique<BrowserCapture>(browser.audio(), monitor,
        [safe = juce::Component::SafePointer(this)](juce::Result result, juce::File file)
        {
            juce::MessageManager::callAsync([safe, result, file]
            {
                if (safe == nullptr)
                    return;
                safe->recordingMessage = result.wasOk() ? "Recording saved." : result.getErrorMessage();
                safe->updateCaptureControls();
                if (result.wasOk() && safe->onRecordingSaved)
                    safe->onRecordingSaved(file);
            });
        });
    capture->setMonitorEnabled(listen.getToggleState());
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
        capture.reset();
        updateCaptureControls();
        const auto code = browser.exitCode();
        if (code == BrowserProcess::autoDeElevatedExitCode)
            showFailure("Reopen SampleSurf or your DAW without Run as administrator to use the browser.", false);
        else
            showFailure("The browser stopped (exit code " + juce::String(static_cast<juce::int64>(code))
                        + "). You can restart it here.");
        return;
    }

    if (browser.isReady())
    {
        updateCaptureControls();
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

void BrowserPane::toggleRecording()
{
    if (!capture)
        return;
    recordingMessage.clear();
    if (capture->state() == BrowserCapture::State::recording)
        capture->finish();
    else
    {
        const auto folder = juce::File::getSpecialLocation(juce::File::userMusicDirectory)
            .getChildFile("SampleSurf").getChildFile("Recordings");
        if (!capture->start(folder.getChildFile("Browser-" + juce::Uuid().toString() + ".wav")))
            recordingMessage = "Could not start browser recording.";
    }
    updateCaptureControls();
}

void BrowserPane::updateCaptureControls()
{
    const auto state = capture ? capture->state() : BrowserCapture::State::idle;
    const auto capturing = state == BrowserCapture::State::recording;
    const auto available = capture && capture->isAvailable() && !capture->audioFailed();
    listen.setEnabled(available);
    record.setEnabled(available && (capturing || state == BrowserCapture::State::idle));
    record.setButtonText(capturing ? "Stop recording" : "Record browser");

    auto text = recordingMessage;
    if (capture && !available)
        text = "Browser audio capture is unavailable.";
    if (state == BrowserCapture::State::starting)
        text = "Preparing recording...";
    else if (capturing)
        text = "Recording  " + juce::String(static_cast<double>(capture->recordedFrames())
                      / SharedBrowserAudio::sampleRate, 1) + " s";
    else if (state == BrowserCapture::State::stopping)
        text = "Saving recording...";
    recordingTime.setText(text, juce::dontSendNotification);
}

void BrowserPane::showFailure(juce::String text, bool canRestart)
{
    surface.setVisible(false);
    status.setText(std::move(text), juce::dontSendNotification);
    status.setVisible(true);
    retry.setVisible(canRestart && !browser.isRunning());
    resized();
    if (browser.isRunning())
        startTimer(100);
    else
        stopTimer();
}
}

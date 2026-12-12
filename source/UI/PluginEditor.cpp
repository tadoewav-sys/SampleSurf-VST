#include "UI/PluginEditor.h"
#include "Export/WaveExport.h"

namespace samplesurf
{
namespace
{
const juce::Colour background(0xff101114), surface(0xff17191e), border(0xff30343c);
const juce::Colour text(0xfff2f3f5), muted(0xffa3a9b5), accent(0xffac99ff);
const juce::Colour wave(0xff8074bc), accentInk(0xff181228);

juce::String timeLabel(double seconds)
{
    return juce::String(seconds, 2) + " s";
}

void styleLabel(juce::Label& label, float height, juce::Colour colour)
{
    label.setFont(juce::FontOptions(height));
    label.setColour(juce::Label::textColourId, colour);
    label.setBorderSize({});
    label.setInterceptsMouseClicks(false, false);
}
}

WaveformView::WaveformView(juce::AudioFormatManager& formats)
    : thumbnail(256, formats, cache)
{
    thumbnail.addChangeListener(this);
    setTitle("Audio waveform");
    setDescription("Drag across the waveform to select a range.");
}

WaveformView::~WaveformView()
{
    thumbnail.removeChangeListener(this);
}

void WaveformView::setDocument(const SampleDocument& next, FrameRange nextSelection)
{
    document = next;
    selection = FrameRange(0, document.frames).getIntersectionWith(nextSelection);
    if (document.frames > 0)
        thumbnail.setSource(new juce::FileInputSource(document.file));
    else
        thumbnail.clear();
    repaint();
}

void WaveformView::selectAll()
{
    selection = { 0, document.frames };
    if (onSelection)
        onSelection(selection);
    repaint();
}

juce::Rectangle<int> WaveformView::plotBounds() const
{
    auto plot = getLocalBounds().reduced(14);
    plot.removeFromBottom(24);
    return plot;
}

void WaveformView::paint(juce::Graphics& g)
{
    auto panel = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(surface);
    g.fillRoundedRectangle(panel, 12.0f);
    g.setColour(border);
    g.drawRoundedRectangle(panel, 12.0f, 1.0f);

    if (document.frames == 0)
    {
        g.setColour(muted);
        g.setFont(juce::FontOptions(16.0f));
        g.drawText("Open or drop an audio file to begin", getLocalBounds().reduced(16), juce::Justification::centred);
        return;
    }

    const auto plot = plotBounds();
    const auto duration = static_cast<double>(document.frames) / document.sampleRate;
    const auto xFor = [this, plot](auto frame)
    {
        return static_cast<float>(plot.getX()) + static_cast<float>(
            static_cast<double>(frame) * plot.getWidth() / static_cast<double>(document.frames));
    };

    if (!selection.isEmpty())
    {
        const auto start = xFor(selection.getStart());
        const auto end = xFor(selection.getEnd());
        g.setColour(accent.withAlpha(0.16f));
        g.fillRect(juce::Rectangle<float>(start, static_cast<float>(plot.getY()), end - start,
                                        static_cast<float>(plot.getHeight())));
    }

    g.setFont(juce::FontOptions(12.0f));
    constexpr int divisions = 4;
    for (int i = 0; i <= divisions; ++i)
    {
        const auto x = plot.getX() + i * plot.getWidth() / divisions;
        g.setColour(border);
        g.drawVerticalLine(x, static_cast<float>(plot.getY()), static_cast<float>(plot.getBottom()));
        g.setColour(muted);
        const auto rightAligned = i == divisions;
        g.drawText(timeLabel(duration * i / divisions), rightAligned ? x - 86 : x + 3, plot.getBottom() + 7,
                   86, 16, rightAligned ? juce::Justification::centredRight : juce::Justification::centredLeft);
    }

    for (unsigned int ch = 0; ch < document.channels; ++ch)
    {
        const auto y = plot.getY() + (2 * static_cast<int>(ch) + 1) * plot.getHeight()
                                      / (2 * static_cast<int>(document.channels));
        g.setColour(border);
        g.drawHorizontalLine(y, static_cast<float>(plot.getX()), static_cast<float>(plot.getRight()));
    }

    if (thumbnail.getTotalLength() > 0.0)
    {
        g.setColour(wave);
        thumbnail.drawChannels(g, plot, 0.0, duration, 0.88f);
    }

    if (!selection.isEmpty())
    {
        g.setColour(accent);
        for (const auto edge : { selection.getStart(), selection.getEnd() })
            g.drawVerticalLine(juce::roundToInt(xFor(edge)), static_cast<float>(plot.getY()),
                               static_cast<float>(plot.getBottom()));
    }
}

void WaveformView::mouseDown(const juce::MouseEvent& event)
{
    if (document.frames == 0 || !plotBounds().contains(event.getPosition()))
        return;

    const auto plot = plotBounds();
    const auto frame = [this, plot](int x)
    {
        return static_cast<juce::int64>(std::llround(static_cast<double>(x - plot.getX()) / plot.getWidth()
                                        * static_cast<double>(document.frames)));
    };

    anchor = frame(event.x);
    if (!selection.isEmpty())
    {
        const auto pixelsPerFrame = static_cast<double>(plot.getWidth()) / static_cast<double>(document.frames);
        if (std::abs(static_cast<double>(anchor - selection.getStart()) * pixelsPerFrame) <= 6.0)
            anchor = selection.getEnd();
        else if (std::abs(static_cast<double>(anchor - selection.getEnd()) * pixelsPerFrame) <= 6.0)
            anchor = selection.getStart();
    }
    selectTo(event.x);
}

void WaveformView::mouseDrag(const juce::MouseEvent& event)
{
    if (document.frames > 0 && plotBounds().contains(event.getMouseDownPosition()))
        selectTo(event.x);
}

void WaveformView::selectTo(int x)
{
    const auto plot = plotBounds();
    const auto ratio = juce::jlimit(0.0, 1.0, static_cast<double>(x - plot.getX()) / plot.getWidth());
    const auto edge = static_cast<juce::int64>(std::llround(ratio * static_cast<double>(document.frames)));
    selection = { juce::jmin(anchor, edge), juce::jmax(anchor, edge) };
    if (onSelection)
        onSelection(selection);
    repaint();
}

FileDragButton::FileDragButton() : juce::TextButton("Drag WAV")
{
    setTitle("Drag WAV into your DAW");
    setTooltip("Drag the prepared WAV file to your DAW.");
}

void FileDragButton::setFile(juce::File next)
{
    file = std::move(next);
    setEnabled(file != juce::File{});
}

void FileDragButton::mouseDown(const juce::MouseEvent& event)
{
    juce::TextButton::mouseDown(event);
    started = false;
}

void FileDragButton::mouseDrag(const juce::MouseEvent& event)
{
    if (!started && event.mouseWasDraggedSinceMouseDown() && isEnabled() && file.existsAsFile())
    {
        started = true;
        juce::DragAndDropContainer::performExternalDragDropOfFiles({ file.getFullPathName() }, false, this);
    }
}

void FileDragButton::mouseUp(const juce::MouseEvent& event)
{
    juce::TextButton::mouseUp(event);
}

PluginEditor::PluginEditor(PluginProcessor& owner)
    : juce::AudioProcessorEditor(owner), processor(owner)
{
    setTitle("SampleSurf");
    colours.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff24262e));
    colours.setColour(juce::TextButton::textColourOffId, text);
    colours.setColour(juce::ToggleButton::textColourId, text);
    colours.setColour(juce::ToggleButton::tickColourId, accent);
    colours.setColour(juce::ToggleButton::tickDisabledColourId, muted);
    setLookAndFeel(&colours);

    for (auto* button : { &open, &save })
    {
        button->setColour(juce::TextButton::buttonColourId, accent);
        button->setColour(juce::TextButton::textColourOffId, accentInk);
    }

    formats.registerBasicFormats();
    styleLabel(title, 27.0f, text);
    styleLabel(details, 14.0f, muted);
    styleLabel(status, 13.0f, muted);
    title.setText("SampleSurf", juce::dontSendNotification);
    details.setText("No audio loaded", juce::dontSendNotification);
    open.setTooltip("Open a mono or stereo audio file.");
    play.setTooltip("Preview the selection, or the entire file if no range is selected.");
    all.setTooltip("Select the entire audio file.");
    prepare.setTooltip("Render the selection to a persistent WAV for dragging.");
    save.setTooltip("Export the selection to a WAV file.");

    const std::array<juce::Component*, 12> controls {
        &title, &details, &status, &waveform, &open, &play, &stop, &all, &loop, &save, &prepare, &drag
    };
    for (auto* component : controls)
        addAndMakeVisible(component);

#if SAMPLESURF_EMBEDDED_BROWSER
    addChildComponent(browser);
    addAndMakeVisible(browserTab);
    browser.onRecordingSaved = [this](juce::File file)
    {
        if (busy || chooser != nullptr)
        {
            status.setText("Saved recording to " + file.getFullPathName(), juce::dontSendNotification);
            return;
        }
        browser.setVisible(false);
        waveform.setVisible(true);
        browserTab.setButtonText("Browser");
        openFile(file, { file, {}, loop.getToggleState() });
    };
    browserTab.onClick = [this]
    {
        const bool showBrowser = !browser.isVisible();
        browser.setVisible(showBrowser);
        waveform.setVisible(!showBrowser);
        browserTab.setButtonText(showBrowser ? "Waveform" : "Browser");
    };
#endif

    open.onClick = [this] { browse(); };
    play.onClick = [this] { previewSelection(); };
    stop.onClick = [this] { processor.audition().stop(); };
    all.onClick = [this] { waveform.selectAll(); };
    loop.onClick = [this] { rememberSelection(); };
    save.onClick = [this] { chooseExport(); };
    prepare.onClick = [this]
    {
        const auto name = juce::File::createLegalFileName(document.file.getFileNameWithoutExtension()).substring(0, 90);
        exportSelection(defaultExportDirectory().getChildFile(name + "-" + juce::Uuid().toString() + ".wav"),
                        ExportKind::prepareDrag);
    };
    waveform.onSelection = [this](FrameRange)
    {
        drag.setFile({});
        rememberSelection();
        updateDetails();
    };

    setResizable(true, true);
    setResizeLimits(640, 360, 1600, 1000);
    setSize(960, 540);
    drag.setFile({});
    updateControls();

    const auto state = processor.getEditorState();
    loop.setToggleState(state.loop, juce::dontSendNotification);
    if (state.sample != juce::File{})
        openFile(state.sample, state);
}

PluginEditor::~PluginEditor()
{
    closing.store(true);
    chooser.reset();
    worker.removeAllJobs(true, -1);
    processor.audition().stop();
    setLookAndFeel(nullptr);
}

void PluginEditor::paint(juce::Graphics& g)
{
    g.fillAll(background);
    g.setColour(accent);
    g.fillRoundedRectangle(24.0f, 35.0f, 4.0f, 26.0f, 2.0f);
    g.setColour(border);
    g.fillRect(24, 88, getWidth() - 48, 1);
}

void PluginEditor::resized()
{
    auto layout = getLocalBounds().reduced(24);
    auto header = layout.removeFromTop(54);
    open.setBounds(header.removeFromRight(112).withSizeKeepingCentre(112, 34));
#if SAMPLESURF_EMBEDDED_BROWSER
    header.removeFromRight(8);
    browserTab.setBounds(header.removeFromRight(100).withSizeKeepingCentre(100, 34));
#endif
    title.setBounds(header.reduced(15, 0));
    layout.removeFromTop(22);
    details.setBounds(layout.removeFromTop(28));
    layout.removeFromTop(6);

    status.setBounds(layout.removeFromBottom(24));
    auto actions = layout.removeFromBottom(42);
    layout.removeFromBottom(10);

    const auto place = [&actions](juce::Component& component, int width)
    {
        component.setBounds(actions.removeFromLeft(width).withSizeKeepingCentre(width, 32));
        actions.removeFromLeft(8);
    };
    place(play, 60);
    place(stop, 60);
    place(loop, 66);
    place(all, 76);
    drag.setBounds(actions.removeFromRight(82).withSizeKeepingCentre(82, 32));
    actions.removeFromRight(8);
    prepare.setBounds(actions.removeFromRight(96).withSizeKeepingCentre(96, 32));
    actions.removeFromRight(8);
    save.setBounds(actions.removeFromRight(96).withSizeKeepingCentre(96, 32));
    waveform.setBounds(layout);
#if SAMPLESURF_EMBEDDED_BROWSER
    browser.setBounds(layout);
#endif
}

void PluginEditor::browse()
{
    if (busy || chooser != nullptr)
        return;

    chooser = std::make_unique<juce::FileChooser>("Open audio", document.file, formats.getWildcardForAllFormats());
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                         [safe = juce::Component::SafePointer(this)](const juce::FileChooser& dialog)
    {
        if (safe == nullptr)
            return;
        const auto file = dialog.getResult();
        safe->chooser.reset();
        if (file != juce::File{})
            safe->openFile(file, { file, {}, safe->loop.getToggleState() });
    });
}

void PluginEditor::openFile(const juce::File& file, EditorState state)
{
    setBusy(true);
    status.setText("Opening " + file.getFileName() + "...", juce::dontSendNotification);
    worker.addJob([safe = juce::Component::SafePointer(this), file, state]
    {
        SampleDocument next;
        const auto result = inspectSample(file, next);
        juce::MessageManager::callAsync([safe, result, next, state]
        {
            if (safe == nullptr)
                return;
            if (result.wasOk())
            {
                safe->processor.audition().stop();
                safe->document = next;
                safe->waveform.setDocument(next, state.selection);
                safe->loop.setToggleState(state.loop, juce::dontSendNotification);
                safe->drag.setFile({});
                safe->rememberSelection();
                safe->updateDetails();
            }
            safe->status.setText(result.getErrorMessage(), juce::dontSendNotification);
            safe->setBusy(false);
        });
    });
}

void PluginEditor::previewSelection()
{
    const auto range = waveform.getSelection();
    const auto shouldLoop = loop.getToggleState();
    setBusy(true);
    status.setText("Loading preview...", juce::dontSendNotification);
    worker.addJob([this, safe = juce::Component::SafePointer(this), sample = document, range, shouldLoop]
    {
        auto audio = std::make_shared<Preview>();
        const auto result = loadPreview(sample, range, shouldLoop, *audio, [this] { return closing.load(); });
        juce::MessageManager::callAsync([safe, audio, result]
        {
            if (safe == nullptr)
                return;
            if (result.wasOk())
                safe->processor.audition().play(std::move(*audio));
            safe->status.setText(result.getErrorMessage(), juce::dontSendNotification);
            safe->setBusy(false);
        });
    });
}

void PluginEditor::chooseExport()
{
    if (busy || chooser != nullptr)
        return;

    const auto preferred = defaultExportDirectory();
    const auto directory = preferred.isDirectory() ? preferred : document.file.getParentDirectory();
    chooser = std::make_unique<juce::FileChooser>("Export WAV",
        directory.getChildFile(document.file.getFileNameWithoutExtension() + "-selection.wav"), "*.wav");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                         | juce::FileBrowserComponent::warnAboutOverwriting,
                         [safe = juce::Component::SafePointer(this)](const juce::FileChooser& dialog)
    {
        if (safe == nullptr)
            return;
        const auto file = dialog.getResult();
        safe->chooser.reset();
        if (file != juce::File{})
            safe->exportSelection(file.withFileExtension("wav"), ExportKind::save);
    });
}

void PluginEditor::exportSelection(const juce::File& destination, ExportKind kind)
{
    const auto range = waveform.getSelection();
    setBusy(true);
    status.setText("Writing WAV...", juce::dontSendNotification);
    worker.addJob([this, safe = juce::Component::SafePointer(this), sample = document, destination, kind, range]
    {
        const auto result = exportWave(sample, range, destination, [this] { return closing.load(); });
        juce::MessageManager::callAsync([safe, result, destination, kind]
        {
            if (safe == nullptr)
                return;
            if (result.wasOk() && kind == ExportKind::prepareDrag)
                safe->drag.setFile(destination);
            safe->status.setText(result.wasOk() ? "Saved " + destination.getFullPathName()
                                                : result.getErrorMessage(), juce::dontSendNotification);
            safe->setBusy(false);
        });
    });
}

void PluginEditor::setBusy(bool value)
{
    busy = value;
    updateControls();
}

void PluginEditor::updateControls()
{
    open.setEnabled(!busy);
    const bool ready = document.frames > 0 && !busy;
    for (auto* component : std::array<juce::Component*, 6> { &play, &all, &loop, &save, &prepare, &waveform })
        component->setEnabled(ready);
    stop.setEnabled(ready);
}

void PluginEditor::updateDetails()
{
    const auto range = resolveSelection(document, waveform.getSelection());
    const auto separator = "   " + juce::String::charToString(0x00b7) + "   ";
    details.setText(document.file.getFileName() + separator
                    + juce::String(document.sampleRate / 1000.0, 1) + " kHz" + separator
                    + (document.channels == 1 ? "Mono" : "Stereo") + separator
                    + timeLabel(static_cast<double>(range.getLength()) / document.sampleRate)
                    + (range.getLength() == document.frames ? "" : " selected"),
                    juce::dontSendNotification);
}

void PluginEditor::rememberSelection()
{
    processor.setEditorState({ document.file, waveform.getSelection(), loop.getToggleState() });
}

bool PluginEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    return !busy && chooser == nullptr && files.size() == 1;
}

void PluginEditor::filesDropped(const juce::StringArray& files, int, int)
{
    if (isInterestedInFileDrag(files) && juce::File::isAbsolutePath(files[0]))
    {
        const juce::File file(files[0]);
        openFile(file, { file, {}, loop.getToggleState() });
    }
}
}

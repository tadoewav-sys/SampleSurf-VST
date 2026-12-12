#include "Plugin/PluginProcessor.h"
#include "UI/PluginEditor.h"

namespace samplesurf
{
PluginProcessor::PluginProcessor()
    : AudioProcessor(BusesProperties().withOutput("SampleSurf Output", juce::AudioChannelSet::stereo(), true))
{
}

void PluginProcessor::prepareToPlay(double sampleRate, int)
{
    renderRate = sampleRate;
}

bool PluginProcessor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    const auto output = layout.getMainOutputChannelSet();
    return layout.getMainInputChannelSet().isDisabled()
        && (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo());
}

void PluginProcessor::processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi)
{
    const juce::ScopedNoDenormals guard;
    midi.clear();

    if (audio.getNumChannels() == 0 || audio.getNumSamples() == 0)
        return;

    preview.render(audio.getWritePointer(0), audio.getNumChannels() > 1 ? audio.getWritePointer(1) : nullptr,
                   static_cast<std::size_t>(audio.getNumSamples()), renderRate);
#if SAMPLESURF_EMBEDDED_BROWSER
    browserMonitor.mix(audio.getWritePointer(0), audio.getNumChannels() > 1 ? audio.getWritePointer(1) : nullptr,
                       static_cast<std::size_t>(audio.getNumSamples()), renderRate);
#endif
}

juce::AudioProcessorEditor* PluginProcessor::createEditor()
{
    return new PluginEditor(*this);
}

EditorState PluginProcessor::getEditorState() const
{
    const juce::ScopedLock lock(stateLock);
    return editorState;
}

void PluginProcessor::setEditorState(EditorState state)
{
    const juce::ScopedLock lock(stateLock);
    editorState = std::move(state);
}

void PluginProcessor::getStateInformation(juce::MemoryBlock& data)
{
    const auto state = getEditorState();
    juce::XmlElement xml("SampleSurf");
    xml.setAttribute("version", 1);
    xml.setAttribute("sample", state.sample.getFullPathName());
    xml.setAttribute("start", juce::String(state.selection.getStart()));
    xml.setAttribute("end", juce::String(state.selection.getEnd()));
    xml.setAttribute("loop", state.loop);
    copyXmlToBinary(xml, data);
}

void PluginProcessor::setStateInformation(const void* data, int size)
{
    if (data == nullptr || size <= 0 || size > 64 * 1024)
        return;

    const auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || !xml->hasTagName("SampleSurf") || xml->getIntAttribute("version") != 1)
        return;

    const auto path = xml->getStringAttribute("sample");
    if (path.isNotEmpty() && !juce::File::isAbsolutePath(path))
        return;

    const auto start = juce::jmax<juce::int64>(0, xml->getStringAttribute("start").getLargeIntValue());
    const auto end = juce::jmax(start, xml->getStringAttribute("end").getLargeIntValue());
    setEditorState({ path.isEmpty() ? juce::File{} : juce::File(path), { start, end }, xml->getBoolAttribute("loop") });
}
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new samplesurf::PluginProcessor();
}

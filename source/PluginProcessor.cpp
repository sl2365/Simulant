#include <type_traits>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "InterfaceStateLogic.h"
#include <cmath>
#include <algorithm>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace
{
namespace ParameterIds
{
constexpr auto mix = "mix";
constexpr auto output = "output";
constexpr auto bypass = "bypass";
}

constexpr float smoothingSeconds = 0.020f;

}

SimulantAudioProcessor::SimulantAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "SimulantParameters", createParameterLayout()),
      transport(*this, parameters)
{
    bindParameterPointers();
    for (auto& value : sequencerAnimatedNormalised)
        value.store(-1.0f, std::memory_order_relaxed);
    parameters.state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    setSavedParameterState(parameters.copyState());
    getSettingsDirectory().createDirectory();
    themeSettings = getSettingsDirectory();
    if (themeSettings.createDirectory().failed() || !themeSettings.hasWriteAccess())
        themeSettings = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
            .getChildFile("Dead Channel Audio").getChildFile(juce::String(JucePlugin_Name) + "_Data")
            .getChildFile("Settings");
    themeSettings.createDirectory();
    templateTheme::readTheme(themeSettings.getChildFile("Theme.xml"), componentColours);
    initialiseInterfaceState();
    setSavedParameterState(parameters.copyState());
    getPresetsDirectory().createDirectory();
    getSequencesDirectory().createDirectory();
    for (auto& event : midiIncoming) event.store(0, std::memory_order_relaxed);
    for (auto& first : midiFirstValue) first.store(0, std::memory_order_relaxed);
    updateMidiCapture();
}

SimulantAudioProcessor::~SimulantAudioProcessor()
{
    midiCaptureEnabled.store(false, std::memory_order_release);
    stopTimer();
    for (const auto* id : colourIds) parameters.removeParameterListener(id, this);
}


void SimulantAudioProcessor::initialiseInterfaceState()
{
    for (size_t i = 0; i < colourIds.size(); ++i) colourValues[i] = parameters.getRawParameterValue(colourIds[i]);
    const auto settings = getSettingsDirectory();
    const auto zoomFile = settings.getChildFile("ZoomDefault.txt");
    if (zoomFile.existsAsFile())
    {
        const auto text = zoomFile.loadFileAsString().trim();
        if (text.containsOnly("0123456789") && text.isNotEmpty())
        {
            const int value = text.getIntValue();
            if (value >= 75 && value <= 300) setInstanceZoom(value);
        }
    }
    const auto xml = juce::XmlDocument::parse(settings.getChildFile("SequencerColour.xml"));
    if (xml != nullptr && xml->hasTagName("SequencerColour"))
    {
        std::array<float, 3> values {};
        bool valid = true;
        for (size_t i = 0; i < values.size(); ++i)
        {
            const auto value = xml->getDoubleAttribute(colourIds[i], -1.0);
            valid = valid && std::isfinite(value) && value >= (i == 2 ? 0.2 : 0.0) && value <= 1.0;
            values[i] = static_cast<float>(value);
        }
        if (valid)
        {
            for (size_t i = 0; i < values.size(); ++i)
            {
                auto* param = parameters.getParameter(colourIds[i]);
                const auto normalised = param->convertTo0to1(values[i]);
                param->setValueNotifyingHost(normalised);
                defaultColour[i].store(param->convertFrom0to1(normalised));
            }
            hasDefaultColour.store(true);
            colourMatches.store(true);
            colourLocked.store(true);
        }
    }
    for (const auto* id : colourIds) parameters.addParameterListener(id, this);
}

void SimulantAudioProcessor::saveDefaultZoom() const
{
    getSettingsDirectory().getChildFile("ZoomDefault.txt").replaceWithText(juce::String(getInstanceZoom()));
}

bool SimulantAudioProcessor::matchesDefaultColour() const noexcept
{
    if (!hasDefaultColour.load()) return false;
    for (size_t i = 0; i < colourIds.size(); ++i)
        if (std::abs(colourValues[i]->load() - defaultColour[i].load()) > 0.00049f)
            return false;
    return true;
}

void SimulantAudioProcessor::parameterChanged(const juce::String& changedId, float newValue)
{
    if (restoringColour.load()) return;
    // APVTS does not guarantee a raw-value read for the changing parameter
    // inside its listener; use the callback value for that parameter.
    bool match = hasDefaultColour.load();
    for (size_t i = 0; i < colourIds.size() && match; ++i)
        match = std::abs((changedId == colourIds[i] ? newValue : colourValues[i]->load()) - defaultColour[i].load()) <= 0.00049f;
    const bool previous = colourMatches.exchange(match);
    colourLocked.store(dca::interfaceState::colourLockAfterChange(colourLocked.load(), previous, match));
}

void SimulantAudioProcessor::toggleSequencerColourLock()
{
    if (colourLocked.load()) { colourLocked.store(false); return; }
    juce::XmlElement xml("SequencerColour");
    std::array<float, 3> values {};
    for (size_t i = 0; i < colourIds.size(); ++i)
    {
        values[i] = colourValues[i]->load();
        xml.setAttribute(colourIds[i], static_cast<double>(values[i]));
    }
    const juce::TemporaryFile file(getSettingsDirectory().getChildFile("SequencerColour.xml"));
    if (!file.getFile().replaceWithText(xml.toString()) || !file.overwriteTargetFileWithTemporary()) return;
    for (size_t i = 0; i < values.size(); ++i) defaultColour[i].store(values[i]);
    hasDefaultColour.store(true);
    colourMatches.store(true);
    colourLocked.store(true);
}

void SimulantAudioProcessor::applyLockedColour(juce::ValueTree& state)
{
    // Presets never carry instance-only UI state, even if externally edited.
    state.removeProperty("instanceZoom", nullptr);
    state.removeProperty("sequencerColourLocked", nullptr);
    if (!colourLocked.load() || !hasDefaultColour.load()) return;
    for (int n = 0; n < state.getNumChildren(); ++n)
    {
        auto child = state.getChild(n);
        for (size_t i = 0; i < colourIds.size(); ++i)
            if (child.getProperty("id").toString() == colourIds[i])
                child.setProperty("value", defaultColour[i].load(), nullptr);
    }
}

namespace
{
bool isSequencerNudge(const juce::String& id)
{
    return id == "sequencerStepNudge" || id == "sequencerGateNudge";
}
}

bool SimulantAudioProcessor::isMidiLearnTarget(const juce::String& id) const
{
    for (const auto* colourId : colourIds)
        if (id == colourId) return false;
    return id == "sequencerWaveform" || id == "sequencerUserSequence"
        || isSequencerNudge(id) || parameters.getParameter(id) != nullptr;
}

// Called only on the message thread, by either the editor arrows or MIDI.
void SimulantAudioProcessor::nudgeSequencerPattern(bool gates, int displacement)
{
    constexpr int count = simulantfx::sequencer::stepCount;
    if (displacement % count == 0) return;
    std::array<juce::RangedAudioParameter*, count> cells {};
    std::array<float, count> values {};
    for (int i = 0; i < count; ++i)
    {
        const auto index = static_cast<std::size_t>(i);
        cells[index] = parameters.getParameter(gates
            ? simulantfx::sequencer::gateStepParameterId(i)
            : simulantfx::sequencer::stepParameterId(i));
        if (cells[index] == nullptr) return;
        values[index] = cells[index]->convertFrom0to1(cells[index]->getValue());
    }
    for (int i = 0; i < count; ++i)
    {
        auto* p = cells[static_cast<std::size_t>(i)];
        const auto source = static_cast<std::size_t>(
            dca::interfaceState::nudgeSourceIndex(i, displacement, count));
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(values[source]));
        p->endChangeGesture();
    }
}

juce::Array<juce::File> SimulantAudioProcessor::listUserSequences()
{
    juce::Array<juce::File> files;
    getSequencesDirectory().findChildFiles(files, juce::File::findFiles, false, "*.simulantseq");
    std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b)
    { return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension(), true) < 0; });
    return files;
}

void SimulantAudioProcessor::selectWaveform(int index, bool force)
{
    if (!juce::isPositiveAndBelow(index, 14) || (!force && selectedWaveform == index)) return;
    const bool bipolar = parameters.getRawParameterValue("sequencerBipolar")->load() >= 0.5f;
    const auto values = simulantfx::sequencer::makeWaveform(static_cast<simulantfx::sequencer::Waveform>(index), bipolar);
    for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
        if (auto* p = parameters.getParameter(simulantfx::sequencer::stepParameterId(step)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(values[static_cast<size_t>(step)]));
            p->endChangeGesture();
        }
    selectedWaveform = index;
}

bool SimulantAudioProcessor::selectUserSequence(const juce::File& file, bool force)
{
    if (!force && file == selectedUserSequence) return true;
    if (!file.existsAsFile() || file.getParentDirectory() != getSequencesDirectory()) return false;
    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || !xml->hasTagName("SimulantSequence")) return false;
    const auto set = [this](const juce::String& id, double value)
    {
        if (auto* p = parameters.getParameter(id); p != nullptr && std::isfinite(value))
        {
            const auto& range = p->getNormalisableRange();
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(range.start, range.end, static_cast<float>(value))));
            p->endChangeGesture();
        }
    };
    if (xml->hasAttribute("gateShort")) set("sequencerGateShortLength", xml->getDoubleAttribute("gateShort", 0.5));
    if (xml->hasAttribute("gateLong")) set("sequencerGateLongLength", xml->getDoubleAttribute("gateLong", 0.9));
    for (auto* stepElement : xml->getChildWithTagNameIterator("Step"))
    {
        const int step = stepElement->getIntAttribute("index", -1);
        if (!juce::isPositiveAndBelow(step, simulantfx::sequencer::stepCount)) continue;
        set(simulantfx::sequencer::stepParameterId(step), stepElement->getDoubleAttribute("value", 1.0));
        if (stepElement->hasAttribute("gate")) set(simulantfx::sequencer::gateStepParameterId(step), stepElement->getDoubleAttribute("gate", static_cast<int>(simulantfx::sequencer::GateStepMode::rest)));
    }
    selectedUserSequence = file;
    return true;
}

void SimulantAudioProcessor::dispatchMidiValue(const juce::String& id, int value)
{
    if (id == "sequencerWaveform") { selectWaveform(dca::interfaceState::ccIndex(value, 14)); return; }
    if (id == "sequencerUserSequence")
    {
        const auto files = listUserSequences();
        if (!files.isEmpty()) selectUserSequence(files[dca::interfaceState::ccIndex(value, files.size())]);
        else selectedUserSequence = juce::File();
        return;
    }
    if (auto* p = parameters.getParameter(id))
    {
        const auto snapped = p->convertTo0to1(p->convertFrom0to1(static_cast<float>(value) / 127.0f));
        if (p->getValue() != snapped) p->setValueNotifyingHost(snapped);
    }
}

void SimulantAudioProcessor::writeMidiMappingsToState(juce::ValueTree& state) const
{
    const juce::ScopedLock lock(midiStateLock);
    // Only the DAW state copy receives this child; it never enters APVTS.
    juce::ValueTree mappings { "MidiLearnMappings" };
    for (int cc = 0; cc < midiCCCount; ++cc)
    {
        const auto& id = midiMapping[static_cast<std::size_t>(cc)];
        if (id.isEmpty()) continue;
        juce::ValueTree entry { "Mapping" };
        entry.setProperty("cc", cc, nullptr);
        entry.setProperty("target", id, nullptr);
        mappings.appendChild(entry, nullptr);
    }
    state.appendChild(mappings, nullptr);
}

void SimulantAudioProcessor::restoreMidiMappingsFromState(juce::ValueTree& state)
{
    const juce::ScopedLock lock(midiStateLock);
    const auto mappings = state.getChildWithName("MidiLearnMappings");
    // Replace, never merge. A project saved before this feature has no map.
    midiMapping.fill(juce::String());
    if (mappings.isValid())
    {
        for (int i = 0; i < mappings.getNumChildren(); ++i)
        {
            const auto entry = mappings.getChild(i);
            if (!entry.hasType("Mapping")) continue;
            const auto id = entry.getProperty("target").toString();
            const auto ccText = entry.getProperty("cc").toString();
            if (id.isEmpty() || !isMidiLearnTarget(id) || ccText.isEmpty()
                || ccText.length() > 3 || !ccText.containsOnly("0123456789")) continue;
            const int cc = ccText.getIntValue();
            if (cc < 0 || cc >= midiCCCount) continue;
            for (auto& mapped : midiMapping) if (mapped == id) mapped.clear();
            midiMapping[static_cast<std::size_t>(cc)] = id;
        }
    }
    // Strip all instance-only children before replacing the parameter tree.
    for (int i = state.getNumChildren(); --i >= 0;)
        if (state.getChild(i).hasType("MidiLearnMappings"))
            state.removeChild(i, nullptr);
    midiArmedId.clear();
    midiArmAfter = 0;
    midiLastDrained = 0;
    midiConsumed.fill(0);
    midiCaptureGeneration.fetch_add(1, std::memory_order_release);
    updateMidiCapture();
}

void SimulantAudioProcessor::notifyMidiMappingChanged()
{
    // Mapping edits are non-parameter project changes, even when the learned
    // control value itself does not change. Let the host mark its state dirty.
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

int SimulantAudioProcessor::getMidiLearnCC(const juce::String& id) const
{
    const juce::ScopedLock lock(midiStateLock);
    if (id.isEmpty()) return -1;
    for (int cc = 0; cc < midiCCCount; ++cc)
        if (midiMapping[static_cast<std::size_t>(cc)] == id) return cc;
    return -1;
}

void SimulantAudioProcessor::updateMidiCapture()
{
    const bool needed = midiArmedId.isNotEmpty() || std::any_of(midiMapping.begin(), midiMapping.end(),
        [](const juce::String& id) { return id.isNotEmpty(); });
    midiCaptureEnabled.store(needed, std::memory_order_release);
    if (needed) { if (!isTimerRunning()) startTimerHz(60); }
    else stopTimer();
}

void SimulantAudioProcessor::armMidiLearn(const juce::String& id)
{
    const juce::ScopedLock lock(midiStateLock);
    if (!isMidiLearnTarget(id)) return;
    midiArmAfter = midiLatest.load(std::memory_order_acquire) >> 14;
    midiArmedId = id;
    updateMidiCapture();
}

void SimulantAudioProcessor::cancelMidiLearn()
{
    const juce::ScopedLock lock(midiStateLock);
    midiArmedId.clear();
    updateMidiCapture();
}

void SimulantAudioProcessor::clearMidiLearn(const juce::String& id)
{
    bool changed = false;
    {
        const juce::ScopedLock lock(midiStateLock);
        if (midiArmedId == id) midiArmedId.clear();
        const int cc = getMidiLearnCC(id);
        if (cc >= 0)
        {
            midiMapping[static_cast<std::size_t>(cc)].clear();
            changed = true;
        }
        updateMidiCapture();
    }
    if (changed) notifyMidiMappingChanged();
}

void SimulantAudioProcessor::captureMidiCC(const juce::MidiBuffer& midi) noexcept
{
    if (!midiCaptureEnabled.load(std::memory_order_acquire)) return;
    const auto generation = midiCaptureGeneration.load(std::memory_order_acquire);
    if (midiCaptureAcknowledged.load(std::memory_order_relaxed) != generation)
    {
        // Only the producer resets its own mailboxes. Preserve the monotonic
        // serial so arming during a state restore also remains well defined.
        for (auto& event : midiIncoming) event.store(0, std::memory_order_relaxed);
        for (auto& first : midiFirstValue) first.store(0, std::memory_order_relaxed);
        midiLatest.store(0, std::memory_order_relaxed);
        midiCaptureAcknowledged.store(generation, std::memory_order_release);
    }
    for (const auto event : midi)
    {
        if (event.numBytes != 3 || (event.data[0] & 0xf0) != 0xb0) continue;
        const int cc = event.data[1] & 0x7f;
        if (cc >= midiCCCount) continue;
        const int value = event.data[2] & 0x7f;
        const auto index = static_cast<std::size_t>(cc);
        if (midiIncoming[index].load(std::memory_order_relaxed) == 0)
            midiFirstValue[index].store(value, std::memory_order_relaxed);
        const auto packed = (++midiSerial << 14) | (static_cast<std::uint64_t>(cc) << 7)
            | static_cast<std::uint64_t>(value);
        midiIncoming[static_cast<std::size_t>(cc)].store(packed, std::memory_order_release);
        midiLatest.store(packed, std::memory_order_release);
    }
}

void SimulantAudioProcessor::timerCallback()
{
    bool mappingChanged = false;
    {
        const juce::ScopedLock lock(midiStateLock);
        if (midiCaptureAcknowledged.load(std::memory_order_acquire)
            != midiCaptureGeneration.load(std::memory_order_acquire)) return;
        const auto latest = midiLatest.load(std::memory_order_acquire);
        if (latest == midiLastDrained) return;
        midiLastDrained = latest;
        if (midiArmedId.isNotEmpty() && (latest >> 14) > midiArmAfter)
        {
            const auto cc = static_cast<std::size_t>((latest >> 7) & 0x7f);
            if (cc < midiMapping.size())
            {
                for (std::size_t i = 0; i < midiMapping.size(); ++i)
                {
                    if (midiMapping[i] != midiArmedId) continue;
                    midiMapping[i].clear();
                }
                mappingChanged = true;
                midiMapping[cc] = midiArmedId;
                midiArmedId.clear();
                // The learning gesture sets the starting position without moving
                // the pattern. Subsequent messages use their exact signed change.
                if (isSequencerNudge(midiMapping[cc]))
                    midiConsumed[cc] = latest;
                else
                    // Preserve the existing behaviour for absolute controls.
                    dispatchMidiValue(midiMapping[cc], static_cast<int>(latest & 0x7f));
            }
        }
        for (std::size_t cc = 0; cc < midiIncoming.size(); ++cc)
        {
            const auto event = midiIncoming[cc].load(std::memory_order_acquire);
            const auto previous = midiConsumed[cc];
            if (event == previous) continue;
            midiConsumed[cc] = event;
            if (isSequencerNudge(midiMapping[cc]))
            {
                // Absolute differences telescope: intermediate positions can be
                // coalesced without losing any net circular displacement.
                const int before = previous == 0
                    ? midiFirstValue[cc].load(std::memory_order_relaxed)
                    : static_cast<int>(previous & 0x7f);
                const int shift = dca::interfaceState::absoluteNudgeDelta(
                    before, static_cast<int>(event & 0x7f));
                if (shift != 0)
                    nudgeSequencerPattern(midiMapping[cc] == "sequencerGateNudge", shift);
                continue;
            }
            if (midiMapping[cc].isEmpty()) continue;
            dispatchMidiValue(midiMapping[cc], static_cast<int>(event & 0x7f));
        }
    }
    if (mappingChanged) notifyMidiMappingChanged();
}
juce::File SimulantAudioProcessor::getDataDirectory()
{
#if JUCE_WINDOWS
    std::array<wchar_t, 32768> modulePath {};
    const auto moduleHandle = static_cast<HMODULE>(
        juce::Process::getCurrentModuleInstanceHandle());
    if (moduleHandle != nullptr)
    {
        const auto pathLength = ::GetModuleFileNameW(
            moduleHandle, modulePath.data(),
            static_cast<DWORD>(modulePath.size()));
        if (pathLength > 0 && pathLength < modulePath.size() - 1)
        {
            const juce::File moduleFile(juce::String(modulePath.data()));
            auto folder = moduleFile.getParentDirectory();
            for (int depth = 0; depth < 6; ++depth)
            {
                if (folder.hasFileExtension(".vst3"))
                    return folder.getParentDirectory().getChildFile(juce::String(JucePlugin_Name) + "_Data");
                const auto parent = folder.getParentDirectory();
                if (parent == folder)
                    break;
                folder = parent;
            }
            return moduleFile.getParentDirectory().getChildFile(juce::String(JucePlugin_Name) + "_Data");
        }
    }
#endif
    return juce::File::getSpecialLocation(juce::File::currentApplicationFile)
        .getParentDirectory().getChildFile(juce::String(JucePlugin_Name) + "_Data");
}

juce::File SimulantAudioProcessor::getSettingsDirectory()
{
    return getDataDirectory().getChildFile("Settings");
}

juce::File SimulantAudioProcessor::getPresetsDirectory()
{
    return getDataDirectory().getChildFile("Presets");
}

juce::File SimulantAudioProcessor::getSequencesDirectory()
{
    return getDataDirectory().getChildFile("Sequences");
}

juce::Result SimulantAudioProcessor::savePresetToFile(
    const juce::File& presetFile)
{
    if (presetFile == juce::File())
        return juce::Result::fail("No preset file was selected.");

    const auto parent = presetFile.getParentDirectory();
    const auto root = getPresetsDirectory();
    if (parent != root && ! parent.isAChildOf(root))
        return juce::Result::fail(
            "Presets must be saved inside the Simulant Presets folder.");
    if (! parent.isDirectory() && parent.createDirectory().failed())
        return juce::Result::fail("The preset folder could not be created.");

    auto state = parameters.copyState();
    writeRoutingState(state);
    transport.normaliseManualGateForSave(state);
    state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    state.removeProperty("currentPresetPath", nullptr);
    const auto xml = state.createXml();
    if (xml == nullptr)
        return juce::Result::fail("The plugin state could not be encoded.");

    const juce::TemporaryFile temporaryFile(presetFile);
    if (! temporaryFile.getFile().replaceWithText(xml->toString())
        || ! temporaryFile.overwriteTargetFileWithTemporary())
        return juce::Result::fail("The preset could not be written safely.");

    parameters.state.setProperty(
        "currentPresetPath", presetFile.getFullPathName(), nullptr);
    setSavedParameterState(state);
    return juce::Result::ok();
}

juce::Result SimulantAudioProcessor::loadPresetFromFile(
    const juce::File& presetFile)
{
    if (! presetFile.existsAsFile())
        return juce::Result::fail("The preset file no longer exists.");
    const auto parent = presetFile.getParentDirectory();
    const auto root = getPresetsDirectory();
    if (parent != root && ! parent.isAChildOf(root))
        return juce::Result::fail(
            "Presets must be loaded from the Simulant Presets folder.");

    const auto xml = juce::XmlDocument::parse(presetFile);
    if (xml == nullptr || ! xml->hasTagName("SimulantParameters"))
        return juce::Result::fail("This is not a Simulant preset.");
    auto restored = juce::ValueTree::fromXml(*xml);
    if (static_cast<int>(restored.getProperty("schemaVersion", 0))
        != stateSchemaVersion)
        return juce::Result::fail(
            "This preset does not use the current Simulant schema.");

    restored.removeProperty("currentPresetPath", nullptr);
    for (int i = restored.getNumChildren(); --i >= 0;)
        if (restored.getChild(i).hasType("MidiLearnMappings"))
            restored.removeChild(i, nullptr);
    applyLockedColour(restored);
    const bool wasLocked = colourLocked.load();
    const bool previouslyMatched = colourMatches.load();
    restoringColour.store(true);
    setSavedParameterState(restored);
    parameters.replaceState(restored);
    const bool nowMatches = matchesDefaultColour();
    colourMatches.store(nowMatches);
    colourLocked.store(wasLocked || (nowMatches && !previouslyMatched));
    restoringColour.store(false);
    restoreRoutingState(restored);
    transport.refreshManualGateAfterStateLoad();
    parameters.state.setProperty(
        "currentPresetPath", presetFile.getFullPathName(), nullptr);
    return juce::Result::ok();
}

juce::File SimulantAudioProcessor::getCurrentPresetFile() const
{
    const auto path = parameters.state.getProperty(
        "currentPresetPath", juce::String()).toString();
    return path.isEmpty() ? juce::File() : juce::File(path);
}

void SimulantAudioProcessor::setSavedParameterState(const juce::ValueTree& state)
{
    const juce::ScopedLock lock(savedParameterStateLock);
    savedParameterState = state.createCopy();
    savedParameterState.removeProperty("currentPresetPath", nullptr);
}

std::optional<float> SimulantAudioProcessor::getSavedParameterValue(
    const juce::String& parameterId) const
{
    const juce::ScopedLock lock(savedParameterStateLock);
    for (int index = 0; index < savedParameterState.getNumChildren(); ++index)
    {
        const auto child = savedParameterState.getChild(index);
        if (child.getProperty("id").toString() != parameterId)
            continue;
        const float value = child.getProperty("value").toString()
            .getFloatValue();
        return std::isfinite(value) ? std::optional<float>(value)
                                    : std::nullopt;
    }
    return std::nullopt;
}

juce::AudioProcessorValueTreeState::ParameterLayout
SimulantAudioProcessor::createParameterLayout()
{
    using APF = juce::AudioParameterFloat;
    using APB = juce::AudioParameterBool;
    using APC = juce::AudioParameterChoice;
    using API = juce::AudioParameterInt;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;

    const auto percentageAttributes = juce::AudioParameterFloatAttributes()
        .withLabel("%");
    const auto targetDepthAttributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            return juce::String(juce::roundToInt(value * 100.0f)) + "%";
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue() * 0.01f;
        });
    const auto sequencerDepthOffsetAttributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            const auto percent = value * 100.0f;
            return std::abs(percent) < 0.05f
                ? juce::String("0%")
                : juce::String(percent, 1) + "%";
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue() * 0.01f;
        });
    auto outputRange = juce::NormalisableRange<float>(-24.0f, 12.0f, 0.1f);
    outputRange.setSkewForCentre(0.0f);

    for (const auto& module : simulantfx::modules::info)
        if (module.powerParameter != nullptr)
            layout.push_back(std::make_unique<APB>(
            juce::ParameterID(module.powerParameter, 1),
            juce::String(module.name) + " Enabled", false));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::mix, 1), "Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 35.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float value, int)
            { return juce::String(2.0f * value - 100.0f, 1); })
            .withValueFromStringFunction([](const juce::String& text)
            { return juce::jlimit(0.0f, 100.0f, 50.0f + 0.5f * text.getFloatValue()); })));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::output, 1), "Output", outputRange,
        0.0f, juce::AudioParameterFloatAttributes().withLabel("dB")));
    layout.push_back(std::make_unique<APB>(
        juce::ParameterID(ParameterIds::bypass, 1), "Internal Bypass", false));

    layout.push_back(std::make_unique<APB>(
        juce::ParameterID("sequencerEnabled", 1), "Sequencer Enabled", true));
    layout.push_back(std::make_unique<APB>(
        juce::ParameterID("sequencerHostSync", 1), "Sequencer Host Sync", true));
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID("sequencerRate", 1), "Sequencer Rate",
        juce::StringArray { "1/128", "1/64T", "1/64", "1/32T", "1/32",
            "1/16T", "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2T",
            "1/2", "1/1" }, 6));
    layout.push_back(std::make_unique<API>(
        juce::ParameterID("sequencerStart", 1), "Sequencer Start", 1,
        simulantfx::sequencer::stepCount - 1, 1));
    layout.push_back(std::make_unique<API>(
        juce::ParameterID("sequencerEnd", 1), "Sequencer End", 2,
        simulantfx::sequencer::stepCount, simulantfx::sequencer::stepCount));
    layout.push_back(std::make_unique<APB>(
        juce::ParameterID("sequencerRangeLink", 1),
        "Sequencer Range Link", false));
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID("sequencerDirection", 1), "Sequencer Direction",
        juce::StringArray { "Loop", "Bounce", "Reverse", "Played", "Random", "Once" },
        0));
    layout.push_back(std::make_unique<APB>(
        juce::ParameterID("sequencerBipolar", 1), "Sequencer Bipolar", false));
    layout.push_back(std::make_unique<APB>(
        juce::ParameterID("sequencerUnipolarNegative", 1),
        "Sequencer Unipolar Negative", false));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerAttack", 1), "Sequencer Attack",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
        targetDepthAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerRelease", 1), "Sequencer Release",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
        targetDepthAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerPeak", 1), "Sequencer Depth",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
        sequencerDepthOffsetAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerMove", 1), "Sequencer Offset",
        juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
        sequencerDepthOffsetAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerHue", 1), "Sequencer Hue",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.5f));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerSaturation", 1), "Sequencer Saturation",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.5f));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerLuminance", 1), "Sequencer Luminance",
        juce::NormalisableRange<float>(0.2f, 1.0f, 0.001f), 0.5f));

    for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(simulantfx::sequencer::stepParameterId(step), 1),
            "Sequencer Step " + juce::String(step + 1),
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.0001f), 1.0f));

    juce::StringArray targetNames { "None" };
    for (const auto& target : simulantfx::sequencer::targets)
        targetNames.add(target.displayName);
    for (int slot = 0; slot < simulantfx::sequencer::targetSlotCount; ++slot)
    {
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(simulantfx::sequencer::targetParameterId(slot), 1),
            "Sequencer Target " + juce::String(slot + 1), targetNames, 0));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(
                simulantfx::sequencer::targetEnabledParameterId(slot), 1),
            "Sequencer Target " + juce::String(slot + 1) + " Enabled", true));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(
                simulantfx::sequencer::targetDepthParameterId(slot), 1),
            "Sequencer Target " + juce::String(slot + 1) + " Depth",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f,
            targetDepthAttributes));
    }

    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerGateShortLength", 1),
        "Sequencer Gate Short Length",
        juce::NormalisableRange<float>(0.10f, 0.60f, 0.01f), 0.50f,
        targetDepthAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerGateLongLength", 1),
        "Sequencer Gate Long Length",
        juce::NormalisableRange<float>(0.65f, 0.95f, 0.01f), 0.90f,
        targetDepthAttributes));
    for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(simulantfx::sequencer::gateStepParameterId(step), 1),
            "Sequencer Gate Step " + juce::String(step + 1),
            juce::StringArray { "Off", "Short", "Long", "Rest" },
            static_cast<int>(simulantfx::sequencer::GateStepMode::rest)));
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID("sequencerGateMode", 1), "Sequencer Gate Mode",
        juce::StringArray { "Input", "Effect", "Output", "Off" }, 0));

    juce::AudioProcessorValueTreeState::ParameterLayout combined(layout.begin(), layout.end());
    SimulantTransport::addParameters(combined);
    namespace tapeModel = simulantfx::tape;
    for (std::size_t i = 0; i < tapeModel::count; ++i)
    {
        const auto& control = tapeModel::parameters[i];
        auto attributes = juce::AudioParameterFloatAttributes()
            .withLabel(control.unit)
            .withStringFromValueFunction([i](float value, int)
            {
                if (i == tapeModel::formula)
                    return juce::String(tapeModel::formulaNames[static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(tapeModel::formulaNames.size()) - 1, juce::roundToInt(value)))]);
                if (i == tapeModel::speed)
                    return juce::String(tapeModel::speedNames[static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(tapeModel::speedNames.size()) - 1, juce::roundToInt(value)))]);
                if (i == tapeModel::machine)
                    return juce::String(tapeModel::machineNames[static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(tapeModel::machineNames.size()) - 1, juce::roundToInt(value)))]);
                const auto& info = tapeModel::parameters[i];
                const auto unit = juce::String(info.unit);
                return juce::String(value, info.interval < 1.0f ? 1 : 0)
                     + (unit == "%" ? juce::String("%") : juce::String(" ") + unit);
            })
            .withValueFromStringFunction([i](const juce::String& text)
            {
                if (i == tapeModel::formula)
                    for (std::size_t choice = 0; choice < tapeModel::formulaNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(tapeModel::formulaNames[choice]))
                            return static_cast<float>(choice);
                if (i == tapeModel::machine)
                    for (std::size_t choice = 0; choice < tapeModel::machineNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(tapeModel::machineNames[choice]))
                            return static_cast<float>(choice);
                if (i == tapeModel::speed)
                {
                    if (text.trim().equalsIgnoreCase("Auto")) return 0.0f;
                    const float ips = text.getFloatValue();
                    std::size_t nearest = 0;
                    for (std::size_t choice = 1; choice < tapeModel::speeds.size(); ++choice)
                        if (std::abs(ips - tapeModel::speeds[choice]) < std::abs(ips - tapeModel::speeds[nearest]))
                            nearest = choice;
                    return static_cast<float>(nearest);
                }
                return text.getFloatValue();
            });
        combined.add(std::make_unique<APF>(juce::ParameterID(control.id, 1),
            control.name, juce::NormalisableRange<float>(control.minimum, control.maximum, control.interval),
            control.initial, attributes));
    }
    namespace vinylModel = simulantfx::vinyl;
    for (std::size_t i = 0; i < vinylModel::count; ++i)
    {
        const auto& control = vinylModel::parameters[i];
        auto attributes = juce::AudioParameterFloatAttributes()
            .withLabel(control.unit)
            .withStringFromValueFunction([i](float value, int)
            {
                if (i == vinylModel::skip && value >= 100.0f)
                    return juce::String("Lock");
                if (i == vinylModel::rpm)
                    return juce::String(vinylModel::rpmNames[static_cast<std::size_t>(juce::jlimit(0, 2, juce::roundToInt(value)))]) + " rpm";
                if (i == vinylModel::pressing)
                    return juce::String(vinylModel::pressingNames[static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(vinylModel::pressingNames.size()) - 1, juce::roundToInt(value)))]);
                if (i == vinylModel::cartridge)
                    return juce::String(vinylModel::cartridgeNames[static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(vinylModel::cartridgeNames.size()) - 1, juce::roundToInt(value)))]);
                const auto& info = vinylModel::parameters[i];
                const auto unit = juce::String(info.unit);
                return juce::String(value, info.interval < 1.0f ? 1 : 0)
                    + (unit == "%" ? juce::String("%") : juce::String(" ") + unit);
            })
            .withValueFromStringFunction([i](const juce::String& text)
            {
                if (i == vinylModel::skip && text.trim().equalsIgnoreCase("Lock"))
                    return 100.0f;
                if (i == vinylModel::pressing)
                    for (std::size_t choice = 0; choice < vinylModel::pressingNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(vinylModel::pressingNames[choice]))
                            return static_cast<float>(choice);
                if (i == vinylModel::cartridge)
                    for (std::size_t choice = 0; choice < vinylModel::cartridgeNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(vinylModel::cartridgeNames[choice]))
                            return static_cast<float>(choice);
                if (i == vinylModel::rpm)
                {
                    const float speed = text.getFloatValue();
                    std::size_t nearest = 0;
                    for (std::size_t choice = 1; choice < vinylModel::rpmValues.size(); ++choice)
                        if (std::abs(speed - vinylModel::rpmValues[choice]) < std::abs(speed - vinylModel::rpmValues[nearest]))
                            nearest = choice;
                    return static_cast<float>(nearest);
                }
                return text.getFloatValue();
            });
        combined.add(std::make_unique<APF>(juce::ParameterID(control.id, 1),
            control.name, juce::NormalisableRange<float>(control.minimum, control.maximum, control.interval),
            control.initial, attributes));
    }
    namespace vhsModel = simulantfx::vhs;
    for (std::size_t i = 0; i < vhsModel::count; ++i)
    {
        const auto& control = vhsModel::parameters[i];
        auto attributes = juce::AudioParameterFloatAttributes()
            .withLabel(control.unit)
            .withStringFromValueFunction([i](float value, int)
            {
                if (i == vhsModel::format)
                    return juce::String(vhsModel::formatNames[static_cast<std::size_t>(juce::jlimit(0, 4, juce::roundToInt(value)))]);
                if (i == vhsModel::deck)
                    return juce::String(vhsModel::deckNames[static_cast<std::size_t>(juce::jlimit(0, 3, juce::roundToInt(value)))]);
                if (i == vhsModel::mode)
                    return juce::String(vhsModel::modeNames[static_cast<std::size_t>(juce::jlimit(0, 1, juce::roundToInt(value)))]);
                if (i == vhsModel::speed)
                    return juce::String(vhsModel::speedNames[static_cast<std::size_t>(juce::jlimit(0, 2, juce::roundToInt(value)))]);
                if (i == vhsModel::field)
                    return juce::String(vhsModel::fieldNames[static_cast<std::size_t>(juce::jlimit(0, 1, juce::roundToInt(value)))]);
                const auto& info = vhsModel::parameters[i];
                const auto unit = juce::String(info.unit);
                return juce::String(value, info.interval < 1.0f ? 1 : 0)
                    + (unit == "%" ? juce::String("%") : juce::String(" ") + unit);
            })
            .withValueFromStringFunction([i](const juce::String& text)
            {
                if (i == vhsModel::format)
                    for (std::size_t choice = 0; choice < vhsModel::formatNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(vhsModel::formatNames[choice]))
                            return static_cast<float>(choice);
                if (i == vhsModel::deck)
                    for (std::size_t choice = 0; choice < vhsModel::deckNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(vhsModel::deckNames[choice]))
                            return static_cast<float>(choice);
                if (i == vhsModel::mode)
                    for (std::size_t choice = 0; choice < vhsModel::modeNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(vhsModel::modeNames[choice]))
                            return static_cast<float>(choice);
                if (i == vhsModel::speed)
                    for (std::size_t choice = 0; choice < vhsModel::speedNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(vhsModel::speedNames[choice]))
                            return static_cast<float>(choice);
                if (i == vhsModel::field)
                {
                    const float hz = text.getFloatValue();
                    if (hz > 2.0f) return hz < 54.97f ? 0.0f : 1.0f;
                }
                return text.getFloatValue();
            });
        combined.add(std::make_unique<APF>(juce::ParameterID(control.id, 1),
            control.name, juce::NormalisableRange<float>(control.minimum, control.maximum, control.interval),
            control.initial, attributes));
    }
    namespace motionModel = simulantfx::motion;
    for (std::size_t i = 0; i < motionModel::count; ++i)
    {
        const auto& control = motionModel::parameters[i];
        const auto unit = juce::String(control.unit);
        const int decimals = control.interval < 1.0f ? 1 : 0;
        auto attributes = juce::AudioParameterFloatAttributes()
            .withLabel(control.unit)
            .withStringFromValueFunction([unit, decimals, i](float value, int)
            {
                if (i == motionModel::profile)
                    return juce::String(motionModel::profileNames[static_cast<std::size_t>(juce::jlimit(0, 5, juce::roundToInt(value)))]);
                return juce::String(value, decimals)
                    + (unit == "%" ? juce::String("%") : juce::String(" ") + unit);
            })
            .withValueFromStringFunction([i](const juce::String& text)
            {
                if (i == motionModel::profile)
                    for (std::size_t choice = 0; choice < motionModel::profileNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(motionModel::profileNames[choice]))
                            return static_cast<float>(choice);
                return text.getFloatValue();
            });
        combined.add(std::make_unique<APF>(juce::ParameterID(control.id, 1),
            control.name, juce::NormalisableRange<float>(control.minimum, control.maximum, control.interval),
            control.initial, attributes));
    }
    for (std::size_t i = 0; i < simulantfx::wear::count; ++i)
    {
        const auto& control = simulantfx::wear::parameters[i];
        const auto unit = juce::String(control.unit);
        const int decimals = control.interval < 1.0f ? 1 : 0;
        auto attributes = juce::AudioParameterFloatAttributes()
            .withLabel(control.unit)
            .withStringFromValueFunction([unit, decimals, i](float value, int)
            {
                if (i == simulantfx::wear::profile)
                    return juce::String(simulantfx::wear::profileNames[static_cast<std::size_t>(juce::jlimit(0, 5, juce::roundToInt(value)))]);
                return juce::String(value, decimals)
                    + (unit == "%" ? juce::String("%") : juce::String(" ") + unit);
            })
            .withValueFromStringFunction([i](const juce::String& text)
            {
                if (i == simulantfx::wear::profile)
                    for (std::size_t choice = 0; choice < simulantfx::wear::profileNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(simulantfx::wear::profileNames[choice]))
                            return static_cast<float>(choice);
                return text.getFloatValue();
            });
        combined.add(std::make_unique<APF>(juce::ParameterID(control.id, 1),
            control.name, juce::NormalisableRange<float>(control.minimum, control.maximum, control.interval),
            control.initial, attributes));
    }
    for (std::size_t i = 0; i < simulantfx::noise::count; ++i)
    {
        const auto& control = simulantfx::noise::parameters[i];
        const auto unit = juce::String(control.unit);
        const int decimals = control.interval < 1.0f ? 1 : 0;
        auto attributes = juce::AudioParameterFloatAttributes()
            .withLabel(control.unit)
            .withStringFromValueFunction([unit, decimals, i](float value, int)
            {
                if (i == simulantfx::noise::profile)
                    return juce::String(simulantfx::noise::profileNames[static_cast<std::size_t>(juce::jlimit(0, 5, juce::roundToInt(value)))]);
                return juce::String(value, decimals)
                    + (unit == "%" ? juce::String("%") : juce::String(" ") + unit);
            })
            .withValueFromStringFunction([i](const juce::String& text)
            {
                if (i == simulantfx::noise::profile)
                    for (std::size_t choice = 0; choice < simulantfx::noise::profileNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(simulantfx::noise::profileNames[choice]))
                            return static_cast<float>(choice);
                return text.getFloatValue();
            });
        combined.add(std::make_unique<APF>(juce::ParameterID(control.id, 1),
            control.name, juce::NormalisableRange<float>(control.minimum, control.maximum, control.interval),
            control.initial, attributes));
    }
    for (std::size_t i = 0; i < simulantfx::digital::count; ++i)
    {
        const auto& control = simulantfx::digital::parameters[i];
        const auto unit = juce::String(control.unit);
        const int decimals = control.interval < 1.0f ? 1 : 0;
        auto attributes = juce::AudioParameterFloatAttributes()
            .withLabel(control.unit)
            .withStringFromValueFunction([unit, decimals, i](float value, int)
            {
                if (i == simulantfx::digital::profile)
                    return juce::String(simulantfx::digital::profileNames[static_cast<std::size_t>(juce::jlimit(0, 5, juce::roundToInt(value)))]);
                return juce::String(value, decimals)
                    + (unit == "%" ? juce::String("%") : juce::String(" ") + unit);
            })
            .withValueFromStringFunction([i](const juce::String& text)
            {
                if (i == simulantfx::digital::profile)
                    for (std::size_t choice = 0; choice < simulantfx::digital::profileNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(simulantfx::digital::profileNames[choice]))
                            return static_cast<float>(choice);
                return text.getFloatValue();
            });
        combined.add(std::make_unique<APF>(juce::ParameterID(control.id, 1),
            control.name, juce::NormalisableRange<float>(control.minimum, control.maximum, control.interval),
            control.initial, attributes));
    }
    for (std::size_t i = 0; i < simulantfx::tone::count; ++i)
    {
        const auto& control = simulantfx::tone::parameters[i];
        const auto unit = juce::String(control.unit);
        const int decimals = control.interval < 1.0f ? 1 : 0;
        auto attributes = juce::AudioParameterFloatAttributes()
            .withLabel(control.unit)
            .withStringFromValueFunction([unit, decimals, i](float value, int)
            {
                if (i == simulantfx::tone::profile)
                    return juce::String(simulantfx::tone::profileNames[static_cast<std::size_t>(juce::jlimit(0, 5, juce::roundToInt(value)))]);
                return juce::String(value, decimals)
                    + (unit == "%" ? juce::String("%") : juce::String(" ") + unit);
            })
            .withValueFromStringFunction([i](const juce::String& text)
            {
                if (i == simulantfx::tone::profile)
                    for (std::size_t choice = 0; choice < simulantfx::tone::profileNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(simulantfx::tone::profileNames[choice]))
                            return static_cast<float>(choice);
                return text.getFloatValue();
            });
        combined.add(std::make_unique<APF>(juce::ParameterID(control.id, 1),
            control.name, juce::NormalisableRange<float>(control.minimum, control.maximum, control.interval),
            control.initial, attributes));
    }
    for (std::size_t i = 0; i < simulantfx::dynamics::count; ++i)
    {
        const auto& control = simulantfx::dynamics::parameters[i];
        const auto unit = juce::String(control.unit);
        const int decimals = control.interval < 1.0f ? 1 : 0;
        auto attributes = juce::AudioParameterFloatAttributes()
            .withLabel(control.unit)
            .withStringFromValueFunction([unit, decimals, i](float value, int)
            {
                if (i == simulantfx::dynamics::profile)
                    return juce::String(simulantfx::dynamics::profileNames[static_cast<std::size_t>(juce::jlimit(0, 5, juce::roundToInt(value)))]);
                return juce::String(value, decimals)
                    + ((unit == "%" || unit == ":1") ? unit : juce::String(" ") + unit);
            })
            .withValueFromStringFunction([i](const juce::String& text)
            {
                if (i == simulantfx::dynamics::profile)
                    for (std::size_t choice = 0; choice < simulantfx::dynamics::profileNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(simulantfx::dynamics::profileNames[choice]))
                            return static_cast<float>(choice);
                return text.getFloatValue();
            });
        combined.add(std::make_unique<APF>(juce::ParameterID(control.id, 1),
            control.name, juce::NormalisableRange<float>(control.minimum, control.maximum, control.interval),
            control.initial, attributes));
    }
    for (std::size_t i = 0; i < simulantfx::creative::count; ++i)
    {
        const auto& control = simulantfx::creative::parameters[i];
        auto attributes = juce::AudioParameterFloatAttributes()
            .withLabel(control.unit)
            .withStringFromValueFunction([i](float value, int)
            {
                if (i == simulantfx::creative::mode)
                    return juce::String(simulantfx::creative::modeNames[static_cast<std::size_t>(juce::jlimit(0, 8, juce::roundToInt(value)))]);
                if (i == simulantfx::creative::quantise)
                    return juce::String(simulantfx::creative::quantiseNames[static_cast<std::size_t>(juce::jlimit(0,5,juce::roundToInt(value)))]);
                if (i == simulantfx::creative::direction)
                    return juce::String(simulantfx::creative::directionNames[static_cast<std::size_t>(juce::jlimit(0,2,juce::roundToInt(value)))]);
                if (i == simulantfx::creative::timing) return juce::String(value >= .5f ? "Sync" : "Free");
                if (i == simulantfx::creative::division)
                    return juce::String(simulantfx::creative::divisionNames[static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(simulantfx::creative::divisionNames.size()) - 1, juce::roundToInt(value)))]);
                const auto& spec = simulantfx::creative::parameters[i];
                const juce::String unit(spec.unit);
                return juce::String(value, spec.interval < 1.0f ? 1 : 0)
                    + (unit == "%" ? unit : juce::String(" ") + unit);
            })
            .withValueFromStringFunction([i](const juce::String& text)
            {
                if (i == simulantfx::creative::mode)
                    for (std::size_t m = 0; m < simulantfx::creative::modeNames.size(); ++m)
                        if (text.trim().equalsIgnoreCase(simulantfx::creative::modeNames[m])) return static_cast<float>(m);
                if (i == simulantfx::creative::quantise)
                    for (std::size_t m=0;m<simulantfx::creative::quantiseNames.size();++m)
                        if (text.trim().equalsIgnoreCase(simulantfx::creative::quantiseNames[m])) return static_cast<float>(m);
                if (i == simulantfx::creative::direction)
                    for (std::size_t m=0;m<simulantfx::creative::directionNames.size();++m)
                        if (text.trim().equalsIgnoreCase(simulantfx::creative::directionNames[m])) return static_cast<float>(m);
                if (i == simulantfx::creative::timing)
                {
                    if (text.trim().equalsIgnoreCase("Sync")) return 1.0f;
                    if (text.trim().equalsIgnoreCase("Free")) return 0.0f;
                }
                if (i == simulantfx::creative::division)
                    for (std::size_t m = 0; m < simulantfx::creative::divisionNames.size(); ++m)
                        if (text.trim().equalsIgnoreCase(simulantfx::creative::divisionNames[m])) return static_cast<float>(m);
                return text.getFloatValue();
            });
        combined.add(std::make_unique<APF>(juce::ParameterID(control.id, 1), control.name,
            juce::NormalisableRange<float>(control.minimum, control.maximum, control.interval), control.initial, attributes));
    }
    for (std::size_t i = 0; i < simulantfx::space::count; ++i)
    {
        const auto& control = simulantfx::space::parameters[i];
        const auto unit = juce::String(control.unit);
        const int decimals = control.interval < 1.0f ? 1 : 0;
        auto attributes = juce::AudioParameterFloatAttributes()
            .withLabel(control.unit)
            .withStringFromValueFunction([unit, decimals, i](float value, int)
            {
                if (i == simulantfx::space::profile)
                    return juce::String(simulantfx::space::profileNames[static_cast<std::size_t>(juce::jlimit(0, 5, juce::roundToInt(value)))]);
                return juce::String(value, decimals)
                    + ((unit.isEmpty() || unit == "%" || unit == ":1") ? unit : juce::String(" ") + unit);
            })
            .withValueFromStringFunction([i](const juce::String& text)
            {
                if (i == simulantfx::space::profile)
                    for (std::size_t choice = 0; choice < simulantfx::space::profileNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(simulantfx::space::profileNames[choice]))
                            return static_cast<float>(choice);
                return text.getFloatValue();
            });
        combined.add(std::make_unique<APF>(juce::ParameterID(control.id, 1),
            control.name, juce::NormalisableRange<float>(control.minimum, control.maximum, control.interval),
            control.initial, attributes));
    }
    for (std::size_t i = 0; i < simulantfx::echo::count; ++i)
    {
        const auto& control = simulantfx::echo::parameters[i];
        const auto unit = juce::String(control.unit);
        const int decimals = control.interval < 1.0f ? 1 : 0;
        auto attributes = juce::AudioParameterFloatAttributes()
            .withLabel(control.unit)
            .withStringFromValueFunction([unit, decimals, i](float value, int)
            {
                if (i == simulantfx::echo::profile)
                    return juce::String(simulantfx::echo::profileNames[static_cast<std::size_t>(juce::jlimit(0, 5, juce::roundToInt(value)))]);
                if (i == simulantfx::echo::sync) return juce::String(value >= .5f ? "Sync" : "Free");
                if (i == simulantfx::echo::division)
                    return juce::String(simulantfx::echo::divisionNames[static_cast<std::size_t>(juce::jlimit(0, 8, juce::roundToInt(value)))]);
                return juce::String(value, decimals)
                    + ((unit.isEmpty() || unit == "%" || unit == ":1") ? unit : juce::String(" ") + unit);
            })
            .withValueFromStringFunction([i](const juce::String& text)
            {
                if (i == simulantfx::echo::profile)
                    for (std::size_t choice = 0; choice < simulantfx::echo::profileNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(simulantfx::echo::profileNames[choice]))
                            return static_cast<float>(choice);
                if (i == simulantfx::echo::sync)
                {
                    if (text.trim().equalsIgnoreCase("Sync")) return 1.0f;
                    if (text.trim().equalsIgnoreCase("Free")) return 0.0f;
                }
                if (i == simulantfx::echo::division)
                    for (std::size_t choice=0; choice<simulantfx::echo::divisionNames.size(); ++choice)
                        if (text.trim().equalsIgnoreCase(simulantfx::echo::divisionNames[choice])) return static_cast<float>(choice);
                return text.getFloatValue();
            });
        combined.add(std::make_unique<APF>(juce::ParameterID(control.id, 1),
            control.name, juce::NormalisableRange<float>(control.minimum, control.maximum, control.interval),
            control.initial, attributes));
    }
    return combined;
}

void SimulantAudioProcessor::bindParameterPointers()
{
    const auto bind = [this](const juce::String& id)
    {
        auto* value = parameters.getRawParameterValue(id);
        jassert(value != nullptr);
        return value;
    };
    for (std::size_t i = 0; i < simulantfx::modules::count; ++i)
        raw.moduleEnabled[i] = simulantfx::modules::info[i].powerParameter != nullptr
            ? bind(simulantfx::modules::info[i].powerParameter) : nullptr;
    for (std::size_t i = 0; i < raw.tapeControls.size(); ++i)
        raw.tapeControls[i] = bind(simulantfx::tape::parameters[i].id);
    for (std::size_t i = 0; i < raw.vinylControls.size(); ++i)
        raw.vinylControls[i] = bind(simulantfx::vinyl::parameters[i].id);
    for (std::size_t i = 0; i < raw.vhsControls.size(); ++i)
        raw.vhsControls[i] = bind(simulantfx::vhs::parameters[i].id);
    for (std::size_t i = 0; i < raw.motionControls.size(); ++i)
        raw.motionControls[i] = bind(simulantfx::motion::parameters[i].id);
    for (std::size_t i = 0; i < raw.wearControls.size(); ++i)
        raw.wearControls[i] = bind(simulantfx::wear::parameters[i].id);
    for (std::size_t i = 0; i < raw.noiseControls.size(); ++i)
        raw.noiseControls[i] = bind(simulantfx::noise::parameters[i].id);
    for (std::size_t i = 0; i < raw.digitalControls.size(); ++i)
        raw.digitalControls[i] = bind(simulantfx::digital::parameters[i].id);
    for (std::size_t i = 0; i < raw.toneControls.size(); ++i)
        raw.toneControls[i] = bind(simulantfx::tone::parameters[i].id);
    for (std::size_t i = 0; i < raw.dynamicsControls.size(); ++i)
        raw.dynamicsControls[i] = bind(simulantfx::dynamics::parameters[i].id);
    for (std::size_t i = 0; i < raw.spaceControls.size(); ++i)
        raw.spaceControls[i] = bind(simulantfx::space::parameters[i].id);
    for (std::size_t i = 0; i < raw.echoControls.size(); ++i)
        raw.echoControls[i] = bind(simulantfx::echo::parameters[i].id);
    for (std::size_t i = 0; i < raw.creativeControls.size(); ++i)
        raw.creativeControls[i] = bind(simulantfx::creative::parameters[i].id);
    raw.mix = bind(ParameterIds::mix);
    raw.output = bind(ParameterIds::output);
    raw.bypass = bind(ParameterIds::bypass);
    raw.sequencerEnabled = bind("sequencerEnabled");
    raw.sequencerHostSync = bind("sequencerHostSync");
    raw.sequencerRate = bind("sequencerRate");
    raw.sequencerStart = bind("sequencerStart");
    raw.sequencerEnd = bind("sequencerEnd");
    raw.sequencerDirection = bind("sequencerDirection");
    raw.sequencerBipolar = bind("sequencerBipolar");
    raw.sequencerUnipolarNegative = bind("sequencerUnipolarNegative");
    raw.sequencerAttack = bind("sequencerAttack");
    raw.sequencerRelease = bind("sequencerRelease");
    raw.sequencerPeak = bind("sequencerPeak");
    raw.sequencerMove = bind("sequencerMove");
    raw.sequencerGateShortLength = bind("sequencerGateShortLength");
    raw.sequencerGateLongLength = bind("sequencerGateLongLength");
    raw.sequencerGateMode = bind("sequencerGateMode");
    for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
    {
        const auto index = static_cast<size_t>(step);
        raw.sequencerSteps[index] = bind(
            simulantfx::sequencer::stepParameterId(step));
        raw.sequencerGateSteps[index] = bind(
            simulantfx::sequencer::gateStepParameterId(step));
    }
    for (int slot = 0; slot < simulantfx::sequencer::targetSlotCount; ++slot)
    {
        const auto index = static_cast<size_t>(slot);
        raw.sequencerTargets[index] = bind(
            simulantfx::sequencer::targetParameterId(slot));
        raw.sequencerTargetEnabled[index] = bind(
            simulantfx::sequencer::targetEnabledParameterId(slot));
        raw.sequencerTargetDepth[index] = bind(
            simulantfx::sequencer::targetDepthParameterId(slot));
    }
    for (size_t target = 0; target < simulantfx::sequencer::targets.size(); ++target)
        sequencerTargetParameters[target] = parameters.getParameter(
            simulantfx::sequencer::targets[target].parameterId);
}

float SimulantAudioProcessor::load(const std::atomic<float>* value) noexcept
{
    const float loaded = value != nullptr
        ? value->load(std::memory_order_relaxed) : 0.0f;
    return std::isfinite(loaded) ? loaded : 0.0f;
}

bool SimulantAudioProcessor::isSequencerTargetAssigned(int targetChoice) const noexcept
{
    if (targetChoice <= 0)
        return false;
    for (size_t slot = 0; slot < raw.sequencerTargets.size(); ++slot)
        if (load(raw.sequencerTargetEnabled[slot]) >= 0.5f
            && static_cast<int>(std::lround(load(raw.sequencerTargets[slot])))
                   == targetChoice)
            return true;
    return false;
}

void SimulantAudioProcessor::snapshotSequencerTargets(bool enabled) noexcept
{
    decltype(targetDepths) next;
    if (enabled)
        for (std::size_t slot = 0; slot < raw.sequencerTargets.size(); ++slot)
            if (load(raw.sequencerTargetEnabled[slot]) >= 0.5f)
            {
                const float choice = load(raw.sequencerTargets[slot]);
                if (choice >= 1.0f && choice <= static_cast<float>(sequencerTargetParameters.size()))
                    next.assign(static_cast<int>(std::lround(choice)), load(raw.sequencerTargetDepth[slot]));
            }
    for (std::size_t i = 0; i < sequencerAnimatedNormalised.size(); ++i)
    {
        const int choice = static_cast<int>(i + 1);
        if (targetDepths.assigned(choice) && !next.assigned(choice))
            sequencerAnimatedNormalised[i].store(-1.0f, std::memory_order_relaxed);
    }
    targetDepths = next;
}

float SimulantAudioProcessor::sequencerModulatedValue(
    int targetChoice, float baseValue, float canonicalSequenceValue,
    bool bipolar, bool unipolarNegative) const noexcept
{
    const float depth = targetDepths.get(targetChoice);
    if (depth < 0.0f) return baseValue;
    auto* parameter = sequencerTargetParameters[static_cast<size_t>(targetChoice - 1)];
    if (parameter == nullptr)
        return baseValue;

    canonicalSequenceValue = simulantfx::sequencer::applyTargetDepth(
        canonicalSequenceValue, bipolar, depth);
    const float baseNormalised = juce::jlimit(
        0.0f, 1.0f, parameter->convertTo0to1(baseValue));
    float modulatedNormalised = baseNormalised;
    if (bipolar)
    {
        const float deviation = 2.0f * canonicalSequenceValue - 1.0f;
        const float radius = juce::jmin(
            baseNormalised, 1.0f - baseNormalised);
        modulatedNormalised = baseNormalised + deviation * radius;
    }
    else
    {
        const float amount = juce::jlimit(
            0.0f, 1.0f, 2.0f * canonicalSequenceValue - 1.0f);
        modulatedNormalised = unipolarNegative
            ? baseNormalised - amount * baseNormalised
            : baseNormalised + amount * (1.0f - baseNormalised);
    }
    modulatedNormalised = juce::jlimit(
        0.0f, 1.0f, modulatedNormalised);
    sequencerAnimatedNormalised[static_cast<size_t>(targetChoice - 1)].store(
        modulatedNormalised, std::memory_order_relaxed);
    return parameter->convertFrom0to1(modulatedNormalised);
}

std::optional<float> SimulantAudioProcessor::getSequencerAnimatedNormalised(
    const juce::String& parameterId) const noexcept
{
    const int choice = simulantfx::sequencer::targetChoiceForParameter(parameterId);
    if (choice <= 0
        || choice > static_cast<int>(sequencerAnimatedNormalised.size())
        || load(raw.sequencerEnabled) < 0.5f
        || ! isSequencerTargetAssigned(choice))
        return std::nullopt;
    const float value = sequencerAnimatedNormalised[
        static_cast<size_t>(choice - 1)].load(std::memory_order_relaxed);
    if (! std::isfinite(value) || value < 0.0f)
        return std::nullopt;
    return juce::jlimit(0.0f, 1.0f, value);
}

bool SimulantAudioProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    return input == output
        && (output == juce::AudioChannelSet::mono()
            || output == juce::AudioChannelSet::stereo());
}

void SimulantAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    displayBpm.store(120.0f, std::memory_order_relaxed);
    playbackActions.store(0, std::memory_order_relaxed);
    transport.prepareToPlay(sampleRate, getTotalNumInputChannels());
    transportScratch.setSize(channelCount, juce::jmax(1, samplesPerBlock));
    routingScratch.setSize(channelCount, transportScratch.getNumSamples());
    transportGateScratch.resize(static_cast<size_t>(transportScratch.getNumSamples()));
    currentSampleRate = juce::jmax(1.0, sampleRate);
    routingTransition.reset(requestedRouting.load(std::memory_order_relaxed),
                            juce::jmax(1, juce::roundToInt(currentSampleRate * smoothingSeconds)));
    const auto resetSmoother = [this](LinearSmoother& smoother, float value)
    {
        smoother.reset(currentSampleRate, smoothingSeconds);
        smoother.setCurrentAndTargetValue(value);
    };
    tape.prepare(currentSampleRate);
    tapeAwake = false;
    resetSmoother(tapeFade, isModuleEnabled(simulantfx::modules::Id::tape) ? 1.0f : 0.0f);
    vinylDisplayWord.store(0, std::memory_order_relaxed);
    vinyl.prepare(currentSampleRate);
    vinylAwake = false;
    resetSmoother(vinylFade, isModuleEnabled(simulantfx::modules::Id::vinyl) ? 1.0f : 0.0f);
    vhs.prepare(currentSampleRate);
    vhsAwake = false;
    resetSmoother(vhsFade, isModuleEnabled(simulantfx::modules::Id::vhs) ? 1.0f : 0.0f);
    motion.prepare(currentSampleRate);
    motionAwake = false;
    resetSmoother(motionFade, isModuleEnabled(simulantfx::modules::Id::motion) ? 1.0f : 0.0f);
    wear.prepare(currentSampleRate);
    wearAwake = false;
    resetSmoother(wearFade, isModuleEnabled(simulantfx::modules::Id::wear) ? 1.0f : 0.0f);
    noise.prepare(currentSampleRate);
    noiseAwake = false;
    resetSmoother(noiseFade, isModuleEnabled(simulantfx::modules::Id::noise) ? 1.0f : 0.0f);
    digital.prepare(currentSampleRate);
    digitalAwake = false;
    resetSmoother(digitalFade, isModuleEnabled(simulantfx::modules::Id::digital) ? 1.0f : 0.0f);
    tone.prepare(currentSampleRate);
    toneAwake = false;
    resetSmoother(toneFade, isModuleEnabled(simulantfx::modules::Id::tone) ? 1.0f : 0.0f);
    dynamics.prepare(currentSampleRate);
    dynamicsHistory.prepare(currentSampleRate);
    for (auto& history : mediaHistories) history.prepare(currentSampleRate);
    dynamicsAwake = false;
    resetSmoother(dynamicsFade, isModuleEnabled(simulantfx::modules::Id::dynamics) ? 1.0f : 0.0f);
    space.prepare(currentSampleRate);
    spaceAwake = false;
    resetSmoother(spaceFade, isModuleEnabled(simulantfx::modules::Id::space) ? 1.0f : 0.0f);
    echo.prepare(currentSampleRate);
    echoAwake = false;
    resetSmoother(echoFade, isModuleEnabled(simulantfx::modules::Id::echo) ? 1.0f : 0.0f);
    creative.prepare(currentSampleRate);
    creativeAwake = false;
    resetSmoother(creativeFade, isModuleEnabled(simulantfx::modules::Id::playback) ? 1.0f : 0.0f);
    resetSmoother(transportFade, isModuleEnabled(simulantfx::modules::Id::transport) ? 1.0f : 0.0f);
    resetSmoother(mixValue,
        juce::jlimit(0.0f, 1.0f, load(raw.mix) * 0.01f));
    resetSmoother(outputGainValue,
        juce::Decibels::decibelsToGain(load(raw.output)));
    resetSmoother(bypassValue, load(raw.bypass) >= 0.5f ? 1.0f : 0.0f);
    snapshotSequencerTargets(false);
    activeSequencerStep.store(-1, std::memory_order_relaxed);
    sequencerFreePhase = 0.0;
    sequencerHeldNotes = 0;
    sequencerOnceRunning = false;
    previousSequencerCanonical = 1.0f;
    sequencerGateGain = 1.0f;
}

void SimulantAudioProcessor::releaseResources()
{
    dynamicsHistory.clear();
    for (auto& history : mediaHistories) history.clear();
    vinylDisplayWord.store(0, std::memory_order_relaxed);
    snapshotSequencerTargets(false);
    activeSequencerStep.store(-1, std::memory_order_relaxed);
}

bool SimulantAudioProcessor::isModuleEnabled(simulantfx::modules::Id id) const noexcept
{
    const auto i = simulantfx::modules::index(id);
    return i < raw.moduleEnabled.size() && load(raw.moduleEnabled[i]) >= 0.5f;
}

float SimulantAudioProcessor::sanitiseSample(float sample, float limit) noexcept
{
    return simulantfx::foundation::boundedSample(sample, limit);
}

void SimulantAudioProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    dynamicsHistory.clear();
    for (auto& history : mediaHistories) history.clear();
    vinylDisplayWord.store(0, std::memory_order_relaxed);
    playbackActions.store(0, std::memory_order_relaxed);
    creative.cancelActions();
    captureMidiCC(midi);
    snapshotSequencerTargets(false);
    activeSequencerStep.store(-1, std::memory_order_relaxed);
    juce::AudioProcessor::processBlockBypassed(buffer, midi);
}

void SimulantAudioProcessor::processBlock(
    juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    captureMidiCC(midi);
    juce::ScopedNoDenormals noDenormals;
    const int sampleCount = buffer.getNumSamples();
    const int hostChannels = buffer.getNumChannels();
    const int activeChannels = juce::jmin(channelCount, hostChannels);
    for (int channel = activeChannels; channel < hostChannels; ++channel)
        buffer.clear(channel, 0, sampleCount);
    if (sampleCount <= 0 || activeChannels <= 0)
        return;

    const bool sequenceEnabled = load(raw.sequencerEnabled) >= 0.5f;
    snapshotSequencerTargets(sequenceEnabled);
    const bool hostSync = load(raw.sequencerHostSync) >= 0.5f;
    const auto direction = static_cast<simulantfx::sequencer::Direction>(
        juce::jlimit(0, 5, static_cast<int>(std::lround(
            load(raw.sequencerDirection)))));

    juce::Optional<juce::AudioPlayHead::PositionInfo> hostPosition;
    if (sequenceEnabled && hostSync
        && direction != simulantfx::sequencer::Direction::played)
        if (auto* playhead = getPlayHead())
            hostPosition = playhead->getPosition();
    double bpm = 120.0;
    if (hostPosition.hasValue())
        if (const auto hostBpm = hostPosition->getBpm())
            if (std::isfinite(*hostBpm) && *hostBpm > 0.0)
                bpm = juce::jlimit(10.0, 1000.0, *hostBpm);

    const bool onceMode = direction == simulantfx::sequencer::Direction::once;
    int onceTriggerOffset = 0;
    bool phraseTriggered = false;
    if (! sequenceEnabled || ! onceMode)
        sequencerOnceRunning = false;
    if (sequenceEnabled && onceMode)
    {
        for (const auto metadata : midi)
            if (metadata.getMessage().isNoteOn())
            {
                phraseTriggered = true;
                onceTriggerOffset = juce::jlimit(0, sampleCount - 1, metadata.samplePosition);
            }
        if (phraseTriggered)
        {
            sequencerOnceRunning = true;
            previousSequencerCanonical = 0.5f;
        }
    }
    if (sequenceEnabled && direction == simulantfx::sequencer::Direction::played)
    {
        for (const auto metadata : midi)
        {
            const auto message = metadata.getMessage();
            if (message.isNoteOn())
            {
                if (sequencerHeldNotes == 0)
                    phraseTriggered = true;
                ++sequencerHeldNotes;
            }
            else if (message.isNoteOff())
                sequencerHeldNotes = juce::jmax(0, sequencerHeldNotes - 1);
            else if (message.isAllNotesOff() || message.isAllSoundOff())
                sequencerHeldNotes = 0;
        }
    }
    else
        sequencerHeldNotes = 0;

    std::array<float, simulantfx::sequencer::stepCount> steps {};
    float sequenceMinimum = 1.0f;
    float sequenceMaximum = 0.0f;
    for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
    {
        const auto index = static_cast<size_t>(step);
        steps[index] = juce::jlimit(
            0.0f, 1.0f, load(raw.sequencerSteps[index]));
        sequenceMinimum = juce::jmin(sequenceMinimum, steps[index]);
        sequenceMaximum = juce::jmax(sequenceMaximum, steps[index]);
    }
    const bool bipolar = load(raw.sequencerBipolar) >= 0.5f;
    const bool unipolarNegative = ! bipolar
        && load(raw.sequencerUnipolarNegative) >= 0.5f;
    const bool sequenceModulating = sequenceEnabled && (! onceMode || sequencerOnceRunning);
    const auto modulatedPrevious = [this, sequenceModulating, bipolar,
                                    unipolarNegative](
        int target, const std::atomic<float>* parameter)
    {
        const float base = load(parameter);
        return sequenceModulating
            ? sequencerModulatedValue(target, base,
                previousSequencerCanonical, bipolar, unipolarNegative)
            : base;
    };
    const float peak = juce::jlimit(-1.0f, 1.0f, modulatedPrevious(
        simulantfx::sequencer::sequencerDepthTargetChoice, raw.sequencerPeak));
    const float move = juce::jlimit(-1.0f, 1.0f, modulatedPrevious(
        simulantfx::sequencer::sequencerOffsetTargetChoice, raw.sequencerMove));
    if (sequenceEnabled
        && (std::abs(peak) > 0.000001f || std::abs(move) > 0.000001f))
        for (auto& value : steps)
            value = simulantfx::sequencer::applyDepthOffset(
                value, sequenceMinimum, sequenceMaximum,
                peak, move, bipolar);

    const int rate = juce::jlimit(
        0, simulantfx::sequencer::rateChoiceCount - 1,
        static_cast<int>(std::lround(load(raw.sequencerRate))));
    const double beatsPerStep = simulantfx::sequencer::beatsForRate(rate);
    const double phaseIncrement = bpm / (
        60.0 * beatsPerStep * currentSampleRate);
    if (phraseTriggered)
        sequencerFreePhase = onceMode ? -static_cast<double>(onceTriggerOffset) * phaseIncrement : 0.0;
    double gatePhaseAtBlockStart = sequencerFreePhase;
    double sequencePhase = sequencerFreePhase
        + 0.5 * static_cast<double>(sampleCount) * phaseIncrement;
    if (sequenceEnabled && hostSync
        && direction != simulantfx::sequencer::Direction::played && ! onceMode
        && hostPosition.hasValue())
        if (const auto ppq = hostPosition->getPpqPosition())
            if (std::isfinite(*ppq))
            {
                sequencePhase = *ppq / beatsPerStep;
                gatePhaseAtBlockStart = sequencePhase;
            }
    if (sequenceModulating)
        sequencerFreePhase += static_cast<double>(sampleCount) * phaseIncrement;
    if (! onceMode && sequencerFreePhase > 1048576.0)
        sequencerFreePhase = std::fmod(
            sequencerFreePhase,
            static_cast<double>(simulantfx::sequencer::stepCount * 8));

    const int firstStep = juce::jlimit(
        1, simulantfx::sequencer::stepCount - 1,
        static_cast<int>(std::lround(modulatedPrevious(
            simulantfx::sequencer::sequencerStartTargetChoice,
            raw.sequencerStart)))) - 1;
    const int lastStep = juce::jlimit(
        firstStep + 2, simulantfx::sequencer::stepCount,
        static_cast<int>(std::lround(modulatedPrevious(
            simulantfx::sequencer::sequencerEndTargetChoice,
            raw.sequencerEnd)))) - 1;
    const float attack = juce::jlimit(0.0f, 1.0f, modulatedPrevious(
        simulantfx::sequencer::sequencerAttackTargetChoice, raw.sequencerAttack));
    const float release = juce::jlimit(0.0f, 1.0f, modulatedPrevious(
        simulantfx::sequencer::sequencerReleaseTargetChoice,
        raw.sequencerRelease));
    const int onceLength = lastStep - firstStep + 1;
    const bool onceBlockRunning = onceMode && sequencerOnceRunning;
    const bool sequenceActive = sequenceEnabled && (! onceMode ||
        (onceBlockRunning && simulantfx::sequencer::oncePhaseActive(sequencePhase, onceLength)));
    if (onceBlockRunning && sequencerFreePhase >= onceLength)
        sequencerOnceRunning = false;
    int activeStep = -1;
    float canonical = onceMode ? 0.5f : 1.0f;
    if (sequenceActive)
        canonical = simulantfx::sequencer::evaluate(
            steps, sequencePhase, firstStep, lastStep, direction,
            attack, release, &activeStep);
    previousSequencerCanonical = canonical;
    activeSequencerStep.store(activeStep, std::memory_order_relaxed);

    const auto sequenced = [this, sequenceActive, canonical, bipolar,
                            unipolarNegative](
        int target, const std::atomic<float>* parameter)
    {
        const float base = load(parameter);
        return sequenceActive
            ? sequencerModulatedValue(target, base, canonical,
                bipolar, unipolarNegative)
            : base;
    };
    mixValue.setTargetValue(juce::jlimit(
        0.0f, 1.0f, sequenced(simulantfx::sequencer::mixTargetChoice,
            raw.mix) * 0.01f));
    outputGainValue.setTargetValue(juce::Decibels::decibelsToGain(
        sequenced(simulantfx::sequencer::outputTargetChoice, raw.output)));
    bypassValue.setTargetValue(load(raw.bypass) >= 0.5f ? 1.0f : 0.0f);

    std::array<simulantfx::sequencer::GateStepMode,
               simulantfx::sequencer::stepCount> gateSteps {};
    for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
        gateSteps[static_cast<size_t>(step)] =
            simulantfx::sequencer::gateStepModeFromChoice(
                load(raw.sequencerGateSteps[static_cast<size_t>(step)]));
    const float shortLength = juce::jlimit(0.10f, 0.60f, sequenced(
        simulantfx::sequencer::sequencerGateShortTargetChoice,
        raw.sequencerGateShortLength));
    const float longLength = juce::jlimit(0.65f, 0.95f, sequenced(
        simulantfx::sequencer::sequencerGateLongTargetChoice,
        raw.sequencerGateLongLength));
    const int gateMode = juce::jlimit(
        0, 3, juce::roundToInt(load(raw.sequencerGateMode)));
    const float gateSmoothing = 1.0f - std::exp(
        -1.0f / static_cast<float>(0.002 * currentSampleRate));

    std::array<float, SimulantTransport::continuousControlCount> transportControls {};
    for (int i = 0; i < SimulantTransport::continuousControlCount; ++i)
        transportControls[static_cast<size_t>(i)] = sequenced(simulantfx::sequencer::transportTargetChoice(i), transport.getContinuousControl(i));
    transport.setContinuousControls(transportControls);
    transportFade.setTargetValue(isModuleEnabled(simulantfx::modules::Id::transport) ? 1.0f : 0.0f);
    // Set controls once per host block; inactive engines sleep after their fade.
    const bool tapeEnabled = isModuleEnabled(simulantfx::modules::Id::tape);
    tapeFade.setTargetValue(tapeEnabled ? 1.0f : 0.0f);
    if (tapeEnabled || tapeFade.isSmoothing() || tapeFade.getCurrentValue() > 0.0f)
    {
        simulantfx::tape::Controls tapeControls {};
        for (std::size_t i = 0; i < tapeControls.size(); ++i)
            tapeControls[i] = sequenced(simulantfx::sequencer::tapeTargetChoice(i), raw.tapeControls[i]);
        if (!tapeAwake) tape.reset();
        tape.setControls(tapeControls, !tapeAwake);
        tapeAwake = true;
    }
    else
    {
        tapeAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.tapeControls.size(); ++i)
            if (targetDepths.assigned(simulantfx::sequencer::tapeTargetChoice(i)))
                sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::tapeTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // Vinyl follows Tape; independently crossfade and sleep when disabled.
    const bool vinylEnabled = isModuleEnabled(simulantfx::modules::Id::vinyl);
    vinylFade.setTargetValue(vinylEnabled ? 1.0f : 0.0f);
    if (vinylEnabled || vinylFade.isSmoothing() || vinylFade.getCurrentValue() > 0.0f)
    {
        simulantfx::vinyl::Controls vinylControls {};
        for (std::size_t i = 0; i < vinylControls.size(); ++i)
            vinylControls[i] = sequenced(simulantfx::sequencer::vinylTargetChoice(i), raw.vinylControls[i]);
        if (!vinylAwake) vinyl.reset();
        vinyl.setControls(vinylControls, !vinylAwake);
        vinylAwake = true;
    }
    else
    {
        vinylAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.vinylControls.size(); ++i)
            if (targetDepths.assigned(simulantfx::sequencer::vinylTargetChoice(i)))
                sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::vinylTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // VHS follows Vinyl; independently crossfade and sleep when disabled.
    const bool vhsEnabled = isModuleEnabled(simulantfx::modules::Id::vhs);
    vhsFade.setTargetValue(vhsEnabled ? 1.0f : 0.0f);
    if (vhsEnabled || vhsFade.isSmoothing() || vhsFade.getCurrentValue() > 0.0f)
    {
        simulantfx::vhs::Controls vhsControls {};
        for (std::size_t i = 0; i < vhsControls.size(); ++i)
            vhsControls[i] = sequenced(simulantfx::sequencer::vhsTargetChoice(i), raw.vhsControls[i]);
        if (!vhsAwake) vhs.reset();
        vhs.setControls(vhsControls, !vhsAwake);
        vhsAwake = true;
    }
    else
    {
        vhsAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.vhsControls.size(); ++i)
            if (targetDepths.assigned(simulantfx::sequencer::vhsTargetChoice(i)))
                sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::vhsTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // MOTION follows VHS; independently crossfade and sleep when disabled.
    const bool motionEnabled = isModuleEnabled(simulantfx::modules::Id::motion);
    motionFade.setTargetValue(motionEnabled ? 1.0f : 0.0f);
    if (motionEnabled || motionFade.isSmoothing() || motionFade.getCurrentValue() > 0.0f)
    {
        simulantfx::motion::Controls motionControls {};
        for (std::size_t i = 0; i < motionControls.size(); ++i)
            motionControls[i] = sequenced(simulantfx::sequencer::motionTargetChoice(i), raw.motionControls[i]);
        if (!motionAwake) motion.reset();
        motion.setControls(motionControls, !motionAwake);
        motionAwake = true;
    }
    else
    {
        motionAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.motionControls.size(); ++i)
            if (targetDepths.assigned(simulantfx::sequencer::motionTargetChoice(i)))
                sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::motionTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // WEAR follows Motion; independently crossfade and sleep when disabled.
    const bool wearEnabled = isModuleEnabled(simulantfx::modules::Id::wear);
    wearFade.setTargetValue(wearEnabled ? 1.0f : 0.0f);
    if (wearEnabled || wearFade.isSmoothing() || wearFade.getCurrentValue() > 0.0f)
    {
        simulantfx::wear::Controls wearControls {};
        for (std::size_t i = 0; i < wearControls.size(); ++i)
            wearControls[i] = sequenced(simulantfx::sequencer::wearTargetChoice(i), raw.wearControls[i]);
        if (!wearAwake) wear.reset();
        wear.setControls(wearControls, !wearAwake);
        wearAwake = true;
    }
    else
    {
        wearAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.wearControls.size(); ++i)
            if (targetDepths.assigned(simulantfx::sequencer::wearTargetChoice(i)))
                sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::wearTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // NOISE follows Wear; independently crossfade and sleep when disabled.
    const bool noiseEnabled = isModuleEnabled(simulantfx::modules::Id::noise);
    noiseFade.setTargetValue(noiseEnabled ? 1.0f : 0.0f);
    if (noiseEnabled || noiseFade.isSmoothing() || noiseFade.getCurrentValue() > 0.0f)
    {
        simulantfx::noise::Controls noiseControls {};
        for (std::size_t i = 0; i < noiseControls.size(); ++i)
            noiseControls[i] = sequenced(simulantfx::sequencer::noiseTargetChoice(i), raw.noiseControls[i]);
        if (!noiseAwake) noise.reset();
        noise.setControls(noiseControls, !noiseAwake);
        noiseAwake = true;
    }
    else
    {
        noiseAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.noiseControls.size(); ++i)
            if (targetDepths.assigned(simulantfx::sequencer::noiseTargetChoice(i)))
                sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::noiseTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // DIGITAL follows Noise; independently crossfade and sleep when disabled.
    const bool digitalEnabled = isModuleEnabled(simulantfx::modules::Id::digital);
    digitalFade.setTargetValue(digitalEnabled ? 1.0f : 0.0f);
    if (digitalEnabled || digitalFade.isSmoothing() || digitalFade.getCurrentValue() > 0.0f)
    {
        simulantfx::digital::Controls digitalControls {};
        for (std::size_t i = 0; i < digitalControls.size(); ++i)
            digitalControls[i] = sequenced(simulantfx::sequencer::digitalTargetChoice(i), raw.digitalControls[i]);
        if (!digitalAwake) digital.reset();
        digital.setControls(digitalControls, !digitalAwake);
        digitalAwake = true;
    }
    else
    {
        digitalAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.digitalControls.size(); ++i)
            if (targetDepths.assigned(simulantfx::sequencer::digitalTargetChoice(i)))
                sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::digitalTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // TONE follows Digital; independently crossfade and sleep when disabled.
    const bool toneEnabled = isModuleEnabled(simulantfx::modules::Id::tone);
    toneFade.setTargetValue(toneEnabled ? 1.0f : 0.0f);
    if (toneEnabled || toneFade.isSmoothing() || toneFade.getCurrentValue() > 0.0f)
    {
        simulantfx::tone::Controls toneControls {};
        for (std::size_t i = 0; i < toneControls.size(); ++i)
            toneControls[i] = sequenced(simulantfx::sequencer::toneTargetChoice(i), raw.toneControls[i]);
        if (!toneAwake) tone.reset();
        tone.setControls(toneControls, !toneAwake);
        toneAwake = true;
    }
    else
    {
        toneAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.toneControls.size(); ++i)
            if (targetDepths.assigned(simulantfx::sequencer::toneTargetChoice(i)))
                sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::toneTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // DYNAMICS follows Tone; independently crossfade and sleep when disabled.
    const bool dynamicsEnabled = isModuleEnabled(simulantfx::modules::Id::dynamics);
    dynamicsFade.setTargetValue(dynamicsEnabled ? 1.0f : 0.0f);
    if (dynamicsEnabled || dynamicsFade.isSmoothing() || dynamicsFade.getCurrentValue() > 0.0f)
    {
        simulantfx::dynamics::Controls dynamicsControls {};
        for (std::size_t i = 0; i < dynamicsControls.size(); ++i)
            dynamicsControls[i] = sequenced(simulantfx::sequencer::dynamicsTargetChoice(i), raw.dynamicsControls[i]);
        if (!dynamicsAwake) dynamics.reset();
        dynamics.setControls(dynamicsControls, !dynamicsAwake);
        dynamicsAwake = true;
    }
    else
    {
        dynamicsAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.dynamicsControls.size(); ++i)
            if (targetDepths.assigned(simulantfx::sequencer::dynamicsTargetChoice(i)))
                sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::dynamicsTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    const bool captureDynamics = dynamicsHistory.beginBlock(dynamicsEnabled && load(raw.bypass) < 0.5f);
    std::array<bool,4> captureMedia {};
    for (std::size_t i=0;i<captureMedia.size();++i)
        captureMedia[i] = mediaHistories[i].beginBlock(isModuleEnabled(simulantfx::mediaDisplay::ids[i]) && load(raw.bypass)<.5f);
    const bool spaceEnabled = isModuleEnabled(simulantfx::modules::Id::space);
    spaceFade.setTargetValue(spaceEnabled ? 1.0f : 0.0f);
    if (spaceEnabled || spaceFade.isSmoothing() || spaceFade.getCurrentValue() > 0.0f)
    {
        simulantfx::space::Controls spaceControls {};
        for (std::size_t i = 0; i < spaceControls.size(); ++i)
            spaceControls[i] = sequenced(simulantfx::sequencer::spaceTargetChoice(i), raw.spaceControls[i]);
        if (!spaceAwake) space.reset();
        space.setControls(spaceControls, !spaceAwake);
        spaceAwake = true;
    }
    else
    {
        spaceAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.spaceControls.size(); ++i)
            if (targetDepths.assigned(simulantfx::sequencer::spaceTargetChoice(i)))
                sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::spaceTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // Query tempo only for a synced effect if the sequencer has not already supplied it.
    double effectBpm = bpm;
    bool effectTempoRead = hostPosition.hasValue();
    const auto syncedEffectTempo = [&]() noexcept
    {
        if (!effectTempoRead)
        {
            effectTempoRead = true;
            if (auto* playhead = getPlayHead())
                if (const auto position = playhead->getPosition())
                    if (const auto tempo = position->getBpm())
                        if (std::isfinite(*tempo) && *tempo > 0.0)
                            effectBpm = juce::jlimit(10.0, 1000.0, *tempo);
        }
        return effectBpm;
    };
    const bool echoEnabled = isModuleEnabled(simulantfx::modules::Id::echo);
    echoFade.setTargetValue(echoEnabled ? 1.0f : 0.0f);
    if (echoEnabled || echoFade.isSmoothing() || echoFade.getCurrentValue() > 0.0f)
    {
        simulantfx::echo::Controls echoControls {};
        for (std::size_t i = 0; i < echoControls.size(); ++i)
            echoControls[i] = sequenced(simulantfx::sequencer::echoTargetChoice(i), raw.echoControls[i]);
        if (!echoAwake) echo.reset();
        echo.setControls(echoControls, !echoAwake, echoControls[simulantfx::echo::sync] >= .5f ? syncedEffectTempo() : bpm);
        echoAwake = true;
    }
    else
    {
        echoAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.echoControls.size(); ++i)
            if (targetDepths.assigned(simulantfx::sequencer::echoTargetChoice(i)))
                sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::echoTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // Creative playback follows the original TapeStopper and precedes Tape.
    const bool creativeEnabled = isModuleEnabled(simulantfx::modules::Id::playback);
    const unsigned actions = playbackActions.exchange(0, std::memory_order_relaxed);
    creativeFade.setTargetValue(creativeEnabled ? 1.0f : 0.0f);
    if (creativeEnabled || creativeFade.isSmoothing() || creativeFade.getCurrentValue() > 0.0f)
    {
        simulantfx::creative::Controls creativeControls {};
        for (std::size_t i = 0; i < creativeControls.size(); ++i)
            creativeControls[i] = sequenced(simulantfx::sequencer::creativeTargetChoice(i), raw.creativeControls[i]);
        const double playbackBpm = creativeControls[simulantfx::creative::timing] >= .5f ? syncedEffectTempo() : bpm;
        if (!creativeAwake) creative.reset();
        creative.setControls(creativeControls, !creativeAwake, playbackBpm);
        // Read the host transport only for an enabled, quantised PLAYBACK action.
        bool playing = false;
        double ppq = 0.0, gridBpm = playbackBpm;
        if (creativeEnabled && (actions || creative.hasPendingAction()) && creativeControls[simulantfx::creative::quantise] >= .5f)
        {
            auto gridPosition = hostPosition;
            if (!gridPosition.hasValue())
                if (auto* playhead = getPlayHead()) gridPosition = playhead->getPosition();
            if (gridPosition.hasValue())
            {
                const auto beat = gridPosition->getPpqPosition();
                const auto tempo = gridPosition->getBpm();
                if (beat && tempo && std::isfinite(*beat) && std::isfinite(*tempo) && *tempo > 0.0)
                {
                    playing = gridPosition->getIsPlaying(); ppq = *beat;
                    gridBpm = juce::jlimit(10.0,1000.0,*tempo);
                }
            }
        }
        if (creativeEnabled) creative.beginBlock(actions, playing, ppq, gridBpm, sampleCount);
        else creative.cancelActions();
        creativeAwake = true;
    }
    else
    {
        creativeAwake = false;
        for (std::size_t i = 0; i < raw.creativeControls.size(); ++i)
            if (targetDepths.assigned(simulantfx::sequencer::creativeTargetChoice(i)))
                sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::creativeTargetChoice(i) - 1)].store(-1.0f, std::memory_order_relaxed);
    }
    // Publish the same tempo used by synced audio effects. Never query the
    // playhead from the editor, or add host queries solely for drawing.
    if (effectTempoRead)
        displayBpm.store(static_cast<float>(effectBpm), std::memory_order_relaxed);
    const int scratchSize = routingScratch.getNumSamples();
    if (scratchSize <= 0) return; // prepareToPlay owns all scratch allocation.
    auto* left = buffer.getWritePointer(0);
    auto* right = activeChannels > 1 ? buffer.getWritePointer(1) : nullptr;
    auto* wetLeft = routingScratch.getWritePointer(0);
    auto* wetRight = activeChannels > 1 ? routingScratch.getWritePointer(1) : nullptr;
    using Id = simulantfx::modules::Id;
    using simulantfx::foundation::blend;
    for (int offset = 0; offset < sampleCount;)
    {
        const int count = routingTransition.beginChunk(
            requestedRouting.load(std::memory_order_relaxed),
            juce::jmin(scratchSize, sampleCount - offset));
        for (int i = 0; i < count; ++i)
        {
            float gateTarget = 1.0f;
            if (sequenceEnabled && gateMode != 3 && (! onceMode || (onceBlockRunning
                && simulantfx::sequencer::oncePhaseActive(gatePhaseAtBlockStart
                    + static_cast<double>(offset + i) * phaseIncrement, onceLength))))
            {
                const auto position = simulantfx::sequencer::positionForPhase(
                    gatePhaseAtBlockStart + static_cast<double>(offset + i) * phaseIncrement,
                    lastStep - firstStep + 1, direction);
                gateTarget = simulantfx::sequencer::gateStepTarget(
                    gateSteps[static_cast<size_t>(firstStep + position.current)],
                    position.fraction, shortLength, longLength);
            }
            sequencerGateGain += gateSmoothing * (gateTarget - sequencerGateGain);
            sequencerGateGain = juce::jlimit(0.0f, 1.0f, sequencerGateGain);
            transportGateScratch[static_cast<size_t>(i)] = sequencerGateGain;
            const float inputGate = gateMode == 0 ? sequencerGateGain : 1.0f;
            // Sanitize before the signal reaches any stateful engine or history.
            left[offset + i] = sanitiseSample(left[offset + i], 64.0f);
            wetLeft[i] = left[offset + i] * inputGate;
            if (wetRight != nullptr)
            {
                right[offset + i] = sanitiseSample(right[offset + i], 64.0f);
                wetRight[i] = right[offset + i] * inputGate;
            }
        }
        const auto runEngine = [&](auto& engine, auto& smoother, bool& awake, bool enabled, int mediaSlot = -1)
        {
            if (!awake) return;
            auto* mediaHistory = mediaSlot >= 0 && captureMedia[static_cast<std::size_t>(mediaSlot)]
                ? &mediaHistories[static_cast<std::size_t>(mediaSlot)] : nullptr;
            for (int i = 0; i < count; ++i)
            {
                const float fade = smoother.getNextValue();
                if (fade > 0.0f)
                {
                    float l = wetLeft[i], r = wetRight != nullptr ? wetRight[i] : l;
                    if constexpr (std::is_same_v<std::decay_t<decltype(engine)>, simulantfx::dynamics::Engine>)
                    {
                        if (captureDynamics)
                        {
                            const float inputL=l, inputR=r;
                            simulantfx::dynamics::MeterSample meter;
                            engine.process(l, r, wetRight != nullptr, &meter);
                            wetLeft[i] = blend(wetLeft[i], sanitiseSample(l, 64.0f), fade);
                            if (wetRight != nullptr) wetRight[i] = blend(wetRight[i], sanitiseSample(r, 64.0f), fade);
                            dynamicsHistory.record(inputL, inputR, wetLeft[i], wetRight != nullptr ? wetRight[i] : wetLeft[i], meter);
                            continue;
                        }
                    }
                    if (mediaHistory != nullptr)
                    {
                        const float inputL = l, inputR = r;
                        float detail = 0.0f;
                        using Engine = std::decay_t<decltype(engine)>;
                        if constexpr (std::is_same_v<Engine, simulantfx::noise::Engine>)
                            engine.process(l, r, wetRight != nullptr, &detail);
                        else
                            engine.process(l, r, wetRight != nullptr);
                        wetLeft[i] = blend(wetLeft[i], sanitiseSample(l, 64.0f), fade);
                        if (wetRight != nullptr) wetRight[i] = blend(wetRight[i], sanitiseSample(r, 64.0f), fade);
                        const float outputR = wetRight != nullptr ? wetRight[i] : wetLeft[i];
                        if constexpr (std::is_same_v<Engine, simulantfx::vhs::Engine>)
                            detail = engine.displayDropout();
                        else if constexpr (std::is_same_v<Engine, simulantfx::wear::Engine>)
                            detail = engine.displayDropout(wetRight != nullptr);
                        else if constexpr (std::is_same_v<Engine, simulantfx::tape::Engine>)
                            detail = (std::max)(std::abs(wetLeft[i]-inputL), std::abs(outputR-inputR));
                        else if constexpr (std::is_same_v<Engine, simulantfx::noise::Engine>)
                            detail *= fade;
                        mediaHistory->record(inputL,inputR,wetLeft[i],outputR,detail);
                        continue;
                    }
                    engine.process(l, r, wetRight != nullptr);
                    wetLeft[i] = blend(wetLeft[i], sanitiseSample(l, 64.0f), fade);
                    if (wetRight != nullptr) wetRight[i] = blend(wetRight[i], sanitiseSample(r, 64.0f), fade);
                }
                else if (!enabled && !smoother.isSmoothing())
                {
                    awake = false;
                    break;
                }
            }
        };
        for (const auto id : routingTransition.currentOrder())
        {
            switch (id)
            {
                case Id::transport:
                {
                    // TapeStopper needs contiguous blocks and the real host offset.
                    // Its idle history also follows the signal at its chosen position.
                    if (transportFade.isSmoothing() || transportFade.getCurrentValue() > 0.0f)
                    {
                        for (int ch = 0; ch < activeChannels; ++ch)
                            transportScratch.copyFrom(ch, 0, routingScratch, ch, 0, count);
                        juce::AudioBuffer<float> view(transportScratch.getArrayOfWritePointers(), activeChannels, count);
                        transport.processBlock(view, offset);
                        const auto* l = transportScratch.getReadPointer(0);
                        const auto* r = activeChannels > 1 ? transportScratch.getReadPointer(1) : nullptr;
                        for (int i = 0; i < count; ++i)
                        {
                            const float fade = transportFade.getNextValue();
                            wetLeft[i] = blend(wetLeft[i], sanitiseSample(l[i], 64.0f), fade);
                            if (wetRight != nullptr) wetRight[i] = blend(wetRight[i], sanitiseSample(r[i], 64.0f), fade);
                        }
                    }
                    else
                    {
                        juce::AudioBuffer<float> view(routingScratch.getArrayOfWritePointers(), activeChannels, count);
                        transport.idle(view, 0, count);
                    }
                    break;
                }
                case Id::playback: runEngine(creative, creativeFade, creativeAwake, creativeEnabled); break;
                case Id::tape: runEngine(tape, tapeFade, tapeAwake, tapeEnabled, 0); break;
                case Id::vinyl: runEngine(vinyl, vinylFade, vinylAwake, vinylEnabled); break;
                case Id::vhs: runEngine(vhs, vhsFade, vhsAwake, vhsEnabled, 1); break;
                case Id::motion: runEngine(motion, motionFade, motionAwake, motionEnabled); break;
                case Id::wear: runEngine(wear, wearFade, wearAwake, wearEnabled, 2); break;
                case Id::noise: runEngine(noise, noiseFade, noiseAwake, noiseEnabled, 3); break;
                case Id::digital: runEngine(digital, digitalFade, digitalAwake, digitalEnabled); break;
                case Id::tone: runEngine(tone, toneFade, toneAwake, toneEnabled); break;
                case Id::dynamics: runEngine(dynamics, dynamicsFade, dynamicsAwake, dynamicsEnabled); break;
                case Id::space: runEngine(space, spaceFade, spaceAwake, spaceEnabled); break;
                case Id::echo: runEngine(echo, echoFade, echoAwake, echoEnabled); break;
                default: break;
            }
        }
        for (int i = 0; i < count; ++i)
        {
            const int sample = offset + i;
            const float dryL = left[sample];
            const float dryR = right != nullptr ? right[sample] : dryL;
            const float gate = transportGateScratch[static_cast<size_t>(i)];
            const float inputL = gateMode == 0 ? dryL * gate : dryL;
            const float inputR = gateMode == 0 ? dryR * gate : dryR;
            const float routeGain = routingTransition.nextGain();
            float wetL = wetLeft[i];
            float wetR = wetRight != nullptr ? wetRight[i] : wetL;
            if (routeGain < 1.0f)
            {
                wetL = blend(inputL, wetL, routeGain);
                wetR = blend(inputR, wetR, routeGain);
            }
            if (gateMode == 1) { wetL *= gate; wetR *= gate; }
            const float mix = mixValue.getNextValue();
            const float gain = outputGainValue.getNextValue();
            float processedL = gain * blend(dryL, wetL, mix);
            float processedR = gain * blend(dryR, wetR, mix);
            if (gateMode == 2) { processedL *= gate; processedR *= gate; }
            const float bypass = bypassValue.getNextValue();
            left[sample] = sanitiseSample(blend(processedL, dryL, bypass), 64.0f);
            if (right != nullptr)
                right[sample] = sanitiseSample(blend(processedR, dryR, bypass), 64.0f);
        }
        offset += count;
    }
    vinylDisplayWord.store(vinylAwake && vinylEnabled && load(raw.bypass) < 0.5f
        ? simulantfx::vinyl::packDisplay(vinyl.displayState()) : 0u, std::memory_order_relaxed);
}

void SimulantAudioProcessor::setRoutingOrder(const simulantfx::routing::Order& order)
{
    const auto packed = simulantfx::routing::pack(order);
    if (simulantfx::routing::valid(packed)
        && requestedRouting.exchange(packed, std::memory_order_relaxed) != packed)
        updateHostDisplay(juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
}

void SimulantAudioProcessor::writeRoutingState(juce::ValueTree& state) const
{
    state.setProperty("routingOrder", juce::String(static_cast<juce::int64>(
        requestedRouting.load(std::memory_order_relaxed))), nullptr);
}

void SimulantAudioProcessor::restoreRoutingState(const juce::ValueTree& state)
{
    const auto text = state.getProperty("routingOrder", juce::String()).toString();
    requestedRouting.store(simulantfx::routing::parseDecimal(text.toRawUTF8()),
                           std::memory_order_relaxed);
}

void SimulantAudioProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    const juce::ScopedLock lock(midiStateLock);
    auto state = parameters.copyState();
    writeRoutingState(state);
    transport.normaliseManualGateForSave(state);
    state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    state.setProperty("instanceZoom", getInstanceZoom(), nullptr);
    state.setProperty("sequencerColourLocked", isSequencerColourLocked(), nullptr);
    writeMidiMappingsToState(state);
    if (const auto xml = state.createXml())
        copyXmlToBinary(*xml, destination);
}

void SimulantAudioProcessor::setStateInformation(const void* data, int size)
{
    const auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || ! xml->hasTagName("SimulantParameters"))
        return;
    auto state = juce::ValueTree::fromXml(*xml);
    if (static_cast<int>(state.getProperty("schemaVersion", 0))
        != stateSchemaVersion)
        return;
    const juce::ScopedLock lock(midiStateLock);
    restoreMidiMappingsFromState(state);
    setInstanceZoom(static_cast<int>(state.getProperty("instanceZoom", getInstanceZoom())));
    const bool savedLock = static_cast<bool>(state.getProperty("sequencerColourLocked", false));
    state.removeProperty("instanceZoom", nullptr);
    state.removeProperty("sequencerColourLocked", nullptr);
    restoringColour.store(true);
    setSavedParameterState(state);
    parameters.replaceState(state);
    // If the project is moved to a machine without the separate default file,
    // retain its saved locked colour as the in-memory reference, without
    // changing the user's global default on disk.
    if (savedLock && !hasDefaultColour.load())
    {
        for (size_t i = 0; i < colourIds.size(); ++i) defaultColour[i].store(colourValues[i]->load());
        hasDefaultColour.store(true);
    }
    colourMatches.store(matchesDefaultColour());
    colourLocked.store(savedLock);
    restoringColour.store(false);
    restoreRoutingState(state);
    transport.refreshManualGateAfterStateLoad();
}

juce::AudioProcessorEditor* SimulantAudioProcessor::createEditor()
{
    return new SimulantAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SimulantAudioProcessor();
}

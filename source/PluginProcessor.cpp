#include <type_traits>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "InterfaceStateLogic.h"
#include "PresetStateCompatibility.h"
#include <charconv>
#include <cmath>
#include <algorithm>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace
{
float onePoleCoefficient(float cutoffHz, double sampleRate) noexcept
{
    const auto safeRate = juce::jmax(1.0, sampleRate);
    const auto safeCutoff = juce::jlimit(
        1.0f, static_cast<float>(safeRate * 0.45), cutoffHz);
    return std::exp(-juce::MathConstants<float>::twoPi * safeCutoff
                    / static_cast<float>(safeRate));
}

namespace ParameterIds
{
constexpr auto mix = "mix";
constexpr auto output = "output";
constexpr auto bypass = "bypass";
}

constexpr float smoothingSeconds = 0.020f;

}

SimulantAudioProcessor::SimulantAudioProcessor()
    : AudioProcessor([]{
          auto buses = BusesProperties().withInput("Input", juce::AudioChannelSet::stereo(), true)
              .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)
              .withOutput("Output", juce::AudioChannelSet::stereo(), true);
          for (std::size_t i=0;i<simulantfx::routing::count;++i)
              buses = buses.withOutput(simulantfx::modules::info[i].name, juce::AudioChannelSet::stereo(), false);
          return buses;
      }()),
      parameters(*this, nullptr, "SimulantParameters", createParameterLayout()),
      transport(*this, parameters)
{
    bindParameterPointers();
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
    for (auto& value : sequencerAnimatedNormalised)
        value.store(-1.0f, std::memory_order_relaxed);
    parameters.state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    for (int bank = 0; bank < simulantfx::sequencer::bankCount; ++bank)
        parameters.state.setProperty("waveform" + juce::String(bank + 1),
            static_cast<int>(simulantfx::sequencer::Waveform::sine), nullptr);
    factoryParameterState = parameters.copyState();
    writeRoutingState(factoryParameterState);
    transport.normaliseManualGateForSave(factoryParameterState);
    setSavedParameterState(parameters.copyState());
    getSettingsDirectory().createDirectory();
    // Initialise once, before any editor exists; subsequent instances do not
    // reload defaults into the already active theme.
    (void) sharedTheme();
    initialiseInterfaceState();
    setSavedParameterState(parameters.copyState());
    getPresetsDirectory().createDirectory();
    ensureInitPreset();
    getSequencesDirectory().createDirectory();
    for (auto& event : midiIncoming) event.store(0, std::memory_order_relaxed);
    for (auto& first : midiFirstValue) first.store(0, std::memory_order_relaxed);
    updateMidiCapture();
}

SimulantAudioProcessor::~SimulantAudioProcessor()
{
    midiCaptureEnabled.store(false, std::memory_order_release);
    stopTimer();
}


templateTheme::SharedThemeStore& SimulantAudioProcessor::sharedTheme()
{
    static templateTheme::SharedThemeStore theme([] {
        auto directory = getSettingsDirectory();
        if (directory.createDirectory().failed() || !directory.hasWriteAccess())
            directory = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                .getChildFile("Dead Channel Audio").getChildFile(juce::String(JucePlugin_Name) + "_Data")
                .getChildFile("Settings");
        directory.createDirectory();
        return directory;
    }());
    return theme;
}

void SimulantAudioProcessor::initialiseInterfaceState()
{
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

}

void SimulantAudioProcessor::saveDefaultZoom() const
{
    getSettingsDirectory().getChildFile("ZoomDefault.txt").replaceWithText(juce::String(getInstanceZoom()));
}

void SimulantAudioProcessor::stripInstanceProperties(juce::ValueTree& state)
{
    state.removeProperty("editorLowerPanelState", nullptr);
    // Presets never carry instance-only UI state, even if externally edited.
    state.removeProperty("instanceZoom", nullptr);
    state.removeProperty("editorSelectedModule", nullptr);
    state.removeProperty("transportEditorPage", nullptr);
    state.removeProperty("hideBar", nullptr); // Ignore obsolete v1.34.1 host metadata.
}

namespace
{
bool isSequencerNudge(const juce::String& id)
{
    return simulantfx::sequencer::baseId(id) == "sequencerStepNudge" || id == "sequencerGateNudge";
}
}

bool SimulantAudioProcessor::isMidiLearnTarget(const juce::String& id) const
{
    if (simulantfx::sequencer::isTargetAssignmentId(id)) return false;
    return simulantfx::sequencer::baseId(id) == "sequencerWaveform" || simulantfx::sequencer::baseId(id) == "sequencerUserSequence"
        || isSequencerNudge(id) || parameters.getParameter(id) != nullptr;
}

// Called only on the message thread, by either the editor arrows or MIDI.
void SimulantAudioProcessor::nudgeSequencerPattern(bool gates, int displacement, int bank)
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
            : simulantfx::sequencer::stepParameterId(i, bank));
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

void SimulantAudioProcessor::selectWaveform(int index, bool force, int bank)
{
    const juce::ScopedLock lock(midiStateLock);
    if (!juce::isPositiveAndBelow(index, 14) || (!force && selectedWaveforms[static_cast<size_t>(bank)] == index)) return;
    const bool bipolar = parameters.getRawParameterValue(simulantfx::sequencer::bankId("sequencerBipolar", bank))->load() >= 0.5f;
    const auto values = simulantfx::sequencer::makeWaveform(static_cast<simulantfx::sequencer::Waveform>(index), bipolar);
    for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
        if (auto* p = parameters.getParameter(simulantfx::sequencer::stepParameterId(step, bank)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(values[static_cast<size_t>(step)]));
            p->endChangeGesture();
        }
    selectedWaveforms[static_cast<size_t>(bank)] = index;
    selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
    parameters.state.setProperty("waveform" + juce::String(bank + 1), index, nullptr);
}

bool SimulantAudioProcessor::selectUserSequence(const juce::File& file, bool force, int bank)
{
    const juce::ScopedLock lock(midiStateLock);
    if (!force && file == selectedUserSequences[static_cast<size_t>(bank)]) return true;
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
    if (xml->hasAttribute("gateAttack")) set("sequencerGateAttack", xml->getDoubleAttribute("gateAttack", 2.0));
    if (xml->hasAttribute("gateRelease")) set("sequencerGateRelease", xml->getDoubleAttribute("gateRelease", 2.0));
    for (auto* stepElement : xml->getChildWithTagNameIterator("Step"))
    {
        const int step = stepElement->getIntAttribute("index", -1);
        if (!juce::isPositiveAndBelow(step, simulantfx::sequencer::stepCount)) continue;
        set(simulantfx::sequencer::stepParameterId(step, bank), stepElement->getDoubleAttribute("value", 1.0));
        if (stepElement->hasAttribute("gate")) set(simulantfx::sequencer::gateStepParameterId(step), stepElement->getDoubleAttribute("gate", static_cast<int>(simulantfx::sequencer::GateStepMode::rest)));
    }
    selectedUserSequences[static_cast<size_t>(bank)] = file;
    selectedWaveforms[static_cast<size_t>(bank)] = -1;
    parameters.state.setProperty("waveform" + juce::String(bank + 1), -1, nullptr);
    return true;
}

void SimulantAudioProcessor::dispatchMidiValue(const juce::String& id, int value)
{
    if (simulantfx::sequencer::isTargetAssignmentId(id)) return;
    const int bank = simulantfx::sequencer::bankForId(id);
    const auto base = simulantfx::sequencer::baseId(id);
    if (base == "sequencerWaveform") { selectWaveform(dca::interfaceState::ccIndex(value, 14), false, bank); return; }
    if (base == "sequencerUserSequence")
    {
        const auto files = listUserSequences();
        if (!files.isEmpty()) selectUserSequence(files[dca::interfaceState::ccIndex(value, files.size())], false, bank);
        else selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
        return;
    }
    if (auto* p = parameters.getParameter(id))
    {
        const auto normalised = static_cast<float>(value) / 127.0f;
        // Match the chronological SLICE knob rather than its legacy stored indices.
        const std::array<int,5> directions{0,1,2,4,5};
        const auto snapped=base=="sequencerDirection"
            ? p->convertTo0to1(static_cast<float>(directions[static_cast<size_t>(dca::interfaceState::ccIndex(value,5))]))
            : id == "transport_slice"
            ? p->convertTo0to1(static_cast<float>(simulantfx::transportTiming::indexAtRank(
                simulantfx::stopPerformance::sliceOrder,
                juce::roundToInt(normalised * static_cast<float>(simulantfx::stopPerformance::sliceOrder.size()-1)))))
            : p->convertTo0to1(p->convertFrom0to1(normalised));
        const bool releasingSpeedLock = id == "transport_manualLock" && p->getValue() >= .5f && snapped < .5f;
        if (p->getValue() != snapped) p->setValueNotifyingHost(snapped);
        if (releasingSpeedLock)
            if (auto* speed = parameters.getParameter("transport_manualSpeed"))
                speed->setValueNotifyingHost(1.0f);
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
                    nudgeSequencerPattern(midiMapping[cc] == "sequencerGateNudge", shift, simulantfx::sequencer::bankForId(midiMapping[cc]));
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

// Construct INIT from the immutable factory snapshot, not the current patch.
void SimulantAudioProcessor::ensureInitPreset() const
{
    static juce::CriticalSection creationLock;
    const juce::ScopedLock lock(creationLock);
    const auto folder = getPresetsDirectory().getChildFile("Default");
    if (folder.createDirectory().failed()) return;
    const auto target = folder.getChildFile("INIT.simulantpreset");
    if (target.exists()) return;
    auto state = factoryParameterState.createCopy();
    if (auto xml = state.createXml())
    {
        const juce::TemporaryFile temp(target);
        if (temp.getFile().replaceWithText(xml->toString()) && !target.exists())
        {
#if JUCE_WINDOWS
            // Do not replace an INIT created concurrently by a different host.
            ::MoveFileW(temp.getFile().getFullPathName().toWideCharPointer(),
                        target.getFullPathName().toWideCharPointer());
#else
            temp.overwriteTargetFileWithTemporary();
#endif
        }
    }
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

    const juce::ScopedLock lock(midiStateLock);
    auto state = parameters.copyState();
    writeRoutingState(state);
    transport.normaliseManualGateForSave(state);
    stripInstanceProperties(state);
    for (int i = state.getNumChildren(); --i >= 0;)
        if (state.getChild(i).hasType("MidiLearnMappings")) state.removeChild(i, nullptr);
    if (!validateSequencerTargetState(state))
        return juce::Result::fail("Invalid sequencer targets: each parameter may be assigned only once.");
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

juce::Result SimulantAudioProcessor::completeCompatibleState(juce::ValueTree& state, bool hostState)
{
    using namespace simulantfx::sequencer;
    const auto routing = state.getProperty("routingOrder", factoryParameterState.getProperty("routingOrder"));
    const auto result = dca::presetState::complete(state, factoryParameterState, parameters,
        stateSchemaVersion, bankCount, targetSlotCount, static_cast<int>(Waveform::sine),
        [](int schema)
        {
            if (schema == stateSchemaVersion) return static_cast<int>(targets.size());
            if (schema == 34) return previousTargetCount;
            if (schema == 33) return legacyTargetCount + 16;
            if (schema == 31 || schema == 32) return legacyTargetCount + 15;
            if (schema == 30) return legacyTargetCount + 14;
            if (schema == 29) return legacyTargetCount;
            return -1;
        },
        isTargetAssignmentId, targetParameterId, juce::Identifier("instanceZoom"), hostState);
    if (result.failed()) return result;
    // Legacy choice 3 stays reserved for old host automation. In saved states
    // migrate it to Forward + Played so the visible Direction list has no Played.
    for (int bank=0; bank<bankCount; ++bank)
    {
        juce::ValueTree dir, mode;
        for (int i=0; i<state.getNumChildren(); ++i)
        {
            auto child=state.getChild(i);
            const auto id=child.getProperty("id").toString();
            if(id==bankId("sequencerDirection",bank)) dir=child;
            if(id==bankId("sequencerDirectionMode",bank)) mode=child;
        }
        if(dir.isValid() && mode.isValid() && static_cast<int>(dir.getProperty("value"))==3)
        {
            dir.setProperty("value",0,nullptr);
            if(static_cast<int>(mode.getProperty("value"))==0) mode.setProperty("value",3,nullptr);
        }
    }
    state.setProperty("routingOrder", routing, nullptr);
    return result;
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
    if (const auto completed = completeCompatibleState(restored, false); completed.failed())
        return completed;

    if (!validateSequencerTargetState(restored))
        return juce::Result::fail("Invalid sequencer targets: each parameter may be assigned only once.");

    restored.removeProperty("currentPresetPath", nullptr);
    for (int i = restored.getNumChildren(); --i >= 0;)
        if (restored.getChild(i).hasType("MidiLearnMappings"))
            restored.removeChild(i, nullptr);
    stripInstanceProperties(restored);
    const juce::ScopedLock lock(midiStateLock);
    setSavedParameterState(restored);
    parameters.replaceState(restored);
    for (int bank = 0; bank < simulantfx::sequencer::bankCount; ++bank)
    {
        selectedWaveforms[static_cast<size_t>(bank)] = juce::jlimit(-1, 13, static_cast<int>(restored.getProperty("waveform" + juce::String(bank + 1), 4)));
        selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
    }
    parameters.state.setProperty(
        "currentPresetPath", presetFile.getFullPathName(), nullptr);
    restoreRoutingState(restored);
    transport.refreshManualGateAfterStateLoad();
    pendingEnvelopeReset.store(true,std::memory_order_release);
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

juce::StringArray SimulantAudioProcessor::sidechainChoices(std::size_t module)
{
    using Id=simulantfx::modules::Id;
    juce::StringArray choices{"Off","Duck","Gate"};
    if(module==static_cast<std::size_t>(Id::transport)) { choices.add("Play"); choices.add("Freeze"); }
    if(module==static_cast<std::size_t>(Id::playback)) choices.add("Retrigger");
    if(module==static_cast<std::size_t>(Id::dynamics)) choices.add("Detector");
    return choices;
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
    const auto targetPhaseAttributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            return juce::String(juce::roundToInt(value * 360.0f)) + juce::String::fromUTF8("\xc2\xb0");
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue() / 360.0f;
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

    layout.push_back(std::make_unique<APB>(juce::ParameterID("sequencerMasterEnabled", 1), "Sequencer Master Enabled", true));
    const auto defaultSteps = simulantfx::sequencer::makeWaveform(simulantfx::sequencer::Waveform::sine, false);
    for (int bank = 0; bank < simulantfx::sequencer::bankCount; ++bank)
    {
        const auto bankName = "SEQ " + juce::String(bank + 1);
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerEnabled", bank), 1), bankName + " Enabled", bank == 0));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerHostSync", bank), 1), bankName + " Host Sync", true));
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerRate", bank), 1), bankName + " Rate",
            juce::StringArray { "1/128", "1/64T", "1/64", "1/32T", "1/32",
                "1/16T", "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2T",
                "1/2", "1/1" }, 6));
        layout.push_back(std::make_unique<API>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerStart", bank), 1), bankName + " Start", 1,
            simulantfx::sequencer::stepCount - 1, 1));
        layout.push_back(std::make_unique<API>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerEnd", bank), 1), bankName + " End", 2,
            simulantfx::sequencer::stepCount, simulantfx::sequencer::stepCount));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerRangeLink", bank), 1),
            bankName + " Range Link", false));
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerDirection", bank), 1), bankName + " Direction",
            juce::StringArray { "Forward", "Bounce", "Reverse", "Played (Legacy)", "Random", "Once" },
            0));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerBipolar", bank), 1), bankName + " Bipolar", false));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerUnipolarNegative", bank), 1),
            bankName + " Unipolar Negative", false));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerAttack", bank), 1), bankName + " Attack",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
            targetDepthAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerRelease", bank), 1), bankName + " Release",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.0f,
            targetDepthAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerPeak", bank), 1), bankName + " Depth",
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
            sequencerDepthOffsetAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerMove", bank), 1), bankName + " Offset",
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.001f), 0.0f,
            sequencerDepthOffsetAttributes));
        for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
            layout.push_back(std::make_unique<APF>(
                juce::ParameterID(simulantfx::sequencer::stepParameterId(step, bank), 1),
                bankName + " Step " + juce::String(step + 1),
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.0001f), defaultSteps[static_cast<size_t>(step)]));

        juce::StringArray targetNames { "None" };
        for (const auto& target : simulantfx::sequencer::targets)
            targetNames.add(target.displayName);
        for (int slot = 0; slot < simulantfx::sequencer::targetSlotCount; ++slot)
        {
            layout.push_back(std::make_unique<APC>(
                juce::ParameterID(simulantfx::sequencer::targetParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1), targetNames, 0,
                juce::AudioParameterChoiceAttributes().withAutomatable(false)));
            layout.push_back(std::make_unique<APB>(
                juce::ParameterID(
                    simulantfx::sequencer::targetEnabledParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1) + " Enabled", true));
            layout.push_back(std::make_unique<APF>(
                juce::ParameterID(
                    simulantfx::sequencer::targetDepthParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1) + " Depth",
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f,
                targetDepthAttributes));
            layout.push_back(std::make_unique<APF>(
                juce::ParameterID(simulantfx::sequencer::targetPhaseParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1) + " Phase",
                juce::NormalisableRange<float>(0.0f, 1.0f, 1.0f / 360.0f), 0.0f,
                targetPhaseAttributes));
        }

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

    const auto gateTimeAttributes = juce::AudioParameterFloatAttributes()
        .withLabel("ms")
        .withStringFromValueFunction([](float value, int) { return juce::String(value, 1) + " ms"; })
        .withValueFromStringFunction([](const juce::String& text) { return text.getFloatValue(); });
    for (const auto* id : { "sequencerGateAttack", "sequencerGateRelease" })
        layout.push_back(std::make_unique<APF>(juce::ParameterID(id, 1),
            juce::String(id) == "sequencerGateAttack" ? "Gate Attack" : "Gate Release",
            juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 2.0f, gateTimeAttributes));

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
    combined.add(std::make_unique<APB>(juce::ParameterID("routing_parallel",1),"Routing Parallel",false));
    combined.add(std::make_unique<APB>(juce::ParameterID("routing_main",1),"Routing Main Output",true));
    for(std::size_t i=0;i<simulantfx::routing::count;++i)
    {
        const auto name=juce::String(simulantfx::modules::info[i].name)+" Sidechain ";
        combined.add(std::make_unique<APC>(juce::ParameterID(sidechainParameterId(i,"mode"),1),name+"Mode",sidechainChoices(i),0));
        const auto add=[&](const char* field,const char* label,float lo,float hi,float initial,float skew=1.0f)
        {
            combined.add(std::make_unique<APF>(juce::ParameterID(sidechainParameterId(i,field),1),name+label,
                 juce::NormalisableRange<float>(lo,hi,0.0f,skew),initial));
        };
        add("threshold","Threshold",-60.0f,0.0f,-18.0f);
        add("amount","Amount",0.0f,100.0f,100.0f);
        add("attack","Attack",0.1f,500.0f,1.0f,0.3f);
        add("release","Release",1.0f,2000.0f,70.0f,0.3f);
    }
    // Append rather than inserting among the existing host parameters.
    combined.add(std::make_unique<APC>(juce::ParameterID("transport_filterSlope",1),
        "TapeStop Filter Slope",juce::StringArray{"6 dB/oct","12 dB/oct","24 dB/oct"},0));
    for(int bank=0;bank<simulantfx::sequencer::bankCount;++bank)
    {
        const auto bankName=juce::String("Sequencer ")+juce::String(bank+1);
        combined.add(std::make_unique<APC>(
            juce::ParameterID(simulantfx::sequencer::bankId("sequencerDirectionMode", bank), 1), bankName + " Direction Mode",
            juce::StringArray { "Normal", "Env Played", "Env Step", "Played", "Step" }, 0));
    }
    // Envelope follower is independent of the three sequencer banks and Gate.
    const auto envFloat = [&](const char* id, const char* name, float lo, float hi, float interval, float def,
                              const char* unit, int decimals, bool skew)
    {
        auto range = juce::NormalisableRange<float>(lo, hi, interval);
        if (skew) range.setSkewForCentre(std::sqrt(lo * hi));
        const juce::String suffix(unit);
        auto attrs = juce::AudioParameterFloatAttributes().withLabel(suffix)
            .withStringFromValueFunction([suffix, decimals](float v, int) { return juce::String(v, v==0.0f?0:decimals) + suffix; })
            .withValueFromStringFunction([](const juce::String& text) { return text.getFloatValue(); });
        combined.add(std::make_unique<APF>(juce::ParameterID(id, 1), name, range, def, attrs));
    };
    envFloat("envSensitivity", "Envelope Sensitivity", -24, 24, 0.1f, 0, " dB", 1, false);
    envFloat("envAttack", "Envelope Attack", 1, 500, 0.1f, 10, " ms", 1, true);
    envFloat("envRelease", "Envelope Release", 1, 2000, 0.1f, 80, " ms", 1, true);
    envFloat("envHP", "Envelope Detection HP", 20, 20000, 1, 20, " Hz", 0, true);
    envFloat("envLP", "Envelope Detection LP", 20, 20000, 1, 20000, " Hz", 0, true);
    envFloat("envDepth", "Envelope Depth", -100, 100, 0.1f, 100, "%", 1, false);
    combined.add(std::make_unique<APB>(juce::ParameterID("envEnabled", 1), "Envelope On", false));
    combined.add(std::make_unique<APB>(juce::ParameterID("envExternal", 1), "Envelope External", false));
    juce::StringArray envTargetNames { "None" };
    for (int choice = 1; choice <= static_cast<int>(simulantfx::sequencer::targets.size()); ++choice)
        envTargetNames.add(simulantfx::sequencer::targetName(choice));
    for (int slot = 0; slot < simulantfx::envelope::slotCount; ++slot)
    {
        using namespace simulantfx::sequencer;
        combined.add(std::make_unique<APC>(juce::ParameterID(envTargetId(slot), 1),
            "Envelope Target " + juce::String(slot+1), envTargetNames, 0,
            juce::AudioParameterChoiceAttributes().withAutomatable(false)));
        combined.add(std::make_unique<APB>(juce::ParameterID(envTargetEnabledId(slot), 1),
            "Envelope Target " + juce::String(slot+1) + " Enabled", true));
        combined.add(std::make_unique<APF>(juce::ParameterID(envTargetDepthId(slot), 1),
            "Envelope Target " + juce::String(slot+1) + " Depth",
            juce::NormalisableRange<float>(0, 1, 0.0005f), 1.0f,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction([](float v, int) { return juce::String(v*200.0f-100.0f, v==0.5f?0:1)+"%"; })
                .withValueFromStringFunction([](const juce::String& v) { return (v.getFloatValue()+100.0f)/200.0f; })));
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
    routingParallel=bind("routing_parallel");
    routingMain=bind("routing_main");
    for(std::size_t i=0;i<sidechainParameters.size();++i)
        sidechainParameters[i]={bind(sidechainParameterId(i,"mode")),bind(sidechainParameterId(i,"threshold")),
            bind(sidechainParameterId(i,"amount")),bind(sidechainParameterId(i,"attack")),bind(sidechainParameterId(i,"release"))};
    raw.mix = bind(ParameterIds::mix);
    raw.output = bind(ParameterIds::output);
    raw.bypass = bind(ParameterIds::bypass);
    masterSequencerEnabled = bind("sequencerMasterEnabled");
    for (int bank = 0; bank < simulantfx::sequencer::bankCount; ++bank)
    {
        auto& bankRaw = bank == 0 ? raw : extraBanks[static_cast<size_t>(bank - 1)];
        bankRaw.sequencerEnabled = bind(simulantfx::sequencer::bankId("sequencerEnabled", bank));
        bankRaw.sequencerHostSync = bind(simulantfx::sequencer::bankId("sequencerHostSync", bank));
        bankRaw.sequencerRate = bind(simulantfx::sequencer::bankId("sequencerRate", bank));
        bankRaw.sequencerStart = bind(simulantfx::sequencer::bankId("sequencerStart", bank));
        bankRaw.sequencerEnd = bind(simulantfx::sequencer::bankId("sequencerEnd", bank));
        bankRaw.sequencerDirection = bind(simulantfx::sequencer::bankId("sequencerDirection", bank));
        bankRaw.sequencerDirectionMode = bind(simulantfx::sequencer::bankId("sequencerDirectionMode", bank));
        bankRaw.sequencerBipolar = bind(simulantfx::sequencer::bankId("sequencerBipolar", bank));
        bankRaw.sequencerUnipolarNegative = bind(simulantfx::sequencer::bankId("sequencerUnipolarNegative", bank));
        bankRaw.sequencerAttack = bind(simulantfx::sequencer::bankId("sequencerAttack", bank));
        bankRaw.sequencerRelease = bind(simulantfx::sequencer::bankId("sequencerRelease", bank));
        bankRaw.sequencerPeak = bind(simulantfx::sequencer::bankId("sequencerPeak", bank));
        bankRaw.sequencerMove = bind(simulantfx::sequencer::bankId("sequencerMove", bank));
        for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
        {
            const auto index = static_cast<size_t>(step);
            bankRaw.sequencerSteps[index] = bind(
                simulantfx::sequencer::stepParameterId(step, bank));
        }
        for (int slot = 0; slot < simulantfx::sequencer::targetSlotCount; ++slot)
        {
            const auto index = static_cast<size_t>(slot);
            bankRaw.sequencerTargets[index] = bind(
                simulantfx::sequencer::targetParameterId(slot, bank));
            bankRaw.sequencerTargetEnabled[index] = bind(
                simulantfx::sequencer::targetEnabledParameterId(slot, bank));
            bankRaw.sequencerTargetDepth[index] = bind(
                simulantfx::sequencer::targetDepthParameterId(slot, bank));
            bankRaw.sequencerTargetPhase[index] = bind(simulantfx::sequencer::targetPhaseParameterId(slot, bank));
        }
    }
    raw.sequencerGateShortLength = bind("sequencerGateShortLength");
    raw.sequencerGateLongLength = bind("sequencerGateLongLength");
    raw.sequencerGateAttack = bind("sequencerGateAttack");
    raw.sequencerGateRelease = bind("sequencerGateRelease");
    raw.sequencerGateMode = bind("sequencerGateMode");
    for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
        raw.sequencerGateSteps[static_cast<size_t>(step)] = bind(simulantfx::sequencer::gateStepParameterId(step));
    const std::array<const char*, 8> envIds { "envSensitivity","envAttack","envRelease","envHP","envLP","envDepth","envEnabled","envExternal" };
    for (size_t i=0; i<envIds.size(); ++i) envControls[i] = bind(envIds[i]);
    for (int i=0; i<simulantfx::envelope::slotCount; ++i)
    {
        envChoices[static_cast<size_t>(i)] = bind(simulantfx::sequencer::envTargetId(i));
        envDepths[static_cast<size_t>(i)] = bind(simulantfx::sequencer::envTargetDepthId(i));
        envEnabledSlots[static_cast<size_t>(i)] = bind(simulantfx::sequencer::envTargetEnabledId(i));
    }
    for (size_t target = 0; target < simulantfx::sequencer::targets.size(); ++target)
    {
        const auto& info = simulantfx::sequencer::targets[target];
        auto* parameter = parameters.getParameter(info.parameterId);
        sequencerTargetParameters[target] = parameter;
        using Response = simulantfx::sequencer::TargetResponse;
        const bool mirrored = info.response == Response::mirrored ||
            (info.response == Response::automatic &&
                (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr ||
                 dynamic_cast<juce::AudioParameterChoice*>(parameter) != nullptr));
        // Cache the legal number of states once, outside the audio callback.
        // Explicit float-backed radio selectors have a linear integer range.
        if (mirrored && parameter != nullptr)
        {
            if (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr)
                sequencerSelectorChoiceCounts[target] = 2;
            else if (dynamic_cast<juce::AudioParameterChoice*>(parameter) != nullptr)
                sequencerSelectorChoiceCounts[target] = parameter->getNumSteps();
            else
            {
                const auto& range = parameter->getNormalisableRange();
                sequencerSelectorChoiceCounts[target] = range.interval > 0.0f
                    ? juce::jmax(1, juce::roundToInt((range.end-range.start)/range.interval)+1) : 0;
            }
        }
    }
}

float SimulantAudioProcessor::load(const std::atomic<float>* value) noexcept
{
    const float loaded = value != nullptr
        ? value->load(std::memory_order_relaxed) : 0.0f;
    return std::isfinite(loaded) ? loaded : 0.0f;
}

simulantfx::sequencer::TargetLayout SimulantAudioProcessor::sequencerTargetLayout() const noexcept
{
    simulantfx::sequencer::TargetLayout layout;
    for (int bank = 0; bank < simulantfx::sequencer::bankCount; ++bank)
    {
        const auto& bankRaw = bankPointers(bank);
        for (size_t slot = 0; slot < bankRaw.sequencerTargets.size(); ++slot)
            layout.choices[static_cast<size_t>(bank)][slot] = juce::roundToInt(load(bankRaw.sequencerTargets[slot]));
    }
    return layout;
}

bool SimulantAudioProcessor::validateSequencerTargetState(const juce::ValueTree& state)
{
    using namespace simulantfx::sequencer;
    TargetLayout layout;
    for (int bank = 0; bank < bankCount; ++bank)
        for (int slot = 0; slot < targetSlotCount; ++slot)
        {
            const auto id = targetParameterId(slot, bank);
            int matches = 0;
            for (int i = 0; i < state.getNumChildren(); ++i)
            {
                const auto child = state.getChild(i);
                if (child.getProperty("id").toString() != id) continue;
                if (++matches != 1 || !child.hasProperty("value")) return false;
                const auto valueText = child.getProperty("value").toString();
                const auto* begin = valueText.toRawUTF8();
                const auto* end = begin + valueText.getNumBytesAsUTF8();
                double value = 0.0;
                const auto parsed = std::from_chars(begin, end, value);
                if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(value) || value < 0.0
                    || value > static_cast<double>(targets.size()) || std::floor(value) != value) return false;
                layout.choices[static_cast<size_t>(bank)][static_cast<size_t>(slot)] = static_cast<int>(value);
            }
            if (matches != 1) return false;
        }
    if (!layout.valid()) return false;
    std::array<bool, targets.size()+1> envOwned {};
    for (int slot=0; slot<simulantfx::envelope::slotCount; ++slot)
    {
        int matches=0;
        for (int i=0; i<state.getNumChildren(); ++i)
        {
            const auto field=state.getChild(i);
            if (field.getProperty("id").toString()!=envTargetId(slot)) continue;
            double value=0;
            if (++matches != 1 || !dca::presetState::number(field.getProperty("value"), value)
                || value<0 || value>static_cast<double>(targets.size()) || std::floor(value)!=value) return false;
            const int choice=static_cast<int>(value);
            if (choice!=0 && (!isEnvelopeDestination(choice) || envOwned[static_cast<size_t>(choice)])) return false;
            envOwned[static_cast<size_t>(choice)]=true;
        }
        if (matches != 1) return false;
    }
    return true;
}

int SimulantAudioProcessor::assignedSequencerBank(int targetChoice) const noexcept
{
    if (!simulantfx::sequencer::TargetLayout::validChoice(targetChoice)) return -1;
    // Label colour follows ownership, not enabled state.
    for (int bank = 0; bank < simulantfx::sequencer::bankCount; ++bank)
        for (auto* choice : bankPointers(bank).sequencerTargets)
            if (juce::roundToInt(load(choice)) == targetChoice) return bank;
    return -1;
}

dca::targetOwnership::DropPlan SimulantAudioProcessor::planSequencerTargetDrop(int choice, int bank) const noexcept
{
    return sequencerTargetLayout().plan(choice, bank);
}

void SimulantAudioProcessor::setSequencerTargetValue(const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter(id))
    {
        const auto normalised = parameter->convertTo0to1(value);
        if (parameter->getValue() == normalised) return;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(normalised);
        parameter->endChangeGesture();
    }
}

bool SimulantAudioProcessor::commitSequencerTargetDrop(int choice, int bank, dca::targetOwnership::Location expectedOwner)
{
    using namespace simulantfx::sequencer;
    using dca::targetOwnership::DropKind;
    {
        const juce::ScopedLock lock(midiStateLock);
        // Recheck ownership and capacity after the asynchronous confirmation.
        const auto plan = sequencerTargetLayout().plan(choice, bank);
        if (!(plan.source == expectedOwner)) return false;
        if (plan.kind == DropKind::unchanged) return true;
        if (plan.kind != DropKind::add && plan.kind != DropKind::move) return false;
        const int slot = plan.destination.slot;
        if (plan.kind == DropKind::move)
        {
            const auto& source = bankPointers(plan.source.bank);
            const auto index = static_cast<size_t>(plan.source.slot);
            const auto depth = load(source.sequencerTargetDepth[index]);
            const auto phase = load(source.sequencerTargetPhase[index]);
            const auto enabled = load(source.sequencerTargetEnabled[index]);
            // Clear source before publishing destination; no duplicate exists during the edit.
            setSequencerTargetValue(targetParameterId(plan.source.slot, plan.source.bank), 0.0f);
            setSequencerTargetValue(targetDepthParameterId(slot, bank), depth);
            setSequencerTargetValue(targetPhaseParameterId(slot, bank), phase);
            setSequencerTargetValue(targetEnabledParameterId(slot, bank), enabled);
        }
        else
        {
            // A newly assigned target starts at full depth; only a Move
            // carries the previous target's customised depth and phase.
            setSequencerTargetValue(targetDepthParameterId(slot, bank), 1.0f);
            setSequencerTargetValue(targetPhaseParameterId(slot, bank), 0.0f);
            setSequencerTargetValue(targetEnabledParameterId(slot, bank), 1.0f);
        }
        setSequencerTargetValue(targetParameterId(slot, bank), static_cast<float>(choice));
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    return true;
}

void SimulantAudioProcessor::removeSequencerTarget(int bank, int slot)
{
    using namespace simulantfx::sequencer;
    if (!juce::isPositiveAndBelow(bank, bankCount) || !juce::isPositiveAndBelow(slot, targetSlotCount)) return;
    {
        const juce::ScopedLock lock(midiStateLock);
        setSequencerTargetValue(targetParameterId(slot, bank), 0.0f);
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

void SimulantAudioProcessor::randomiseSequencerTargets(int bank)
{
    using namespace simulantfx::sequencer;
    if (!juce::isPositiveAndBelow(bank, bankCount)) return;
    {
        const juce::ScopedLock lock(midiStateLock);
        const auto layout = sequencerTargetLayout();
        if (!layout.valid()) return;
        juce::Random random;
        const auto replacement = layout.randomBank(bank, [&random](int count) { return random.nextInt(count); });
        // Clear the whole edited bank before reassigning, so slot permutations cannot duplicate targets.
        for (int slot = 0; slot < targetSlotCount; ++slot)
            setSequencerTargetValue(targetParameterId(slot, bank), 0.0f);
        for (int slot = 0; slot < targetSlotCount; ++slot)
        {
            setSequencerTargetValue(targetEnabledParameterId(slot, bank), random.nextBool() ? 1.0f : 0.0f);
            setSequencerTargetValue(targetDepthParameterId(slot, bank), random.nextFloat());
            setSequencerTargetValue(targetParameterId(slot, bank), static_cast<float>(replacement[static_cast<size_t>(slot)]));
        }
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

SimulantAudioProcessor::TargetHighlights SimulantAudioProcessor::getTargetHighlights() const noexcept
{
    using namespace simulantfx::sequencer;
    TargetHighlights result;
    result.sequencerOwners = sequencerTargetLayout().owners();
    for (auto* target : envChoices)
    {
        const auto choice = juce::roundToInt(load(target));
        if (isEnvelopeDestination(choice))
            result.envelopeOwners[static_cast<size_t>(canonicalTargetChoice(choice))] = true;
    }
    return result;
}

bool SimulantAudioProcessor::isEnvelopeTargetAssigned(int choice) const noexcept
{
    using namespace simulantfx::sequencer;
    if (!isEnvelopeDestination(choice)) return false;
    const int canonical=canonicalTargetChoice(choice);
    for (auto* target : envChoices)
        if (canonicalTargetChoice(juce::roundToInt(load(target)))==canonical) return true;
    return false;
}

bool SimulantAudioProcessor::addEnvelopeTarget(int choice)
{
    using namespace simulantfx::sequencer;
    const juce::ScopedLock lock(midiStateLock);
    if (!isEnvelopeDestination(choice) || isEnvelopeTargetAssigned(choice)) return false;
    for (int slot=0;slot<simulantfx::envelope::slotCount;++slot)
        if (load(envChoices[static_cast<size_t>(slot)])==0)
        {
            setSequencerTargetValue(envTargetDepthId(slot),1);
            setSequencerTargetValue(envTargetEnabledId(slot),1);
            setSequencerTargetValue(envTargetId(slot),static_cast<float>(choice));
            updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
            return true;
        }
    return false;
}

void SimulantAudioProcessor::removeEnvelopeTarget(int slot)
{
    if (slot<0 || slot>=simulantfx::envelope::slotCount) return;
    {
        const juce::ScopedLock lock(midiStateLock);
        setSequencerTargetValue(simulantfx::sequencer::envTargetId(slot),0);
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

std::array<std::uint32_t, simulantfx::envelope::historySize> SimulantAudioProcessor::envelopeDisplay() const noexcept
{
    std::array<std::uint32_t, simulantfx::envelope::historySize> result {};
    if (!isEnvelopeEffective()) return result;
    auto write=envHistoryWrite.load(std::memory_order_acquire);
    for (size_t i=0;i<result.size();++i)
        result[i]=envHistory[(write+i)%result.size()].load(std::memory_order_relaxed);
    return result;
}

bool SimulantAudioProcessor::isSequencerTargetAssigned(int targetChoice) const noexcept
{ return assignedSequencerBank(targetChoice) >= 0; }
float SimulantAudioProcessor::applySequencerFrames(int targetChoice, float baseValue,
    const std::array<simulantfx::sequencer::ModulationFrame, simulantfx::sequencer::bankCount>& frames) const noexcept
{
    if (targetChoice <= 0 || targetChoice > static_cast<int>(sequencerTargetParameters.size())) return baseValue;
    auto* parameter = sequencerTargetParameters[static_cast<size_t>(targetChoice - 1)];
    if (parameter == nullptr) return baseValue;
    const int frameChoice = simulantfx::sequencer::canonicalTargetChoice(targetChoice);
    bool assigned = false;
    for (const auto& frame : frames) assigned = assigned || frame[static_cast<size_t>(frameChoice)].assigned;
    auto& animated = sequencerAnimatedNormalised[static_cast<size_t>(targetChoice - 1)];
    const float envAmount = envAmounts[static_cast<size_t>(frameChoice)];
    const bool envAssigned = envAmount != 0.0f;
    if (!assigned && !envAssigned) { animated.store(-1.0f, std::memory_order_relaxed); return baseValue; }
    // SLICE is a continuous modulation target in duration order, not in
    // append-only choice-index order. Convert the result back to its stable ID.
    if (targetChoice == simulantfx::sequencer::transportTargetChoice(11))
    {
        namespace tt = simulantfx::transportTiming;
        constexpr const auto& order = simulantfx::stopPerformance::sliceOrder;
        constexpr auto last = static_cast<float>(order.size()-1);
        const float base = static_cast<float>(tt::rankOfIndex(order,juce::roundToInt(baseValue)))/last;
        float value = simulantfx::sequencer::combineModulation(base,frames,targetChoice,0);
        if(envAssigned) value=simulantfx::envelope::modulate(value,envBlockLevel,envAmount);
        const float actual = static_cast<float>(tt::indexAtRank(order,juce::roundToInt(value*last)));
        animated.store(parameter->convertTo0to1(actual),std::memory_order_relaxed);
        return actual;
    }
    const float base = juce::jlimit(0.0f, 1.0f, parameter->convertTo0to1(baseValue));
    const int selectorChoiceCount = sequencerSelectorChoiceCounts[static_cast<size_t>(targetChoice - 1)];
    float value = targetChoice == simulantfx::sequencer::bypassTargetChoice
        ? simulantfx::sequencer::combineBypassAsPower(base, frames)
        : simulantfx::sequencer::combineModulation(base, frames, frameChoice, selectorChoiceCount);
    if (envAssigned)
    {
        if (selectorChoiceCount == 0)
            value = simulantfx::envelope::modulate(value,envBlockLevel,envAmount);
        else if (std::abs(envAmount)>=0.5f)
        {
            const bool on=(envBlockLevel>=0.5f)==(envAmount>0.0f);
            value=(on != (targetChoice==simulantfx::sequencer::bypassTargetChoice)) ? 1.0f : 0.0f;
        }
    }
    const float actual = parameter->convertFrom0to1(value);
    animated.store(selectorChoiceCount > 0 ? parameter->convertTo0to1(actual) : value, std::memory_order_relaxed);
    return actual;
}
std::optional<float> SimulantAudioProcessor::getSequencerAnimatedNormalised(const juce::String& parameterId) const noexcept
{
    return getSequencerAnimatedNormalised(simulantfx::sequencer::targetChoiceForParameter(parameterId));
}

std::optional<float> SimulantAudioProcessor::getSequencerAnimatedNormalised(int choice) const noexcept
{
    if (choice <= 0 || choice > static_cast<int>(sequencerAnimatedNormalised.size())) return std::nullopt;
    // Most controls are not modulated. Avoid ownership scans for those
    // whose audio-thread animation snapshot is already inactive.
    const float value = sequencerAnimatedNormalised[static_cast<size_t>(choice - 1)].load(std::memory_order_relaxed);
    if (!std::isfinite(value) || value < 0.0f) return std::nullopt;
    if ((!(load(masterSequencerEnabled) >= 0.5f && isSequencerTargetAssigned(choice))
            && !(isEnvelopeEffective() && isEnvelopeTargetAssigned(choice)))
        || lastCallbackWasBypassed.load(std::memory_order_relaxed)) return std::nullopt;
    const auto lastCallback = lastProcessBlockMs.load(std::memory_order_relaxed);
    if (lastCallback == 0 || juce::Time::getMillisecondCounter() - lastCallback > 250u) return std::nullopt;
    return juce::jlimit(0.0f, 1.0f, value);
}

bool SimulantAudioProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    if(input!=output || (output!=juce::AudioChannelSet::mono() && output!=juce::AudioChannelSet::stereo())) return false;
    if(layouts.inputBuses.size()!=2 || layouts.outputBuses.size()!=static_cast<int>(simulantfx::routing::count)+1) return false;
    const auto sc=layouts.inputBuses[1];
    if(!sc.isDisabled() && sc!=juce::AudioChannelSet::mono() && sc!=juce::AudioChannelSet::stereo()) return false;
    for(int i=1;i<layouts.outputBuses.size();++i)
        if(!layouts.outputBuses[i].isDisabled() && layouts.outputBuses[i]!=juce::AudioChannelSet::stereo()) return false;
    return true;
}

void SimulantAudioProcessor::resetEnvelopeState() noexcept
{
    envDetector.reset();
    envTriggerEdges.reset();
    envCoefficientSettings.fill(-1000.0f);
    envAmounts.fill(0);
    envBlockLevel=0;
    envWasActive=false;
    envEffective.store(false,std::memory_order_relaxed);
    envExternalSelected.store(load(envControls[7])>=0.5f,std::memory_order_relaxed);
    envHistoryCounter=0;
    envDetectedPeak=0;
    for(auto& cell:envHistory) cell.store(0,std::memory_order_relaxed);
    envHistoryWrite.store(0,std::memory_order_release);
}

void SimulantAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    displayBpm.store(120.0f, std::memory_order_relaxed);
    playbackActions.store(0, std::memory_order_relaxed);
    transport.prepareToPlay(sampleRate, getMainBusNumInputChannels());
    transportScratch.setSize(channelCount, juce::jmax(1, samplesPerBlock));
    routingScratch.setSize(channelCount, transportScratch.getNumSamples());
    sidechainScratch.setSize(2,transportScratch.getNumSamples());
    parallelScratch.setSize(2,transportScratch.getNumSamples());
    moduleFadeScratch.resize(static_cast<std::size_t>(transportScratch.getNumSamples()));
    parallelWeightScratch.resize(moduleFadeScratch.size());
    sidechainEnvelopeScratch.resize(moduleFadeScratch.size());
    for(auto& detector:sidechainDetectors) detector.reset();
    transportGateScratch.resize(static_cast<size_t>(transportScratch.getNumSamples()));
    currentSampleRate = juce::jmax(1.0, sampleRate);
    routingTransition.reset(requestedRouting.load(std::memory_order_relaxed),
                            juce::jmax(1, juce::roundToInt(currentSampleRate * smoothingSeconds)), isRoutingParallel());
    const auto resetSmoother = [this](LinearSmoother& smoother, float value)
    {
        smoother.reset(currentSampleRate, smoothingSeconds);
        smoother.setCurrentAndTargetValue(value);
    };
    resetSmoother(routingMainFade,load(routingMain)>=.5f?1.0f:0.0f);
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
    bankClocks = {}; midiPhrases.reset(); resetEnvelopeState();
    previousFrames = {};
    sequencerGateEnvelopes.reset();
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
    for (auto& value : sequencerAnimatedNormalised) value.store(-1.0f, std::memory_order_relaxed);
}

void SimulantAudioProcessor::releaseResources()
{
    dynamicsHistory.clear();
    for (auto& history : mediaHistories) history.clear();
    vinylDisplayWord.store(0, std::memory_order_relaxed);
    previousFrames = {};
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
    for (auto& value : sequencerAnimatedNormalised) value.store(-1.0f, std::memory_order_relaxed);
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
    lastCallbackWasBypassed.store(true,std::memory_order_relaxed);
    if(envWasActive) resetEnvelopeState(); else envTriggerEdges.reset();
    bankClocks={}; midiPhrases.reset();
    lastProcessBlockMs.store(juce::Time::getMillisecondCounter(),std::memory_order_relaxed);
    captureMidiCC(midi);
    previousFrames = {};
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
    for (auto& value : sequencerAnimatedNormalised) value.store(-1.0f, std::memory_order_relaxed);
    juce::AudioProcessor::processBlockBypassed(buffer, midi);
    for(int bus=1;bus<getBusCount(false);++bus)
        if(getBus(false,bus)->isEnabled()) getBusBuffer(buffer,false,bus).clear();
}

void SimulantAudioProcessor::processBlock(
    juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    captureMidiCC(midi);
    juce::ScopedNoDenormals noDenormals;
    const int sampleCount = buffer.getNumSamples();
    auto mainBus=getBusBuffer(buffer,false,0);
    const int activeChannels=juce::jmin(channelCount,mainBus.getNumChannels());
    auto sideBus=getBusBuffer(buffer,true,1);
    const bool hasSC=sideBus.getNumChannels()>0;
    sidechainAvailable.store(hasSC,std::memory_order_relaxed);
    namespace sc=simulantfx::sidechain;
    std::array<sc::Settings,simulantfx::routing::count> scSettings{};
    std::array<std::array<float*,2>,simulantfx::routing::count> aux{};
    bool anyAux=false, anySC=false;
    for(std::size_t j=0;j<aux.size();++j)
    {
        if(getBus(false,static_cast<int>(j)+1)->isEnabled())
        {
            auto bus=getBusBuffer(buffer,false,static_cast<int>(j)+1);
            if(bus.getNumChannels()==2) { aux[j]={bus.getWritePointer(0),bus.getWritePointer(1)}; anyAux=true; }
        }
        const auto& p=sidechainParameters[j];
        auto& cfg=scSettings[j];
        cfg.mode=hasSC?juce::roundToInt(load(p.mode)):0;
        if(cfg.mode!=0)
        {
            anySC=true;
            cfg.threshold=juce::Decibels::decibelsToGain(load(p.threshold));
            cfg.amount=load(p.amount)*.01f;
            cfg.attackPole=sc::coefficient(currentSampleRate,load(p.attack));
            cfg.releasePole=sc::coefficient(currentSampleRate,load(p.release));
        }
        else sidechainDetectors[j].reset();
    }
    routingMainFade.setTargetValue(load(routingMain)>=.5f?1.0f:0.0f);
    if (sampleCount <= 0 || activeChannels <= 0)
        return;

    using namespace simulantfx::sequencer;
    using dca::sequencerTrigger::Mode;
    using dca::sequencerTrigger::isStep;
    using dca::sequencerTrigger::isPlayed;
    using dca::sequencerTrigger::usesEnvelope;
    lastProcessBlockMs.store(juce::Time::getMillisecondCounter(),std::memory_order_relaxed);
    lastCallbackWasBypassed.store(false,std::memory_order_relaxed);
    if(pendingEnvelopeReset.exchange(false,std::memory_order_acq_rel)){resetEnvelopeState(); bankClocks={}; midiPhrases.reset(); previousFrames={};}
    const bool midiInitiallyHeld = midiPhrases.held>0;
    int midiRises=0, lastPhraseOffset=0, lastNoteOffset=-1, lastReleaseOffset=sampleCount;
    for (const auto metadata : midi)
    {
        const auto message=metadata.getMessage();
        const int offset=juce::jlimit(0,sampleCount-1,metadata.samplePosition);
        if(message.isNoteOn())
        {
            lastNoteOffset=offset;
            if(midiPhrases.noteOn(message.getChannel(),message.getNoteNumber()))
            { ++midiRises; lastPhraseOffset=offset; lastReleaseOffset=sampleCount; }
        }
        else if(message.isNoteOff() || message.isAllNotesOff() || message.isAllSoundOff())
        {
            const bool wasHeld=midiPhrases.held>0;
            if(message.isNoteOff()) midiPhrases.noteOff(message.getChannel(),message.getNoteNumber());
            else midiPhrases.allOff(message.getChannel());
            if(wasHeld && midiPhrases.held==0) lastReleaseOffset=offset;
        }
    }
    // Detector runs after current sequencer frames: consume the previous
    // callback's complete envelope-edge summary to avoid a modulation cycle.
    const int envRises=envTriggerEdges.rises;
    const bool envelopeHigh=envTriggerEdges.high;
    const bool masterEnabled = load(masterSequencerEnabled) >= 0.5f;
    const int gateMode = juce::jlimit(
        0, 3, juce::roundToInt(load(raw.sequencerGateMode)));
    const bool gateEnabled = gateMode != 3;
    struct GateClock { bool enabled=false, once=false, running=false, stepped=false; double phase=0.0, increment=0.0, stepBase=0.0; int length=32, first=0, last=31, from=0, until=0; Direction direction=Direction::loop; } gateClock;
    juce::Optional<juce::AudioPlayHead::PositionInfo> sharedHostPosition;
    double sharedBpm=120.0;
    std::array<int, bankCount> displaySteps { -1, -1, -1 };
    // Snapshot all slot choices once per block, including disabled banks/targets.
    // Even if a host writes a structural choice directly, only one owner may modulate.
    const auto targetLayout = masterEnabled ? sequencerTargetLayout() : TargetLayout {};
    const auto owners = targetLayout.owners();
    auto priorFrames = previousFrames;
    for (int bank = 0; bank < bankCount; ++bank)
        if (!masterEnabled || load(bankPointers(bank).sequencerEnabled) < 0.5f) priorFrames[static_cast<size_t>(bank)] = {};
    // Discard a previous-block modulation sample if its target has moved or been removed.
    for (int bank = 0; bank < bankCount; ++bank)
        for (size_t choice = 1; choice < owners.size(); ++choice)
            if (priorFrames[static_cast<size_t>(bank)][choice].assigned && owners[choice].bank != bank)
                priorFrames[static_cast<size_t>(bank)][choice] = {};
    std::array<ModulationFrame, bankCount> frames {};
    std::array<bool, targets.size()+1> hardTargets {};
    for (int bank = 0; bank < bankCount; ++bank)
    {
        const auto& bankRaw = bankPointers(bank);
        auto& clock = bankClocks[static_cast<size_t>(bank)];
        const bool sequenceEnabled = masterEnabled && load(bankRaw.sequencerEnabled) >= 0.5f;
        // Bank 1 supplies the shared Gate clock even with modulation disabled.
        const bool clockEnabled = sequenceEnabled || (bank == 0 && gateEnabled);
        if (!clockEnabled)
        {
            clock.suspend();
            continue;
        }
        const bool hostSync=load(bankRaw.sequencerHostSync)>=0.5f;
        auto direction=static_cast<Direction>(juce::jlimit(0,5,juce::roundToInt(load(bankRaw.sequencerDirection))));
        auto mode=static_cast<Mode>(juce::jlimit(0,4,juce::roundToInt(load(bankRaw.sequencerDirectionMode))));
        if(direction==Direction::played)
        {
            // Legacy host automation can still address the reserved old index.
            direction=Direction::loop;
            if(mode==Mode::normal) mode=Mode::played;
        }
        const bool changed=clock.select(mode,static_cast<int>(direction));
        const bool onceMode=direction==Direction::once;
        const bool stepMode=isStep(mode);
        const bool playedMode=isPlayed(mode);
        const bool envMode=usesEnvelope(mode);
        juce::Optional<juce::AudioPlayHead::PositionInfo> hostPosition;
        if(hostSync)
            if(auto* playhead=getPlayHead()) hostPosition=playhead->getPosition();
        double bpm=120.0;
        if(hostPosition.hasValue())
            if(const auto hostBpm=hostPosition->getBpm())
                if(std::isfinite(*hostBpm) && *hostBpm>0.0) bpm=juce::jlimit(10.0,1000.0,*hostBpm);
        if(hostPosition.hasValue()&&!sharedHostPosition.hasValue()){sharedHostPosition=hostPosition;sharedBpm=bpm;}
        const bool sourceHigh=envMode?envelopeHigh:midiPhrases.held>0;
        const int rises=envMode?envRises:midiRises;
        const int triggerOffset=envMode?0:lastPhraseOffset;
        const bool phraseTriggered=playedMode && (rises>0 || (changed && sourceHigh));
        const bool normalOnceTriggered=mode==Mode::normal && onceMode && lastNoteOffset>=0;
        if(normalOnceTriggered || phraseTriggered) clock.onceRunning=true;
        if(!onceMode) clock.onceRunning=false;
        const auto previousTick=clock.stepTick;
        const double previousElapsed=clock.stepElapsed;
        if(stepMode) clock.advanceSteps(rises);
        const bool playedDuring=sourceHigh || (!envMode && (midiInitiallyHeld || rises>0))
            || (envMode && rises>0);
        const bool clockRunning=stepMode ? clock.stepTick>=0
            : playedMode ? playedDuring && (!onceMode || clock.onceRunning)
            : !onceMode || clock.onceRunning;
        clock.sourceHeld=sourceHigh;

        std::array<float, simulantfx::sequencer::stepCount> steps {};
        const bool bipolar = sequenceEnabled && load(bankRaw.sequencerBipolar) >= 0.5f;
        const bool unipolarNegative = sequenceEnabled && ! bipolar
            && load(bankRaw.sequencerUnipolarNegative) >= 0.5f;
        const bool sequenceModulating = sequenceEnabled && clockRunning;
        const auto modulatedPrevious = [this, bank, sequenceModulating, &priorFrames](int target, const std::atomic<float>* parameter)
        {
            const float base = load(parameter);
            return sequenceModulating ? applySequencerFrames(simulantfx::sequencer::bankControlChoice(target, bank), base, priorFrames) : base;
        };
        if (sequenceEnabled)
        {
            float sequenceMinimum = 1.0f;
            float sequenceMaximum = 0.0f;
            for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
            {
                const auto index = static_cast<size_t>(step);
                steps[index] = juce::jlimit(
                    0.0f, 1.0f, load(bankRaw.sequencerSteps[index]));
                sequenceMinimum = juce::jmin(sequenceMinimum, steps[index]);
                sequenceMaximum = juce::jmax(sequenceMaximum, steps[index]);
            }
            const float peak = juce::jlimit(-1.0f, 1.0f, modulatedPrevious(
                simulantfx::sequencer::sequencerDepthTargetChoice, bankRaw.sequencerPeak));
            const float move = juce::jlimit(-1.0f, 1.0f, modulatedPrevious(
                simulantfx::sequencer::sequencerOffsetTargetChoice, bankRaw.sequencerMove));
            if (std::abs(peak) > 0.000001f || std::abs(move) > 0.000001f)
                for (auto& value : steps)
                    value = simulantfx::sequencer::applyDepthOffset(
                        value, sequenceMinimum, sequenceMaximum,
                        peak, move, bipolar);
        }

        const int rate = juce::jlimit(
            0, simulantfx::sequencer::rateChoiceCount - 1,
            static_cast<int>(std::lround(load(bankRaw.sequencerRate))));
        const double beatsPerStep = simulantfx::sequencer::beatsForRate(rate);
        const double phaseIncrement = bpm / (
            60.0 * beatsPerStep * currentSampleRate);
        if(normalOnceTriggered || phraseTriggered)
            clock.freePhase=-static_cast<double>(normalOnceTriggered?lastNoteOffset:triggerOffset)*phaseIncrement;
        double clockPhaseAtBlockStart=clock.freePhase;
        double sequencePhase=clock.freePhase+0.5*static_cast<double>(sampleCount)*phaseIncrement;
        int activeFrom=0, activeUntil=sampleCount;
        if(playedMode)
        {
            if(phraseTriggered) activeFrom=triggerOffset;
            if(!envMode && !sourceHigh) activeUntil=lastReleaseOffset;
            if(activeUntil>activeFrom)
                sequencePhase=clock.freePhase+0.5*static_cast<double>(activeFrom+activeUntil)*phaseIncrement;
        }
        if(mode==Mode::normal && hostSync && !onceMode && hostPosition.hasValue())
            if(const auto ppq=hostPosition->getPpqPosition())
                if(std::isfinite(*ppq)){sequencePhase=*ppq/beatsPerStep; clockPhaseAtBlockStart=sequencePhase;}
        if(clockRunning && !stepMode)
            clock.freePhase+=static_cast<double>(playedMode?activeUntil:sampleCount)*phaseIncrement;
        if(!onceMode && clock.freePhase>1048576.0)
            clock.freePhase=std::fmod(clock.freePhase,static_cast<double>(stepCount*8));

        const int firstStep = juce::jlimit(
            1, simulantfx::sequencer::stepCount - 1,
            static_cast<int>(std::lround(modulatedPrevious(
                simulantfx::sequencer::sequencerStartTargetChoice,
                bankRaw.sequencerStart)))) - 1;
        const int lastStep = juce::jlimit(
            firstStep + 2, simulantfx::sequencer::stepCount,
            static_cast<int>(std::lround(modulatedPrevious(
                simulantfx::sequencer::sequencerEndTargetChoice,
                bankRaw.sequencerEnd)))) - 1;
        const float attack = juce::jlimit(0.0f, 1.0f, modulatedPrevious(
            simulantfx::sequencer::sequencerAttackTargetChoice, bankRaw.sequencerAttack));
        const float release = juce::jlimit(0.0f, 1.0f, modulatedPrevious(
            simulantfx::sequencer::sequencerReleaseTargetChoice,
            bankRaw.sequencerRelease));
        const int onceLength = lastStep - firstStep + 1;
        double stepBase=0.0;
        if(stepMode && clock.stepTick>=0)
        {
            const int cycle=direction==Direction::bounce?2*(onceLength-1):direction==Direction::random?8*onceLength:onceLength;
            clock.constrainStep(onceLength,cycle,onceMode);
            const bool finishedOnce=onceMode && previousTick>=onceLength-1;
            if(finishedOnce) clock.stepElapsed=previousElapsed;
            stepBase=static_cast<double>(clock.stepTick);
            sequencePhase=stepBase;
            if(rises>0 && !finishedOnce) activeFrom=triggerOffset;
            clockPhaseAtBlockStart=stepBase+clock.stepElapsed-static_cast<double>(activeFrom)*phaseIncrement;
            clock.stepElapsed=(std::min)(0.999999,clock.stepElapsed+static_cast<double>(sampleCount-activeFrom)*phaseIncrement);
        }
        const bool onceBlockRunning=onceMode && clock.onceRunning;
        const bool inRange=!onceMode || stepMode || (onceBlockRunning && oncePhaseActive(sequencePhase,onceLength));
        const bool sequenceActive=sequenceEnabled && clockRunning && inRange && activeUntil>activeFrom;
        if(onceBlockRunning && !stepMode && clock.freePhase>=onceLength) clock.onceRunning=false;
        if(playedMode && !sourceHigh) clock.onceRunning=false;
        float canonical=onceMode?0.5f:1.0f;
        if(sequenceActive)
            canonical=simulantfx::sequencer::evaluate(steps,sequencePhase,firstStep,lastStep,direction,
                stepMode?0.0f:attack,stepMode?0.0f:release);
        auto& frame = frames[static_cast<size_t>(bank)];
        if (sequenceActive)
            for (size_t slot = 0; slot < bankRaw.sequencerTargets.size(); ++slot)
            {
                if (load(bankRaw.sequencerTargetEnabled[slot]) < 0.5f) continue;
                const int choice = targetLayout.choices[static_cast<size_t>(bank)][slot];
                if (!TargetLayout::validChoice(choice)) continue;
                if (!(owners[static_cast<size_t>(choice)] == dca::targetOwnership::Location { bank, static_cast<int>(slot) })) continue;
                auto& destination = frame[static_cast<size_t>(choice)];
                if (destination.assigned) continue;
                float value = canonical;
                const float phase = load(bankRaw.sequencerTargetPhase[slot]);
                if (phase > 0.0f && phase < 1.0f)
                    value = simulantfx::sequencer::evaluate(steps, simulantfx::sequencer::phaseWithTargetOffset(sequencePhase, onceLength, direction, phase), firstStep, lastStep, direction, stepMode?0.0f:attack, stepMode?0.0f:release);
                destination = { value, load(bankRaw.sequencerTargetDepth[slot]), true, bipolar, unipolarNegative };
                hardTargets[static_cast<size_t>(choice)] = hardStepModulation(destination, stepMode, attack, release);
            }
        // Display every bank at the final sample, like Gate, independently of
        // the block-rate modulation evaluation. Each bank retains its own clock.
        const double displayPhase=stepMode?stepBase:clockPhaseAtBlockStart+static_cast<double>(sampleCount-1)*phaseIncrement;
        const bool displayActive=sequenceEnabled && clockRunning && (!playedMode || sourceHigh)
            && (!onceMode || stepMode || oncePhaseActive(displayPhase,onceLength));
        displaySteps[static_cast<size_t>(bank)]=displayActive?firstStep+simulantfx::sequencer::positionForPhase(displayPhase,onceLength,direction).current:-1;
        if(bank==0)
            gateClock={gateEnabled,onceMode&&!stepMode,clockRunning,stepMode,clockPhaseAtBlockStart,phaseIncrement,stepBase,
                onceLength,firstStep,lastStep,activeFrom,activeUntil,direction};
    }
    previousFrames = frames;
    for (size_t target = 1; target <= sequencerAnimatedNormalised.size(); ++target)
    {
        bool assigned = false;
        for (const auto& frame : frames) assigned = assigned || frame[target].assigned;
        if (!assigned) sequencerAnimatedNormalised[target - 1].store(-1.0f, std::memory_order_relaxed);
    }
    const auto sequenced = [this, &frames](int target, const std::atomic<float>* parameter)
    { return applySequencerFrames(target, load(parameter), frames); };
    // Evaluate envelope controls AFTER the sequencer, then scan only the
    // chosen input bus before writing any output. Never feed ENV back to
    // sequencer or ENV controls. Effect destinations combine in that order.
    envAmounts.fill(0.0f);
    envTriggerEdges.beginBlock();
    const bool envOn=sequenced(envEnabledTargetChoice,envControls[6])>=0.5f;
    const bool external=sequenced(envExternalTargetChoice,envControls[7])>=0.5f;
    const bool sideAvailable=getBusCount(true)>1 && getChannelCountOfBus(true,1)>0;
    envExternalAvailable.store(sideAvailable,std::memory_order_relaxed);
    envExternalSelected.store(external,std::memory_order_relaxed);
    const bool envActive=envOn && (!external || sideAvailable);
    envEffective.store(envActive,std::memory_order_relaxed);
    const float sens=sequenced(envSensitivityTargetChoice,envControls[0]);
    const float att=sequenced(envAttackTargetChoice,envControls[1]);
    const float rel=sequenced(envReleaseTargetChoice,envControls[2]);
    const float hp=sequenced(envHPTargetChoice,envControls[3]);
    const float lp=sequenced(envLPTargetChoice,envControls[4]);
    const float depth=sequenced(envDepthTargetChoice,envControls[5])*0.01f;
    if (envActive)
    {
        if (!envWasActive || external!=envLastExternal) { envDetector.reset(); envTriggerEdges.reset(); envDetectedPeak=0; envHistoryCounter=0; }
        if (sens != envCoefficientSettings[0]) envGain = juce::Decibels::decibelsToGain(sens);
        if (att != envCoefficientSettings[1]) envAttackCoefficient = simulantfx::envelope::timeCoefficient(att,currentSampleRate);
        if (rel != envCoefficientSettings[2]) envReleaseCoefficient = simulantfx::envelope::timeCoefficient(rel,currentSampleRate);
        if (hp != envCoefficientSettings[3]) envHPCoefficient = onePoleCoefficient(hp,currentSampleRate);
        if (lp != envCoefficientSettings[4]) envLPCoefficient = onePoleCoefficient(lp,currentSampleRate);
        envCoefficientSettings = { sens, att, rel, hp, lp };
        const bool highPass = hp > 20, lowPass = lp < 20000;
        const auto input=getBusBuffer(buffer,true,external?1:0);
        const auto* inL=input.getReadPointer(0);
        const auto* inR=input.getNumChannels()>1?input.getReadPointer(1):inL;
        const unsigned graphPeriod=static_cast<unsigned>(juce::jmax(1.0,currentSampleRate/100.0));
        for(int sample=0;sample<sampleCount;++sample)
        {
            float detected=0;
            envBlockLevel=envDetector.step(inL[sample], inR[sample], envHPCoefficient, envLPCoefficient,
                highPass, lowPass, envGain, envAttackCoefficient, envReleaseCoefficient, detected);
            envTriggerEdges.observe(envBlockLevel);
            envDetectedPeak=juce::jmax(envDetectedPeak,detected);
            if (++envHistoryCounter>=graphPeriod)
            {
                envHistoryCounter=0;
                const auto write=envHistoryWrite.load(std::memory_order_relaxed);
                envHistory[write % envHistory.size()].store(simulantfx::envelope::pack(envDetectedPeak,envBlockLevel),std::memory_order_relaxed);
                envHistoryWrite.store((write+1)%static_cast<unsigned>(envHistory.size()),std::memory_order_release);
                envDetectedPeak=0;
            }
        }
        std::array<bool,simulantfx::sequencer::targets.size()+1> envOwned {};
        for (size_t slot=0;slot<envChoices.size();++slot)
        {
            const int choice=juce::roundToInt(load(envChoices[slot]));
            if (!isEnvelopeDestination(choice) || load(envEnabledSlots[slot])<0.5f) continue;
            const auto key=static_cast<size_t>(canonicalTargetChoice(choice));
            if (!envOwned[key]) { envOwned[key]=true; envAmounts[key]=depth*(2.0f*load(envDepths[slot])-1.0f); }
        }
    }
    else
    {
        envBlockLevel=0;
        envTriggerEdges.reset();
        if (envWasActive)
        {
            envDetector.reset();
            for (auto& cell:envHistory) cell.store(0,std::memory_order_relaxed);
        }
    }
    envWasActive=envActive;
    envLastExternal=external;

    const auto hard = [&hardTargets](int choice) noexcept
    { return hardTargets[static_cast<size_t>(canonicalTargetChoice(choice))]; };
    setModulatedTarget(mixValue,juce::jlimit(0.0f,1.0f,sequenced(mixTargetChoice,raw.mix)*0.01f),hard(mixTargetChoice));
    setModulatedTarget(outputGainValue,juce::Decibels::decibelsToGain(sequenced(outputTargetChoice,raw.output)),hard(outputTargetChoice));
    setModulatedTarget(bypassValue,sequenced(bypassTargetChoice,raw.bypass)>=0.5f?1.0f:0.0f,hard(bypassTargetChoice));
    const auto hostPosition=sharedHostPosition;
    const double bpm=sharedBpm;
    std::array<simulantfx::sequencer::GateStepMode,
               simulantfx::sequencer::stepCount> gateSteps {};
    if (gateEnabled)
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
    const bool gateProcessing = gateEnabled || !sequencerGateEnvelopes.open();
    const double gateAttack = gateProcessing ? simulantfx::sequencer::gateSmoothingCoefficient(
        juce::jlimit(0.0f, 100.0f, sequenced(simulantfx::sequencer::sequencerGateAttackTargetChoice,
            raw.sequencerGateAttack)), currentSampleRate) : 0.0f;
    const double gateRelease = gateProcessing ? simulantfx::sequencer::gateSmoothingCoefficient(
        juce::jlimit(0.0f, 100.0f, sequenced(simulantfx::sequencer::sequencerGateReleaseTargetChoice,
            raw.sequencerGateRelease)), currentSampleRate) : 0.0f;
    int gateActiveStep = -1;

    const auto moduleEnabled=[&](simulantfx::modules::Id id)
    {
        const auto i=simulantfx::modules::index(id);
        return sequenced(modulePowerTargetChoice(i),raw.moduleEnabled[i])>=0.5f;
    };
    std::array<float, SimulantTransport::continuousControlCount> transportControls {};
    for (int i = 0; i < SimulantTransport::continuousControlCount; ++i)
        transportControls[static_cast<size_t>(i)] = sequenced(simulantfx::sequencer::transportTargetChoice(i), transport.getContinuousControl(i));
    std::array<bool,SimulantTransport::continuousControlCount> transportHard{};
    for(int i=0;i<SimulantTransport::continuousControlCount;++i) transportHard[static_cast<size_t>(i)]=hard(transportTargetChoice(i));
    transport.setContinuousControls(transportControls,transportHard);
    setModulatedTarget(transportFade,moduleEnabled(simulantfx::modules::Id::transport) ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::transport))));
    // Set controls once per host block; inactive engines sleep after their fade.
    const bool tapeEnabled = moduleEnabled(simulantfx::modules::Id::tape);
    setModulatedTarget(tapeFade,tapeEnabled ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::tape))));
    if (tapeEnabled || tapeFade.isSmoothing() || tapeFade.getCurrentValue() > 0.0f)
    {
        simulantfx::tape::Controls tapeControls {};
        std::array<bool,simulantfx::tape::count> tapeHard {};
        for(std::size_t i=0;i<tapeHard.size();++i) tapeHard[i]=hard(tapeTargetChoice(i));
        for (std::size_t i = 0; i < tapeControls.size(); ++i)
            tapeControls[i] = sequenced(simulantfx::sequencer::tapeTargetChoice(i), raw.tapeControls[i]);
        if (!tapeAwake) tape.reset();
        tape.setControls(tapeControls, !tapeAwake, tapeHard);
        tapeAwake = true;
    }
    else
    {
        tapeAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.tapeControls.size(); ++i)
            sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::tapeTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // Vinyl follows Tape; independently crossfade and sleep when disabled.
    const bool vinylEnabled = moduleEnabled(simulantfx::modules::Id::vinyl);
    setModulatedTarget(vinylFade,vinylEnabled ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::vinyl))));
    if (vinylEnabled || vinylFade.isSmoothing() || vinylFade.getCurrentValue() > 0.0f)
    {
        simulantfx::vinyl::Controls vinylControls {};
        std::array<bool,simulantfx::vinyl::count> vinylHard {};
        for(std::size_t i=0;i<vinylHard.size();++i) vinylHard[i]=hard(vinylTargetChoice(i));
        for (std::size_t i = 0; i < vinylControls.size(); ++i)
            vinylControls[i] = sequenced(simulantfx::sequencer::vinylTargetChoice(i), raw.vinylControls[i]);
        if (!vinylAwake) vinyl.reset();
        vinyl.setControls(vinylControls, !vinylAwake, vinylHard);
        vinylAwake = true;
    }
    else
    {
        vinylAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.vinylControls.size(); ++i)
            sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::vinylTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // VHS follows Vinyl; independently crossfade and sleep when disabled.
    const bool vhsEnabled = moduleEnabled(simulantfx::modules::Id::vhs);
    setModulatedTarget(vhsFade,vhsEnabled ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::vhs))));
    if (vhsEnabled || vhsFade.isSmoothing() || vhsFade.getCurrentValue() > 0.0f)
    {
        simulantfx::vhs::Controls vhsControls {};
        std::array<bool,simulantfx::vhs::count> vhsHard {};
        for(std::size_t i=0;i<vhsHard.size();++i) vhsHard[i]=hard(vhsTargetChoice(i));
        for (std::size_t i = 0; i < vhsControls.size(); ++i)
            vhsControls[i] = sequenced(simulantfx::sequencer::vhsTargetChoice(i), raw.vhsControls[i]);
        if (!vhsAwake) vhs.reset();
        vhs.setControls(vhsControls, !vhsAwake, vhsHard);
        vhsAwake = true;
    }
    else
    {
        vhsAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.vhsControls.size(); ++i)
            sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::vhsTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // MOTION follows VHS; independently crossfade and sleep when disabled.
    const bool motionEnabled = moduleEnabled(simulantfx::modules::Id::motion);
    setModulatedTarget(motionFade,motionEnabled ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::motion))));
    if (motionEnabled || motionFade.isSmoothing() || motionFade.getCurrentValue() > 0.0f)
    {
        simulantfx::motion::Controls motionControls {};
        std::array<bool,simulantfx::motion::count> motionHard {};
        for(std::size_t i=0;i<motionHard.size();++i) motionHard[i]=hard(motionTargetChoice(i));
        for (std::size_t i = 0; i < motionControls.size(); ++i)
            motionControls[i] = sequenced(simulantfx::sequencer::motionTargetChoice(i), raw.motionControls[i]);
        if (!motionAwake) motion.reset();
        motion.setControls(motionControls, !motionAwake, motionHard);
        motionAwake = true;
    }
    else
    {
        motionAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.motionControls.size(); ++i)
            sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::motionTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // WEAR follows Motion; independently crossfade and sleep when disabled.
    const bool wearEnabled = moduleEnabled(simulantfx::modules::Id::wear);
    setModulatedTarget(wearFade,wearEnabled ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::wear))));
    if (wearEnabled || wearFade.isSmoothing() || wearFade.getCurrentValue() > 0.0f)
    {
        simulantfx::wear::Controls wearControls {};
        std::array<bool,simulantfx::wear::count> wearHard {};
        for(std::size_t i=0;i<wearHard.size();++i) wearHard[i]=hard(wearTargetChoice(i));
        for (std::size_t i = 0; i < wearControls.size(); ++i)
            wearControls[i] = sequenced(simulantfx::sequencer::wearTargetChoice(i), raw.wearControls[i]);
        if (!wearAwake) wear.reset();
        wear.setControls(wearControls, !wearAwake, wearHard);
        wearAwake = true;
    }
    else
    {
        wearAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.wearControls.size(); ++i)
            sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::wearTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // NOISE follows Wear; independently crossfade and sleep when disabled.
    const bool noiseEnabled = moduleEnabled(simulantfx::modules::Id::noise);
    setModulatedTarget(noiseFade,noiseEnabled ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::noise))));
    if (noiseEnabled || noiseFade.isSmoothing() || noiseFade.getCurrentValue() > 0.0f)
    {
        simulantfx::noise::Controls noiseControls {};
        std::array<bool,simulantfx::noise::count> noiseHard {};
        for(std::size_t i=0;i<noiseHard.size();++i) noiseHard[i]=hard(noiseTargetChoice(i));
        for (std::size_t i = 0; i < noiseControls.size(); ++i)
            noiseControls[i] = sequenced(simulantfx::sequencer::noiseTargetChoice(i), raw.noiseControls[i]);
        if (!noiseAwake) noise.reset();
        noise.setControls(noiseControls, !noiseAwake, noiseHard);
        noiseAwake = true;
    }
    else
    {
        noiseAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.noiseControls.size(); ++i)
            sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::noiseTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // DIGITAL follows Noise; independently crossfade and sleep when disabled.
    const bool digitalEnabled = moduleEnabled(simulantfx::modules::Id::digital);
    setModulatedTarget(digitalFade,digitalEnabled ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::digital))));
    if (digitalEnabled || digitalFade.isSmoothing() || digitalFade.getCurrentValue() > 0.0f)
    {
        simulantfx::digital::Controls digitalControls {};
        std::array<bool,simulantfx::digital::count> digitalHard {};
        for(std::size_t i=0;i<digitalHard.size();++i) digitalHard[i]=hard(digitalTargetChoice(i));
        for (std::size_t i = 0; i < digitalControls.size(); ++i)
            digitalControls[i] = sequenced(simulantfx::sequencer::digitalTargetChoice(i), raw.digitalControls[i]);
        if (!digitalAwake) digital.reset();
        digital.setControls(digitalControls, !digitalAwake, digitalHard);
        digitalAwake = true;
    }
    else
    {
        digitalAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.digitalControls.size(); ++i)
            sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::digitalTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // TONE follows Digital; independently crossfade and sleep when disabled.
    const bool toneEnabled = moduleEnabled(simulantfx::modules::Id::tone);
    setModulatedTarget(toneFade,toneEnabled ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::tone))));
    if (toneEnabled || toneFade.isSmoothing() || toneFade.getCurrentValue() > 0.0f)
    {
        simulantfx::tone::Controls toneControls {};
        std::array<bool,simulantfx::tone::count> toneHard {};
        for(std::size_t i=0;i<toneHard.size();++i) toneHard[i]=hard(toneTargetChoice(i));
        for (std::size_t i = 0; i < toneControls.size(); ++i)
            toneControls[i] = sequenced(simulantfx::sequencer::toneTargetChoice(i), raw.toneControls[i]);
        if (!toneAwake) tone.reset();
        tone.setControls(toneControls, !toneAwake, toneHard);
        toneAwake = true;
    }
    else
    {
        toneAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.toneControls.size(); ++i)
            sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::toneTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // DYNAMICS follows Tone; independently crossfade and sleep when disabled.
    const bool dynamicsEnabled = moduleEnabled(simulantfx::modules::Id::dynamics);
    setModulatedTarget(dynamicsFade,dynamicsEnabled ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::dynamics))));
    if (dynamicsEnabled || dynamicsFade.isSmoothing() || dynamicsFade.getCurrentValue() > 0.0f)
    {
        simulantfx::dynamics::Controls dynamicsControls {};
        std::array<bool,simulantfx::dynamics::count> dynamicsHard {};
        for(std::size_t i=0;i<dynamicsHard.size();++i) dynamicsHard[i]=hard(dynamicsTargetChoice(i));
        for (std::size_t i = 0; i < dynamicsControls.size(); ++i)
            dynamicsControls[i] = sequenced(simulantfx::sequencer::dynamicsTargetChoice(i), raw.dynamicsControls[i]);
        if (!dynamicsAwake) dynamics.reset();
        dynamics.setControls(dynamicsControls, !dynamicsAwake, dynamicsHard);
        dynamicsAwake = true;
    }
    else
    {
        dynamicsAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.dynamicsControls.size(); ++i)
            sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::dynamicsTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    const bool captureDynamics = dynamicsHistory.beginBlock(dynamicsEnabled && bypassValue.getTargetValue() < 0.5f);
    std::array<bool,4> captureMedia {};
    for (std::size_t i=0;i<captureMedia.size();++i)
        captureMedia[i] = mediaHistories[i].beginBlock(moduleEnabled(simulantfx::mediaDisplay::ids[i]) && bypassValue.getTargetValue()<.5f);
    const bool spaceEnabled = moduleEnabled(simulantfx::modules::Id::space);
    setModulatedTarget(spaceFade,spaceEnabled ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::space))));
    if (spaceEnabled || spaceFade.isSmoothing() || spaceFade.getCurrentValue() > 0.0f)
    {
        simulantfx::space::Controls spaceControls {};
        std::array<bool,simulantfx::space::count> spaceHard {};
        for(std::size_t i=0;i<spaceHard.size();++i) spaceHard[i]=hard(spaceTargetChoice(i));
        for (std::size_t i = 0; i < spaceControls.size(); ++i)
            spaceControls[i] = sequenced(simulantfx::sequencer::spaceTargetChoice(i), raw.spaceControls[i]);
        if (!spaceAwake) space.reset();
        space.setControls(spaceControls, !spaceAwake, spaceHard);
        spaceAwake = true;
    }
    else
    {
        spaceAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.spaceControls.size(); ++i)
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
    const bool echoEnabled = moduleEnabled(simulantfx::modules::Id::echo);
    setModulatedTarget(echoFade,echoEnabled ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::echo))));
    if (echoEnabled || echoFade.isSmoothing() || echoFade.getCurrentValue() > 0.0f)
    {
        simulantfx::echo::Controls echoControls {};
        std::array<bool,simulantfx::echo::count> echoHard {};
        for(std::size_t i=0;i<echoHard.size();++i) echoHard[i]=hard(echoTargetChoice(i));
        for (std::size_t i = 0; i < echoControls.size(); ++i)
            echoControls[i] = sequenced(simulantfx::sequencer::echoTargetChoice(i), raw.echoControls[i]);
        if (!echoAwake) echo.reset();
        echo.setControls(echoControls, !echoAwake, echoControls[simulantfx::echo::sync] >= .5f ? syncedEffectTempo() : bpm, echoHard);
        echoAwake = true;
    }
    else
    {
        echoAwake = false;
        // Do not display stale animated target values for a sleeping module.
        for (std::size_t i = 0; i < raw.echoControls.size(); ++i)
            sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::echoTargetChoice(i) - 1)]
                .store(-1.0f, std::memory_order_relaxed);
    }
    // Creative playback follows the original TapeStopper and precedes Tape.
    const bool creativeEnabled = moduleEnabled(simulantfx::modules::Id::playback);
    const unsigned actions = playbackActions.exchange(0, std::memory_order_relaxed);
    setModulatedTarget(creativeFade,creativeEnabled ? 1.0f : 0.0f,hard(modulePowerTargetChoice(simulantfx::modules::index(simulantfx::modules::Id::playback))));
    if (creativeEnabled || creativeFade.isSmoothing() || creativeFade.getCurrentValue() > 0.0f)
    {
        simulantfx::creative::Controls creativeControls {};
        std::array<bool,simulantfx::creative::count> creativeHard {};
        for(std::size_t i=0;i<creativeHard.size();++i) creativeHard[i]=hard(creativeTargetChoice(i));
        for (std::size_t i = 0; i < creativeControls.size(); ++i)
            creativeControls[i] = sequenced(simulantfx::sequencer::creativeTargetChoice(i), raw.creativeControls[i]);
        const double playbackBpm = creativeControls[simulantfx::creative::timing] >= .5f ? syncedEffectTempo() : bpm;
        if (!creativeAwake) creative.reset();
        creative.setControls(creativeControls, !creativeAwake, playbackBpm, creativeHard);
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
            sequencerAnimatedNormalised[static_cast<std::size_t>(simulantfx::sequencer::creativeTargetChoice(i) - 1)].store(-1.0f, std::memory_order_relaxed);
    }
    // Publish the same tempo used by synced audio effects. Never query the
    // playhead from the editor, or add host queries solely for drawing.
    if (effectTempoRead)
        displayBpm.store(static_cast<float>(effectBpm), std::memory_order_relaxed);
    const int scratchSize = routingScratch.getNumSamples();
    if (scratchSize <= 0) return; // prepareToPlay owns all scratch allocation.
    auto* left = mainBus.getWritePointer(0);
    auto* right = activeChannels > 1 ? mainBus.getWritePointer(1) : nullptr;
    auto* wetLeft = routingScratch.getWritePointer(0);
    auto* wetRight = activeChannels > 1 ? routingScratch.getWritePointer(1) : nullptr;
    using Id = simulantfx::modules::Id;
    using simulantfx::foundation::blend;
    for (int offset = 0; offset < sampleCount;)
    {
        const int count = routingTransition.beginChunk(
            requestedRouting.load(std::memory_order_relaxed),
            juce::jmin(scratchSize, sampleCount - offset),isRoutingParallel());
        const bool parallel=routingTransition.isParallel();
        const bool track=parallel||anyAux;
        if(anySC)
        {
            for(int ch=0;ch<2;++ch)
                sidechainScratch.copyFrom(ch,0,sideBus,juce::jmin(ch,sideBus.getNumChannels()-1),offset,count);
        }
        if(parallel)
        {
            parallelScratch.clear(0,count);
            std::fill_n(parallelWeightScratch.begin(),count,0.0f);
        }
        for (int i = 0; i < count; ++i)
        {
            float gateTarget = 1.0f;
            if (gateEnabled)
            {
                gateActiveStep = -1;
                const int absoluteSample=offset+i;
                const double rawPhase=gateClock.phase+static_cast<double>(absoluteSample)*gateClock.increment;
                const double gatePhase=gateClock.stepped?juce::jlimit(gateClock.stepBase,gateClock.stepBase+0.999999,rawPhase):rawPhase;
                if(gateClock.enabled && gateClock.running && absoluteSample>=gateClock.from && absoluteSample<gateClock.until
                    && (!gateClock.once || oncePhaseActive(gatePhase,gateClock.length)))
                {
                    const auto position=positionForPhase(gatePhase,gateClock.last-gateClock.first+1,gateClock.direction);
                    gateActiveStep = gateClock.first + position.current;
                    gateTarget = simulantfx::sequencer::gateStepTarget(
                        gateSteps[static_cast<size_t>(gateActiveStep)],
                        position.fraction, shortLength, longLength);
                }
            }
            const auto gateGains = gateProcessing
                ? sequencerGateEnvelopes.advance(gateMode, gateTarget, gateAttack, gateRelease)
                : std::array<float, 3> { 1.0f, 1.0f, 1.0f };

            transportGateScratch[static_cast<size_t>(i)] = gateGains;
            const float inputGate = gateGains[0];
            // Sanitize before the signal reaches any stateful engine or history.
            left[offset + i] = sanitiseSample(left[offset + i], 64.0f);
            wetLeft[i] = left[offset + i] * inputGate;
            if (wetRight != nullptr)
            {
                right[offset + i] = sanitiseSample(right[offset + i], 64.0f);
                wetRight[i] = right[offset + i] * inputGate;
            }
        }
        int currentSCMode=0;
        const float* scL=sidechainScratch.getReadPointer(0);
        const float* scR=sidechainScratch.getReadPointer(1);
        const auto effectAt=[&](int i){return currentSCMode==0?1.0f:sidechainEnvelopeScratch[static_cast<std::size_t>(i)].effect;};
        const auto runEngine = [&](auto& engine, auto& smoother, bool& awake, bool enabled, int mediaSlot = -1)
        {
            if (!awake) return;
            auto* mediaHistory = mediaSlot >= 0 && captureMedia[static_cast<std::size_t>(mediaSlot)]
                ? &mediaHistories[static_cast<std::size_t>(mediaSlot)] : nullptr;
            for (int i = 0; i < count; ++i)
            {
                const float power = smoother.getNextValue();
                if(track) moduleFadeScratch[static_cast<std::size_t>(i)]=power;
                const float fade=power*effectAt(i);
                if (power > 0.0f)
                {
                    float l = wetLeft[i], r = wetRight != nullptr ? wetRight[i] : l;
                    if constexpr (std::is_same_v<std::decay_t<decltype(engine)>, simulantfx::dynamics::Engine>)
                    {
                        if (captureDynamics)
                        {
                            const float inputL=l, inputR=r;
                            simulantfx::dynamics::MeterSample meter;
                            engine.process(l, r, wetRight != nullptr, &meter,currentSCMode==sc::action, currentSCMode==sc::action?scL[i]:0.0f,currentSCMode==sc::action?scR[i]:0.0f);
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
                    if constexpr(std::is_same_v<std::decay_t<decltype(engine)>,simulantfx::dynamics::Engine>)
                        engine.process(l,r,wetRight!=nullptr,nullptr,currentSCMode==sc::action,currentSCMode==sc::action?scL[i]:0.0f,currentSCMode==sc::action?scR[i]:0.0f);
                    else if constexpr(std::is_same_v<std::decay_t<decltype(engine)>,simulantfx::creative::Engine>)
                        engine.process(l,r,wetRight!=nullptr,currentSCMode==sc::action&&sidechainEnvelopeScratch[static_cast<std::size_t>(i)].rising);
                    else engine.process(l, r, wetRight != nullptr);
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
            const auto module=static_cast<std::size_t>(id);
            const auto& cfg=scSettings[module];
            currentSCMode=cfg.mode;
            if(track) std::fill_n(moduleFadeScratch.begin(),count,0.0f);
            if(currentSCMode!=0)
                for(int i=0;i<count;++i)
                    sidechainEnvelopeScratch[static_cast<std::size_t>(i)]=sidechainDetectors[module].advance(
                        juce::jmax(std::abs(sanitiseSample(scL[i],64.0f)),std::abs(sanitiseSample(scR[i],64.0f))),cfg);
            if(parallel)
                for(int i=0;i<count;++i)
                {
                    const auto g=transportGateScratch[static_cast<std::size_t>(i)][0];
                    wetLeft[i]=left[offset+i]*g;
                    if(wetRight) wetRight[i]=right[offset+i]*g;
                }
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
                        transport.processBlock(view, offset, currentSCMode>=sc::action?sidechainEnvelopeScratch.data():nullptr,currentSCMode==sc::freeze);
                        const auto* l = transportScratch.getReadPointer(0);
                        const auto* r = activeChannels > 1 ? transportScratch.getReadPointer(1) : nullptr;
                        for (int i = 0; i < count; ++i)
                        {
                            const float power=transportFade.getNextValue();
                            if(track) moduleFadeScratch[static_cast<std::size_t>(i)]=power;
                            const float fade=power*effectAt(i);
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
            if(track)
            {
                auto* sumL=parallelScratch.getWritePointer(0);
                auto* sumR=parallelScratch.getWritePointer(1);
                auto out=aux[module];
                for(int i=0;i<count;++i)
                {
                    const auto g=transportGateScratch[static_cast<std::size_t>(i)];
                    const float power=moduleFadeScratch[static_cast<std::size_t>(i)];
                    const float l=wetLeft[i],rr=wetRight?wetRight[i]:l;
                    if(parallel)
                    {
                        sumL[i]+=l-left[offset+i]*g[0];
                        sumR[i]+=rr-(right?right[offset+i]:left[offset+i])*g[0];
                        parallelWeightScratch[static_cast<std::size_t>(i)]+=power;
                    }
                    if(out[0]) {out[0][offset+i]=l*power*g[1]*g[2];out[1][offset+i]=rr*power*g[1]*g[2];}
                }
            }
        }
        for (int i = 0; i < count; ++i)
        {
            const int sample = offset + i;
            const float dryL = left[sample];
            const float dryR = right != nullptr ? right[sample] : dryL;
            const auto gateGains = transportGateScratch[static_cast<size_t>(i)];
            const float inputL = dryL * gateGains[0];
            const float inputR = dryR * gateGains[0];
            const float routeGain = routingTransition.nextGain();
            float wetL = wetLeft[i];
            float wetR = wetRight != nullptr ? wetRight[i] : wetL;
            if(parallel)
            {
                const float weight=parallelWeightScratch[static_cast<std::size_t>(i)];
                wetL=sc::parallelSample(inputL,parallelScratch.getSample(0,i),weight);
                wetR=sc::parallelSample(inputR,parallelScratch.getSample(1,i),weight);
            }
            if (routeGain < 1.0f)
            {
                wetL = blend(inputL, wetL, routeGain);
                wetR = blend(inputR, wetR, routeGain);
            }
            wetL *= gateGains[1];
            wetR *= gateGains[1];
            const float mix = mixValue.getNextValue();
            const float gain = outputGainValue.getNextValue();
            float processedL = gain * blend(dryL, wetL, mix);
            float processedR = gain * blend(dryR, wetR, mix);
            processedL *= gateGains[2];
            processedR *= gateGains[2];
            const float bypass = bypassValue.getNextValue();
            if(anyAux)
                for(const auto& out:aux) if(out[0])
                    for(auto* ch:out) ch[sample]=sanitiseSample(ch[sample]*routeGain*(1.0f-bypass),64.0f);
            const float mainGain=routingMainFade.getNextValue();
            left[sample] = sanitiseSample(blend(processedL, dryL, bypass)*mainGain, 64.0f);
            if (right != nullptr)
                right[sample] = sanitiseSample(blend(processedR, dryR, bypass)*mainGain, 64.0f);
        }
        offset += count;
    }
    // Publish one coherent display snapshot after the final audio sample.
    std::uint32_t displaySnapshot = static_cast<std::uint32_t>(gateActiveStep + 1) << 18;
    for (int bank = 0; bank < bankCount; ++bank)
        displaySnapshot |= static_cast<std::uint32_t>(displaySteps[static_cast<size_t>(bank)] + 1) << (6 * bank);
    sequencerDisplaySteps.store(displaySnapshot, std::memory_order_relaxed);
    vinylDisplayWord.store(vinylAwake && vinylEnabled && sequenced(bypassTargetChoice,raw.bypass) < 0.5f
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
    if(const int lowerPanel=getEditorLowerPanelState();lowerPanel>=0) state.setProperty("editorLowerPanelState",lowerPanel,nullptr);
    state.setProperty("editorSelectedModule", static_cast<int>(editorSelectedModule.load()), nullptr);
    state.setProperty("transportEditorPage", transport.getEditorPageState(), nullptr);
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
    const auto selected = static_cast<int>(state.getProperty("editorSelectedModule", 0));
    const auto page = static_cast<int>(state.getProperty("transportEditorPage", 0));
    double lowerPanel=-1;
    const bool validLowerPanel=dca::presetState::number(state.getProperty("editorLowerPanelState"),lowerPanel)&&lowerPanel>=0&&lowerPanel<=11&&std::floor(lowerPanel)==lowerPanel;
    if (completeCompatibleState(state, true).failed())
        return;
    if (!validateSequencerTargetState(state)) return;
    const juce::ScopedLock lock(midiStateLock);
    restoreMidiMappingsFromState(state);
    setInstanceZoom(static_cast<int>(state.getProperty("instanceZoom", getInstanceZoom())));
    editorSelectedModule.store(static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(simulantfx::modules::count)-1, selected)));
    transport.setEditorPageState(juce::jlimit(0,7,page));
    if(validLowerPanel) setEditorLowerPanelState(static_cast<int>(lowerPanel));
    stripInstanceProperties(state);
    setSavedParameterState(state);
    parameters.replaceState(state);
    for (int bank = 0; bank < simulantfx::sequencer::bankCount; ++bank)
    {
        selectedWaveforms[static_cast<size_t>(bank)] = juce::jlimit(-1, 13, static_cast<int>(state.getProperty("waveform" + juce::String(bank + 1), 4)));
        selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
    }
    restoreRoutingState(state);
    transport.refreshManualGateAfterStateLoad();
    pendingEnvelopeReset.store(true,std::memory_order_release);
}

juce::AudioProcessorEditor* SimulantAudioProcessor::createEditor()
{
    return new SimulantAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SimulantAudioProcessor();
}

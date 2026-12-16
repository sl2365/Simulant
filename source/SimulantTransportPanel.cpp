#include "SimulantTransportPanel.h"
#include "ThemePalette.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <utility>
#include <vector>

namespace
{
constexpr auto engageParameterId = "transport_engage";
constexpr auto fullSpeedMuteParameterId = "transport_fullSpeedMute";
constexpr auto upRetriggerParameterId = "transport_upRetrigger";
constexpr auto downRetriggerParameterId = "transport_downRetrigger";
constexpr auto triggerModeParameterId = "transport_triggerMode";
constexpr auto downEnabledParameterId = "transport_downEnabled";
constexpr auto upEnabledParameterId = "transport_upEnabled";
constexpr auto downSpeedParameterId = "transport_downSpeed";
constexpr auto upSpeedParameterId = "transport_upSpeed";
constexpr auto muteAtParameterId = "transport_muteAt";
constexpr auto timingModeParameterId = "transport_timingMode";
constexpr auto downSyncDivisionParameterId = "transport_downSyncDivision";
constexpr auto upSyncDivisionParameterId = "transport_upSyncDivision";
constexpr auto pitchCurveEnabledParameterId = "transport_pitchCurveEnabled";
constexpr auto filterCurveEnabledParameterId = "transport_filterCurveEnabled";
constexpr auto volumeCurveEnabledParameterId = "transport_volumeCurveEnabled";
constexpr auto pitchAmountParameterId = "transport_pitchAmount";
constexpr auto filterAmountParameterId = "transport_filterAmount";
constexpr auto volumeAmountParameterId = "transport_volumeAmount";
constexpr auto driveParameterId = "transport_drive";
constexpr auto wowParameterId = "transport_wow";
constexpr auto flutterParameterId = "transport_flutter";
constexpr auto fluxParameterId = "transport_flux";
constexpr auto mixParameterId = "transport_mix";
constexpr auto sequencerEnabledParameterId = "transport_sequencerEnabled";
constexpr auto sequencerClockModeParameterId = "transport_sequencerClockMode";
constexpr auto sequencerResolutionParameterId = "transport_sequencerResolution";
constexpr auto sequencerFreeRateParameterId = "transport_sequencerFreeRate";
constexpr auto sequencerStartParameterId = "transport_sequencerStart";
constexpr auto sequencerEndParameterId = "transport_sequencerEnd";
constexpr auto sequencerOffsetParameterId = "transport_sequencerOffset";


namespace tc = simulantfx::transportcurves;
juce::String curvePointParameterId(int target,int direction,int point,const char* axis)
{
    const char* names[] {"pitch","filter","volume"};
    return "transport_" + juce::String(names[target]) + (direction==0?"Down":"Up") + "Env" + juce::String(point+1) + axis;
}

juce::String sequencerStepParameterId (int stepIndex)
{
    return "transport_seqStep" + juce::String (stepIndex + 1);
}

class TapeStopButtonLookAndFeel final : public juce::LookAndFeel_V4, public templateTheme::PaletteProvider
{
public:
    explicit TapeStopButtonLookAndFeel(juce::LookAndFeel& shared) : sharedLook(shared) {}
    const templateTheme::Palette& getThemePalette() const noexcept override { return templateTheme::getPalette(sharedLook); }
private:
    juce::LookAndFeel& sharedLook;
public:
    void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& colour, bool hover, bool down) override
    {
        if (static_cast<bool>(button.getProperties().getWithDefault("greenLedLabel", false))
            || static_cast<bool>(button.getProperties().getWithDefault("setupCog", false))
            || static_cast<bool>(button.getProperties().getWithDefault("resetIcon", false))
            || static_cast<bool>(button.getProperties().getWithDefault("directionLed", false))
            || static_cast<bool>(button.getProperties().getWithDefault("playModeLed", false))) return;
        const auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        const bool highlighted = button.getToggleState() || colour == juce::Colour(0xffd05b52) || colour == juce::Colour(0xff4fac61) || colour == juce::Colour(0xff168bd4);
        auto fill = highlighted ? templateTheme::ink(*this, juce::Colour(0xff47432c)) : templateTheme::ink(*this, juce::Colour(0xff242a30));
        if (hover) fill = fill.brighter(0.10f); if (down) fill = fill.darker(0.15f);
        g.setColour(fill); g.fillRoundedRectangle(bounds, 3.0f);
        const auto border = highlighted ? (colour == juce::Colour(0xffd05b52) || colour == juce::Colour(0xff4fac61) || colour == juce::Colour(0xff168bd4) ? colour : juce::Colour(0xffd2b84f)) : juce::Colour(0xff59616a);
        g.setColour(templateTheme::ink(*this, border)); g.drawRoundedRectangle(bounds, 3.0f, 1.0f);
    }
    void drawButtonText(juce::Graphics& g, juce::TextButton& button, bool, bool) override
    {
        if (static_cast<bool>(button.getProperties().getWithDefault("playModeLed", false)))
        {
            const auto area = button.getLocalBounds().toFloat().reduced(3.0f);
            const auto amber = templateTheme::ink(*this, juce::Colour(0xffffad42));
            const bool on = button.getToggleState();
            if (on)
            {
                g.setColour(amber.withAlpha(0.20f));
                g.fillEllipse(area.expanded(3.0f));
            }
            g.setColour(on ? (button.isMouseOver() ? amber.brighter(0.10f) : amber)
                           : templateTheme::ink(*this, juce::Colour(0xff343940)));
            g.fillEllipse(area);
            g.setColour(on ? amber.brighter(0.30f) : templateTheme::ink(*this, juce::Colour(0xff596069)));
            g.drawEllipse(area, 1.0f);
            g.setColour(on ? templateTheme::ink(*this, juce::Colour(0xff242a30)) : templateTheme::ink(*this, juce::Colour(0xffaeb6bf)));
            g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
            g.drawText(button.getButtonText(), button.getLocalBounds(),
                       juce::Justification::centred, false);
            return;
        }
        if (static_cast<bool>(button.getProperties().getWithDefault("resetIcon", false)))
        {
            const auto centre = button.getLocalBounds().toFloat().getCentre();
            constexpr float r = 5.7f;
            juce::Path arrow;
            arrow.addCentredArc(centre.x, centre.y, r, r, 0.0f,
                                1.58f, 7.02f, true);
            const auto x = centre.x + r * std::sin(7.02f);
            const auto y = centre.y - r * std::cos(7.02f);
            arrow.startNewSubPath(x, y - 4.0f);
            arrow.lineTo(x, y);
            arrow.lineTo(x - 4.0f, y);
            g.setColour(templateTheme::ink(*this, juce::Colour(0xff8d949e)).brighter(button.isMouseOver() ? 0.25f : 0.0f));
            g.strokePath(arrow, juce::PathStrokeType(1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            return;
        }
        if (static_cast<bool>(button.getProperties().getWithDefault("directionLed", false)))
        {
            const auto area = button.getLocalBounds().toFloat().reduced(4.0f);
            const auto colour = juce::Colour(static_cast<bool>(button.getProperties().getWithDefault("startDirection",false))?0xff55c96b:0xffd95757);
            if (button.getToggleState()) { g.setColour(colour.withAlpha(0.20f)); g.fillEllipse(area.expanded(3.0f)); }
            g.setColour(button.getToggleState() ? colour : templateTheme::ink(*this, juce::Colour(0xff343940))); g.fillEllipse(area);
            g.setColour(button.getToggleState() ? colour.brighter(0.30f) : templateTheme::ink(*this, juce::Colour(0xff596069))); g.drawEllipse(area, 1.0f);
            return;
        }
        if (static_cast<bool>(button.getProperties().getWithDefault("setupCog", false)))
        {
            const auto centre = button.getLocalBounds().toFloat().getCentre().translated(2.0f, 0.0f);
            auto colour = button.getToggleState() ? templateTheme::ink(*this, juce::Colour(0xffd2b84f))
                                                  : templateTheme::ink(*this, juce::Colour(0xff8d949e));
            if (button.isMouseOver()) colour = colour.brighter(0.2f);
            juce::Path cog;
            for (int vertex = 0; vertex < 32; ++vertex)
            {
                const auto angle = juce::MathConstants<float>::twoPi * static_cast<float>(vertex) / 32.0f;
                const auto radius = vertex % 4 == 1 || vertex % 4 == 2 ? 6.5f : 5.0f;
                const auto x = centre.x + radius * std::cos(angle);
                const auto y = centre.y + radius * std::sin(angle);
                if (vertex == 0) cog.startNewSubPath(x, y); else cog.lineTo(x, y);
            }
            cog.closeSubPath();
            g.setColour(colour);
            g.strokePath(cog, juce::PathStrokeType(1.1f));
            g.drawEllipse(juce::Rectangle<float>(4.5f, 4.5f).withCentre(centre), 1.1f);
            return;
        }
        if (static_cast<bool>(button.getProperties().getWithDefault("greenLedLabel", false)))
        {
            const auto green = templateTheme::ink(*this, juce::Colour(0xff55c96b));
            const bool compactSyncLed = static_cast<bool>(button.getProperties().getWithDefault("compactSyncLed", false));
            const auto diameter = compactSyncLed ? 8.0f : 10.0f;
            const juce::Font labelFont(juce::FontOptions(10.5f, juce::Font::bold));
            const bool centred = static_cast<bool>(button.getProperties().getWithDefault("centredLedLabel", false));
            const int labelWidth = juce::roundToInt(std::ceil(juce::GlyphArrangement::getStringWidth(labelFont, button.getButtonText()))) + 1;
            constexpr float gap = 6.0f;
            const float left = centred ? (static_cast<float>(button.getWidth()) - diameter - gap - static_cast<float>(labelWidth)) * 0.5f : 7.0f - diameter * 0.5f;
            const auto led = juce::Rectangle<float>(diameter, diameter).withCentre({ left + diameter * 0.5f, button.getHeight() * 0.5f });
            if (compactSyncLed && button.getToggleState())
            {
                g.setColour(green.withAlpha(0.20f));
                g.fillEllipse(led.expanded(3.0f));
            }
            g.setColour(button.getToggleState() ? green : templateTheme::ink(*this, juce::Colour(0xff343940)));
            g.fillEllipse(led);
            g.setColour(button.getToggleState() ? green.brighter(0.30f) : templateTheme::ink(*this, juce::Colour(0xff596069)));
            g.drawEllipse(led, 1.0f);
            g.setColour(templateTheme::ink(*this, juce::Colour(0xff8d949e)));
            g.setFont(labelFont);
            const auto textBounds = centred
                ? juce::Rectangle<int>(juce::roundToInt(left + diameter + gap), 0, labelWidth, button.getHeight())
                : button.getLocalBounds().withTrimmedLeft(17);
            g.drawFittedText(button.getButtonText(), textBounds, juce::Justification::centredLeft, 1);
            return;
        }
        g.setColour(button.getToggleState() ? templateTheme::ink(*this, juce::Colour(0xffd2b84f)) : templateTheme::ink(*this, juce::Colour(0xffaeb6bf)));
        g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
        auto text = button.getLocalBounds().reduced(4, 2);
        if (static_cast<bool>(button.getProperties().getWithDefault("embeddedLed", false)))
            text = text.withTrimmedLeft(16);
        g.drawFittedText(button.getButtonText(), text, juce::Justification::centred, 1);
    }
};

class MainTriggerComponent final : public juce::Component,
                                   public juce::SettableTooltipClient,
                                   private juce::Timer
{
public:
    explicit MainTriggerComponent (SimulantTransport& owner)
        : processor (owner),
          engageParameter (owner.getValueTreeState().getParameter (engageParameterId)),
          triggerModeValue (owner.getValueTreeState().getRawParameterValue
                            (triggerModeParameterId))
    {
        setName("PLAY / STOP");
        setTooltip("Trigger the current slowdown or speedup transition.");
        getProperties().set("midiLearnId", engageParameterId);
        setMouseCursor (juce::MouseCursor::NormalCursor);
        startTimerHz (30);
    }

    ~MainTriggerComponent() override
    {
        if (gestureActive && engageParameter != nullptr)
        { engageParameter->setValueNotifyingHost(0.0f); engageParameter->endChangeGesture(); }
    }

    void paint (juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat().reduced (2.0f);
        const auto manualEngaged = processor.isManualEngaged();
        const auto sequencerControlling = processor.getCurrentSequencerStep() >= 0;
        const auto engaged = sequencerControlling
                                 ? processor.isSequencerGateActive() : manualEngaged;
        const auto hoverLift = isMouseOver() ? 0.10f : 0.0f;

        juce::ColourGradient fill (templateTheme::ink(getLookAndFeel(), juce::Colour(0xff3d4650)).brighter (hoverLift),
                                   bounds.getX(), bounds.getY(),
                                   templateTheme::ink(getLookAndFeel(), juce::Colour(0xff242a30)).brighter (hoverLift),
                                   bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (bounds, 7.0f);
        g.setColour (templateTheme::ink(getLookAndFeel(), juce::Colour(0xff59616a)));
        g.drawRoundedRectangle (bounds, 7.0f, 1.0f);

        const auto showStopIcon = engaged != processor.isButtonDisplayReversed();
        g.setColour (templateTheme::ink(getLookAndFeel(), juce::Colour(showStopIcon ? 0xffd95757 : 0xff55c96b)));

        if (showStopIcon)
        {
            const auto side = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.34f;
            g.fillRoundedRectangle (bounds.withSizeKeepingCentre (side, side), 2.0f);
        }
        else
        {
            const juce::Point<float> upperLeft
                { bounds.getX() + bounds.getWidth() * 0.37f,
                  bounds.getY() + bounds.getHeight() * 0.27f };
            const juce::Point<float> lowerLeft
                { upperLeft.x, bounds.getBottom() - bounds.getHeight() * 0.27f };
            const juce::Point<float> right
                { bounds.getX() + bounds.getWidth() * 0.72f, bounds.getCentreY() };
            const auto between = [] (juce::Point<float> from,
                                     juce::Point<float> to, float amount)
            {
                return juce::Point<float> { from.x + (to.x - from.x) * amount,
                                            from.y + (to.y - from.y) * amount };
            };

            constexpr auto cornerAmount = 0.12f;
            const auto start = between (upperLeft, right, cornerAmount);
            const auto beforeRight = between (right, upperLeft, cornerAmount);
            const auto afterRight = between (right, lowerLeft, cornerAmount);
            const auto beforeLower = between (lowerLeft, right, cornerAmount);
            const auto afterLower = between (lowerLeft, upperLeft, cornerAmount);
            const auto beforeUpper = between (upperLeft, lowerLeft, cornerAmount);

            juce::Path play;
            play.startNewSubPath (start);
            play.lineTo (beforeRight);
            play.quadraticTo (right.x, right.y, afterRight.x, afterRight.y);
            play.lineTo (beforeLower);
            play.quadraticTo (lowerLeft.x, lowerLeft.y, afterLower.x, afterLower.y);
            play.lineTo (beforeUpper);
            play.quadraticTo (upperLeft.x, upperLeft.y, start.x, start.y);
            play.closeSubPath();
            g.fillPath (play);
        }
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (! event.mods.isLeftButtonDown() || engageParameter == nullptr
            || processor.getCurrentSequencerStep() >= 0)
            return;

        engageParameter->beginChangeGesture();
        gestureActive = true;

        const auto toggleMode = triggerModeValue != nullptr
                                && triggerModeValue->load() >= 0.5f;
        const auto newValue = toggleMode ? !processor.isManualEngaged() : true;
        // A fresh manual press must work even if a stored latch was suppressed
        // by the sequencer. Release that raw latch before pressing again.
        if (newValue && engageParameter->getValue() >= 0.5f && !processor.isManualEngaged())
            engageParameter->setValueNotifyingHost (0.0f);
        engageParameter->setValueNotifyingHost (newValue ? 1.0f : 0.0f);

        if (toggleMode)
        {
            engageParameter->endChangeGesture();
            gestureActive = false;
        }

        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (! gestureActive || engageParameter == nullptr)
            return;

        engageParameter->setValueNotifyingHost (0.0f);
        engageParameter->endChangeGesture();
        gestureActive = false;
        repaint();
    }

private:
    void timerCallback() override
    {
        if (isShowing()) repaint();
    }

    SimulantTransport& processor;
    juce::RangedAudioParameter* engageParameter = nullptr;
    std::atomic<float>* triggerModeValue = nullptr;
    bool gestureActive = false;
};

class TimingBarComponent final : public juce::Component,
                                      public juce::SettableTooltipClient,
                                 private juce::Timer
{
public:
    TimingBarComponent (SimulantTransport& owner,
                        juce::AudioProcessorValueTreeState& state)
        : processor (owner),
          downParameter (state.getParameter (downSpeedParameterId)),
          upParameter (state.getParameter (upSpeedParameterId)),
          downValue (state.getRawParameterValue (downSpeedParameterId)),
          upValue (state.getRawParameterValue (upSpeedParameterId)),
          downSyncParameter (state.getParameter (downSyncDivisionParameterId)),
          upSyncParameter (state.getParameter (upSyncDivisionParameterId)),
          downSyncValue (state.getRawParameterValue (downSyncDivisionParameterId)),
          upSyncValue (state.getRawParameterValue (upSyncDivisionParameterId)),
          timingModeValue (state.getRawParameterValue (timingModeParameterId))
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        setName("SPEED");
        setTooltip("Adjust STOP with the left button and START with the right button, in seconds or note divisions.");
        startTimerHz (30);
    }

    ~TimingBarComponent() override
    {
        stopTimer();
        if (activeParameter != nullptr)
            activeParameter->endChangeGesture();
    }


    void paint (juce::Graphics& g) override
    {
        const auto bar = getBarBounds();
        g.setColour (templateTheme::ink(getLookAndFeel(), juce::Colour(0xff171b17)));
        g.fillRoundedRectangle (bar, 3.0f);
        g.setColour (templateTheme::ink(getLookAndFeel(), juce::Colour(0xff3c4140)));
        g.drawRoundedRectangle (bar, 3.0f, 2.0f);

        const auto usableWidth = juce::jmax (1.0f, bar.getWidth() - 8.0f);
        const auto markerX = [&bar, usableWidth] (float value)
        {
            return bar.getX() + 4.0f + usableWidth * juce::jlimit (0.0f, 1.0f, value);
        };

        const auto isSynced = timingModeValue != nullptr && timingModeValue->load() >= 0.5f;
        const auto downDivision = juce::jlimit
                                  (0, SimulantTransport::numSyncDivisions - 1,
                                   downSyncValue != nullptr
                                       ? juce::roundToInt (downSyncValue->load()) : 5);
        const auto upDivision = juce::jlimit
                                (0, SimulantTransport::numSyncDivisions - 1,
                                 upSyncValue != nullptr
                                     ? juce::roundToInt (upSyncValue->load()) : 5);
        const auto down = isSynced
                              ? static_cast<float> (downDivision)
                                    / static_cast<float>
                                        (SimulantTransport::numSyncDivisions - 1)
                              : (downValue != nullptr ? downValue->load() : 0.20f);
        const auto up = isSynced
                            ? static_cast<float> (upDivision)
                                  / static_cast<float>
                                      (SimulantTransport::numSyncDivisions - 1)
                            : (upValue != nullptr ? upValue->load() : 0.20f);
        const auto position = processor.getVisualPosition();

        g.setColour (templateTheme::ink(getLookAndFeel(), juce::Colour(0xffd95757)));
        g.fillRect (markerX (down) - 1.5f, bar.getY() + 2.0f, 3.0f, bar.getHeight() - 4.0f);
        g.setColour (templateTheme::ink(getLookAndFeel(), juce::Colour(0xff55c96b)));
        g.fillRect (markerX (up) - 1.5f, bar.getY() + 2.0f, 3.0f, bar.getHeight() - 4.0f);
        g.setColour (templateTheme::ink(getLookAndFeel(), juce::Colour(0xff73b8d1)));
        g.fillRect (markerX (position) - 1.0f, bar.getY() + 2.0f, 2.0f, bar.getHeight() - 4.0f);

        juce::String downText;
        juce::String upText;

        if (isSynced)
        {
            downText = SimulantTransport::syncDivisionName (downDivision);
            upText = SimulantTransport::syncDivisionName (upDivision);
        }
        else
        {
            const auto downSeconds = SimulantTransport::speedControlToSeconds (down);
            const auto upSeconds = SimulantTransport::speedControlToSeconds (up);
            downText = juce::String (downSeconds, downSeconds >= 1.0f ? 2 : 3) + " s";
            upText = juce::String (upSeconds, upSeconds >= 1.0f ? 2 : 3) + " s";
        }

        g.setColour (templateTheme::ink(getLookAndFeel(), juce::Colour(0xff8d949e)));
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawFittedText ("STOP " + downText + "    /    START " + upText,
                    getLocalBounds().removeFromBottom (18), juce::Justification::centred, 1);
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (! getBarBounds().contains (event.position))
            return;

        const auto isSynced = timingModeValue != nullptr && timingModeValue->load() >= 0.5f;
        activeParameter = isSynced
                              ? (event.mods.isRightButtonDown()
                                     ? upSyncParameter : downSyncParameter)
                              : (event.mods.isRightButtonDown() ? upParameter : downParameter);

        if (activeParameter != nullptr)
        {
            activeParameter->beginChangeGesture();
            updateFromMouse (event);
        }
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (activeParameter != nullptr)
            updateFromMouse (event);
    }

    void mouseMove (const juce::MouseEvent& event) override
    {
        setMouseCursor (getBarBounds().contains (event.position)
                            ? juce::MouseCursor::LeftRightResizeCursor
                            : juce::MouseCursor::NormalCursor);
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (activeParameter != nullptr)
        {
            activeParameter->endChangeGesture();
            activeParameter = nullptr;
        }
    }

private:
    juce::Rectangle<float> getBarBounds() const
    {
        return getLocalBounds().toFloat().withTrimmedBottom (19.0f).reduced (1.0f);
    }

    void timerCallback() override
    {
        repaint();
    }

    void updateFromMouse (const juce::MouseEvent& event)
    {
        const auto width = static_cast<float> (juce::jmax (1, getWidth() - 10));
        const auto value = juce::jlimit (0.0f, 1.0f, (event.position.x - 5.0f) / width);
        const auto isSyncParameter = activeParameter == downSyncParameter
                                     || activeParameter == upSyncParameter;

        if (isSyncParameter)
        {
            const auto division = juce::jlimit
                                  (0, SimulantTransport::numSyncDivisions - 1,
                                   juce::roundToInt
                                       (value * (SimulantTransport::numSyncDivisions - 1)));
            activeParameter->setValueNotifyingHost
                (activeParameter->convertTo0to1 (static_cast<float> (division)));
        }
        else
        {
            activeParameter->setValueNotifyingHost (value);
        }

        if (isShowing()) repaint();
    }

    SimulantTransport& processor;
    juce::RangedAudioParameter* downParameter = nullptr;
    juce::RangedAudioParameter* upParameter = nullptr;
    std::atomic<float>* downValue = nullptr;
    std::atomic<float>* upValue = nullptr;
    juce::RangedAudioParameter* downSyncParameter = nullptr;
    juce::RangedAudioParameter* upSyncParameter = nullptr;
    std::atomic<float>* downSyncValue = nullptr;
    std::atomic<float>* upSyncValue = nullptr;
    std::atomic<float>* timingModeValue = nullptr;
    juce::RangedAudioParameter* activeParameter = nullptr;
};

class EnvelopeEditorComponent final : public juce::Component,
                                      public juce::SettableTooltipClient,
                                      private juce::Timer
{
public:
    EnvelopeEditorComponent(SimulantTransport& owner,juce::AudioProcessorValueTreeState& state):processor(owner)
    {
        const char* enabledIds[]{pitchCurveEnabledParameterId,filterCurveEnabledParameterId,volumeCurveEnabledParameterId};
        for(int target=0;target<3;++target)
        {
            enabled[target]=state.getParameter(enabledIds[target]);
            for(int direction=0;direction<2;++direction)
                for(int point=0;point<tc::slots;++point)
                {
                    auto& p=controls[target][direction][point];
                    if(point<tc::internalPoints)
                    {
                        p.x=state.getParameter(curvePointParameterId(target,direction,point,"X"));
                        p.y=state.getParameter(curvePointParameterId(target,direction,point,"Y"));
                    }
                    p.shape=state.getParameter(curvePointParameterId(target,direction,point,"Shape"));
                }
        }
        setName("ENVELOPE");
        setTooltip("Left STOP, right START. Drag points; double-click empty space to add, Alt-click to remove; Shift-drag a segment to bend it.");
        setMouseCursor(juce::MouseCursor::NormalCursor);
        startTimerHz(30);
    }
    ~EnvelopeEditorComponent() override { stopTimer(); endGestures(); }
    int selectedView() const noexcept { return view; }
    std::function<void()> onViewChanged;
    static juce::Colour viewColour(int v){const juce::Colour c[]{juce::Colour(0xff36a9ff),juce::Colour(0xffff9e3d),juce::Colour(0xffc779ff)};return c[v];}
    void mouseEnter(const juce::MouseEvent& event) override { updateEnvelopeCursor(event); }
    void mouseMove(const juce::MouseEvent& event) override { updateEnvelopeCursor(event); }
    void mouseExit(const juce::MouseEvent&) override
    {
        setMouseCursor(juce::MouseCursor::NormalCursor);
    }
    void paint(juce::Graphics& g) override
    {
        const auto graph=graphBounds();
        g.setColour(templateTheme::ink(getLookAndFeel(), juce::Colour(0xff08120d)));g.fillRoundedRectangle(graph,3.0f);
        g.setColour(templateTheme::ink(getLookAndFeel(), juce::Colour(0xff59616a)));g.drawRoundedRectangle(graph,3.0f,1.0f);
        for(int i=1;i<10;++i) g.drawVerticalLine(juce::roundToInt(graph.getX()+graph.getWidth()*float(i)/10.0f),graph.getY(),graph.getBottom());
        for(int i=1;i<=(view==0?2:3);++i) g.drawHorizontalLine(juce::roundToInt(graph.getY()+graph.getHeight()*float(i)/(view==0?3.0f:4.0f)),graph.getX(),graph.getRight());
        if(view==0)
        {
            g.setFont(juce::FontOptions(8.5f,juce::Font::bold));g.setColour(templateTheme::ink(getLookAndFeel(), juce::Colour(0xff8d949e)));
            g.drawText("100%",graph.toNearestInt().withY(juce::roundToInt(graph.getY()+graph.getHeight()/3.0f)-9).withHeight(9),juce::Justification::centredLeft,false);
            g.drawText("0%",graph.toNearestInt().withY(juce::roundToInt(graph.getY()+graph.getHeight()*2.0f/3.0f)-9).withHeight(9),juce::Justification::centredLeft,false);
        }
        const float alpha=isEnabledView(view)?1.0f:.42f;
        for(int direction=1;direction>=0;--direction)
        {
            const auto c=curve(view,direction);const auto colour=curveColour(view,direction);
            juce::Path path;
            for(int i=0;i<=192;++i)
            {
                const float x=float(i)/192.0f;const auto p=pointPosition(x,c.evaluate(x),graph);
                if(i==0)path.startNewSubPath(p);else path.lineTo(p);
            }
            g.setColour(colour.withAlpha(alpha));g.strokePath(path,juce::PathStrokeType(direction==0?1.8f:2.8f));
            for(int i=1;i<c.count-1;++i)
            {
                const auto& point=c.points[static_cast<std::size_t>(i)];
                const bool active=activeDirection==direction&&activePoint==point.slot;
                const float size=active?8.0f:6.0f;
                const auto handle=juce::Rectangle<float>(size,size).withCentre(pointPosition(point.x,point.y,graph));
                g.setColour(active?templateTheme::ink(getLookAndFeel(), juce::Colour(0xffffff72)):colour.withAlpha(alpha));
                if(direction==0)g.fillRect(handle);else g.fillEllipse(handle);
                g.setColour(templateTheme::ink(getLookAndFeel(), juce::Colour(0xff101616)));
                if(direction==0)g.drawRect(handle,1.0f);else g.drawEllipse(handle,1.0f);
            }
        }
        g.setFont(juce::FontOptions(9.0f,juce::Font::bold));
        g.setColour(templateTheme::ink(getLookAndFeel(), juce::Colour(0xffd95757)));g.drawText("L: STOP",graph.toNearestInt().reduced(5,3),juce::Justification::topLeft,false);
        g.setColour(templateTheme::ink(getLookAndFeel(), juce::Colour(0xff55c96b)));g.drawText("R: START",graph.toNearestInt().reduced(5,3),juce::Justification::topRight,false);
        if(activePoint>=0&&activeDirection>=0)
        {
            const auto& p=controls[view][activeDirection][activePoint];
            const float val=shaping?read(p.shape,0):read(p.y,0);
            const auto text=shaping?juce::String("BEND ")+juce::String(juce::roundToInt(val*100))+"%":juce::String(view==0?"SPEED ":"AMOUNT ")+juce::String(juce::roundToInt((view==0?tc::pitchSpeed(val):val)*100))+"%";
            g.setColour(templateTheme::ink(getLookAndFeel(), juce::Colour(0xffd7ffe0)));g.drawText(text,graph.toNearestInt().reduced(5,3),juce::Justification::centredBottom,false);
        }
        if(view == 0 && processor.isWaveformDisplayEnabled())
        {
            juce::Graphics::ScopedSaveState traceState(g);
            g.reduceClipRegion(graph.toNearestInt());
            std::array<float,SimulantTransport::waveformSampleCount> trace{};processor.copyWaveformSamples(trace);
            juce::Path path;bool active=false;
            for(std::size_t i=0;i<trace.size();++i)
            {
                if(trace[i]<-1.0f){active=false;continue;}
                const auto p=pointPosition(float(i)/float(trace.size()-1),tc::pitchY(trace[i]),graph);
                if(active)path.lineTo(p);else {path.startNewSubPath(p);active=true;}
            }
            g.setColour(templateTheme::ink(getLookAndFeel(), juce::Colour(0xffff3d3d)).withAlpha(.72f));g.strokePath(path,juce::PathStrokeType(1.6f));
        }
        paintTabs(g);
    }
    void mouseDown(const juce::MouseEvent& event) override
    {
        endGestures();
        if(event.getNumberOfClicks()>1)return;
        if(tabArea().contains(event.position))
        {
            for(int i=0;i<3;++i)if(tabBounds(i).contains(event.position))
            {
                if(ledBounds(i).expanded(4.0f).contains(event.position))
                    set(enabled[i],isEnabledView(i)?0.0f:1.0f);
                else { view=i; if(onViewChanged) onViewChanged(); }
                repaint();return;
            }
        }
        if(!graphBounds().contains(event.position)||(!event.mods.isLeftButtonDown()&&!event.mods.isRightButtonDown()))return;
        const int direction=event.mods.isRightButtonDown()?1:0;
        const int nearest=closest(event.position,direction);
        if(event.mods.isAltDown())
        {
            if(nearest>=0)set(controls[view][direction][nearest].x,-1.0f);
            repaint();return;
        }
        if(event.mods.isShiftDown())
        {
            activeDirection=direction;activePoint=curve(view,direction).segmentSlot(xAt(event.position));shaping=true;
            shapeOrigin=event.position.y;shapeInitial=read(controls[view][direction][activePoint].shape,0);
            begin(controls[view][direction][activePoint].shape);return;
        }
        if(nearest<0)return;
        activeDirection=direction;activePoint=nearest;
        auto& p=controls[view][direction][nearest];begin(p.x);begin(p.y);
    }
    void mouseDrag(const juce::MouseEvent& event) override
    {
        if(activePoint<0)return;
        auto& p=controls[view][activeDirection][activePoint];
        if(shaping) change(p.shape,std::clamp(shapeInitial+(shapeOrigin-event.position.y)/45.0f,-1.0f,1.0f));
        else {change(p.x,xAt(event.position));change(p.y,yAt(event.position));}
        repaint();
    }
    void mouseUp(const juce::MouseEvent&) override {endGestures();repaint();}
    void mouseDoubleClick(const juce::MouseEvent& event) override
    {
        if(!graphBounds().contains(event.position)||(!event.mods.isLeftButtonDown()&&!event.mods.isRightButtonDown()))return;
        endGestures();const int direction=event.mods.isRightButtonDown()?1:0;
        const int nearest=closest(event.position,direction);
        if(nearest>=0){set(controls[view][direction][nearest].shape,0.0f);repaint();return;}
        for(int i=0;i<tc::internalPoints;++i)
        {
            auto& p=controls[view][direction][i];
            if(read(p.x,-1)<0.0f){set(p.y,yAt(event.position));set(p.shape,0.0f);set(p.x,xAt(event.position));break;}
        }
        repaint();
    }
    void resetCurrentView()
    {
        endGestures();
        for(auto& direction:controls[view])for(auto& p:direction)for(auto* parameter:{p.x,p.y,p.shape})
            if(parameter!=nullptr)set(parameter,parameter->convertFrom0to1(parameter->getDefaultValue()));
        repaint();
    }
private:
    struct Parameters{juce::RangedAudioParameter* x=nullptr;juce::RangedAudioParameter* y=nullptr;juce::RangedAudioParameter* shape=nullptr;};
    std::array<std::array<std::array<Parameters,tc::slots>,2>,3> controls{};
    std::array<juce::RangedAudioParameter*,3> enabled{};
    SimulantTransport& processor;
    int view=0,activeDirection=-1,activePoint=-1;
    bool shaping=false;float shapeOrigin=0,shapeInitial=0;
    void timerCallback() override {if(isShowing())repaint();}
    void updateEnvelopeCursor(const juce::MouseEvent& event)
    {
        setMouseCursor(graphBounds().contains(event.position)
                           ? juce::MouseCursor::CrosshairCursor
                           : juce::MouseCursor::NormalCursor);
    }
    static float read(juce::RangedAudioParameter* p,float fallback) {return p!=nullptr?p->convertFrom0to1(p->getValue()):fallback;}
    static void begin(juce::RangedAudioParameter* p){if(p)p->beginChangeGesture();}
    static void change(juce::RangedAudioParameter* p,float v){if(p)p->setValueNotifyingHost(p->convertTo0to1(v));}
    static void end(juce::RangedAudioParameter* p){if(p)p->endChangeGesture();}
    static void set(juce::RangedAudioParameter* p,float v){begin(p);change(p,v);end(p);}
    void endGestures()
    {
        if(activePoint>=0){auto& p=controls[view][activeDirection][activePoint];if(shaping)end(p.shape);else{end(p.x);end(p.y);}}
        activePoint=activeDirection=-1;shaping=false;
    }
    bool isEnabledView(int v)const {return read(enabled[v],0)>=.5f;}
    tc::Curve curve(int v,int direction)const
    {
        std::array<float,tc::slots> x{},y{},shape{};
        for(int i=0;i<tc::slots;++i){const auto& p=controls[v][direction][i];x[i]=read(p.x,-1);y[i]=read(p.y,tc::defaultY(v,i));shape[i]=read(p.shape,0);}
        return tc::makeCurve(v,x,y,shape);
    }
    juce::Rectangle<float> graphBounds()const{return getLocalBounds().toFloat().withTrimmedBottom(22.0f).reduced(1.0f,3.0f);}
    juce::Rectangle<float> tabArea()const{return getLocalBounds().toFloat().removeFromBottom(21.0f).reduced(1.0f,0.0f);}
    juce::Rectangle<float> tabBounds(int i)const{const auto a=tabArea();const float w=(a.getWidth()-10.0f)/3.0f;return {a.getX()+(w+5.0f)*float(i),a.getY(),w,a.getHeight()};}
    juce::Rectangle<float> ledBounds(int i)const{const auto b=tabBounds(i);return juce::Rectangle<float>(6.35f,6.35f).withCentre({b.getX()+8.0f,b.getCentreY()});}
    static juce::Point<float> pointPosition(float x,float y,juce::Rectangle<float> g){return {g.getX()+x*g.getWidth(),g.getY()+y*g.getHeight()};}
    float xAt(juce::Point<float> p)const{const auto g=graphBounds();return std::clamp((p.x-g.getX())/g.getWidth(),.001f,.999f);}
    float yAt(juce::Point<float> p)const{const auto g=graphBounds();return std::clamp((p.y-g.getY())/g.getHeight(),0.0f,1.0f);}
    int closest(juce::Point<float> p,int direction)const
    {
        const auto c=curve(view,direction);int best=-1;float distance=10.0f;
        for(int i=1;i<c.count-1;++i){const auto& q=c.points[static_cast<std::size_t>(i)];const float d=p.getDistanceFrom(pointPosition(q.x,q.y,graphBounds()));if(d<distance){distance=d;best=q.slot;}}
        return best;
    }
    static juce::Colour curveColour(int v,int d){const juce::Colour c[3][2]{{juce::Colour(0xff35e7ff),juce::Colour(0xff3278ff)},{juce::Colour(0xffff9e3d),juce::Colour(0xffa96232)},{juce::Colour(0xffd76cff),juce::Colour(0xff5840bd)}};return c[v][d];}
    void paintTabs(juce::Graphics& g)const
    {
        const char* names[]{"PITCH","FILTER","VOLUME"};
        for(int i=0;i<3;++i)
        {
            const auto b=tabBounds(i).reduced(.5f,2.0f);const auto led=ledBounds(i);const auto colour=viewColour(i);
            g.setColour(templateTheme::ink(getLookAndFeel(), juce::Colour(i==view?0xff47432c:0xff242a30)));g.fillRoundedRectangle(b,3.0f);
            g.setColour(templateTheme::ink(getLookAndFeel(), juce::Colour(i==view?0xffd2b84f:0xff59616a)));g.drawRoundedRectangle(b,3.0f,1.0f);
            g.setColour(templateTheme::ink(getLookAndFeel(), juce::Colour(0xff303335)));g.fillEllipse(led.expanded(1.2f));
            if(isEnabledView(i)){g.setColour(colour.withAlpha(.2f));g.fillEllipse(led.expanded(3.0f));}
            g.setColour(colour.withAlpha(isEnabledView(i)?1.0f:.2f));g.fillEllipse(led);
            g.setColour(colour);g.setFont(juce::FontOptions(8.5f,juce::Font::bold));
            g.drawFittedText(names[i],b.toNearestInt().reduced(2,0).withTrimmedLeft(15),juce::Justification::centred,1,.72f);
        }
    }
};

class SequencerEnableLedComponent final : public juce::Component,
                                          public juce::SettableTooltipClient,
                                          private juce::Timer
{
public:
    explicit SequencerEnableLedComponent (juce::AudioProcessorValueTreeState& state)
        : parameter (state.getParameter (sequencerEnabledParameterId)),
          value (state.getRawParameterValue (sequencerEnabledParameterId))
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setName("PLAY SEQUENCER");
        getProperties().set("midiLearnId", sequencerEnabledParameterId);
        setTooltip ("Drive tape-stop transitions with the 64-step Play pattern.");
        startTimerHz (20);
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (4.0f);
        const auto enabled = value != nullptr && value->load() >= 0.5f;
        g.setColour (templateTheme::ink(getLookAndFeel(), juce::Colour(0xff343738)));
        g.fillEllipse (area.expanded (1.5f));
        if (enabled)
        {
            g.setColour (templateTheme::ink(getLookAndFeel(), juce::Colour(0xff35c6ff)).withAlpha (0.20f));
            g.fillEllipse (area.expanded (3.0f));
        }
        g.setColour (enabled ? templateTheme::ink(getLookAndFeel(), juce::Colour(0xff35c6ff))
                             : templateTheme::ink(getLookAndFeel(), juce::Colour(0xff35c6ff)).withAlpha (0.20f));
        g.fillEllipse (area);
        if (enabled)
        {
            g.setColour (templateTheme::ink(getLookAndFeel(), juce::Colour(0xffbcefff)).withAlpha (0.75f));
            g.fillEllipse (area.reduced (2.5f));
        }
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        if (! event.mods.isLeftButtonDown() || parameter == nullptr)
            return;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->getValue() < 0.5f ? 1.0f : 0.0f);
        parameter->endChangeGesture();
        repaint();
    }

private:
    void timerCallback() override { if (isShowing()) repaint(); }

    juce::RangedAudioParameter* parameter = nullptr;
    std::atomic<float>* value = nullptr;
};

class SequencerPanelComponent final : public juce::Component,
                                      public juce::SettableTooltipClient,
                                      private juce::Timer
{
public:
    SequencerPanelComponent (SimulantTransport& owner,
                             juce::AudioProcessorValueTreeState& state)
        : processor (owner),
          startValue (state.getRawParameterValue (sequencerStartParameterId)),
          endValue (state.getRawParameterValue (sequencerEndParameterId))
    {
        for (int step = 0; step < SimulantTransport::numSequencerSteps; ++step)
        {
            stepParameters[static_cast<size_t> (step)]
                = state.getParameter (sequencerStepParameterId (step));
            stepValues[static_cast<size_t> (step)]
                = state.getRawParameterValue (sequencerStepParameterId (step));
        }
        setMouseCursor (juce::MouseCursor::NormalCursor);
        setName("PLAY SEQUENCER");
        setTooltip ("64-step Play sequencer: drag to paint steps and reverse direction to invert them.");
        startTimerHz (30);
    }

    // The heading is painted by the parent; this component starts at the grid.
    // Keep one pixel of breathing room for the first row's stroked outline.
    static constexpr int gridTopInset = 29;

    // Only the visible step cells receive mouse input or the hand cursor.
    bool hitTest (int x, int y) override
    {
        return stepAt ({ static_cast<float> (x), static_cast<float> (y) }) >= 0;
    }

    void mouseEnter (const juce::MouseEvent& event) override { updateStepCursor (event); }
    void mouseMove (const juce::MouseEvent& event) override { updateStepCursor (event); }
    void mouseExit (const juce::MouseEvent&) override
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
    }

    void paint (juce::Graphics& g) override
    {
        const auto start = juce::jlimit(1, SimulantTransport::numSequencerSteps, getIntegerValue(startValue, 1));
        const auto end = juce::jlimit(start, SimulantTransport::numSequencerSteps, getIntegerValue(endValue, SimulantTransport::numSequencerSteps));
        const auto activeStep = processor.getCurrentSequencerStep();
        for (int step = 0; step < SimulantTransport::numSequencerSteps; ++step)
        {
            const auto bounds = getStepBounds (step);
            const auto on = stepValues[static_cast<size_t> (step)] != nullptr
                            && stepValues[static_cast<size_t> (step)]->load() >= 0.5f;
            const auto insideLength = step >= start - 1 && step < end;

            auto fill = on ? templateTheme::ink(getLookAndFeel(), juce::Colour(0xff223749)) : templateTheme::ink(getLookAndFeel(), juce::Colour(0xff242a30));
            auto border = on ? templateTheme::ink(getLookAndFeel(), juce::Colour(0xff168bd4)) : templateTheme::ink(getLookAndFeel(), juce::Colour(0xff59616a));

            if (! insideLength)
            {
                fill = fill.withAlpha (0.30f);
                border = border.withAlpha (0.30f);
            }
            else if (step / 4 % 2 != 0)
            {
                fill = fill.brighter (0.12f);
            }

            g.setColour (fill);
            g.fillRoundedRectangle (bounds, 1.4f);
            g.setColour (step == activeStep ? templateTheme::ink(getLookAndFeel(), juce::Colour(0xffffff8a))
                                            : border);
            g.drawRoundedRectangle (bounds, 1.4f, step == activeStep ? 2.0f : 1.0f);
        }
    }

    void mouseDown (const juce::MouseEvent& event) override
    {
        stepDragActive = false;
        lastPaintedStep = -1;
        paintDirection = 0;
        const auto step = stepAt (event.position);
        if (step >= 0)
        {
            const auto currentlyOn = stepValues[static_cast<size_t> (step)] != nullptr
                                     && stepValues[static_cast<size_t> (step)]->load() >= 0.5f;
            paintStepsOn = ! currentlyOn;
            stepDragActive = true;
            setStep (step, paintStepsOn);
            return;
        }
    }

    void mouseDrag (const juce::MouseEvent& event) override
    {
        if (!stepDragActive) return;
        const auto step = stepAt (event.position);
        if (step < 0 || step == lastPaintedStep) return;

        // Invert the paint state whenever horizontal direction reverses.
        // Fill intermediate cells within a row even during a fast drag.
        if (lastPaintedStep >= 0 && step / 32 == lastPaintedStep / 32)
        {
            const int direction = step > lastPaintedStep ? 1 : -1;
            if (paintDirection != 0 && direction != paintDirection)
            {
                paintStepsOn = !paintStepsOn;
                setStep(lastPaintedStep, paintStepsOn);
            }
            paintDirection = direction;
            while (lastPaintedStep != step)
                setStep(lastPaintedStep + direction, paintStepsOn);
        }
        else
        {
            // Changing rows starts a new horizontal run without changing the paint state.
            paintDirection = 0;
            setStep(step, paintStepsOn);
        }
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        stepDragActive = false;
        lastPaintedStep = -1;
        paintDirection = 0;
    }

private:
    void updateStepCursor (const juce::MouseEvent& event)
    {
        setMouseCursor (stepAt (event.position) >= 0
                            ? juce::MouseCursor::PointingHandCursor
                            : juce::MouseCursor::NormalCursor);
    }

    void timerCallback() override { if (isShowing()) repaint(); }

    juce::Rectangle<float> designRect (float x, float y, float width,
                                       float height) const
    {
        // Preserve the original full-panel mapping after removing the heading area.
        const auto fullHeight = static_cast<float> (getHeight() + gridTopInset);
        return { x * static_cast<float> (getWidth()) / designWidth,
                 y * fullHeight / designHeight - static_cast<float> (gridTopInset),
                 width * static_cast<float> (getWidth()) / designWidth,
                 height * fullHeight / designHeight };
    }

    juce::Rectangle<float> getStepBounds (int step) const
    {
        const auto row = step / 32;
        const auto column = step % 32;
        const auto columnWidth = designWidth / 32.0f;
        const auto cell = designRect (column * columnWidth, 22.0f + row * 18.0f,
                                      columnWidth, 17.0f);
        const auto side = juce::jmin (cell.getWidth() - 2.0f, cell.getHeight() - 2.0f);
        return juce::Rectangle<float> (side, side).withCentre (cell.getCentre());
    }

    int stepAt (juce::Point<float> position) const
    {
        for (int step = 0; step < SimulantTransport::numSequencerSteps; ++step)
            if (getStepBounds (step).contains (position))
                return step;
        return -1;
    }

    static int getIntegerValue (const std::atomic<float>* value, int fallback)
    {
        return value != nullptr ? juce::roundToInt (value->load()) : fallback;
    }

    static void setActualValue (juce::RangedAudioParameter* parameter, float value)
    {
        if (parameter == nullptr)
            return;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        parameter->endChangeGesture();
    }

    void setStep (int step, bool enabled)
    {
        if (step < 0 || step >= SimulantTransport::numSequencerSteps)
            return;
        setActualValue (stepParameters[static_cast<size_t> (step)], enabled ? 1.0f : 0.0f);
        lastPaintedStep = step;
        if (isShowing()) repaint();
    }

    SimulantTransport& processor;
    std::atomic<float>* startValue = nullptr;
    std::atomic<float>* endValue = nullptr;
    std::array<juce::RangedAudioParameter*, SimulantTransport::numSequencerSteps>
        stepParameters {};
    std::array<std::atomic<float>*, SimulantTransport::numSequencerSteps>
        stepValues {};
    bool stepDragActive = false;
    bool paintStepsOn = false;
    int paintDirection = 0;
    int lastPaintedStep = -1;
    static constexpr float designWidth = 690.0f;
    static constexpr float designHeight = 58.0f;
};

class SetupPanelComponent final : public juce::Component,
                                  private juce::Timer
{
public:
    SetupPanelComponent (SimulantTransport& owner,
                         juce::LookAndFeel* buttonLookAndFeel,
                         std::function<void()> settingsChanged)
        : processor (owner), onSettingsChanged (std::move (settingsChanged))
    {
        for (auto* button : { &fullSpeedMuteButton, &buttonDisplayButton,
                              &waveformDisplayButton })
        {
            button->setLookAndFeel (buttonLookAndFeel);
            button->setClickingTogglesState (true);
            button->getProperties().set("greenLedLabel", true);
            button->getProperties().set("compactSyncLed", true);
            button->setColour (juce::TextButton::buttonColourId,
                               juce::Colour (0xffc2c4c3));
            button->setColour (juce::TextButton::buttonOnColourId,
                               juce::Colour (0xff4fac61));
            addAndMakeVisible (*button);
        }

        buttonDisplayButton.setColour (juce::TextButton::buttonOnColourId,
                                       juce::Colour (0xff168bd4));
        waveformDisplayButton.setColour (juce::TextButton::buttonOnColourId,
                                         juce::Colour (0xff168bd4));

        fullSpeedMuteButton.setToggleState (processor.isFullSpeedMuteEnabled(),
                                             juce::dontSendNotification);
        buttonDisplayButton.setToggleState (processor.isButtonDisplayReversed(),
                                             juce::dontSendNotification);
        waveformDisplayButton.setToggleState (processor.isWaveformDisplayEnabled(),
                                               juce::dontSendNotification);

        fullSpeedMuteButton.setName("FULL SPEED MUTE");
        fullSpeedMuteButton.getProperties().set("midiLearnId", fullSpeedMuteParameterId);
        fullSpeedMuteButton.setTooltip
            ("Mute the dry output at full speed for send-effect use");
        buttonDisplayButton.setName("BUTTON DISPLAY");
        buttonDisplayButton.getProperties().set("midiLearnId", "transport_reverseDisplay");
        buttonDisplayButton.setTooltip
            ("Swap the Play and Stop icons without changing the audio behaviour");
        waveformDisplayButton.setName("WAVEFORM DISPLAY");
        waveformDisplayButton.getProperties().set("midiLearnId", "transport_traceDisplay");
        waveformDisplayButton.setTooltip
            ("Show or hide the persistent tape-speed trace on the PITCH envelope");

        fullSpeedMuteButton.onClick = [this]
        {
            processor.setFullSpeedMuteEnabled (fullSpeedMuteButton.getToggleState());
            updateButtonText();
            if (onSettingsChanged)
                onSettingsChanged();
        };

        buttonDisplayButton.onClick = [this]
        {
            processor.setButtonDisplayReversed (buttonDisplayButton.getToggleState());
            updateButtonText();
            if (onSettingsChanged)
                onSettingsChanged();
        };

        waveformDisplayButton.onClick = [this]
        {
            processor.setWaveformDisplayEnabled
                (waveformDisplayButton.getToggleState());
            updateButtonText();
            if (onSettingsChanged)
                onSettingsChanged();
        };

        updateButtonText();
        startTimerHz (20);
    }

    ~SetupPanelComponent() override
    {
        stopTimer();
        fullSpeedMuteButton.setLookAndFeel (nullptr);
        buttonDisplayButton.setLookAndFeel (nullptr);
        waveformDisplayButton.setLookAndFeel (nullptr);
    }

    void resized() override
    {
        fullSpeedMuteButton.setBounds (2, 0, getWidth() - 4, 22);
        buttonDisplayButton.setBounds (2, 24, getWidth() - 4, 22);
        waveformDisplayButton.setBounds (2, 48, getWidth() - 4, 22);
    }

private:
    void timerCallback() override
    {
        if (!isShowing()) return;
        const auto enabled = processor.isFullSpeedMuteEnabled();
        fullSpeedMuteButton.setToggleState(enabled, juce::dontSendNotification);
        buttonDisplayButton.setToggleState(processor.isButtonDisplayReversed(), juce::dontSendNotification);
        waveformDisplayButton.setToggleState(processor.isWaveformDisplayEnabled(), juce::dontSendNotification);
        updateButtonText();
    }

    void updateButtonText()
    {
        fullSpeedMuteButton.setButtonText ("FULL SPEED MUTE");
        buttonDisplayButton.setButtonText (buttonDisplayButton.getToggleState() ? "REVERSED" : "NORMAL");
        waveformDisplayButton.setButtonText ("WAVEFORM");
    }

    SimulantTransport& processor;
    std::function<void()> onSettingsChanged;
    juce::TextButton fullSpeedMuteButton;
    juce::TextButton buttonDisplayButton;
    juce::TextButton waveformDisplayButton;
};
}

SimulantTransportPanel::SimulantTransportPanel (SimulantTransport& p, juce::LookAndFeel& shared, std::function<std::optional<float>(const juce::String&)> saved)
    : processor (p), sharedKnobLookAndFeel(shared), savedValue(std::move(saved))
{
    auto& state = processor.getValueTreeState();

    setOpaque (false);

    smallButtonLookAndFeel = std::make_unique<TapeStopButtonLookAndFeel>(sharedKnobLookAndFeel);
    setupButton.setLookAndFeel (smallButtonLookAndFeel.get());
    upButton.setLookAndFeel (smallButtonLookAndFeel.get());
    downButton.setLookAndFeel (smallButtonLookAndFeel.get());
    triggerModeButton.setLookAndFeel (smallButtonLookAndFeel.get());
    triggerModeButton.getProperties().set("playModeLed", true);
    timingModeButton.setLookAndFeel (smallButtonLookAndFeel.get());
    timingModeButton.getProperties().set("greenLedLabel", true);
    timingModeButton.getProperties().set("compactSyncLed", true);
    envelopeResetButton.setLookAndFeel (smallButtonLookAndFeel.get());
    sequencerViewButton.setLookAndFeel (smallButtonLookAndFeel.get());

    setupButton.setButtonText (juce::String());
    setupButton.getProperties().set("setupCog", true);
    setupButton.setClickingTogglesState (true);
    setupButton.setTooltip ("Adjust full-speed muting, trigger icon orientation and trace visibility.");
    setupButton.onClick = [this]
    {
        showSetupPanel (setupButton.getToggleState());
    };
    addAndMakeVisible (setupButton);

    const auto configureDirection = [this](juce::TextButton& body, juce::TextButton& led, bool up)
    {
        body.setClickingTogglesState(false);
        body.setTriggeredOnMouseDown(true);
        body.getProperties().set("embeddedLed", true);
        addAndMakeVisible(body);
        led.setLookAndFeel(smallButtonLookAndFeel.get());
        led.setClickingTogglesState(true);
        led.getProperties().set("directionLed", true);
        led.getProperties().set("startDirection", up);
        addAndMakeVisible(led);
        body.onClick = [this, up]
        {
            auto& parameterState = processor.getValueTreeState();
            if (processor.getCurrentSequencerStep() < 0)
                if (auto* engage = parameterState.getParameter(engageParameterId))
                {
                    engage->beginChangeGesture();
                    engage->setValueNotifyingHost(up ? 0.0f : 1.0f);
                    engage->endChangeGesture();
                }
            if (auto* trigger = parameterState.getParameter(up ? upRetriggerParameterId : downRetriggerParameterId))
            {
                trigger->beginChangeGesture();
                if (trigger->getValue() >= 0.5f) trigger->setValueNotifyingHost(0.0f);
                trigger->setValueNotifyingHost(1.0f);
                trigger->setValueNotifyingHost(0.0f);
                trigger->endChangeGesture();
            }
        };
    };
    configureDirection(upButton, upPowerButton, true);
    configureDirection(downButton, downPowerButton, false);
    envelopeResetButton.getProperties().set("resetIcon", true);
    envelopeResetButton.setButtonText(juce::String());

    triggerModeButton.setColour (juce::TextButton::buttonColourId,
                                 juce::Colour (0xffc2c4c3));
    triggerModeButton.setColour (juce::TextButton::buttonOnColourId,
                                 juce::Colour (0xffc2c4c3));
    timingModeButton.setColour (juce::TextButton::buttonColourId,
                                juce::Colour (0xffc2c4c3));
    timingModeButton.setColour (juce::TextButton::buttonOnColourId,
                                juce::Colour (0xffc2c4c3));
    envelopeResetButton.setColour (juce::TextButton::buttonColourId,
                                   juce::Colour (0xffc2c4c3));
    envelopeResetButton.setColour (juce::TextButton::buttonOnColourId,
                                   juce::Colour (0xffc2c4c3));
    sequencerViewButton.setColour (juce::TextButton::buttonColourId,
                                   juce::Colour (0xffc2c4c3));
    sequencerViewButton.setColour (juce::TextButton::buttonOnColourId,
                                   juce::Colour (0xff168bd4));
    sequencerSyncButton.setLookAndFeel (smallButtonLookAndFeel.get());
    sequencerSyncButton.getProperties().set("greenLedLabel", true);
    sequencerSyncButton.getProperties().set("compactSyncLed", true);
    sequencerSyncButton.getProperties().set("centredLedLabel", true);
    sequencerSyncButton.getProperties().set("midiLearnId", sequencerClockModeParameterId);
    sequencerSyncButton.setColour (juce::TextButton::buttonColourId,
                                   juce::Colour (0xffc2c4c3));
    sequencerSyncButton.setColour (juce::TextButton::buttonOnColourId,
                                   juce::Colour (0xff55c96b));
    sequencerResetButton.setLookAndFeel (smallButtonLookAndFeel.get());
    sequencerResetButton.setColour (juce::TextButton::buttonColourId,
                                    juce::Colour (0xffc2c4c3));
    sequencerResetButton.setColour (juce::TextButton::buttonOnColourId,
                                    juce::Colour (0xffc2c4c3));

    upAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>
                    (state, upEnabledParameterId, upPowerButton);
    downAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>
                      (state, downEnabledParameterId, downPowerButton);

    triggerModeButton.onClick = [this]
    {
        if (auto* parameter = processor.getValueTreeState().getParameter (triggerModeParameterId))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (parameter->getValue() < 0.5f ? 1.0f : 0.0f);
            parameter->endChangeGesture();
            updateTriggerModeText();
        }
    };
    addAndMakeVisible (triggerModeButton);

    timingModeButton.setTooltip
        ("Switch between continuous seconds and host-tempo divisions");
    timingModeButton.onClick = [this]
    {
        if (auto* parameter = processor.getValueTreeState().getParameter (timingModeParameterId))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost (parameter->getValue() < 0.5f ? 1.0f : 0.0f);
            parameter->endChangeGesture();
            updateTimingModeText();
        }
    };
    addAndMakeVisible (timingModeButton);

    envelopeResetButton.setTooltip
        ("Reset both curves in the selected graph view");
    envelopeResetButton.onClick = [this]
    {
        if (auto* display = static_cast<EnvelopeEditorComponent*> (envelopeEditor.get()))
            display->resetCurrentView();
    };
    addAndMakeVisible (envelopeResetButton);

    sequencerViewButton.setClickingTogglesState (true);
    sequencerViewButton.setTooltip
        ("Switch the bottom panel between tape controls and the 64-step sequencer");
    sequencerViewButton.onClick = [this]
    {
        showSequencerPanel (sequencerViewButton.getToggleState());
    };
    addAndMakeVisible (sequencerViewButton);

    sequencerSyncButton.setClickingTogglesState(true);
    sequencerSyncButton.setTooltip("Switch the Play sequencer between host-synchronised note divisions and free-running milliseconds.");
    sequencerSyncButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    sequencerSyncButton.onClick = [this]
    {
        if (auto* parameter = processor.getValueTreeState().getParameter(sequencerClockModeParameterId))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(parameter->getValue() < 0.5f ? 1.0f : 0.0f);
            parameter->endChangeGesture();
            updatePlayDialVisibility();
        }
    };
    addAndMakeVisible(sequencerSyncButton);

    sequencerResetButton.setTooltip("Clear all 64 Play sequencer steps.");
    sequencerResetButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    sequencerResetButton.onClick = [this]
    {
        for (int step = 0; step < SimulantTransport::numSequencerSteps; ++step)
            if (auto* parameter = processor.getValueTreeState().getParameter(sequencerStepParameterId(step)))
            {
                parameter->beginChangeGesture();
                parameter->setValueNotifyingHost(parameter->convertTo0to1(0.0f));
                parameter->endChangeGesture();
            }
    };
    addAndMakeVisible(sequencerResetButton);

    mainTrigger = std::make_unique<MainTriggerComponent> (processor);
    timingBar = std::make_unique<TimingBarComponent> (processor, state);
    auto editor = std::make_unique<EnvelopeEditorComponent> (processor, state);
    editor->onViewChanged = [this] { updateQuickControls(); };
    envelopeEditor = std::move(editor);
    setupPanel = std::make_unique<SetupPanelComponent>
                 (processor, smallButtonLookAndFeel.get(), [] {});
    sequencerEnableLed = std::make_unique<SequencerEnableLedComponent> (state);
    sequencerPanel = std::make_unique<SequencerPanelComponent> (processor, state);
    addAndMakeVisible (*mainTrigger);
    addAndMakeVisible (*timingBar);
    addAndMakeVisible (*envelopeEditor);
    addAndMakeVisible (*setupPanel);
    addAndMakeVisible (*sequencerEnableLed);
    addAndMakeVisible (*sequencerPanel);
    setupPanel->setVisible (false);
    sequencerPanel->setVisible (false);

    muteAtSlider.setTooltip ("Mutes when the STOP/START travel marker reaches this position");

    for (auto* slider : { &muteAtSlider, &pitchAmountSlider, &filterAmountSlider, &volumeAmountSlider,
                          &driveSlider, &wowSlider, &flutterSlider,
                          &fluxSlider, &mixSlider })
    {
        slider->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider->setLookAndFeel (&sharedKnobLookAndFeel);
        slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 18);
        slider->setMouseDragSensitivity(80);
        slider->setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xff8d949e).brighter(0.18f));
        slider->setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        slider->setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        addAndMakeVisible (*slider);
    }

    pitchAmountSlider.setTooltip ("Scale the signed playback-speed deviation from normal speed.");
    filterAmountSlider.setTooltip ("Maximum low-pass filtering reached by the curve");
    volumeAmountSlider.setTooltip ("Maximum volume reduction reached by the curve");
    driveSlider.setTooltip ("Tape-style saturation amount");
    wowSlider.setTooltip ("Slow tape-speed variation at 0.33 Hz");
    flutterSlider.setTooltip ("Fast tape-speed variation at 6.5 Hz");
    fluxSlider.setTooltip ("Irregular pitch and playback instability during STOP and START");
    mixSlider.setTooltip ("Dry and processed signal balance");

    muteAtAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
                       (state, muteAtParameterId, muteAtSlider);
    pitchAmountAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
        (state, pitchAmountParameterId, pitchAmountSlider);
    filterAmountAttachment
        = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
          (state, filterAmountParameterId, filterAmountSlider);
    volumeAmountAttachment
        = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
          (state, volumeAmountParameterId, volumeAmountSlider);
    driveAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
                      (state, driveParameterId, driveSlider);
    wowAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
                    (state, wowParameterId, wowSlider);
    flutterAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
                        (state, flutterParameterId, flutterSlider);
    fluxAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
                     (state, fluxParameterId, fluxSlider);
    mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>
                    (state, mixParameterId, mixSlider);

    for (auto* label : { &muteAtValueLabel, &pitchAmountValueLabel, &filterAmountValueLabel, &volumeAmountValueLabel,
                         &driveValueLabel, &wowValueLabel,
                         &flutterValueLabel, &fluxValueLabel, &mixValueLabel })
    {
        label->setColour (juce::Label::textColourId, juce::Colour (0xff8d949e));
        label->setFont (juce::FontOptions (10.5f, juce::Font::bold));
        label->setJustificationType (juce::Justification::centredTop);
        label->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (*label);
    }

    triggerModeButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    upPowerButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    downPowerButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    updateTriggerModeText();
    updateTimingModeText();
    updateBottomControlText();
    updateMotionButtonColours();
    characterBankButton.setLookAndFeel(smallButtonLookAndFeel.get());
    characterBankButton.setClickingTogglesState(true);
    characterBankButton.setTooltip("Switch between Drive, Mute At, Blend and Wow, Flutter, Flux without changing their settings.");
    characterBankButton.setName("CHARACTER BANK");
    characterBankButton.onClick = [this] { showingMotionBank = characterBankButton.getToggleState(); updateQuickControls(); };
    addAndMakeVisible(characterBankButton);
    sequencerViewButton.setButtonText("SEQ");
    sequencerViewButton.getProperties().set("embeddedLed", true);
    sequencerViewButton.setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xffc2c4c3));
    const auto mark = [](juce::Component& control, const char* id, const char* name) { control.getProperties().set("midiLearnId", id); control.setName(name); };
    mark(upPowerButton, upEnabledParameterId, "START"); mark(downPowerButton, downEnabledParameterId, "STOP");
    mark(upButton, upRetriggerParameterId, "START"); mark(downButton, downRetriggerParameterId, "STOP");
    mark(triggerModeButton, triggerModeParameterId, "PLAY MODE"); mark(timingModeButton, timingModeParameterId, "TIMING MODE");
    mark(muteAtSlider, muteAtParameterId, "MUTE AT");
    mark(pitchAmountSlider, pitchAmountParameterId, "PITCH AMOUNT");
    mark(filterAmountSlider, filterAmountParameterId, "FILTER AMOUNT"); mark(volumeAmountSlider, volumeAmountParameterId, "VOLUME AMOUNT");
    mark(driveSlider, driveParameterId, "DRIVE"); mark(wowSlider, wowParameterId, "WOW"); mark(flutterSlider, flutterParameterId, "FLUTTER");
    mark(fluxSlider, fluxParameterId, "FLUX"); mark(mixSlider, mixParameterId, "TRANSPORT BLEND");
    upButton.setTooltip("Retrigger acceleration from stopped speed; LED enables its transition.");
    downButton.setTooltip("Retrigger deceleration from full speed; LED enables its transition.");
    upPowerButton.setTooltip("Enable the acceleration transition.");
    downPowerButton.setTooltip("Enable the deceleration transition.");
    triggerModeButton.setTooltip("Select momentary or latching playback control.");
    setupButton.setName("SETUP"); sequencerViewButton.setName("PLAY SEQUENCER"); envelopeResetButton.setName("ENVELOPE RESET");
    sequencerSyncButton.setName("PLAY SEQUENCER SYNC");
    sequencerResetButton.setName("PLAY SEQUENCER RESET");
    sequencerViewButton.setTooltip("Drive tape-stop transitions with the 64-step Play pattern.");
    std::array<ResetSlider*, 9> resetSliders { &muteAtSlider, &pitchAmountSlider, &filterAmountSlider, &volumeAmountSlider, &driveSlider, &wowSlider, &flutterSlider, &fluxSlider, &mixSlider };
    std::array<TargetLabel*, 9> targetLabels { &muteAtValueLabel, &pitchAmountValueLabel, &filterAmountValueLabel, &volumeAmountValueLabel, &driveValueLabel, &wowValueLabel, &flutterValueLabel, &fluxValueLabel, &mixValueLabel };
    const std::array<const char*, 9> resetIds { muteAtParameterId, pitchAmountParameterId, filterAmountParameterId, volumeAmountParameterId, driveParameterId, wowParameterId, flutterParameterId, fluxParameterId, mixParameterId };
    for (size_t i = 0; i < resetSliders.size(); ++i)
    {
        auto* slider = resetSliders[i]; auto* label = targetLabels[i]; const juce::String id(resetIds[i]);
        slider->setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffd2b84f));
        slider->reset = [this, slider, id](bool init) {
            if (auto* parameter = processor.getValueTreeState().getParameter(id))
            {
                const auto factory = parameter->convertFrom0to1(parameter->getDefaultValue());
                slider->setValue(init || !savedValue ? factory : savedValue(id).value_or(factory), juce::sendNotificationSync);
            }
        };
        slider->textFromValueFunction = [](double value) { return juce::String(juce::roundToInt(value)) + "%"; };
        slider->valueFromTextFunction = [](const juce::String& text) { return text.getDoubleValue(); };
        slider->updateText();
        label->headingStyle = true;
        label->parameterId = id;
        label->setName(slider->getName()); label->setTooltip(slider->getTooltip());
        label->setInterceptsMouseClicks(true, false);
    }
    // All nine controls share four compact slots; attachments remain independent.
    for (auto* slider : resetSliders)
        slider->setTextBoxStyle(juce::Slider::TextBoxBelow, false, 44, 18);
    for (auto* label : targetLabels)
        label->compactHeading = true;
    const std::array<ResetSlider*, 3> amounts { &pitchAmountSlider, &filterAmountSlider, &volumeAmountSlider };
    for (int i=0; i<3; ++i)
    {
        const auto colour = EnvelopeEditorComponent::viewColour(i);
        amounts[static_cast<size_t>(i)]->setColour(juce::Slider::rotarySliderFillColourId, colour);
    }
    const std::array<const char*, 5> playIds { sequencerResolutionParameterId,
        sequencerFreeRateParameterId, sequencerStartParameterId, sequencerEndParameterId, sequencerOffsetParameterId };
    const std::array<const char*, 5> playNames { "RATE", "RATE", "BEGIN", "END", "OFFSET" };
    const std::array<const char*, 5> playHelp {
        "Set the host-synchronised Play step duration in note divisions.",
        "Set the free-running Play step duration in milliseconds.",
        "Set the first step of the inclusive Play loop range.",
        "Set the last step of the inclusive Play loop range.",
        "Rotate playback phase inside the Play loop without moving its boundaries." };
    for (size_t i = 0; i < playDials.size(); ++i)
    {
        auto& dial = playDials[i];
        auto& label = playLabels[i];
        const juce::String id(playIds[i]);
        dial.getProperties().set("standardValueFont", true);
        dial.setLookAndFeel(&sharedKnobLookAndFeel);
        dial.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        dial.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
        dial.setMouseDragSensitivity(80);
        dial.setColour(juce::Slider::rotarySliderFillColourId, juce::Colour(0xffd2b84f));
        dial.setColour(juce::Slider::textBoxTextColourId, juce::Colour(0xff8d949e).brighter(0.18f));
        dial.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        dial.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        dial.setName(playNames[i]); dial.setTooltip(playHelp[i]);
        dial.getProperties().set("midiLearnId", id);
        addAndMakeVisible(dial);
        playAttachments[i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(state, id, dial);
        dial.reset = [this, i, id](bool init) {
            if (auto* parameter = processor.getValueTreeState().getParameter(id))
            {
                const auto factory = parameter->convertFrom0to1(parameter->getDefaultValue());
                playDials[i].setValue(init || !savedValue ? factory : savedValue(id).value_or(factory), juce::sendNotificationSync);
            }
        };
        label.setText(playNames[i], juce::dontSendNotification);
        label.setName(playNames[i]); label.setTooltip(playHelp[i]);
        label.setColour(juce::Label::textColourId, juce::Colour(0xff8d949e));
        label.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        label.setJustificationType(juce::Justification::centredTop);
        label.setInterceptsMouseClicks(true, false);
        addAndMakeVisible(label);
    }
    playDials[0].textFromValueFunction = [](double value) {
        return SimulantTransport::sequencerResolutionName(juce::roundToInt(value));
    };
    playDials[0].valueFromTextFunction = [](const juce::String& text) {
        for (int i = 0; i < SimulantTransport::numSequencerResolutions; ++i)
            if (text.trim().equalsIgnoreCase(SimulantTransport::sequencerResolutionName(i))) return static_cast<double>(i);
        return text.getDoubleValue();
    };
    playDials[1].textFromValueFunction = [](double value) { return juce::String(juce::roundToInt(value)) + " ms"; };
    playDials[1].valueFromTextFunction = [](const juce::String& text) { return text.getDoubleValue(); };
    playDials[2].constrain = [this](double value) {
        return juce::jlimit(1.0, juce::jlimit(1.0, 64.0, playDials[3].getValue()), value);
    };
    playDials[3].constrain = [this](double value) {
        return juce::jlimit(juce::jlimit(1.0, 64.0, playDials[2].getValue()), 64.0, value);
    };
    for (auto& dial : playDials) dial.updateText();
    updatePages();
    startTimerHz (30);

}

SimulantTransportPanel::~SimulantTransportPanel()
{
    stopTimer();
    for (auto& dial : playDials) dial.setLookAndFeel(nullptr);
    setupPanel.reset();
    characterBankButton.setLookAndFeel(nullptr);
    setupButton.setLookAndFeel (nullptr);
    upButton.setLookAndFeel (nullptr);
    downButton.setLookAndFeel (nullptr);
    triggerModeButton.setLookAndFeel (nullptr);
    timingModeButton.setLookAndFeel (nullptr);
    upPowerButton.setLookAndFeel(nullptr);
    downPowerButton.setLookAndFeel(nullptr);
    envelopeResetButton.setLookAndFeel (nullptr);
    sequencerViewButton.setLookAndFeel (nullptr);
    sequencerSyncButton.setLookAndFeel (nullptr);
    sequencerResetButton.setLookAndFeel (nullptr);
    muteAtSlider.setLookAndFeel (nullptr);
    pitchAmountSlider.setLookAndFeel (nullptr);
    filterAmountSlider.setLookAndFeel (nullptr);
    volumeAmountSlider.setLookAndFeel (nullptr);
    driveSlider.setLookAndFeel (nullptr);
    wowSlider.setLookAndFeel (nullptr);
    flutterSlider.setLookAndFeel (nullptr);
    fluxSlider.setLookAndFeel (nullptr);
    mixSlider.setLookAndFeel (nullptr);
}

void SimulantTransportPanel::timerCallback()
{
    if (!isShowing()) return;
    triggerModeButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    upPowerButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    downPowerButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    updateTriggerModeText();
    updateTimingModeText();
    updateBottomControlText();
    updateMotionButtonColours();
    updatePlayDialVisibility();
}

void SimulantTransportPanel::updateTimingModeText()
{
    const auto* mode = processor.getValueTreeState().getRawParameterValue (timingModeParameterId);
    timingModeButton.setButtonText ("SYNC");
    timingModeButton.setToggleState(mode != nullptr && mode->load() >= 0.5f, juce::dontSendNotification);
}

void SimulantTransportPanel::updateTargetHighlights(
    const std::function<std::optional<juce::Colour>(const juce::String&)>& assignedColour)
{
    // Only headings change colour; the amount rotaries retain their own
    // envelope accents independently of sequencer assignment.
    const std::array<TargetLabel*, 9> labels { &muteAtValueLabel, &pitchAmountValueLabel,
        &filterAmountValueLabel, &volumeAmountValueLabel, &driveValueLabel,
        &wowValueLabel, &flutterValueLabel, &fluxValueLabel, &mixValueLabel };
    for (auto* label : labels)
    {
        const auto colour = assignedColour(label->parameterId).value_or(templateTheme::ink(sharedKnobLookAndFeel, juce::Colour(0xff8d949e)));
        if (label->findColour(juce::Label::textColourId) != colour)
        {
            label->setColour(juce::Label::textColourId, colour);
            label->repaint();
        }
    }
}

void SimulantTransportPanel::updateBottomControlText()
{
    muteAtValueLabel.setText("MUTE AT", juce::dontSendNotification);
    pitchAmountValueLabel.setText("PTCH AMT", juce::dontSendNotification);
    filterAmountValueLabel.setText("FLTR AMT", juce::dontSendNotification);
    volumeAmountValueLabel.setText("VOL AMT", juce::dontSendNotification);
    driveValueLabel.setText("DRIVE", juce::dontSendNotification);
    wowValueLabel.setText("WOW", juce::dontSendNotification);
    flutterValueLabel.setText("FLUTTER", juce::dontSendNotification);
    fluxValueLabel.setText("FLUX", juce::dontSendNotification);
    mixValueLabel.setText("BLEND", juce::dontSendNotification);
}

void SimulantTransportPanel::updateTriggerModeText()
{
    const auto* mode = processor.getValueTreeState().getRawParameterValue (triggerModeParameterId);
    const bool toggleMode = mode != nullptr && mode->load() >= 0.5f;
    triggerModeButton.setButtonText (toggleMode ? "T" : "M");
    triggerModeButton.setToggleState(toggleMode, juce::dontSendNotification);
}

void SimulantTransportPanel::updateMotionButtonColours()
{
    const auto motion = processor.getMotionDirection();
    const auto* upEnabledValue = processor.getValueTreeState().getRawParameterValue (upEnabledParameterId);
    const auto* downEnabledValue = processor.getValueTreeState().getRawParameterValue (downEnabledParameterId);
    const auto upEnabled = upEnabledValue != nullptr && upEnabledValue->load() >= 0.5f;
    const auto downEnabled = downEnabledValue != nullptr && downEnabledValue->load() >= 0.5f;
    const auto inactive = juce::Colour (0xffc2c4c3);
    const auto up = upEnabled && motion == SimulantTransport::MotionDirection::up
                        ? juce::Colour (0xff4fac61)
                        : inactive;
    const auto down = downEnabled && motion == SimulantTransport::MotionDirection::down
                          ? juce::Colour (0xffd05b52)
                          : inactive;

    upButton.setColour (juce::TextButton::buttonColourId, up);
    upButton.setColour (juce::TextButton::buttonOnColourId, up);
    downButton.setColour (juce::TextButton::buttonColourId, down);
    downButton.setColour (juce::TextButton::buttonOnColourId, down);
}

void SimulantTransportPanel::showSetupPanel(bool value) { showingSetup = value; showingSequencer = false; updatePages(); }
void SimulantTransportPanel::showSequencerPanel(bool value) { showingSequencer = value; showingSetup = false; updatePages(); }
void SimulantTransportPanel::updatePages()
{
    setupButton.setToggleState(showingSetup, juce::dontSendNotification);
    sequencerViewButton.setToggleState(showingSequencer, juce::dontSendNotification);
    const bool graph = !showingSequencer;
    timingBar->setVisible(graph); envelopeEditor->setVisible(graph);
    envelopeResetButton.setVisible(graph);
    setupButton.setVisible(graph);
    setupPanel->setVisible(showingSetup && graph); sequencerPanel->setVisible(showingSequencer);
    updatePlayDialVisibility();
    sequencerEnableLed->setVisible(true);
    timingModeButton.setVisible(graph);
    updateQuickControls();
    resized(); repaint();
}
void SimulantTransportPanel::updateQuickControls()
{
    const bool visible = !showingSetup && !showingSequencer;
    const int view = static_cast<EnvelopeEditorComponent*>(envelopeEditor.get())->selectedView();
    const std::array<ResetSlider*, 3> amounts { &pitchAmountSlider, &filterAmountSlider, &volumeAmountSlider };
    const std::array<TargetLabel*, 3> labels { &pitchAmountValueLabel, &filterAmountValueLabel, &volumeAmountValueLabel };
    for (int i=0; i<3; ++i)
    {
        amounts[static_cast<size_t>(i)]->setVisible(visible && i == view);
        labels[static_cast<size_t>(i)]->setVisible(visible && i == view);
    }
    const std::array<juce::Component*, 6> levelBank { &driveSlider, &driveValueLabel,
        &muteAtSlider, &muteAtValueLabel, &mixSlider, &mixValueLabel };
    const std::array<juce::Component*, 6> motionBank { &wowSlider, &wowValueLabel,
        &flutterSlider, &flutterValueLabel, &fluxSlider, &fluxValueLabel };
    for (auto* component : levelBank) component->setVisible(visible && !showingMotionBank);
    for (auto* component : motionBank) component->setVisible(visible && showingMotionBank);
    characterBankButton.setToggleState(showingMotionBank, juce::dontSendNotification);
    characterBankButton.setButtonText(showingMotionBank ? "CHAR 2" : "CHAR 1");
    characterBankButton.setEnabled(visible);
    characterBankButton.setAlpha(visible ? 1.0f : .32f);
}
void SimulantTransportPanel::updatePlayDialVisibility()
{
    const auto* clock = processor.getValueTreeState().getRawParameterValue(sequencerClockModeParameterId);
    const bool freeClock = clock != nullptr && clock->load() >= 0.5f;
    for (size_t i = 0; i < playDials.size(); ++i)
    {
        const bool visible = showingSequencer && (i >= 2 || (i == 1) == freeClock);
        playDials[i].setVisible(visible);
        playLabels[i].setVisible(visible);
    }
    sequencerSyncButton.setVisible(showingSequencer);
    sequencerResetButton.setVisible(showingSequencer);
    sequencerSyncButton.setToggleState(!freeClock, juce::dontSendNotification);
    sequencerSyncButton.setButtonText("SYNC");
}
void SimulantTransportPanel::paint(juce::Graphics& g)
{
    // The heading is non-interactive and stays in its original position.
    if (showingSequencer)
    {
        const juce::Rectangle<float> heading (2.0f + 488.0f * 600.0f / 690.0f,
                                              83.0f, 202.0f * 600.0f / 690.0f,
                                              19.0f * 73.0f / 58.0f);
        g.setColour (templateTheme::ink(sharedKnobLookAndFeel, juce::Colour(0xffaeb6bf)));
        g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
        g.drawText ("64 STEP PLAY SEQUENCER", heading.toNearestInt(),
                    juce::Justification::centredRight, false);
    }
}
void SimulantTransportPanel::resized()
{
    // Transport uses 604 x 159, with its top aligned to the main MIX heading.
    mainTrigger->setBounds(2, 2, 102, 77);
    upButton.setBounds(109, 2, 65, 23); downButton.setBounds(180, 2, 74, 23);
    sequencerViewButton.setBounds(109, 29, 65, 23);
    sequencerResetButton.setBounds(109, 56, 65, 23);
    // Independent mode selector overlays the Play button, not its trigger gesture.
    triggerModeButton.setBounds(8, 8, 18, 18);
    triggerModeButton.toFront(false);
    characterBankButton.setBounds(180, 29, 74, 23);
    upPowerButton.setBounds(114, 6, 14, 14); downPowerButton.setBounds(185, 6, 14, 14);
    upPowerButton.toFront(false); downPowerButton.toFront(false);
    // Keep original design sizes and scale both graph components uniformly.
    constexpr float graphScale = 344.0f / 364.0f;
    timingBar->setTransform(juce::AffineTransform()); timingBar->setBounds(0, 0, 364, 46);
    timingBar->setTransform(juce::AffineTransform::scale(graphScale).translated(260.0f, 0.0f));
    timingModeButton.setBounds(261, 27, 63, 16);
    timingModeButton.toFront(false);
    envelopeEditor->setTransform(juce::AffineTransform()); envelopeEditor->setBounds(0, 0, 364, 120);
    envelopeEditor->setTransform(juce::AffineTransform::scale(graphScale).translated(260.0f, 42.5f));
    setupPanel->setBounds(2, 83, 142, 70);
    // Reset and settings icons share the right edge below the speed bar.
    envelopeResetButton.setBounds(565, 27, 18, 16);
    setupButton.setBounds(585, 27, 18, 16);
    envelopeResetButton.toFront(false); setupButton.toFront(false);
    // The Play page uses the full panel width below the transport buttons.
    if (showingSequencer)
    {
        constexpr int gridInset = SequencerPanelComponent::gridTopInset;
        sequencerPanel->setBounds(2, 83 + gridInset, 600, 73 - gridInset);
    }
    for (size_t i = 0; i < playDials.size(); ++i)
    {
        const int column = i < 2 ? 0 : static_cast<int>(i) - 1;
        const int x = 260 + column * 86;
        playDials[i].setBounds(x + 13, 13, 60, 57);
        playLabels[i].setBounds(x + 8, 0, 70, 13);
    }
    const auto rateBounds = playDials[0].getBounds();
    sequencerSyncButton.setBounds(rateBounds.getCentreX() - 30, rateBounds.getBottom(), 60, 16);
    sequencerSyncButton.toFront(false);
    const auto seqBounds = sequencerViewButton.getBounds();
    sequencerEnableLed->setBounds(seqBounds.getX() + 5, seqBounds.getY() + 4, 14, 14);
    sequencerEnableLed->toFront(false);
    const auto placeQuick = [](ResetSlider& slider, TargetLabel& label, int column)
    {
        const int x = 1 + column * 63;
        slider.setBounds(x + 9, 104, 44, 48);
        label.setBounds(x, 89, 62, 13);
    };
    placeQuick(driveSlider, driveValueLabel, 0);
    placeQuick(muteAtSlider, muteAtValueLabel, 1);
    placeQuick(mixSlider, mixValueLabel, 2);
    placeQuick(wowSlider, wowValueLabel, 0);
    placeQuick(flutterSlider, flutterValueLabel, 1);
    placeQuick(fluxSlider, fluxValueLabel, 2);
    placeQuick(pitchAmountSlider, pitchAmountValueLabel, 3);
    // Preserve the measured space after :: and between PTCH and AMT at 10.5 px.
    const auto pitchHeading = pitchAmountValueLabel.getBounds();
    pitchAmountValueLabel.setBounds(pitchHeading.withSizeKeepingCentre(72, pitchHeading.getHeight()));
    placeQuick(filterAmountSlider, filterAmountValueLabel, 3);
    placeQuick(volumeAmountSlider, volumeAmountValueLabel, 3);
}

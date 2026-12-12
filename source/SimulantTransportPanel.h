#pragma once
#include "CompactRadioStyle.h"
#include "SimulantTransport.h"
#include <memory>
#include <functional>
#include <optional>

class SimulantTransportPanel final : public juce::Component,
                                               private juce::Timer
{
public:
    explicit SimulantTransportPanel (SimulantTransport&, juce::LookAndFeel&, std::function<std::optional<float>(const juce::String&)>);
    ~SimulantTransportPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void updateTargetHighlights(juce::Colour accent,
                                const std::function<bool(const juce::String&)>& isAssigned);

private:
    void timerCallback() override;
    void updateTriggerModeText();
    void updateTimingModeText();
    void updateBottomControlText();
    void updateMotionButtonColours();
    void showSetupPanel (bool shouldShow);
    void showSequencerPanel (bool shouldShow);
    void updatePages();
    void updateQuickControls();
    juce::TextButton characterBankButton { "CHAR 1" };
    bool showingMotionBank = false;

    SimulantTransport& processor;
    std::unique_ptr<juce::LookAndFeel_V4> smallButtonLookAndFeel;
    juce::LookAndFeel& sharedKnobLookAndFeel;
    std::function<std::optional<float>(const juce::String&)> savedValue;
    class ResetSlider final : public juce::Slider
    {
    public:
        std::function<void(bool)> reset;
        std::function<double(double)> constrain;
        double snapValue(double attemptedValue, DragMode) override
        {
            return constrain ? constrain(attemptedValue) : attemptedValue;
        }
        void mouseDown(const juce::MouseEvent& event) override
        {
            middle = event.mods.isMiddleButtonDown();
            if (middle) { if (reset) reset(true); return; }
            if (normalDragSensitivity > 0) setMouseDragSensitivity(normalDragSensitivity);
            normalDragSensitivity = 0;
            if (event.mods.isLeftButtonDown() && event.mods.isShiftDown())
            {
                normalDragSensitivity = getMouseDragSensitivity();
                setMouseDragSensitivity(normalDragSensitivity * 5);
            }
            juce::Slider::mouseDown(event);
        }
        void mouseDrag(const juce::MouseEvent& event) override { if (!middle) juce::Slider::mouseDrag(event); }
        void mouseUp(const juce::MouseEvent& event) override
        {
            if (!middle) juce::Slider::mouseUp(event);
            middle = false;
            if (normalDragSensitivity > 0)
            {
                setMouseDragSensitivity(normalDragSensitivity);
                normalDragSensitivity = 0;
            }
        }
        void mouseWheelMove(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel) override
        {
            auto adjusted = wheel;
            if (event.mods.isShiftDown())
            {
                adjusted.deltaX *= 0.2f;
                adjusted.deltaY *= 0.2f;
            }
            juce::Slider::mouseWheelMove(event, adjusted);
        }
        void mouseDoubleClick(const juce::MouseEvent& event) override { if (event.mods.isLeftButtonDown() && !event.mods.isMiddleButtonDown() && !event.mods.isRightButtonDown() && reset) reset(false); }
    private: bool middle = false;
        int normalDragSensitivity = 0;
    };
    class TargetLabel final : public juce::Label
    {
    public:
        juce::String parameterId;
        bool headingStyle = false;
        bool compactHeading = false;
        void paint(juce::Graphics& g) override
        {
            if (!headingStyle) { juce::Label::paint(g); return; }
            const auto headingFont = getFont();
            const auto caption = getText();
            g.setFont(headingFont);
            g.setColour(findColour(juce::Label::textColourId));
            if (compactHeading)
            {
                auto text = juce::String(":: ") + caption;
                if (juce::GlyphArrangement::getStringWidth(headingFont, text) > static_cast<float>(getWidth()))
                    text = juce::String("::") + caption;
                g.drawText(text, getLocalBounds(), juce::Justification::centredTop, false);
                return;
            }
            g.drawFittedText(caption, getLocalBounds(), getJustificationType(), 1, 0.72f);
            const auto width = juce::GlyphArrangement::getStringWidth(headingFont, caption);
            const auto markerWidth = juce::GlyphArrangement::getStringWidth(headingFont, "::");
            const auto gap = juce::GlyphArrangement::getStringWidth(headingFont, " ");
            const auto markerLeft = juce::roundToInt((getWidth() - width) * 0.5f - gap - markerWidth - 2.0f);
            g.drawText("::", markerLeft, 0, juce::roundToInt(markerWidth + 4.0f), getHeight(), getJustificationType(), false);
        }
        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (event.getDistanceFromDragStart() < 4 || parameterId.isEmpty()) return;
            if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this))
                if (!container->isDragAndDropActive()) container->startDragging(juce::var(juce::String("simulant-sequencer-target:") + parameterId), this);
        }
    };

    juce::TextButton setupButton;
    juce::TextButton upButton { "START" };
    juce::TextButton downButton { "STOP" };
    juce::TextButton upPowerButton, downPowerButton;
    juce::TextButton triggerModeButton;
    juce::TextButton timingModeButton;
    juce::TextButton envelopeResetButton { "ENV RESET" };
    juce::TextButton sequencerViewButton { "SEQ" };
    dca::compactRadio::TransportSyncLabel sequencerSyncButton { "SYNC" };
    juce::TextButton sequencerResetButton { "RESET" };
    ResetSlider muteAtSlider;
    ResetSlider pitchAmountSlider;
    ResetSlider filterAmountSlider;
    ResetSlider volumeAmountSlider;
    ResetSlider driveSlider;
    ResetSlider wowSlider;
    ResetSlider flutterSlider;
    ResetSlider fluxSlider;
    ResetSlider mixSlider;
    TargetLabel muteAtValueLabel;
    TargetLabel pitchAmountValueLabel;
    TargetLabel filterAmountValueLabel;
    TargetLabel volumeAmountValueLabel;
    TargetLabel driveValueLabel;
    TargetLabel wowValueLabel;
    TargetLabel flutterValueLabel;
    TargetLabel fluxValueLabel;
    TargetLabel mixValueLabel;

    std::unique_ptr<juce::Component> mainTrigger;
    std::unique_ptr<juce::Component> timingBar;
    std::unique_ptr<juce::Component> envelopeEditor;
    std::unique_ptr<juce::Component> setupPanel;
    std::unique_ptr<juce::Component> sequencerEnableLed;
    std::unique_ptr<juce::Component> sequencerPanel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> upAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> downAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> muteAtAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pitchAmountAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        filterAmountAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        volumeAmountAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> driveAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> wowAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> flutterAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fluxAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAttachment;

    // RATE retains separate saved note-division and free-time parameters.
    std::array<ResetSlider, 5> playDials;
    std::array<juce::Label, 5> playLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 5> playAttachments;
    void updatePlayDialVisibility();
    bool showingSetup = false;
    bool showingSequencer = false;


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SimulantTransportPanel)
};

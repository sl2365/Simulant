#pragma once
#include "CentreDetent.h"
#include "CompactRadioStyle.h"
#include "SimulantTransport.h"
#include <memory>
#include <functional>
#include <optional>

// Simulant-specific SYNC hit area; keep the shared Template radio header unchanged.
namespace dca::compactRadio
{
// Match the separate TAPESTOP green SYNC renderer.
class TransportSyncLabel final : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;
    bool hitTest(int x, int y) override
    {
        if (!juce::TextButton::hitTest(x, y)) return false;
        const juce::Font font(juce::FontOptions(10.5f, juce::Font::bold));
        const int labelWidth = static_cast<int>(std::ceil(juce::GlyphArrangement::getStringWidth(font, getButtonText()))) + 1;
        const float left = (static_cast<float>(getWidth()) - 8.0f - 6.0f - static_cast<float>(labelWidth)) * 0.5f;
        const int textX = juce::roundToInt(left + 14.0f);
        return x >= static_cast<int>(std::floor(left)) && x < textX + labelWidth - 1;
    }
};

}

class SimulantTransportPanel final : public juce::Component,
                                               private juce::Timer
{
public:
    explicit SimulantTransportPanel (SimulantTransport&, juce::LookAndFeel&, std::function<std::optional<float>(const juce::String&)>);
    ~SimulantTransportPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void updateAnimatedDisplays(const std::function<std::optional<float>(const juce::String&)>& animatedValue);
    void updateTargetHighlights(const std::function<std::optional<juce::Colour>(const juce::String&)>& assignedColour);

private:
    void timerCallback() override;
    void updateTriggerModeText();
    void updateTimingModeText();
    void updateBottomControlText();
    void updateMotionButtonColours();
    void showSetupPanel (bool shouldShow);
    enum class View { sequencer, character, envelope, perform };
    void selectView (View view);
    void updatePages();
    void updateQuickControls();
    void updatePerformanceControls();
    juce::TextButton characterButton { "CHAR" };
    juce::TextButton envelopeViewButton { "ENV" };
    bool showingEnvelope = false;

    SimulantTransport& processor;
    std::unique_ptr<juce::LookAndFeel_V4> smallButtonLookAndFeel;
    juce::LookAndFeel& sharedKnobLookAndFeel;
    std::function<std::optional<float>(const juce::String&)> savedValue;
    class ResetSlider final : public juce::Slider
    {
    public:
        std::function<void(bool)> reset;
        std::function<double(double)> constrain;
        bool centreDetent=false;
        double snapValue(double attemptedValue, DragMode mode) override
        {
            if (centreDetent && (mode != notDragging || wheelGesture))
            {
                const auto& range=getNormalisableRange();
                const auto interaction=wheelGesture?dca::centreDetent::Interaction::wheel
                    : fineDrag?dca::centreDetent::Interaction::fineDrag:dca::centreDetent::Interaction::drag;
                attemptedValue=dca::centreDetent::snap(attemptedValue,0.0,
                    range.convertTo0to1(getValue()),range.convertTo0to1(std::clamp(attemptedValue,range.start,range.end)),
                    range.convertTo0to1(0.0),interaction);
            }
            return constrain ? constrain(attemptedValue) : attemptedValue;
        }
        void mouseDown(const juce::MouseEvent& event) override
        {
            middle = event.mods.isMiddleButtonDown();
            if (middle) { if (reset) reset(true); return; }
            if (normalDragSensitivity > 0) setMouseDragSensitivity(normalDragSensitivity);
            normalDragSensitivity = 0;
            fineDrag=event.mods.isLeftButtonDown() && event.mods.isShiftDown();
            if (fineDrag)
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
            wheelGesture=true;
            juce::Slider::mouseWheelMove(event, adjusted);
            wheelGesture=false;
        }
        void mouseDoubleClick(const juce::MouseEvent& event) override { if (event.mods.isLeftButtonDown() && !event.mods.isMiddleButtonDown() && !event.mods.isRightButtonDown() && reset) reset(false); }
    private: bool middle = false, wheelGesture=false, fineDrag=false;
        int normalDragSensitivity = 0;
    };
    class TargetLabel final : public juce::Label
    {
    public:
        juce::String parameterId;
        bool headingStyle = false, markerOnly = false;
        int requiredHeadingWidth() const
        {
            const auto headingFont=getFont();
            const float captionWidth=juce::GlyphArrangement::getStringWidth(headingFont,getText().trim());
            const float markerAdvance=juce::GlyphArrangement::getStringWidth(headingFont,"::");
            const float gap=juce::GlyphArrangement::getStringWidth(headingFont," ");
            return static_cast<int>(std::ceil(captionWidth+2.0f*(markerAdvance+gap+2.0f)));
        }
        void paint(juce::Graphics& g) override
        {
            if (!headingStyle) { juce::Label::paint(g); return; }
            const auto headingFont = getFont();
            const auto caption = getText().trim();
            g.setFont(headingFont);
            g.setColour(findColour(juce::Label::textColourId));
            // Same caption/marker placement as the main ParameterDragLabel:
            // the caption is centred over the rotary, independently of "::".
            if (markerOnly) { g.drawText("::", getLocalBounds(), juce::Justification::centred, false); return; }
            g.drawFittedText(caption, getLocalBounds(), getJustificationType(), 1, 0.72f);
            const float captionWidth=juce::GlyphArrangement::getStringWidth(headingFont,caption);
            const float markerAdvance=juce::GlyphArrangement::getStringWidth(headingFont,"::");
            const float gap=juce::GlyphArrangement::getStringWidth(headingFont," ");
            const float captionLeft=static_cast<float>(getWidth())*.5f-captionWidth*.5f;
            constexpr float markerPadding=2.0f;
            const int markerLeft=juce::roundToInt(captionLeft-gap-markerAdvance-markerPadding);
            const int markerWidth=juce::jmax(1,juce::roundToInt(markerAdvance+markerPadding*2.0f));
            g.drawText("::",markerLeft,0,markerWidth,getHeight(),getJustificationType(),false);
        }
        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (event.getDistanceFromDragStart() < 4 || parameterId.isEmpty()) return;
            if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this))
                if (!container->isDragAndDropActive()) container->startDragging(juce::var(juce::String("simulant-sequencer-target:") + parameterId), this);
        }
    };

    juce::TextButton performanceViewButton{"PRFM"};
    bool showingPerformance=false;
    ResetSlider manualSpeedSlider, performanceShapeSlider;
    TargetLabel manualSpeedLabel, performanceShapeLabel, performanceSliceLabel, freezeTargetLabel;
    juce::Label performanceModeLabel, filterSlopeLabel;
    std::array<dca::compactRadio::LedLabelToggle,3> filterSlopeOptions;
    std::array<dca::compactRadio::LedLabelToggle,3> performanceModeOptions;
    ResetSlider performanceSliceDivision, performanceSliceTime;
    juce::ToggleButton manualLockButton, loopHoldButton;
    juce::TextButton loopSyncButton{"S"};
    juce::TextButton loopHoldModeButton{"M"};
    bool updatingPerformanceButtons=false, momentaryHoldPressed=false;
    void setLoopHoldFromUi(bool active);
    void rememberPage();
    void restorePage();
    int lastPageState=-1;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> manualSpeedAttachment, performanceShapeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> performanceTimeAttachment;
    std::unique_ptr<juce::ParameterAttachment> performanceSliceAttachment;
    bool sliceDragActive=false;
    std::unique_ptr<juce::ParameterAttachment> manualLockAttachment, loopSyncAttachment, loopHoldAttachment, loopHoldModeAttachment;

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

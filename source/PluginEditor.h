#pragma once
#include "SortedChoiceAttachment.h"

#include "PluginProcessor.h"
#include "ComponentThemeEditor.h"
#include "SimulantTransportPanel.h"
#include <cmath>
#include <functional>

class SimulantAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                       public juce::DragAndDropContainer,
                                       private juce::Timer,
                                       private juce::ListBoxModel
{
public:
    explicit SimulantAudioProcessorEditor(SimulantAudioProcessor&);
    ~SimulantAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseEnter(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    using SliderAttachment =
        juce::AudioProcessorValueTreeState::SliderAttachment;

    class DetentedSlider final : public juce::Slider
    {
    public:
        std::function<bool()> onSavedStateReset;
        std::function<void()> onInitReset;
        void setCentreDetent(double value, double radius)
        {
            centreDetent = value;
            detentRadius = juce::jmax(0.0, radius);
            centreDetentEnabled = true;
            getProperties().set("hasCentreDetent", true);
            getProperties().set("centreDetentValue", value);
        }
        double snapValue(double attemptedValue, DragMode dragMode) override
        {
            if (centreDetentEnabled && dragMode != notDragging
                && std::abs(attemptedValue - centreDetent) <= detentRadius)
                return centreDetent;
            return attemptedValue;
        }
        void mouseDown(const juce::MouseEvent& event) override
        {
            middleResetGesture = event.mods.isMiddleButtonDown();
            if (middleResetGesture)
            {
                if (isEnabled() && onInitReset != nullptr)
                    onInitReset();
                return;
            }
            // Latch precision for the gesture: changing the native drag
            // sensitivity halfway through an absolute drag would jump the value.
            if (normalDragSensitivity > 0)
                setMouseDragSensitivity(normalDragSensitivity);
            normalDragSensitivity = 0;
            if (event.mods.isLeftButtonDown() && event.mods.isShiftDown())
            {
                normalDragSensitivity = getMouseDragSensitivity();
                setMouseDragSensitivity(normalDragSensitivity * 5);
            }
            juce::Slider::mouseDown(event);
        }
        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (! middleResetGesture)
                juce::Slider::mouseDrag(event);
        }
        void mouseUp(const juce::MouseEvent& event) override
        {
            if (middleResetGesture)
            {
                middleResetGesture = false;
                return;
            }
            juce::Slider::mouseUp(event);
            if (normalDragSensitivity > 0)
            {
                setMouseDragSensitivity(normalDragSensitivity);
                normalDragSensitivity = 0;
            }
        }
        void mouseWheelMove(const juce::MouseEvent& event,
                            const juce::MouseWheelDetails& wheel) override
        {
            // Keep JUCE's native parameter gestures, range mapping and minimum
            // discrete increment; scale only the wheel movement.
            auto adjusted = wheel;
            if (event.mods.isShiftDown())
            {
                adjusted.deltaX *= 0.2f;
                adjusted.deltaY *= 0.2f;
            }
            juce::Slider::mouseWheelMove(event, adjusted);
        }
        void mouseDoubleClick(const juce::MouseEvent& event) override
        {
            if (!event.mods.isLeftButtonDown() || middleResetGesture || event.mods.isMiddleButtonDown() || event.mods.isRightButtonDown())
                return;
            if (onSavedStateReset != nullptr)
            {
                if (onSavedStateReset())
                    return;
                if (onInitReset != nullptr)
                {
                    onInitReset();
                    return;
                }
            }
            juce::Slider::mouseDoubleClick(event);
        }
    private:
        double centreDetent = 0.0;
        double detentRadius = 0.0;
        bool centreDetentEnabled = false;
        bool middleResetGesture = false;
        int normalDragSensitivity = 0;
    };

    class SteppedComboBox final : public juce::ComboBox
    {
    public:
        void mouseWheelMove(const juce::MouseEvent&,
                            const juce::MouseWheelDetails& wheel) override
        {
            if (! isEnabled() || getNumItems() <= 0
                || std::abs(wheel.deltaY) < 0.0001f)
                return;
            const int direction = wheel.deltaY > 0.0f ? -1 : 1;
            const auto now = juce::Time::getMillisecondCounter();
            if (direction == lastWheelDirection
                && now - lastWheelTimeMs < 100u)
                return;
            lastWheelDirection = direction;
            lastWheelTimeMs = now;
            const int current = getSelectedItemIndex();
            const int next = current < 0
                ? (direction > 0 ? 0 : getNumItems() - 1)
                : juce::jlimit(0, getNumItems() - 1, current + direction);
            if (next != getSelectedItemIndex())
                setSelectedItemIndex(next, juce::sendNotificationSync);
        }
    private:
        juce::uint32 lastWheelTimeMs = 0;
        int lastWheelDirection = 0;
    };

    class PresetDisplayLabel final : public juce::Label
    {
    public:
        std::function<void(int)> onStep;
        std::function<void()> onShowMenu;
        void paint(juce::Graphics&) override;
        void mouseDown(const juce::MouseEvent&) override;
        void mouseWheelMove(const juce::MouseEvent&,
                            const juce::MouseWheelDetails&) override;
    private:
        juce::uint32 lastWheelTimeMs = 0;
        int lastWheelDirection = 0;
    };

    class PresetListBox final : public juce::ListBox
    {
    public:
        using juce::ListBox::ListBox;
        std::function<bool(int)> onHorizontalStep;
        bool keyPressed(const juce::KeyPress& key) override
        {
            int direction = 0;
            if (key.getKeyCode() == juce::KeyPress::leftKey)
                direction = -1;
            else if (key.getKeyCode() == juce::KeyPress::rightKey)
                direction = 1;
            if (direction != 0 && onHorizontalStep != nullptr
                && onHorizontalStep(direction))
                return true;
            return juce::ListBox::keyPressed(key);
        }
    };

    class ParameterDragLabel final : public juce::Label
    {
    public:
        std::function<juce::String()> parameterIdProvider;
        bool dragHandleOnly = false;
        bool dragHandleRight = false;
        void setTargetAppearance(bool assigned, juce::Colour accent);
        void refreshThemeColour();
        void paint(juce::Graphics&) override;
        void mouseDrag(const juce::MouseEvent&) override;
    private:
        bool targetAssigned = false;
        juce::Colour targetAccent { 0xff34d6c6 };
    };

    struct Dial
    {
        DetentedSlider slider;
        ParameterDragLabel label;
        std::unique_ptr<SliderAttachment> attachment;
        juce::String help;
        juce::String parameterId;
    };

    class SequencerPanel;
    class MidiLearnOverlay;
    class FolderTreeItem;
    class LookAndFeel final : public juce::LookAndFeel_V4, public templateTheme::PaletteProvider
    {
    public:
        explicit LookAndFeel(bool compactPopupFont = false, bool zoomPopup = false);
        void setThemePalette(const templateTheme::Palette& palette);
        const templateTheme::Palette& getThemePalette() const noexcept override { return *componentPalette; }
        juce::Label* createSliderTextBox(juce::Slider&) override;
        void drawLabel(juce::Graphics&, juce::Label&) override;
        void drawComboBox(juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
        void positionComboBoxText(juce::ComboBox&, juce::Label&) override;
        void drawComboBoxTextWhenNothingSelected(juce::Graphics&, juce::ComboBox&, juce::Label&) override;
        juce::Font getPopupMenuFont() override;
        void getIdealPopupMenuSectionHeaderSizeWithOptions(const juce::String&, int, int&, int&, const juce::PopupMenu::Options&) override;
        juce::Font getComboBoxFont(juce::ComboBox&) override;
        void drawRotarySlider(juce::Graphics&, int, int, int, int,
                              float, float, float, juce::Slider&) override;
        void drawLinearSlider(juce::Graphics&, int, int, int, int,
                              float, float, float,
                              juce::Slider::SliderStyle,
                              juce::Slider&) override;
        void drawToggleButton(juce::Graphics&, juce::ToggleButton&,
                              bool, bool) override;
        void drawPopupMenuItem(juce::Graphics&,
                               const juce::Rectangle<int>&,
                               bool, bool, bool, bool, bool,
                               const juce::String&, const juce::String&,
                               const juce::Drawable*,
                               const juce::Colour*) override;
        void drawPopupMenuBackground(juce::Graphics&, int, int) override;
        void drawPopupMenuSectionHeader(juce::Graphics&, const juce::Rectangle<int>&, const juce::String&) override;
        juce::PopupMenu::Options getOptionsForComboBoxPopupMenu(
            juce::ComboBox&, juce::Label&) override;
        void setPopupBorderColour(juce::Colour colour)
        {
            popupBorderColour = colour;
        }
        void setPopupBorderColourProvider(std::function<juce::Colour()> provider)
        {
            popupBorderColourProvider = std::move(provider);
        }
        juce::Colour getPopupBorderColour() const
        {
            return popupBorderColourProvider ? popupBorderColourProvider() : popupBorderColour;
        }
    private:
        templateTheme::Palette initialPalette = templateTheme::factoryPalette();
        const templateTheme::Palette* componentPalette = &initialPalette;
        juce::Colour popupBorderColour;
        std::function<juce::Colour()> popupBorderColourProvider;
        bool useCompactPopupFont = false;
        bool useZoomPopup = false;
    };

    SimulantAudioProcessor& processor;
    LookAndFeel lookAndFeel;
    LookAndFeel zoomLookAndFeel { false, true };
    juce::Component content;
    juce::ToggleButton componentThemeButton;
    std::unique_ptr<templateTheme::ComponentThemeEditor> componentThemeEditor;
    std::uint64_t observedThemeRevision = 0;
    std::vector<std::unique_ptr<Dial>> dials;
    std::array<Dial*, simulantfx::tape::count> tapeDials {};
    std::array<Dial*, simulantfx::vinyl::count> vinylDials {};
    std::array<Dial*, simulantfx::vhs::count> vhsDials {};
    struct ParameterRadioGroup
    {
        ParameterDragLabel heading;
        std::array<dca::compactRadio::LedLabelToggle, 3> options;
    };
    std::array<ParameterRadioGroup, 3> vhsRadioGroups;
    ParameterRadioGroup vinylRpmRadioGroup, echoHeadsRadioGroup, playbackDirectionGroup;
    dca::compactRadio::LedLabelToggle echoSyncButton, playbackSyncButton;
    juce::ToggleButton playbackCaptureButton, playbackRetrigButton;
    void updateContextualTimingControls();
    void updateParameterRadioGroups();
    std::array<Dial*, simulantfx::motion::count> motionDials {};
    std::array<Dial*, simulantfx::wear::count> wearDials {};
    std::array<Dial*, simulantfx::noise::count> noiseDials {};
    std::array<Dial*, simulantfx::digital::count> digitalDials {};
    std::array<Dial*, simulantfx::tone::count> toneDials {};
    std::array<Dial*, simulantfx::dynamics::count> dynamicsDials {};
    std::array<Dial*, simulantfx::creative::count> creativeDials {};
    std::array<Dial*, simulantfx::space::count> spaceDials {};
    std::array<Dial*, simulantfx::echo::count> echoDials {};
    Dial* mixDial = nullptr;
    Dial* outputDial = nullptr;
    Dial* themeDial = nullptr;
    Dial* browserMixDial = nullptr;
    std::unique_ptr<juce::Drawable> logoDrawable;
    juce::Rectangle<float> logoVisibleFraction { 0.0f, 0.0f, 1.0f, 1.0f };
    juce::Image backgroundImage;
    juce::Label versionLabel;
    juce::Label logoHitArea;
    // Module selection is editor-only; power is saved and host-automatable.
    std::array<juce::ToggleButton, simulantfx::modules::count> moduleSelectors;
    std::array<juce::ToggleButton, simulantfx::modules::count> modulePowerButtons;
    std::array<juce::Component, simulantfx::modules::count> modulePanels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>,
               simulantfx::modules::count> modulePowerAttachments;
    std::unique_ptr<SimulantTransportPanel> transportPanel;
    // Same click/drag separation as Dynamis' FX selector buttons.
    class RoutingSlotButton final : public juce::ToggleButton
    {
    public:
        std::function<void(const juce::MouseEvent&,bool)> onOrderDrag;
        std::function<void(const juce::MouseEvent&)> onOrderDrop;
        void mouseDown(const juce::MouseEvent& event) override
        {
            held=isEnabled() && event.mods.isLeftButtonDown();
            dragged=false;
            if(held) setState(juce::Button::buttonDown);
        }
        void mouseDrag(const juce::MouseEvent& event) override
        {
            if(!held || (!dragged && event.getDistanceFromDragStart()<4)) return;
            const bool firstMove=!dragged;
            dragged=true;
            if(onOrderDrag) onOrderDrag(event,firstMove);
        }
        void mouseUp(const juce::MouseEvent& event) override
        {
            const bool wasHeld=held, wasDragged=dragged;
            held=dragged=false;
            const bool inside=getLocalBounds().contains(event.getPosition());
            setState(inside?juce::Button::buttonOver:juce::Button::buttonNormal);
            if(!wasHeld) return;
            if(wasDragged) { if(onOrderDrop) onOrderDrop(event); }
            else if(inside && isEnabled()) triggerClick();
        }
    private:
        bool held=false, dragged=false;
    };
    std::array<RoutingSlotButton, simulantfx::routing::count> routingSlots;
    juce::ToggleButton routingReset, routingSerial, routingParallelButton, routingMainButton;
    class RoutingDiagram final : public juce::Component
    {
    public:
        void setParallel(bool mode)
        {
            if(parallel!=mode) { parallel=mode; repaint(); }
        }
        void paint(juce::Graphics&) override;
    private:
        bool parallel=false;
    };
    RoutingDiagram routingDiagram;
    simulantfx::routing::Packed routingDragOrder=simulantfx::routing::factoryPacked;
    int routingDragFrom=-1, routingDragInsertion=-1;
    juce::Point<int> routingDragPoint;
    juce::Rectangle<int> routingDragMarker;
    juce::Image routingDragImage;
    juce::Label routingSCLabel;
    std::array<juce::ToggleButton,5> routingSCOptions;
    std::array<int,5> routingSCOptionValues{{-1,-1,-1,-1,-1}};
    std::array<DetentedSlider,4> routingSCSliders;
    std::array<juce::Label,4> routingSCLabels;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,4> routingSCAttachments;
    std::size_t routingSCBound=simulantfx::routing::count;
    simulantfx::modules::Id routingSelection = simulantfx::modules::Id::transport;
    void updateRoutingControls();
    void moveRoutingDrag(const juce::MouseEvent&,std::size_t slot,bool firstMove);
    void finishRoutingDrag(const juce::MouseEvent&);
    void cancelRoutingDrag();
    void updateRoutingInsertion(juce::Point<int>);
    bool canDragRouting() const;
    std::size_t selectedModule = 0;
    std::uint32_t lastVinylDisplayWord = 0;
    void paintVinylHeader(juce::Graphics&) const;
    void paintDynamicsHeader(juce::Graphics&) const;
    void paintSpaceHeader(juce::Graphics&) const;
    void paintEchoHeader(juce::Graphics&) const;
    void paintPlaybackHeader(juce::Graphics&) const;
    void paintMediaHeader(juce::Graphics&) const;
    simulantfx::dynamics::display::Snapshot dynamicsDisplay;
    simulantfx::mediaDisplay::Snapshot mediaDisplay;
    int mediaCaptureSlot = -1;
    std::uint64_t lastMediaPublication = 0;
    juce::uint32 lastMediaUpdateMs = 0;
    void paintSignalHeader(juce::Graphics&) const;
    bool dynamicsCaptureRequested = false;
    std::uint64_t lastDynamicsPublication = 0;
    juce::uint32 lastDynamicsUpdateMs = 0;
    void selectModule(std::size_t index);
    void updateModuleVisibility();
    void layoutMasterControls();
    // Keep the larger paint bounds for the glow, but only the visible power
    // circle is interactive. Use the same diameter property as the renderer.
    class BypassToggle final : public juce::ToggleButton
    {
    public:
        bool hitTest(int x, int y) override
        {
            if (!juce::ToggleButton::hitTest(x, y))
                return false;
            const auto centre = getLocalBounds().toFloat().getCentre();
            const float radius = 0.5f * static_cast<float>(
                getProperties().getWithDefault("ledDiameter", 24.0f));
            const float dx = static_cast<float>(x) - centre.x;
            const float dy = static_cast<float>(y) - centre.y;
            return dx * dx + dy * dy <= radius * radius;
        }
    };
    BypassToggle bypassButton;
    std::unique_ptr<juce::ParameterAttachment> bypassAttachment;
    juce::ToggleButton mixLockButton;
    juce::ToggleButton presetBrowserButton;
    juce::ToggleButton previousPresetButton;
    juce::ToggleButton nextPresetButton;
    PresetDisplayLabel currentPresetLabel;
    juce::TreeView presetFolderTree;
    PresetListBox presetList { "Preset list", this };
    juce::Label presetFolderLabel;
    juce::Label presetListLabel;
    juce::ToggleButton presetSaveButton;
    juce::ToggleButton presetSaveAsButton;
    juce::ToggleButton presetOpenFolderButton;
    juce::ToggleButton midiLearnButton;
    juce::ToggleButton randomButton { "!!!" };
    juce::ToggleButton sequencerButton { "SEQ" };
    juce::ToggleButton sequencerPowerButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> sequencerPowerAttachment;
    std::array<std::unique_ptr<SequencerPanel>, simulantfx::sequencer::bankCount> sequencerPanels;
    SequencerPanel* sequencerPanel = nullptr;
    std::unique_ptr<MidiLearnOverlay> midiLearnOverlay;
    void setMidiLearnOpen(bool);
    std::unique_ptr<FolderTreeItem> presetFolderRoot;
    std::unique_ptr<juce::FileChooser> presetFileChooser;
    std::unique_ptr<juce::AlertWindow> presetFolderNameWindow;
    std::unique_ptr<juce::AlertWindow> presetOverwriteWindow;
    std::unique_ptr<juce::AlertWindow> presetDeleteWindow;
    juce::Array<juce::File> visiblePresetFiles;
    juce::File selectedPresetFolder;
    juce::File currentPresetFile;
    juce::File copiedPresetFile;
    juce::StringArray favouritePresetPaths;
    juce::Label information;

    static constexpr int designWidth = 926;
    static constexpr int collapsedDesignHeight = 276;
    static constexpr int expandedDesignHeight = 530;
    int activeDesignHeight() const noexcept
    {
        return sequencerOpen ? expandedDesignHeight : collapsedDesignHeight;
    }

    Dial* addDial(const char*, const char*, const char*,
                  bool attachToParameter = true);
    bool restoreDialFromSavedState(Dial&);
    void refreshComponentTheme();
    juce::Colour themeAccent() const;
    juce::Colour colourBarColour() const;
    void paintPanelSurround(juce::Graphics&, juce::Rectangle<float>, float globalY) const;
    void setPresetBrowserOpen(bool);
    void updatePresetBrowserVisibility();
    void rebuildPresetFolderTree();
    void selectPresetFolder(const juce::File&);
    void selectFavouritePresets();
    void refreshPresetList();
    void updatePresetNavigationDisplay();
    void setSequencerOpen(bool);
    void showZoomMenu();
    void setZoomPercent(int);
    void updateZoomLimits();
    void updateSequencerTargetHighlights();
    void updateAnimatedParameterDisplays();
    void randomiseEffectParameters();
    bool handlePresetCursorKey(int direction);
    void stepPreset(int direction);
    void showPresetQuickMenu();
    void loadPresetFile(const juce::File&);
    void loadPresetAtBrowserCell(int row, int column);
    void showPresetContextMenu(const juce::File&, juce::Point<int>);
    void confirmDeletePreset(const juce::File&);
    void showPresetFolderContextMenu(const juce::File&, bool,
                                     juce::Point<int>);
    void copyPreset(const juce::File&);
    void pastePresetIntoFolder(const juce::File&);
    void showCreatePresetFolderDialog(const juce::File&);
    void confirmDeletePresetFolder(const juce::File&);
    juce::Array<juce::File> favouritePresetFiles() const;
    juce::Array<juce::File> navigationPresetFiles() const;
    bool isPresetFavourite(const juce::File&) const;
    void togglePresetFavourite(const juce::File&);
    void loadFavouritePresets();
    void saveFavouritePresets() const;
    void saveCurrentPreset();
    void requestPresetSave(const juce::File&, bool saveAs);
    void writePresetFile(const juce::File&, bool saveAs, bool overwriteConfirmed);
    void showPresetSaveAs();
    int getNumRows() override;
    void paintListBoxItem(int, juce::Graphics&, int, int, bool) override;
    void listBoxItemClicked(int, const juce::MouseEvent&) override;
    void returnKeyPressed(int) override;
    void selectedRowsChanged(int) override;
    void timerCallback() override;
    void saveInterfaceSettings() const;

    bool zoomReady = false, zoomMenuOpen = false, closingEditor = false;
    bool presetChooserActive = false, folderDeleteDialogActive = false;
    int observedEditorWidth = designWidth;
    double observedThemeValue = 50.0;
    int stableSettingsTicks = 0;
    bool settingsDirty = false;
    bool restoringLockedMix = false;
    double lockedMixValue = 35.0;
    bool presetBrowserOpen = false;
    bool favouritesViewSelected = false;
    bool sequencerOpen = false;
    bool previousPresetKeyDown = false;
    bool nextPresetKeyDown = false;
    int selectedPresetBrowserColumn = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SimulantAudioProcessorEditor)
};

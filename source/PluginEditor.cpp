#include "PluginEditor.h"
#include "ThemeBackdrop.h"
#include "MidiLearnIcon.h"
#include "CompactRadioStyle.h"
#include "SharedHeaderLayout.h"
#include <BinaryData.h>
#include <algorithm>
#include <cmath>
#include <complex>

namespace
{
const juce::Colour knobTrackColour(0xff343940);
const juce::Colour knobBodyColour(0xff2b3036);
const juce::Colour knobLabelColour(0xff8d949e);
const juce::Colour knobValueColour(knobLabelColour.brighter(0.18f));
const juce::Colour controlAccentColour(0xff65cbb9);
const juce::Colour knobIndicatorColour(0xffd2b84f);
const juce::Colour tempoSyncLedColour(0xff55c96b);
const juce::Colour mediaDropoutColour(0xffd95757);
const juce::Colour linkLedColour(0xffffad42);
const juce::Colour spaceEarlyColour(0xffb89af5);
const juce::Colour bipolarLedColour(0xffd96b72);
const juce::Colour unipolarNegativeLedColour(0xff8f68cf);
const juce::Colour powerLedColour(0xff82d16a);
const juce::Colour presetAccentColour(0xff72b9a9);
// One disabled text shade for all sequencer captions and values, including
// JUCE's internal slider/combobox labels. Keep geometry opacity separate.
constexpr float sequencerDisabledOpacity = 0.48f;
bool sequencerDimmed(juce::Component& component)
{
    for (auto* current = &component; current != nullptr; current = current->getParentComponent())
        if (static_cast<bool>(current->getProperties().getWithDefault("sequencerDimmed", false)))
            return true;
    return false;
}
juce::Colour sequencerDisabledText(juce::Component& component)
{
    const auto& palette = templateTheme::getPalette(component.getLookAndFeel());
    return templateTheme::colour(palette, templateTheme::sequencerPanelBackground).interpolatedWith(
        templateTheme::colour(palette, templateTheme::text), sequencerDisabledOpacity);
}
struct ScopedSequencerGraphicsDim
{
    juce::Graphics& graphics;
    bool dim;
    ScopedSequencerGraphicsDim(juce::Graphics& g, juce::Component& component)
        : graphics(g), dim(sequencerDimmed(component))
    { if (dim) graphics.beginTransparencyLayer(sequencerDisabledOpacity); }
    ~ScopedSequencerGraphicsDim() { if (dim) graphics.endTransparencyLayer(); }
};
constexpr auto presetFileExtension = ".simulantpreset";
constexpr std::array<std::size_t, 3> vhsRadioControls {{
    simulantfx::vhs::mode, simulantfx::vhs::speed, simulantfx::vhs::field
}};
constexpr auto sequencerTargetDragPrefix = "simulant-sequencer-target:";

// Fill the entire control area with nine equally spaced columns, including
// the master. TAPESTOP and ROUTING retain their bespoke control positions.
namespace effectGrid
{
constexpr int origin = 220;
constexpr int rightEdge = 908;
constexpr int gap = 6;
constexpr int mainColumns = 7;
constexpr int masterColumn = mainColumns + 1;
constexpr int columnsTotal = masterColumn + 1;
constexpr float pitch = static_cast<float>(rightEdge - origin + gap) / columnsTotal;
constexpr float singleWidth = pitch - gap;
constexpr int knobWidth = 60;
constexpr int labelWidth = 70;
constexpr int componentOrigin = origin;
constexpr float panelWidth(int columns) noexcept { return columns * pitch - gap; }
constexpr float panelX(int column) noexcept { return origin + column * pitch; }
// JUCE component bounds are integral; round each centre independently so
// the fractional pitch never accumulates a positioning error across the grid.
constexpr int nearestPixel(float value) noexcept { return static_cast<int>(value + 0.5f); }
constexpr int columnOffset(int column) noexcept { return nearestPixel(column * pitch); }
constexpr int radioWidth(int columns) noexcept { return nearestPixel(panelWidth(columns)); }
constexpr int knobX(int column) noexcept { return nearestPixel(column * pitch + (singleWidth - knobWidth) * 0.5f); }
constexpr int componentWidth = nearestPixel(panelWidth(masterColumn));
constexpr int masterKnobX = componentOrigin + knobX(masterColumn);
constexpr bool regular(std::size_t module) noexcept
{
    return module < simulantfx::modules::index(simulantfx::modules::Id::transport);
}
static_assert(pitch > 77.0f && pitch < 78.0f);
static_assert(nearestPixel(panelX(0)) == origin);
static_assert(nearestPixel(panelX(masterColumn) + singleWidth) == rightEdge);
static_assert(componentWidth == 611 && masterKnobX == 842);
static_assert(nearestPixel(panelX(7) + singleWidth + gap) == nearestPixel(panelX(masterColumn)));
}

juce::String parameterHelp(const juce::String& title,
                           const juce::String& description)
{
    // Use a single line where possible; let the existing two-line fitted
    // label handle longer descriptions. Normalize embedded line breaks.
    return title.toUpperCase() + " | "
        + description.replaceCharacters("\r\n", "  ").trim();
}

juce::Array<juce::File> presetFilesInFolder(const juce::File& folder)
{
    juce::Array<juce::File> files;
    if (! folder.isDirectory())
        return files;

    folder.findChildFiles(files, juce::File::findFiles, false);
    files.removeIf([](const juce::File& file)
    {
        return ! file.hasFileExtension(presetFileExtension);
    });
    std::sort(files.begin(), files.end(),
              [](const juce::File& first, const juce::File& second)
              {
                  return first.getFileNameWithoutExtension().compareNatural(
                             second.getFileNameWithoutExtension(), true) < 0;
              });
    return files;
}

juce::Path makeStarPath(juce::Rectangle<float> bounds)
{
    juce::Path path;
    const auto centre = bounds.getCentre();
    const float outerRadius = 0.5f * juce::jmin(bounds.getWidth(),
                                                bounds.getHeight());
    const float innerRadius = outerRadius * 0.43f;
    for (int point = 0; point < 10; ++point)
    {
        const float radius = (point % 2 == 0) ? outerRadius : innerRadius;
        const float angle = -juce::MathConstants<float>::halfPi
            + static_cast<float>(point)
                * juce::MathConstants<float>::pi / 5.0f;
        const juce::Point<float> position(
            centre.x + std::cos(angle) * radius,
            centre.y + std::sin(angle) * radius);
        if (point == 0)
            path.startNewSubPath(position);
        else
            path.lineTo(position);
    }
    path.closeSubPath();
    return path;
}

// Silver-grey sampled from the original TapeStopper surround reference.
const juce::Colour simulantAccentColour(0xffaaacab);

struct InterfaceSettings
{
    bool sequencerOpen = false;
    bool sequencerAnimate = false;
};

InterfaceSettings loadInterfaceSettings()
{
    InterfaceSettings settings;
    const auto file = SimulantAudioProcessor::getSettingsDirectory()
        .getChildFile("Settings.ini");
    if (! file.existsAsFile())
        return settings;

    juce::StringArray lines;
    lines.addLines(file.loadFileAsString());
    bool inGuiSection = false;
    for (auto line : lines)
    {
        line = line.trim();
        if (line.startsWithChar('['))
        {
            inGuiSection = line.equalsIgnoreCase("[GUI]");
            continue;
        }
        if (! inGuiSection)
            continue;

        const int separator = line.indexOfChar('=');
        if (separator <= 0)
            continue;
        const auto key = line.substring(0, separator).trim();
        const auto value = line.substring(separator + 1).trim();
        if (key.equalsIgnoreCase("SequencerOpen"))
            settings.sequencerOpen = value.getIntValue() != 0;
        else if (key.equalsIgnoreCase("SequencerAnimate"))
            settings.sequencerAnimate = value.getIntValue() != 0;
    }
    return settings;
}

void drawLinkGlyph(juce::Graphics& g, juce::Rectangle<float> bounds, bool linked)
{
    const auto c = bounds.getCentre();
    const float scale = juce::jmin(bounds.getWidth(), bounds.getHeight()) / 18.0f;
    juce::Path sides;
    sides.startNewSubPath(c.x - 2.5f * scale, c.y - 3.8f * scale);
    sides.lineTo(c.x - 4.0f * scale, c.y - 3.8f * scale);
    sides.cubicTo(c.x - 8.5f * scale, c.y - 3.8f * scale,
                  c.x - 8.5f * scale, c.y + 3.8f * scale,
                  c.x - 4.0f * scale, c.y + 3.8f * scale);
    sides.lineTo(c.x - 2.5f * scale, c.y + 3.8f * scale);
    sides.startNewSubPath(c.x + 2.5f * scale, c.y - 3.8f * scale);
    sides.lineTo(c.x + 4.0f * scale, c.y - 3.8f * scale);
    sides.cubicTo(c.x + 8.5f * scale, c.y - 3.8f * scale,
                  c.x + 8.5f * scale, c.y + 3.8f * scale,
                  c.x + 4.0f * scale, c.y + 3.8f * scale);
    sides.lineTo(c.x + 2.5f * scale, c.y + 3.8f * scale);
    g.strokePath(sides, juce::PathStrokeType(1.6f * scale,
        juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    if (linked)
    {
        juce::Path middle;
        middle.startNewSubPath(c.x - 2.0f * scale, c.y);
        middle.lineTo(c.x + 2.0f * scale, c.y);
        g.strokePath(middle, juce::PathStrokeType(1.6f * scale,
            juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

// Match Afterglow v1.98.6 circular Link artwork and themed button colours.
void paintCircularLinkButton(juce::Graphics& g, juce::ToggleButton& button,
                         bool active, bool enabled, bool highlighted, bool down)
{
    auto& lf = button.getLookAndFeel();
    const auto bounds = button.getLocalBounds().toFloat();
    const auto circle = bounds.reduced(0.5f);
    auto fill = templateTheme::ink(lf, active && enabled
        ? juce::Colour(0xff47432c) : juce::Colour(0xff242a30));
    if (highlighted && enabled) fill = fill.brighter(0.10f);
    if (down && enabled) fill = fill.darker(0.15f);
    g.setColour(fill);
    g.fillEllipse(circle);
    g.setColour(templateTheme::ink(lf, active && enabled
        ? knobIndicatorColour : (highlighted ? knobLabelColour : juce::Colour(0xff59616a))));
    g.drawEllipse(circle, 1.0f);
    g.setColour(templateTheme::ink(lf, enabled
        ? (active ? knobIndicatorColour : knobValueColour)
        : knobLabelColour).withAlpha(enabled ? 1.0f : 0.5f));
    drawLinkGlyph(g, bounds.reduced(2.5f), active);
}

class CircularTextToggle final : public juce::ToggleButton
{
public:
    bool hitTest(int x, int y) override
    {
        if (!juce::ToggleButton::hitTest(x, y)) return false;
        const auto centre = getLocalBounds().toFloat().getCentre();
        const float dx = static_cast<float>(x) - centre.x;
        const float dy = static_cast<float>(y) - centre.y;
        const float radius = 0.5f * static_cast<float>(juce::jmin(getWidth(), getHeight()));
        return dx * dx + dy * dy <= radius * radius;
    }
};

class PresetPopupList final : public juce::PopupMenu::CustomComponent,
                              private juce::ListBoxModel
{
public:
    PresetPopupList(juce::Array<juce::File> filesToUse,
                    const juce::File& currentFile,
                    const templateTheme::Palette& paletteToUse,
                    std::function<void(const juce::File&)> selectionCallback)
        : juce::PopupMenu::CustomComponent(false),
          files(std::move(filesToUse)),
          palette(paletteToUse),
          onSelected(std::move(selectionCallback)),
          list("Preset quick list", this)
    {
        list.setRowHeight(rowHeight);
        list.setColour(juce::ListBox::backgroundColourId,
                       templateTheme::colour(palette,templateTheme::menuBackground));
        list.setColour(juce::ListBox::outlineColourId,
                       juce::Colours::transparentBlack);
        list.setOutlineThickness(0);
        addAndMakeVisible(list);
        list.updateContent();

        const int currentRow = files.indexOf(currentFile);
        if (currentRow >= 0)
        {
            list.selectRow(currentRow, false, false);
            rowToReveal = currentRow;
        }
    }

    void getIdealSize(int& idealWidth, int& idealHeight) override
    {
        idealWidth = 224;
        idealHeight = juce::jmax(1, juce::jmin(maximumVisibleRows,
                                               files.size())) * rowHeight + 4;
    }

    void resized() override
    {
        // Leave the same two-pixel frame visible as the Mode and Type menus.
        list.setBounds(getLocalBounds().reduced(2));
        if (rowToReveal >= 0)
        {
            list.scrollToEnsureRowIsOnscreen(rowToReveal);
            rowToReveal = -1;
        }
    }

private:
    int getNumRows() override
    {
        return files.size();
    }

    void paintListBoxItem(int row, juce::Graphics& g, int width, int height,
                          bool rowIsSelected) override
    {
        if (! juce::isPositiveAndBelow(row, files.size()))
            return;

        if (rowIsSelected)
        {
            g.setColour(templateTheme::mapColour(palette, juce::Colour(0xff2a3037)));
            g.fillRoundedRectangle(3.0f, 1.0f,
                                   static_cast<float>(width - 6),
                                   static_cast<float>(height - 2), 2.0f);
        }

        g.setColour(rowIsSelected
            ? templateTheme::mapColour(palette, knobIndicatorColour).brighter(0.28f)
            : templateTheme::mapColour(palette, knobValueColour));
        g.setFont(getLookAndFeel().getPopupMenuFont());
        g.drawFittedText(files.getReference(row).getFileNameWithoutExtension(),
                         8, 0, juce::jmax(0, width - 16), height,
                         juce::Justification::centredLeft, 1, 0.75f);
    }

    void listBoxItemClicked(int row, const juce::MouseEvent&) override
    {
        chooseRow(row);
    }

    void returnKeyPressed(int row) override
    {
        chooseRow(row);
    }

    void chooseRow(int row)
    {
        if (! juce::isPositiveAndBelow(row, files.size()))
            return;

        if (onSelected)
            onSelected(files.getReference(row));
        triggerMenuItem();
    }

    static constexpr int rowHeight = 20;
    static constexpr int maximumVisibleRows = 20;
    juce::Array<juce::File> files;
    const templateTheme::Palette& palette;
    std::function<void(const juce::File&)> onSelected;
    juce::ListBox list;
    int rowToReveal = -1;
};
}

class SimulantAudioProcessorEditor::FolderTreeItem final
    : public juce::TreeViewItem
{
public:
    FolderTreeItem(juce::File directoryToUse,
                   std::function<void(const juce::File&, bool)>
                       selectionCallback,
                   std::function<void(const juce::File&, bool,
                                      juce::Point<int>)> contextCallback,
                   bool favouriteItem = false,
                   int depth = 0)
        : directory(std::move(directoryToUse)),
          onSelected(std::move(selectionCallback)),
          onContext(std::move(contextCallback)),
          isFavouriteItem(favouriteItem)
    {
        if (isFavouriteItem || depth >= 32)
            return;

        if (depth == 0)
            addSubItem(new FolderTreeItem(
                directory, onSelected, onContext, true, depth + 1));

        juce::Array<juce::File> childDirectories;
        directory.findChildFiles(childDirectories, juce::File::findDirectories,
                                 false);
        std::sort(childDirectories.begin(), childDirectories.end(),
                  [](const juce::File& first, const juce::File& second)
                  {
                      return first.getFileName().compareNatural(
                                 second.getFileName(), true) < 0;
                  });
        for (const auto& child : childDirectories)
            if (! child.isSymbolicLink())
                addSubItem(new FolderTreeItem(
                    child, onSelected, onContext, false, depth + 1));
    }

    bool mightContainSubItems() override
    {
        return getNumSubItems() > 0;
    }

    juce::String getUniqueName() const override
    {
        return isFavouriteItem
            ? directory.getFullPathName() + "::Favourites"
            : directory.getFullPathName();
    }

    int getItemHeight() const override
    {
        return 22;
    }

    void paintItem(juce::Graphics& g, int width, int height) override
    {
        if (isSelected())
        {
            g.setColour(templateTheme::ink(*this, presetAccentColour).withAlpha(0.30f));
            g.fillRoundedRectangle(0.0f, 1.0f, static_cast<float>(width),
                                   static_cast<float>(height - 2), 3.0f);
        }

        if (isFavouriteItem)
        {
            g.setColour(isSelected() ? templateTheme::ink(*this, knobIndicatorColour)
                                     : templateTheme::ink(*this, knobLabelColour).brighter(0.12f));
            g.fillPath(makeStarPath({ 2.0f,
                static_cast<float>(height) * 0.5f - 6.0f,
                12.0f, 12.0f }));
        }
        else
        {
            const auto folderBounds = juce::Rectangle<float>(
                2.0f, static_cast<float>(height) * 0.5f - 5.0f,
                13.0f, 10.0f);
            g.setColour(isSelected() ? templateTheme::ink(*this, knobIndicatorColour)
                                     : templateTheme::ink(*this, knobLabelColour).brighter(0.12f));
            g.fillRoundedRectangle(folderBounds, 1.5f);
            g.fillRect(folderBounds.getX() + 1.5f,
                       folderBounds.getY() - 2.0f, 5.0f, 3.0f);
        }
        g.setColour(isSelected() ? juce::Colours::white
                                 : templateTheme::ink(*this, knobValueColour));
        g.setFont(juce::Font(juce::FontOptions(11.0f)));
        g.drawFittedText(isFavouriteItem ? "Favourites"
                                         : directory.getFileName(),
                         21, 0, juce::jmax(0, width - 24), height,
                         juce::Justification::centredLeft, 1);
    }

    void itemSelectionChanged(bool isNowSelected) override
    {
        if (isNowSelected && onSelected)
            onSelected(directory, isFavouriteItem);
        repaintItem();
    }

    void itemClicked(const juce::MouseEvent& event) override
    {
        if (event.mods.isPopupMenu() && onContext)
            onContext(directory, isFavouriteItem,
                      event.getScreenPosition());
    }

    FolderTreeItem* findItemForDirectory(const juce::File& target,
                                         bool findFavourites = false)
    {
        if (isFavouriteItem == findFavourites
            && (findFavourites || directory == target))
            return this;

        for (int index = 0; index < getNumSubItems(); ++index)
            if (auto* child = dynamic_cast<FolderTreeItem*>(getSubItem(index)))
                if (auto* match = child->findItemForDirectory(
                        target, findFavourites))
                    return match;
        return nullptr;
    }

private:
    juce::File directory;
    std::function<void(const juce::File&, bool)> onSelected;
    std::function<void(const juce::File&, bool, juce::Point<int>)> onContext;
    bool isFavouriteItem = false;
};

namespace
{
void setParameterActualValue(juce::RangedAudioParameter* parameter,
                             float actualValue)
{
    if (parameter == nullptr)
        return;
    parameter->beginChangeGesture();
    parameter->setValueNotifyingHost(parameter->convertTo0to1(actualValue));
    parameter->endChangeGesture();
}
}

class SimulantAudioProcessorEditor::SequencerPanel final
    : public juce::Component
{
public:
    class StepGrid final : public juce::Component,
                           public juce::SettableTooltipClient
    {
    public:
        StepGrid(SimulantAudioProcessor& audioProcessor,
                 LookAndFeel& sharedLookAndFeelToUse,
                 LookAndFeel& compactLookAndFeelToUse,
                 std::function<void(const juce::String&)> helpCallback, int bank)
            : processor(audioProcessor), bankIndex(bank),
              sharedPopupLookAndFeel(sharedLookAndFeelToUse),
              compactPopupLookAndFeel(compactLookAndFeelToUse), stepHelp(std::move(helpCallback))
        {
            for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
            {
                steps[static_cast<size_t>(step)]
                    = processor.parameters.getParameter(
                        simulantfx::sequencer::stepParameterId(step, bankIndex));
                gateSteps[static_cast<size_t>(step)]
                    = processor.parameters.getParameter(
                        simulantfx::sequencer::gateStepParameterId(step));
            }
            masterPower = processor.parameters.getRawParameterValue("sequencerMasterEnabled");
            bankPower = processor.parameters.getRawParameterValue(simulantfx::sequencer::bankId("sequencerEnabled", bankIndex));
            gateModeValue = processor.parameters.getRawParameterValue("sequencerGateMode");
            start = processor.parameters.getRawParameterValue(simulantfx::sequencer::bankId("sequencerStart", bankIndex));
            end = processor.parameters.getRawParameterValue(simulantfx::sequencer::bankId("sequencerEnd", bankIndex));
            peak = processor.parameters.getRawParameterValue(simulantfx::sequencer::bankId("sequencerPeak", bankIndex));
            move = processor.parameters.getRawParameterValue(simulantfx::sequencer::bankId("sequencerMove", bankIndex));
            attack = processor.parameters.getRawParameterValue(
                simulantfx::sequencer::bankId("sequencerAttack", bankIndex));
            release = processor.parameters.getRawParameterValue(
                simulantfx::sequencer::bankId("sequencerRelease", bankIndex));
            setMouseCursor(juce::MouseCursor::NormalCursor);
            setTooltip("Click or drag vertically to set the sequencer steps; scroll to adjust; hold Shift before dragging or scrolling for fine adjustment");
        }

        void setAccent(juce::Colour colour)
        {
            accent = colour;
            repaint();
        }

        void setPolarityMode(int newMode)
        {
            newMode = juce::jlimit(0, 2, newMode);
            if (polarityMode == newMode)
                return;

            polarityMode = newMode;
            repaint();
        }

        void paint(juce::Graphics& graphics) override
        {
            const auto whole = getLocalBounds().toFloat();
            graphics.setColour(templateTheme::ink(*this, juce::Colour(0xff10151a)));
            graphics.fillRoundedRectangle(whole, 5.0f);
            const auto graph = graphBounds();
            const float columnWidth = graph.getWidth()
                                    / simulantfx::sequencer::stepCount;
            const bool isBipolar = polarityMode == 1;
            const bool isNegative = polarityMode == 2;
            const int first = juce::jlimit(0, 30,
                juce::roundToInt(start != nullptr ? start->load() : 1.0f) - 1);
            const int last = juce::jlimit(first + 1, 31,
                juce::roundToInt(end != nullptr ? end->load() : 32.0f) - 1);
            // The shared gate row must remain independently visible and editable.
            const bool masterOn = masterPower != nullptr && masterPower->load() >= 0.5f;
            const bool bankOn = masterOn && bankPower != nullptr && bankPower->load() >= 0.5f;
            // Gate processing uses SEQ 1's clock and is bypassed in OFF mode.
            const bool gateOn = gateModeValue != nullptr && juce::roundToInt(gateModeValue->load()) != 3;
            const auto displaySteps = processor.getSequencerDisplaySteps(bankIndex);
            const int active = bankOn ? displaySteps.sequence : -1;
            if (! bankOn)
                graphics.beginTransparencyLayer(0.48f);

            std::array<float, simulantfx::sequencer::stepCount> values {};
            float patternMinimum = 1.0f;
            float patternMaximum = 0.0f;
            for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
            {
                const auto index = static_cast<size_t>(step);
                values[index] = steps[index] != nullptr
                    ? steps[index]->convertFrom0to1(steps[index]->getValue())
                    : 1.0f;
                patternMinimum = juce::jmin(patternMinimum, values[index]);
                patternMaximum = juce::jmax(patternMaximum, values[index]);
            }
            const float peakValue = peak != nullptr ? peak->load() : 0.0f;
            const float moveValue = move != nullptr ? move->load() : 0.0f;
            for (auto& value : values)
                value = simulantfx::sequencer::applyDepthOffset(
                    value, patternMinimum, patternMaximum,
                    peakValue, moveValue, isBipolar);

            const auto displayedMagnitude = [isBipolar](float canonical)
            {
                return isBipolar ? juce::jlimit(0.0f, 1.0f, canonical)
                    : juce::jlimit(0.0f, 1.0f, 2.0f * canonical - 1.0f);
            };
            const auto displayY = [graph, isBipolar, isNegative,
                                   &displayedMagnitude](float canonical)
            {
                const float displayed = displayedMagnitude(canonical);
                if (isBipolar)
                    return graph.getBottom() - graph.getHeight() * displayed;
                return isNegative ? graph.getY()
                                      + graph.getHeight() * displayed
                                  : graph.getBottom()
                                      - graph.getHeight() * displayed;
            };
            if (isBipolar)
            {
                graphics.setColour(accent.withAlpha(0.22f));
                graphics.drawHorizontalLine(
                    juce::roundToInt(graph.getCentreY()), graph.getX(),
                    graph.getRight());
            }

            graphics.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
            {
                const float x = graph.getX() + columnWidth * step;
                const auto cell = juce::Rectangle<float>(
                    x, graph.getY(), columnWidth, graph.getHeight());
                if ((step / 4) % 2 != 0)
                {
                    graphics.setColour(templateTheme::ink(*this, juce::Colour(0x0dffffff)));
                    graphics.fillRect(cell);
                }
                if (step == active)
                {
                    graphics.setColour(accent.withAlpha(0.22f));
                    graphics.fillRect(cell);
                }
                const float displayed = displayedMagnitude(
                    values[static_cast<size_t>(step)]);
                graphics.setColour(accent.withAlpha(
                    step == active ? 0.95f : 0.68f));
                if (isBipolar)
                {
                    const float y = graph.getBottom()
                                  - graph.getHeight() * displayed;
                    graphics.fillRect(x + 1.0f,
                        juce::jmin(y, graph.getCentreY()),
                        juce::jmax(1.0f, columnWidth - 2.0f),
                        std::abs(y - graph.getCentreY()));
                }
                else
                {
                    const float y = displayY(values[static_cast<size_t>(step)]);
                    graphics.fillRect(x + 1.0f,
                        isNegative ? graph.getY() : y,
                        juce::jmax(1.0f, columnWidth - 2.0f),
                        juce::jmax(0.0f, graph.getHeight() * displayed));
                }
                graphics.setColour(templateTheme::ink(*this, juce::Colour(0x553b4650)));
                graphics.drawVerticalLine(juce::roundToInt(x + columnWidth),
                                           graph.getY(), graph.getBottom());
            }

            const float attackValue = juce::jlimit(
                0.0f, 1.0f, attack != nullptr ? attack->load() : 0.0f);
            const float releaseValue = juce::jlimit(
                0.0f, 1.0f, release != nullptr ? release->load() : 0.0f);
            juce::Path envelope;
            constexpr int pointsPerStep = 16;
            for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
            {
                const int previous = (step - 1
                    + simulantfx::sequencer::stepCount)
                    % simulantfx::sequencer::stepCount;
                for (int point = 0; point <= pointsPerStep; ++point)
                {
                    const float position = static_cast<float>(point)
                                         / static_cast<float>(pointsPerStep);
                    const float value = simulantfx::sequencer::transition(
                        values[static_cast<size_t>(previous)],
                        values[static_cast<size_t>(step)], position,
                        attackValue, releaseValue);
                    const float x = graph.getX() + columnWidth
                        * (static_cast<float>(step) + position);
                    const float y = displayY(value);
                    if (step == 0 && point == 0)
                        envelope.startNewSubPath(x, y);
                    else
                        envelope.lineTo(x, y);
                }
            }
            graphics.setColour(templateTheme::ink(*this, juce::Colour(0xb0000000)));
            graphics.strokePath(envelope, juce::PathStrokeType(3.2f));
            graphics.setColour(accent.brighter(0.50f));
            graphics.strokePath(envelope, juce::PathStrokeType(1.35f));
            for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
            {
                if (step >= first && step <= last)
                    continue;
                const float x = graph.getX() + columnWidth * step;
                graphics.setColour(templateTheme::ink(*this, juce::Colour(0xb0101419)));
                graphics.fillRect(x, graph.getY(), columnWidth,
                                  graph.getHeight());
            }
            graphics.setColour(accent.withAlpha(0.72f));
            graphics.drawRoundedRectangle(graph, 4.0f, 1.1f);
            if (! bankOn)
                graphics.endTransparencyLayer();
            graphics.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            graphics.setColour(bankOn ? templateTheme::ink(*this, knobLabelColour)
                                      : sequencerDisabledText(*this));
            for (int step = 0; step < simulantfx::sequencer::stepCount; step += 4)
                graphics.drawText(juce::String(step + 1),
                    juce::roundToInt(graph.getX() + columnWidth * step), 0,
                    juce::roundToInt(columnWidth * 4.0f), 12,
                    juce::Justification::centredLeft);

            if (! gateOn)
                graphics.beginTransparencyLayer(0.48f);
            const auto gateColour = processor.sequencerColour(0);
            const int gateActive = gateOn ? displaySteps.gate : -1;
            const int gateFirst = juce::jlimit(0, 30, juce::roundToInt(processor.parameters.getRawParameterValue("sequencerStart")->load()) - 1);
            const int gateLast = juce::jlimit(gateFirst + 1, 31, juce::roundToInt(processor.parameters.getRawParameterValue("sequencerEnd")->load()) - 1);
            const auto gateRow = gateBounds();
            const float gateColumnWidth = gateRow.getWidth()
                                        / simulantfx::sequencer::stepCount;
            for (int step = 0; step < simulantfx::sequencer::stepCount; ++step)
            {
                const auto index = static_cast<size_t>(step);
                const float x = gateRow.getX() + gateColumnWidth * step;
                const auto cell = juce::Rectangle<float>(
                    x + 1.0f, gateRow.getY(),
                    juce::jmax(1.0f, gateColumnWidth - 2.0f),
                    gateRow.getHeight());
                const auto mode = gateSteps[index] != nullptr
                    ? simulantfx::sequencer::gateStepModeFromChoice(
                        gateSteps[index]->convertFrom0to1(
                            gateSteps[index]->getValue()))
                    : simulantfx::sequencer::GateStepMode::rest;
                const auto cellAccent = gateColour.withAlpha(
                    step == gateActive ? 0.95f : 0.72f);

                graphics.setColour(templateTheme::ink(*this, juce::Colour(0xff111820)));
                graphics.fillRoundedRectangle(cell, 2.0f);
                if (mode == simulantfx::sequencer::GateStepMode::shortStep)
                {
                    auto fill = cell.reduced(2.0f);
                    fill.setWidth(fill.getWidth() * 0.5f);
                    graphics.setColour(cellAccent);
                    graphics.fillRoundedRectangle(fill, 1.5f);
                }
                else if (mode == simulantfx::sequencer::GateStepMode::longStep
                         || mode == simulantfx::sequencer::GateStepMode::rest)
                {
                    graphics.setColour(cellAccent);
                    graphics.fillRoundedRectangle(cell.reduced(2.0f), 1.5f);
                    if (mode == simulantfx::sequencer::GateStepMode::rest)
                    {
                        const auto centre = cell.getCentre();
                        const float halfWidth = cell.getWidth() * 0.22f;
                        const float halfHeight = cell.getHeight() * 0.19f;
                        juce::Path arrow;
                        arrow.startNewSubPath(centre.x - halfWidth, centre.y);
                        arrow.lineTo(centre.x + halfWidth, centre.y);
                        arrow.startNewSubPath(centre.x + halfWidth, centre.y);
                        arrow.lineTo(centre.x + halfWidth - halfHeight,
                                     centre.y - halfHeight);
                        arrow.startNewSubPath(centre.x + halfWidth, centre.y);
                        arrow.lineTo(centre.x + halfWidth - halfHeight,
                                     centre.y + halfHeight);
                        graphics.setColour(templateTheme::ink(*this, juce::Colour(0xff10151a))
                                               .withAlpha(0.88f));
                        graphics.strokePath(
                            arrow, juce::PathStrokeType(1.25f));
                    }
                }

                graphics.setColour(
                    mode == simulantfx::sequencer::GateStepMode::off
                        ? templateTheme::ink(*this, knobTrackColour) : cellAccent.brighter(0.18f));
                graphics.drawRoundedRectangle(
                    cell, 2.0f, step == gateActive ? 1.4f : 0.8f);
                if (step < gateFirst || step > gateLast)
                {
                    graphics.setColour(templateTheme::ink(*this, juce::Colour(0xb0101419)));
                    graphics.fillRoundedRectangle(cell, 2.0f);
                }
            }
            if (! gateOn)
                graphics.endTransparencyLayer();
        }

        void mouseDown(const juce::MouseEvent& event) override
        {
            if (event.mods.isPopupMenu())
            {
                if (gateBounds().contains(event.position))
                    showGateMenu();
                else
                    showPatternMenu();
                return;
            }
            lastEditedCell = -1;
            fineStepIndex = -1;
            editingGateRow = gateBounds().contains(event.position);
            if (editingGateRow)
            {
                cycleGateMode(event.position);
                return;
            }
            const auto graph = graphBounds();
            if (event.mods.isShiftDown() && graph.contains(event.position))
            {
                const int step = stepAt(event.position, graph);
                if (auto* parameter = steps[static_cast<std::size_t>(step)])
                {
                    fineStepIndex = step;
                    fineStepAnchor = event.position;
                    fineStepStart = parameter->convertFrom0to1(parameter->getValue());
                    updateStepHelp(event.position);
                }
                return;
            }
            editAt(event.position);
        }

        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (editingGateRow)
                return;
            if (fineStepIndex >= 0)
            {
                // Relative precision edit of the selected step, without an
                // absolute jump on mouse-down or editing neighbouring steps.
                const float height = juce::jmax(1.0f, graphBounds().getHeight());
                const float direction = polarityMode == 2 ? -1.0f : 1.0f;
                const float span = polarityMode == 1 ? 1.0f : 0.5f;
                const float minimum = polarityMode == 1 ? 0.0f : 0.5f;
                const float delta = direction * span * 0.2f
                    * (fineStepAnchor.y - event.position.y) / height;
                setParameterActualValue(steps[static_cast<std::size_t>(fineStepIndex)],
                    juce::jlimit(minimum, 1.0f, fineStepStart + delta));
                updateStepHelp(fineStepAnchor);
                repaint();
                return;
            }
            editAt(event.position);
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            lastEditedCell = -1;
            fineStepIndex = -1;
            editingGateRow = false;
        }

        void mouseEnter(const juce::MouseEvent& event) override
        {
            updateStepHelp(event.position);
        }

        void mouseMove(const juce::MouseEvent& event) override
        {
            updateStepHelp(event.position);
        }

        void mouseWheelMove(const juce::MouseEvent& event,
                            const juce::MouseWheelDetails& wheel) override
        {
            const auto graph = graphBounds();
            if (! graph.contains(event.position) || wheel.deltaY == 0.0f)
                return;
            const int step = stepAt(event.position, graph);
            auto* parameter = steps[static_cast<std::size_t>(step)];
            if (parameter == nullptr) return;
            const float minimum = polarityMode == 1 ? 0.0f : 0.5f;
            // Wheel movement follows the visible bar edge in every polarity.
            const float direction = polarityMode == 2 ? -1.0f : 1.0f;
            const float delta = direction * (wheel.deltaY > 0.0f ? 1.0f : -1.0f)
                * (event.mods.isShiftDown() ? 0.005f : 0.025f);
            const float value = parameter->convertFrom0to1(parameter->getValue());
            setParameterActualValue(parameter, juce::jlimit(minimum, 1.0f, value + delta));
            updateStepHelp(event.position);
            repaint();
        }

        void nudge(int direction)
        {
            processor.nudgeSequencerPattern(false, direction, bankIndex);
            repaint();
        }

        void nudgeGates(int direction)
        {
            processor.nudgeSequencerPattern(true, direction);
            repaint();
        }

        std::function<void()> onSaveRequested;

    private:
        static int stepAt(juce::Point<float> position, juce::Rectangle<float> graph)
        {
            return juce::jlimit(0, simulantfx::sequencer::stepCount - 1,
                static_cast<int>(std::floor((position.x - graph.getX()) / graph.getWidth()
                    * simulantfx::sequencer::stepCount)));
        }

        void updateStepHelp(juce::Point<float> position)
        {
            const auto graph = graphBounds();
            juce::String description("Click or drag vertically to set the sequencer steps; scroll to adjust; hold Shift before dragging or scrolling for fine adjustment");
            if (graph.contains(position))
            {
                const int step = stepAt(position, graph);
                if (auto* parameter = steps[static_cast<std::size_t>(step)])
                {
                    const float canonical = parameter->convertFrom0to1(parameter->getValue());
                    const float value = polarityMode == 1 ? (2.0f * canonical - 1.0f)
                        : juce::jmax(0.0f, 2.0f * canonical - 1.0f) * (polarityMode == 2 ? -1.0f : 1.0f);
                    description += " | Step " + juce::String(step + 1) + ": " + juce::String(value * 100.0f, 1) + "%";
                }
            }
            setTooltip(description);
            if (stepHelp != nullptr) stepHelp(parameterHelp("Steps", description));
        }

        juce::Rectangle<float> graphBounds() const
        {
            const auto gate = gateBounds();
            auto graph = getLocalBounds().toFloat().reduced(5.0f)
                .withTrimmedTop(12.0f);
            graph.setBottom(gate.getY() - 4.0f);
            return graph;
        }

        juce::Rectangle<float> gateBounds() const
        {
            const auto inner = getLocalBounds().toFloat().reduced(5.0f);
            const float columnWidth = inner.getWidth()
                                    / simulantfx::sequencer::stepCount;
            const float height = juce::jmax(
                8.0f, std::floor(columnWidth * 0.60f));
            return { inner.getX(), inner.getBottom() - height,
                     inner.getWidth(), height };
        }

        void cycleGateMode(juce::Point<float> position)
        {
            const auto row = gateBounds();
            const int step = juce::jlimit(
                0, simulantfx::sequencer::stepCount - 1,
                static_cast<int>(std::floor(
                    (position.x - row.getX()) / row.getWidth()
                        * simulantfx::sequencer::stepCount)));
            auto* parameter = gateSteps[static_cast<size_t>(step)];
            if (parameter == nullptr)
                return;
            const int current = static_cast<int>(
                simulantfx::sequencer::gateStepModeFromChoice(
                    parameter->convertFrom0to1(parameter->getValue())));
            const int next = (current + 1)
                % (static_cast<int>(
                    simulantfx::sequencer::GateStepMode::rest) + 1);
            setParameterActualValue(parameter, static_cast<float>(next));
            repaint();
        }

        void editAt(juce::Point<float> position)
        {
            const auto graph = graphBounds();
            if (! graph.contains(position))
                return;
            const float column = (position.x - graph.getX()) / graph.getWidth()
                               * simulantfx::sequencer::stepCount;
            const int step = juce::jlimit(0,
                simulantfx::sequencer::stepCount - 1,
                static_cast<int>(std::floor(column)));
            const bool isBipolar = polarityMode == 1;
            const bool isNegative = polarityMode == 2;
            const float displayed = isBipolar
                ? juce::jlimit(0.0f, 1.0f,
                    (graph.getBottom() - position.y) / graph.getHeight())
                : juce::jlimit(0.0f, 1.0f,
                    (isNegative ? position.y - graph.getY()
                                : graph.getBottom() - position.y)
                        / graph.getHeight());
            const float canonical = isBipolar
                ? displayed : 0.5f + 0.5f * displayed;
            setParameterActualValue(steps[static_cast<size_t>(step)],
                                    canonical);
            lastEditedCell = step;
            updateStepHelp(position);
            repaint();
        }

        void showPatternMenu()
        {
            compactPopupLookAndFeel.setPopupBorderColour(
                sharedPopupLookAndFeel.getPopupBorderColour());
            juce::PopupMenu menu;
            menu.setLookAndFeel(&compactPopupLookAndFeel);
            menu.addItem(1, "Zero");
            menu.addItem(2, "Max");
            menu.addItem(3, "Min");
            menu.addItem(4, "Random");
            menu.addSeparator();
            menu.addItem(5, "Reset");
            menu.addItem(6, "Save Sequence...");
            menu.addSeparator();
            menu.addItem(7, "Copy");
            menu.addItem(8, "Paste", clipboardValid);
            const juce::Component::SafePointer<StepGrid> safeThis(this);
            menu.showMenuAsync(
                juce::PopupMenu::Options()
                    .withTargetComponent(this)
                    .withMinimumWidth(128)
                    .withStandardItemHeight(20),
                [safeThis](int result)
                {
                    if (safeThis == nullptr || result == 0)
                        return;
                    auto& grid = *safeThis;
                    const bool isBipolar = grid.polarityMode == 1;
                    if (result >= 1 && result <= 4)
                    {
                        juce::Random random;
                        for (auto* parameter : grid.steps)
                        {
                            const float value = result == 1 ? 0.5f
                                : result == 2 ? 1.0f
                                : result == 3 ? (isBipolar ? 0.0f : 0.5f)
                                : (isBipolar ? random.nextFloat()
                                             : 0.5f
                                                 + 0.5f * random.nextFloat());
                            setParameterActualValue(parameter, value);
                        }
                    }
                    else if (result == 5)
                    {
                        for (int step = 0;
                             step < simulantfx::sequencer::stepCount; ++step)
                        {
                            auto* parameter = grid.steps[static_cast<size_t>(step)];
                            const auto saved = grid.processor.getSavedParameterValue(
                                simulantfx::sequencer::stepParameterId(step, grid.bankIndex));
                            const float value = saved.has_value()
                                ? *saved
                                : parameter->convertFrom0to1(
                                      parameter->getDefaultValue());
                            setParameterActualValue(parameter, value);
                        }
                    }
                    else if (result == 6
                             && grid.onSaveRequested != nullptr)
                    {
                        grid.onSaveRequested();
                    }
                    else if (result == 7)
                    {
                        for (size_t index = 0; index < grid.steps.size(); ++index)
                            clipboard[index]
                                = grid.steps[index]->convertFrom0to1(
                                    grid.steps[index]->getValue());
                        clipboardValid = true;
                    }
                    else if (result == 8 && clipboardValid)
                    {
                        for (size_t index = 0; index < grid.steps.size(); ++index)
                            setParameterActualValue(grid.steps[index],
                                                    clipboard[index]);
                    }
                    grid.repaint();
                });
        }

        void showGateMenu()
        {
            compactPopupLookAndFeel.setPopupBorderColour(
                sharedPopupLookAndFeel.getPopupBorderColour());
            juce::PopupMenu menu;
            menu.setLookAndFeel(&compactPopupLookAndFeel);
            menu.addItem(1, "Short");
            menu.addItem(2, "Long");
            menu.addItem(3, "Rest");
            menu.addItem(4, "Off");
            menu.addItem(5, "Random");
            menu.addSeparator();
            menu.addItem(6, "Reset");
            menu.addSeparator();
            menu.addItem(7, "Copy");
            menu.addItem(8, "Paste", gateClipboardValid);
            const juce::Component::SafePointer<StepGrid> safeThis(this);
            menu.showMenuAsync(
                juce::PopupMenu::Options()
                    .withTargetComponent(this)
                    .withMinimumWidth(128)
                    .withStandardItemHeight(20),
                [safeThis](int result)
                {
                    if (safeThis == nullptr || result == 0)
                        return;
                    auto& grid = *safeThis;
                    if (result >= 1 && result <= 4)
                    {
                        const std::array<simulantfx::sequencer::GateStepMode, 4>
                            modes
                            {
                                simulantfx::sequencer::GateStepMode::shortStep,
                                simulantfx::sequencer::GateStepMode::longStep,
                                simulantfx::sequencer::GateStepMode::rest,
                                simulantfx::sequencer::GateStepMode::off
                            };
                        const auto mode = modes[static_cast<size_t>(result - 1)];
                        for (auto* parameter : grid.gateSteps)
                            setParameterActualValue(
                                parameter, static_cast<float>(mode));
                    }
                    else if (result == 5)
                    {
                        juce::Random random;
                        for (auto* parameter : grid.gateSteps)
                            setParameterActualValue(parameter,
                                static_cast<float>(random.nextInt(4)));
                    }
                    else if (result == 6)
                    {
                        for (int step = 0;
                             step < simulantfx::sequencer::stepCount; ++step)
                        {
                            auto* parameter = grid.gateSteps[
                                static_cast<size_t>(step)];
                            const auto saved = grid.processor
                                .getSavedParameterValue(
                                    simulantfx::sequencer::gateStepParameterId(
                                        step));
                            const float value = saved.has_value()
                                ? *saved
                                : parameter->convertFrom0to1(
                                      parameter->getDefaultValue());
                            setParameterActualValue(parameter, value);
                        }
                    }
                    else if (result == 7)
                    {
                        for (size_t index = 0;
                             index < grid.gateSteps.size(); ++index)
                            gateClipboard[index] = grid.gateSteps[index]
                                ->convertFrom0to1(
                                    grid.gateSteps[index]->getValue());
                        gateClipboardValid = true;
                    }
                    else if (result == 8 && gateClipboardValid)
                    {
                        for (size_t index = 0;
                             index < grid.gateSteps.size(); ++index)
                            setParameterActualValue(grid.gateSteps[index],
                                                    gateClipboard[index]);
                    }
                    grid.repaint();
                });
        }

        SimulantAudioProcessor& processor;
        const int bankIndex;
        LookAndFeel& sharedPopupLookAndFeel;
        LookAndFeel& compactPopupLookAndFeel;
        std::function<void(const juce::String&)> stepHelp;
        std::array<juce::RangedAudioParameter*,
                   simulantfx::sequencer::stepCount> steps {};
        std::array<juce::RangedAudioParameter*,
                   simulantfx::sequencer::stepCount> gateSteps {};
        std::atomic<float>* masterPower = nullptr;
        std::atomic<float>* bankPower = nullptr;
        std::atomic<float>* gateModeValue = nullptr;
        std::atomic<float>* start = nullptr;
        std::atomic<float>* end = nullptr;
        std::atomic<float>* peak = nullptr;
        std::atomic<float>* move = nullptr;
        std::atomic<float>* attack = nullptr;
        std::atomic<float>* release = nullptr;
        juce::Colour accent { controlAccentColour };
        int polarityMode = 0;
        int lastEditedCell = -1;
        int fineStepIndex = -1;
        juce::Point<float> fineStepAnchor;
        float fineStepStart = 0.5f;
        bool editingGateRow = false;
        inline static std::array<float,
                                 simulantfx::sequencer::stepCount> clipboard {};
        inline static bool clipboardValid = false;
        inline static std::array<float,
                                 simulantfx::sequencer::stepCount>
            gateClipboard {};
        inline static bool gateClipboardValid = false;
    };

    class TargetList final : public juce::Component,
                             public juce::DragAndDropTarget,
                             public juce::SettableTooltipClient
    {
    public:
        TargetList(SimulantAudioProcessor& audioProcessor,
                   std::function<void(const juce::String&)> helpCallback,
                   std::function<juce::Colour()> themeAccentProvider, int bank)
            : processor(audioProcessor), bankIndex(bank), showHelp(std::move(helpCallback)),
              getThemeAccent(std::move(themeAccentProvider))
        {
            for (int slot = 0; slot < simulantfx::sequencer::targetSlotCount;
                 ++slot)
            {
                choices[static_cast<size_t>(slot)]
                    = processor.parameters.getParameter(
                        choiceId(slot));
                enabled[static_cast<size_t>(slot)]
                    = processor.parameters.getParameter(
                        enabledId(slot));
                depths[static_cast<size_t>(slot)]
                    = processor.parameters.getParameter(
                        depthId(slot));
                phases[static_cast<size_t>(slot)]
                    = isEnv() ? nullptr : processor.parameters.getParameter(
                        simulantfx::sequencer::targetPhaseParameterId(slot, bankIndex));
            }
            setName("Targets");
            setTooltip(isEnv()?"Drop an effect parameter here. Bipolar target Depth.":"Drop a parameter label here. Left dial: Depth; right dial: Phase.");
        }

        void visitMidiTargetDials(const std::function<void(juce::Component&, const juce::String&, juce::Rectangle<int>, bool)>& visit)
        {
            const auto slots = assignedSlots();
            for (int row = 0; row < visibleRowCount() && row + firstVisibleRow < static_cast<int>(slots.size()); ++row)
            {
                const int slot = slots[static_cast<std::size_t>(row + firstVisibleRow)];
                visit(*this, depthId(slot), dialBounds(row, false), true);
                if(isEnv()) visit(*this,enabledId(slot), {8,26+row*rowHeight,6,6},true);
                if (!isEnv()) visit(*this, simulantfx::sequencer::targetPhaseParameterId(slot, bankIndex), dialBounds(row, true), true);
            }
        }

        bool isInterestedInDragSource(const SourceDetails& details) override
        {
            const auto description = details.description.toString();
            if (!description.startsWith(sequencerTargetDragPrefix)) return false;
            const int choice=simulantfx::sequencer::targetChoiceForParameter(description.fromFirstOccurrenceOf(sequencerTargetDragPrefix,false,false));
            return isEnv() ? simulantfx::sequencer::isEnvelopeDestination(choice) : choice>0;
        }

        void itemDragEnter(const SourceDetails&) override
        {
            dragOver = true;
            repaint();
        }

        void itemDragExit(const SourceDetails&) override
        {
            dragOver = false;
            repaint();
        }

        ~TargetList() override
        {
            closingTargetList = true;
            if(draggedDialParameter!=nullptr) draggedDialParameter->endChangeGesture();
            if (targetDialog != nullptr)
            {
                targetDialog->exitModalState(0);
                targetDialog->setLookAndFeel(nullptr);
                targetDialog.reset();
            }
        }

        void itemDropped(const SourceDetails& details) override
        {
            dragOver = false;
            repaint();
            if (targetDialog != nullptr) return;
            const int requested = simulantfx::sequencer::targetChoiceForParameter(
                details.description.toString().fromFirstOccurrenceOf(
                    sequencerTargetDragPrefix, false, false));
            if (isEnv())
            {
                if (!processor.isEnvelopeTargetAssigned(requested) && !processor.addEnvelopeTarget(requested))
                    showTargetNotice("Envelope destination unavailable or all 16 slots are occupied.");
                repaint(); return;
            }
            using dca::targetOwnership::DropKind;
            const auto plan = processor.planSequencerTargetDrop(requested, bankIndex);
            switch (plan.kind)
            {
                case DropKind::unchanged: return;
                case DropKind::full:
                    showTargetNotice("SEQ " + juce::String(bankIndex + 1)
                        + " has no free target slots. No target assignments were changed.");
                    return;
                case DropKind::move: confirmTargetMove(requested, plan.source); return;
                case DropKind::add:
                    if (!processor.commitSequencerTargetDrop(requested, bankIndex, plan.source))
                        showTargetNotice("The target assignments changed. Please drop the parameter again.");
                    repaint();
                    return;
                default:
                    if (requested > 0) showTargetNotice("The target assignments are invalid. No target was changed.");
                    return;
            }
        }

        void paint(juce::Graphics& graphics) override
        {
            const bool bankDimmed = sequencerDimmed(*this);
            const auto dimInk = [bankDimmed](juce::Colour colour)
            { return bankDimmed ? colour.withMultipliedAlpha(sequencerDisabledOpacity) : colour; };
            graphics.setColour(dimInk(templateTheme::ink(*this, juce::Colour(0xff10151a))));
            graphics.fillRoundedRectangle(getLocalBounds().toFloat(), 5.0f);
            graphics.setColour(dimInk(dragOver
                ? listColour().brighter(0.25f)
                : listColour().withAlpha(0.65f)));
            graphics.drawRoundedRectangle(getLocalBounds().toFloat().reduced(0.5f),
                                           5.0f, dragOver ? 2.0f : 1.0f);
            graphics.setColour(bankDimmed ? sequencerDisabledText(*this) : templateTheme::ink(*this, knobLabelColour));
            graphics.setFont(juce::FontOptions(10.5f, juce::Font::bold));
            graphics.drawText(isEnv() ? "ENV TARGETS" : "TARGETS", 5, 3, getWidth() - 10, 14,
                              juce::Justification::centred);
            graphics.setColour(dimInk(templateTheme::ink(*this, knobIndicatorColour)));
            graphics.setFont(juce::FontOptions(12.5f, juce::Font::bold));
            if (!isEnv()) graphics.drawText("!!!", randomButtonBounds(),
                              juce::Justification::centred, false);
            const auto slots = assignedSlots();
            const auto depthColour = getThemeAccent();
            if (slots.empty())
            {
                graphics.setColour(bankDimmed ? sequencerDisabledText(*this) : templateTheme::ink(*this, knobLabelColour).darker(0.25f));
                graphics.setFont(juce::FontOptions(10.5f));
                graphics.drawFittedText("DROP PARAMETER LABELS HERE",
                    8, 28, getWidth() - 16, getHeight() - 36,
                    juce::Justification::centred, 2);
                return;
            }
            const int visibleRows = juce::jmax(1, (getHeight() - 20) / rowHeight);
            const int maximumFirst = juce::jmax(
                0, static_cast<int>(slots.size()) - visibleRows);
            firstVisibleRow = juce::jlimit(0, maximumFirst, firstVisibleRow);
            for (int visibleRow = 0;
                 visibleRow < visibleRows
                    && firstVisibleRow + visibleRow
                        < static_cast<int>(slots.size());
                 ++visibleRow)
            {
                const int slot = slots[static_cast<size_t>(
                    firstVisibleRow + visibleRow)];
                const int y = 20 + visibleRow * rowHeight;
                const bool isEnabled = enabledForSlot(slot);
                graphics.setColour(dimInk(isEnabled
                                             ? listColour().withAlpha(0.18f)
                                             : templateTheme::ink(*this, juce::Colour(0xff171c21))));
                graphics.fillRoundedRectangle(4.0f, static_cast<float>(y),
                    static_cast<float>(getWidth() - 8),
                    static_cast<float>(rowHeight - 2), 2.5f);
                graphics.setColour(dimInk(isEnabled ? listColour()
                                             : templateTheme::ink(*this, knobTrackColour)));
                graphics.fillEllipse(8.0f, static_cast<float>(y + 6), 6.0f, 6.0f);

                const float rowAlpha = isEnabled ? 1.0f : 0.42f;
                for (const bool phaseDial : { false, true })
                {
                    if (isEnv() && phaseDial) continue;
                    const auto knob = dialBounds(visibleRow, phaseDial).toFloat();
                    graphics.setColour(dimInk(templateTheme::ink(*this, juce::Colour(0xff090c0f)).withMultipliedAlpha(
                        rowAlpha)));
                    graphics.fillEllipse(knob);
                    graphics.setColour(dimInk(depthColour.withAlpha(
                        0.42f * rowAlpha)));
                    graphics.drawEllipse(knob.reduced(0.5f), 1.0f);
                    const float amount = dialValue(slot, phaseDial);
                    if (isEnv() ? std::abs(amount-0.5f)>0.0001f : amount > 0.0001f)
                    {
                        constexpr float startAngle =
                            juce::MathConstants<float>::pi * 1.20f;
                        constexpr float arcLength =
                            juce::MathConstants<float>::pi * 1.60f;
                        juce::Path arc;
                        const auto arcBounds = knob.reduced(2.5f);
                        arc.addCentredArc(
                            arcBounds.getCentreX(), arcBounds.getCentreY(),
                            arcBounds.getWidth() * 0.5f,
                            arcBounds.getHeight() * 0.5f, 0.0f,
                            isEnv()?startAngle+arcLength*juce::jmin(0.5f,amount):startAngle,
                            startAngle + arcLength * (isEnv()?juce::jmax(0.5f,amount):amount), true);
                        graphics.setColour(dimInk(depthColour.withAlpha(
                            0.90f * rowAlpha)));
                        graphics.strokePath(
                            arc, juce::PathStrokeType(
                                1.7f, juce::PathStrokeType::curved,
                                juce::PathStrokeType::rounded));
                    }

                }
                graphics.setColour(bankDimmed ? sequencerDisabledText(*this)
                    : (isEnabled ? templateTheme::ink(*this, knobValueColour)
                                 : templateTheme::ink(*this, knobLabelColour).darker(0.35f)));
                graphics.setFont(juce::FontOptions(10.5f,
                    isEnabled ? juce::Font::bold : juce::Font::plain));
                graphics.drawFittedText(simulantfx::sequencer::targetName(choiceForSlot(slot)),
                    isEnv()?38:58, y + 1, getWidth() - (isEnv()?61:81),
                    rowHeight - 4, juce::Justification::centredLeft, 1);
                graphics.setColour(dimInk(templateTheme::ink(*this, knobLabelColour)));
                const float closeX = static_cast<float>(getWidth() - 12);
                const float closeY = static_cast<float>(y)
                                   + 0.5f * static_cast<float>(rowHeight - 2);
                graphics.drawLine(closeX - 3.0f, closeY - 3.0f,
                                  closeX + 3.0f, closeY + 3.0f, 1.25f);
                graphics.drawLine(closeX + 3.0f, closeY - 3.0f,
                                  closeX - 3.0f, closeY + 3.0f, 1.25f);
            }
            if (canScrollUp())
            {
                graphics.setColour(dimInk(listColour()));
                const auto bounds = scrollUpBounds().toFloat();
                const auto centre = bounds.getCentre();
                graphics.drawLine(centre.x - 4.0f, centre.y + 2.0f,
                                  centre.x, centre.y - 2.0f, 1.6f);
                graphics.drawLine(centre.x, centre.y - 2.0f,
                                  centre.x + 4.0f, centre.y + 2.0f, 1.6f);
            }
            if (canScrollDown())
            {
                graphics.setColour(dimInk(listColour()));
                const auto bounds = scrollDownBounds().toFloat();
                const auto centre = bounds.getCentre();
                graphics.drawLine(centre.x - 4.0f, centre.y - 2.0f,
                                  centre.x, centre.y + 2.0f, 1.6f);
                graphics.drawLine(centre.x, centre.y + 2.0f,
                                  centre.x + 4.0f, centre.y - 2.0f, 1.6f);
            }
        }

        void mouseDown(const juce::MouseEvent& event) override
        {
            if (event.mods.isMiddleButtonDown())
            {
                resetDial(event, true);
                return;
            }
            if (!event.mods.isLeftButtonDown()) return;
            if (!isEnv() && randomButtonBounds().contains(event.getPosition()))
            {
                randomiseTargets();
                return;
            }
            if (canScrollUp() && scrollUpBounds().contains(event.getPosition()))
            {
                --firstVisibleRow;
                repaint();
                return;
            }
            if (canScrollDown()
                && scrollDownBounds().contains(event.getPosition()))
            {
                ++firstVisibleRow;
                repaint();
                return;
            }
            if (event.y < 20)
                return;
            const int row = (event.y - 20) / rowHeight + firstVisibleRow;
            const auto slots = assignedSlots();
            if (! juce::isPositiveAndBelow(row,
                                           static_cast<int>(slots.size())))
                return;
            const int slot = slots[static_cast<size_t>(row)];
            const int visibleRow = row - firstVisibleRow;
            const int dial = dialAt(visibleRow, event.getPosition());
            if (dial >= 0)
            {
                draggingPhase = dial == 1;
                draggedDialParameter = dialParameter(slot, draggingPhase);
                if (draggedDialParameter != nullptr)
                {
                    dragStartDialValue = dialValue(slot, draggingPhase);
                    dragStartY = event.y;
                    dialDragSensitivity = event.mods.isShiftDown() ? 600.0f : 120.0f;
                    draggedDialParameter->beginChangeGesture();
                }
            }
            else if (dialBounds(visibleRow, false).contains(event.getPosition())
                     || (!isEnv() && dialBounds(visibleRow, true).contains(event.getPosition())))
                return; // Empty corners are neither the knob nor the target row.
            else if (event.x >= getWidth() - 24)
                { if (isEnv()) processor.removeEnvelopeTarget(slot); else processor.removeSequencerTarget(bankIndex, slot); }
            else
                setParameterActualValue(enabled[static_cast<size_t>(slot)],
                                        enabledForSlot(slot) ? 0.0f : 1.0f);
            repaint();
        }

        void mouseDrag(const juce::MouseEvent& event) override
        {
            if (draggedDialParameter == nullptr)
                return;

            float value = juce::jlimit(
                0.0f, 1.0f,
                dragStartDialValue
                    + static_cast<float>(dragStartY - event.y) / dialDragSensitivity);
            if (isEnv())
                value=static_cast<float>(dca::centreDetent::snap(value,0.5,
                    draggedDialParameter->getValue(),value,0.5,
                    dialDragSensitivity>120?dca::centreDetent::Interaction::fineDrag:dca::centreDetent::Interaction::drag));
            draggedDialParameter->setValueNotifyingHost(
                draggedDialParameter->convertTo0to1(value));
            setDialTooltip(draggedDialParameter->convertFrom0to1(draggedDialParameter->getValue()), draggingPhase);
            repaint();
        }

        void mouseUp(const juce::MouseEvent&) override
        {
            if (draggedDialParameter != nullptr)
            {
                draggedDialParameter->endChangeGesture();
                draggedDialParameter = nullptr;
            }
        }

        void mouseDoubleClick(const juce::MouseEvent& event) override
        {
            if (event.mods.isLeftButtonDown() && !event.mods.isMiddleButtonDown() && !event.mods.isRightButtonDown())
                resetDial(event, false);
        }

        void resetDial(const juce::MouseEvent& event, bool init)
        {
            if (! isEnabled())
                return;
            const int row = (event.y - 20) / rowHeight + firstVisibleRow;
            const auto slots = assignedSlots();
            if (event.y < 20
                || ! juce::isPositiveAndBelow(
                    row, static_cast<int>(slots.size())))
                return;

            const int visibleRow = row - firstVisibleRow;
            const int dial = dialAt(visibleRow, event.getPosition());
            if (dial < 0)
                return;
            const bool phaseDial = dial == 1;
            const int slot = slots[static_cast<size_t>(row)];
            auto* parameter = dialParameter(slot, phaseDial);
            if (parameter == nullptr)
                return;
            if (draggedDialParameter != nullptr)
            {
                draggedDialParameter->endChangeGesture();
                draggedDialParameter = nullptr;
            }
            const auto saved = init ? std::optional<float>{}
                : processor.getSavedParameterValue(phaseDial
                    ? simulantfx::sequencer::targetPhaseParameterId(slot, bankIndex)
                    : depthId(slot));
            const float value = saved.value_or(parameter->convertFrom0to1(parameter->getDefaultValue()));
            setParameterActualValue(parameter, value);
            setDialTooltip(parameter->convertFrom0to1(
                parameter->getValue()), phaseDial);
            repaint();
        }

        void mouseMove(const juce::MouseEvent& event) override
        {
            if (!isEnv() && randomButtonBounds().contains(event.getPosition()))
            {
                setMouseCursor(juce::MouseCursor::PointingHandCursor);
                const auto tooltip =
                    "Randomise target assignments, enabled states and individual Depths";
                setName("Randomise Targets");
                setTooltip(tooltip);
                if (showHelp != nullptr)
                    showHelp(parameterHelp("Randomise Targets", tooltip));
                return;
            }
            if ((canScrollUp()
                    && scrollUpBounds().contains(event.getPosition()))
                || (canScrollDown()
                    && scrollDownBounds().contains(event.getPosition())))
            {
                setMouseCursor(juce::MouseCursor::PointingHandCursor);
                const bool upwards = scrollUpBounds().contains(
                    event.getPosition());
                const auto tooltip = upwards ? "Show earlier targets"
                                             : "Show later targets";
                setName("Targets");
                setTooltip(tooltip);
                if (showHelp != nullptr)
                    showHelp(parameterHelp("Targets", tooltip));
                return;
            }

            const int row = (event.y - 20) / rowHeight + firstVisibleRow;
            const auto slots = assignedSlots();
            const int visibleRow = row - firstVisibleRow;
            if (event.y >= 20
                && juce::isPositiveAndBelow(
                    row, static_cast<int>(slots.size()))
                && dialAt(visibleRow, event.getPosition()) >= 0)
            {
                setMouseCursor(juce::MouseCursor::UpDownResizeCursor);
                const bool phaseDial = dialAt(visibleRow, event.getPosition()) == 1;
                setDialTooltip(dialValue(slots[static_cast<size_t>(row)], phaseDial), phaseDial);
            }
            else
            {
                setMouseCursor(juce::MouseCursor::NormalCursor);
                setName("Targets");
                setTooltip(isEnv()?"Drop an effect parameter here. Bipolar target Depth.":"Drop a parameter label here. Left dial: Depth; right dial: Phase.");
                if (showHelp != nullptr)
                    showHelp(parameterHelp("Targets", getTooltip()));
            }
        }

        void mouseWheelMove(const juce::MouseEvent& event,
                            const juce::MouseWheelDetails& wheel) override
        {
            const auto slots = assignedSlots();
            const int row = (event.y - 20) / rowHeight + firstVisibleRow;
            const int visibleRow = row - firstVisibleRow;
            if (event.y >= 20
                && juce::isPositiveAndBelow(
                    row, static_cast<int>(slots.size()))
                && dialAt(visibleRow, event.getPosition()) >= 0)
            {
                const bool phaseDial = dialAt(visibleRow, event.getPosition()) == 1;
                auto* parameter = dialParameter(slots[static_cast<size_t>(row)], phaseDial);
                if (parameter != nullptr)
                {
                    float value = juce::jlimit(
                        0.0f, 1.0f,
                        parameter->convertFrom0to1(parameter->getValue())
                            + wheel.deltaY * (event.mods.isShiftDown() ? 0.024f : 0.12f));
                    if (isEnv()) value=static_cast<float>(dca::centreDetent::snap(value,0.5,
                        parameter->getValue(),value,0.5,dca::centreDetent::Interaction::wheel));
                    parameter->beginChangeGesture();
                    parameter->setValueNotifyingHost(
                        parameter->convertTo0to1(value));
                    parameter->endChangeGesture();
                    setDialTooltip(parameter->convertFrom0to1(parameter->getValue()), phaseDial);
                    repaint();
                }
                return;
            }

            const int visibleRows = juce::jmax(1, (getHeight() - 20) / rowHeight);
            const int maximumFirst = juce::jmax(
                0, static_cast<int>(slots.size()) - visibleRows);
            firstVisibleRow = juce::jlimit(
                0, maximumFirst,
                firstVisibleRow + (wheel.deltaY > 0.0f ? -1 : 1));
            repaint();
        }

    private:
        bool isEnv() const noexcept { return bankIndex == simulantfx::sequencer::envBank; }
        juce::Colour listColour() const noexcept { return isEnv()?processor.envelopeColour():processor.sequencerColour(bankIndex); }
        juce::String choiceId(int slot) const { return isEnv()?simulantfx::sequencer::envTargetId(slot):simulantfx::sequencer::targetParameterId(slot,bankIndex); }
        juce::String depthId(int slot) const { return isEnv()?simulantfx::sequencer::envTargetDepthId(slot):simulantfx::sequencer::targetDepthParameterId(slot,bankIndex); }
        juce::String enabledId(int slot) const { return isEnv()?simulantfx::sequencer::envTargetEnabledId(slot):simulantfx::sequencer::targetEnabledParameterId(slot,bankIndex); }

        void showTargetNotice(const juce::String& message)
        {
            openTargetDialog(isEnv()?"Envelope Targets":"Sequencer Targets", message, -1, {});
        }

        void confirmTargetMove(int choice, dca::targetOwnership::Location source)
        {
            const auto from = "SEQ " + juce::String(source.bank + 1);
            const auto to = "SEQ " + juce::String(bankIndex + 1);
            openTargetDialog("Move sequencer target?",
                simulantfx::sequencer::targetName(choice) + " is already assigned to " + from
                    + ".\n\nWould you like to move it to " + to + "?", choice, source);
        }

        void openTargetDialog(const juce::String& title, const juce::String& message,
                              int choice, dca::targetOwnership::Location source)
        {
            if (closingTargetList || targetDialog != nullptr) return;
            // Anchor the dialog to the entire plugin GUI, not the TARGETS list.
            auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>();
            auto* anchor = editor != nullptr ? static_cast<juce::Component*>(editor)
                                             : getTopLevelComponent();
            targetDialog = std::make_unique<juce::AlertWindow>(title, message,
                juce::AlertWindow::WarningIcon, anchor);
            targetDialog->setLookAndFeel(&getLookAndFeel());
            if (choice > 0)
            {
                targetDialog->addButton("Keep in SEQ " + juce::String(source.bank + 1), 0,
                    juce::KeyPress(juce::KeyPress::escapeKey, 0, 0),
                    juce::KeyPress(juce::KeyPress::returnKey, 0, 0));
                targetDialog->addButton("Move to SEQ " + juce::String(bankIndex + 1), 1);
            }
            else
                targetDialog->addButton("OK", 0, juce::KeyPress(juce::KeyPress::escapeKey, 0, 0),
                    juce::KeyPress(juce::KeyPress::returnKey, 0, 0));
            // Centre after the message and buttons have established the final size.
            targetDialog->centreAroundComponent(anchor, targetDialog->getWidth(),
                                               targetDialog->getHeight());
            const juce::Component::SafePointer<TargetList> safeThis(this);
            targetDialog->enterModalState(true, juce::ModalCallbackFunction::create(
                [safeThis, choice, source](int result)
                {
                    auto* list = safeThis.getComponent();
                    if (list == nullptr || list->closingTargetList || list->targetDialog == nullptr) return;
                    list->targetDialog->setLookAndFeel(nullptr);
                    list->targetDialog.reset();
                    if (result == 1 && choice > 0)
                    {
                        if (!list->processor.commitSequencerTargetDrop(choice, list->bankIndex, source))
                            list->showTargetNotice("The target assignments changed or the destination is full. No target was moved.");
                        list->repaint();
                    }
                }), false);
        }

        void randomiseTargets()
        {
            processor.randomiseSequencerTargets(bankIndex);
            firstVisibleRow = 0;
            repaint();
            if (showHelp != nullptr)
                showHelp("RANDOMISE TARGETS\nTarget assignments, enabled states and individual Depths were randomised using unassigned parameters.");
        }

        juce::Rectangle<int> randomButtonBounds() const
        {
            return { 0, 2, 24, 16 };
        }

        int choiceForSlot(int slot) const
        {
            auto* parameter = choices[static_cast<size_t>(slot)];
            return parameter != nullptr ? juce::roundToInt(
                parameter->convertFrom0to1(parameter->getValue())) : 0;
        }

        bool enabledForSlot(int slot) const
        {
            auto* parameter = enabled[static_cast<size_t>(slot)];
            return parameter != nullptr
                && parameter->convertFrom0to1(parameter->getValue()) >= 0.5f;
        }

        juce::RangedAudioParameter* dialParameter(int slot, bool phaseDial) const
        {
            return phaseDial ? phases[static_cast<size_t>(slot)] : depths[static_cast<size_t>(slot)];
        }

        float dialValue(int slot, bool phaseDial) const
        {
            auto* parameter = dialParameter(slot, phaseDial);
            return parameter != nullptr
                ? juce::jlimit(0.0f, 1.0f, parameter->convertFrom0to1(parameter->getValue()))
                : (phaseDial ? 0.0f : 1.0f);
        }

        juce::Rectangle<int> dialBounds(int visibleRow, bool phaseDial) const
        {
            return { phaseDial ? 38 : 18, 21 + visibleRow * rowHeight, 16, 16 };
        }

        int dialAt(int visibleRow, juce::Point<int> pos) const
        {
            for (const bool phaseDial : { false, true })
            {
                if (isEnv() && phaseDial) continue;
                const auto delta = pos.toFloat() - dialBounds(visibleRow, phaseDial).toFloat().getCentre();
                if (delta.x * delta.x + delta.y * delta.y <= 64.0f)
                    return phaseDial ? 1 : 0;
            }
            return -1;
        }

        void setDialTooltip(float value, bool phaseDial)
        {
            const auto name = phaseDial ? "Target Phase" : "Target Depth";
            const auto tooltip = phaseDial
                ? "Shift this target's position in the sequence ("
                    + juce::String(juce::roundToInt(value * 360.0f)) + juce::String::fromUTF8("\xc2\xb0") + ")"
                : "Modulation amount (" + juce::String(juce::roundToInt(isEnv()?value*200.0f-100.0f:value*100.0f)) + "%)";
            setName(name);
            setTooltip(tooltip);
            if (showHelp != nullptr)
                showHelp(parameterHelp(name, tooltip));
        }

        std::vector<int> assignedSlots() const
        {
            std::vector<int> result;
            for (int slot = 0; slot < simulantfx::sequencer::targetSlotCount;
                 ++slot)
                if (choiceForSlot(slot) > 0)
                    result.push_back(slot);
            return result;
        }

        int visibleRowCount() const
        {
            return juce::jmax(1, (getHeight() - 20) / rowHeight);
        }

        bool canScrollUp() const
        {
            return firstVisibleRow > 0;
        }

        bool canScrollDown() const
        {
            return firstVisibleRow + visibleRowCount()
                < static_cast<int>(assignedSlots().size());
        }

        juce::Rectangle<int> scrollUpBounds() const
        {
            return { getWidth() - 22, 1, 20, 18 };
        }

        juce::Rectangle<int> scrollDownBounds() const
        {
            return { getWidth() - 22, getHeight() - 14, 20, 13 };
        }

        SimulantAudioProcessor& processor;
        const int bankIndex;
        std::function<void(const juce::String&)> showHelp;
        std::function<juce::Colour()> getThemeAccent;
        std::array<juce::RangedAudioParameter*,
                   simulantfx::sequencer::targetSlotCount> choices {};
        std::array<juce::RangedAudioParameter*,
                   simulantfx::sequencer::targetSlotCount> enabled {};
        std::array<juce::RangedAudioParameter*,
                   simulantfx::sequencer::targetSlotCount> depths {}, phases {};
        bool draggingPhase = false;
        juce::RangedAudioParameter* draggedDialParameter = nullptr;
        float dragStartDialValue = 1.0f;
        int dragStartY = 0;
        float dialDragSensitivity = 120.0f;
        bool dragOver = false;
        bool closingTargetList = false;
        std::unique_ptr<juce::AlertWindow> targetDialog;
        int firstVisibleRow = 0;
        static constexpr int rowHeight = 20;
    };

    class EnvelopeGraph final : public juce::Component, public juce::SettableTooltipClient
    {
    public:
        explicit EnvelopeGraph(SimulantAudioProcessor& p):processor(p)
        {
            setName("Envelope display");
            setTooltip("Detector input and smoothed envelope over the last 1.28 seconds (read only)");
            setMouseCursor(juce::MouseCursor::NormalCursor);
        }
        void refresh()
        {
            const auto next = processor.envelopeDisplay();
            const bool active = processor.isEnvelopeEffective();
            const bool missing = processor.isEnvelopeExternalSelected() && !processor.isEnvelopeExternalAvailable();
            if (next == history && active == displayedActive && missing == displayedMissing) return;
            history = next;
            displayedActive = active;
            displayedMissing = missing;
            repaint();
        }
        void paint(juce::Graphics& g) override
        {
            auto area=getLocalBounds().toFloat().reduced(1.0f);
            const auto& palette=processor.componentPalette();
            g.setColour(templateTheme::colour(palette,templateTheme::gridBackground));
            g.fillRoundedRectangle(area,4.0f);
            g.setColour(templateTheme::colour(palette,templateTheme::gridLine).withAlpha(0.55f));
            for(int i=1;i<4;++i) g.drawHorizontalLine(juce::roundToInt(area.getY()+area.getHeight()*i/4.0f),area.getX(),area.getRight());
            for(bool smooth:{false,true})
            {
                juce::Path path;
                for(size_t i=0;i<history.size();++i)
                {
                    const auto word=history[i];
                    const float v=static_cast<float>(smooth?(word&65535u):(word>>16))/65535.0f;
                    const float x=area.getX()+area.getWidth()*static_cast<float>(i)/static_cast<float>(history.size()-1);
                    const float y=area.getBottom()-1.0f-v*(area.getHeight()-2.0f);
                    if(i==0) path.startNewSubPath(x,y); else path.lineTo(x,y);
                }
                g.setColour(templateTheme::colour(palette,smooth?templateTheme::envelopeTrace:templateTheme::envelopeInput));
                g.strokePath(path,juce::PathStrokeType(smooth?1.5f:1.0f));
            }
            if (!displayedActive)
            {
                g.setFont(juce::FontOptions(10.5f));
                g.setColour(templateTheme::colour(palette,templateTheme::text));
                g.drawText(displayedMissing?"NO SIDECHAIN INPUT":"ENV OFF",
                    getLocalBounds(),juce::Justification::centred);
            }
        }
    private:
        SimulantAudioProcessor& processor;
        std::array<std::uint32_t, simulantfx::envelope::historySize> history {};
        bool displayedActive = false, displayedMissing = false;
    };

    SequencerPanel(SimulantAudioProcessor& audioProcessor,
                   LookAndFeel& sharedLookAndFeel,
                   std::function<void(juce::Graphics&, juce::Rectangle<float>)> surroundPainter,
                   std::function<void(const juce::String&)> helpCallback,
                   std::function<juce::Colour()> themeAccentProvider, int bank)
        : processor(audioProcessor), bankIndex(bank),
          paintSurround(std::move(surroundPainter)),
          showHelp(std::move(helpCallback)),
          grid(audioProcessor, sharedLookAndFeel, patternMenuLookAndFeel, showHelp, bankIndex),
          targets(audioProcessor, showHelp, themeAccentProvider, bankIndex),
          envTargets(audioProcessor, showHelp, std::move(themeAccentProvider), simulantfx::sequencer::envBank),
          envGraph(audioProcessor)
    {
        setLookAndFeel(&sharedLookAndFeel);
        patternMenuLookAndFeel.setThemePalette(sharedLookAndFeel.getThemePalette());
        addMouseListener(this, true);
        addAndMakeVisible(grid);
        addAndMakeVisible(targets);
        addChildComponent(envTargets);
        addChildComponent(envGraph);
        // ENV view selection is independent of the shared ENV power parameter.
        dca::compactRadio::configure(envViewButton);
        envViewButton.getProperties().set("sequencerBankSelector", true);
        envViewButton.setButtonText("ENV");
        envViewButton.setName("Envelope");
        envViewButton.setTooltip("Show the envelope follower; sequencers and Gate continue running");
        envViewButton.setClickingTogglesState(false);
        envViewButton.onClick=[this] { if(onEnvViewChanged) onEnvViewChanged(!envView); };
        addAndMakeVisible(envViewButton);
        envPowerButton.setName("Envelope Power");
        envPowerButton.setTooltip("Enable the signal-driven envelope follower");
        envPowerButton.setClickingTogglesState(true);
        envPowerButton.getProperties().set("statusLedOnly",true);
        envPowerButton.getProperties().set("ledDiameter",8.0f);
        envPowerButton.getProperties().set("sequencerBankPower",true);
        envPowerButton.getProperties().set("activeColour",powerLedColour.toString());
        envPowerButton.getProperties().set("midiLearnId","envEnabled");
        envPowerButton.getProperties().set("envDragId","envEnabled");
        addAndMakeVisible(envPowerButton);
        envPowerAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.parameters,"envEnabled",envPowerButton);
        envSource.setName("Envelope Source");
        envSource.setTooltip("Detect the main input (INT) or external sidechain (EXT)");
        envSource.setClickingTogglesState(true);
        envSource.setButtonText("INT");
        envSource.getProperties().set("standardTextButton",true);
        envSource.getProperties().set("yellowActive",true);
        envSource.getProperties().set("midiLearnId","envExternal");
        envSource.getProperties().set("envDragId","envExternal");
        addChildComponent(envSource);
        envSourceAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.parameters,"envExternal",envSource);
        const std::array<const char*,6> envCaption {"SENS","ATT","REL","HP","LP","DEPTH"};
        const std::array<const char*,6> envNames {"Envelope Sensitivity","Envelope Attack","Envelope Release","Envelope Detection High-Pass","Envelope Detection Low-Pass","Envelope Depth"};
        const std::array<const char*,6> envHelp {"Adjust the detector input level",
            "Time for the envelope to rise","Time for the envelope to fall",
            "Remove low frequency detector content; 20 Hz bypasses",
            "Remove high frequency detector content; 20 kHz bypasses",
            "Bipolar overall modulation strength"};
        for(size_t i=0;i<envKnobs.size();++i)
        {
            const juce::String id=envIds[i];
            auto& k=envKnobs[i]; auto& label=envLabels[i];
            auto* param=processor.parameters.getParameter(id);
            const auto range=param->getNormalisableRange();
            configureKnob(k,range.start,range.end,range.interval);
            k.setTextBoxStyle(juce::Slider::TextBoxBelow,false,59,18);
            k.setName(envNames[i]); k.setTooltip(envHelp[i]);
            label.setName(envNames[i]); label.setText(envCaption[i],juce::dontSendNotification);
            label.setJustificationType(juce::Justification::centred);
            label.setFont(juce::FontOptions(10.5f,juce::Font::bold));
            label.fixedCaptionWidth=true;
            label.parameterIdProvider=[id]{return id;};
            label.setTooltip(envHelp[i]);
            addChildComponent(k); addChildComponent(label);
            envAttachments[i]=makeSliderAttachment(id,k);
            if (i==3 || i==4)
            {
                k.textFromValueFunction=[](double v) { return v>=1000 ? juce::String(v/1000.0, v>=10000?1:2)+" kHz" : juce::String(v,0)+" Hz"; };
                k.valueFromTextFunction=[](const juce::String& text) { return static_cast<double>(text.getFloatValue())*(text.containsIgnoreCase("kHz")?1000.0:1.0); };
                k.updateText();
            }
            configureSavedReset(k,id);
        }
        setEnvView(false);
        for (int choice = 0; choice < 3; ++choice)
        {
            auto& button = bankButtons[static_cast<size_t>(choice)];
            dca::compactRadio::configure(button);
            button.getProperties().set("sequencerBankSelector", true);
            button.setButtonText("SEQ " + juce::String(choice + 1));
            button.setName("Sequencer " + juce::String(choice + 1));
            button.setTooltip("Select the sequencer to edit; enabled sequencers run together");
            button.setClickingTogglesState(false);
            button.setToggleState(choice == bankIndex, juce::dontSendNotification);
            button.onClick = [this, choice] { if (onBankSelected != nullptr) onBankSelected(choice); };
            addAndMakeVisible(button);

            auto& power = bankPowerButtons[static_cast<size_t>(choice)];
            power.setButtonText({});
            power.setName("Sequencer " + juce::String(choice + 1) + " Power");
            power.setTooltip("Enable or disable modulation for sequencer " + juce::String(choice + 1));
            power.setClickingTogglesState(true);
            power.getProperties().set("statusLedOnly", true);
            power.getProperties().set("sequencerBankPower", true);
            power.getProperties().set("activeColour", powerLedColour.toString());
            power.getProperties().set("midiLearnId", simulantfx::sequencer::bankId("sequencerEnabled", choice));
            addAndMakeVisible(power);
        }
        const std::array<juce::Component*, 37> components
        {{ &hostSync, &bipolarButton,
           &animateButton, &gateModeButtons[0], &gateModeButtons[1],
           &gateModeButtons[2], &gateModeButtons[3],
           &waveformBox, &userSequenceBox, &directionBox, &directionModeBox,
           &rateSlider, &startSlider, &endSlider, &attackSlider,
           &releaseSlider, &peakSlider, &moveSlider,
           &startLabel, &endLabel, &attackLabel, &releaseLabel,
           &peakLabel, &moveLabel, &shortGateLabel, &longGateLabel,
           &nudgeLeft, &nudgeRight, &gateNudgeLeft, &gateNudgeRight,
           &rangeLinkButton,
           &shortGateSlider, &longGateSlider, &gateAttackSlider, &gateReleaseSlider,
           &gateAttackLabel, &gateReleaseLabel }};
        for (auto* component : components)
            addAndMakeVisible(component);

        waveformBox.getProperties().set("midiLearnId", simulantfx::sequencer::bankId("sequencerWaveform", bankIndex));
        userSequenceBox.getProperties().set("midiLearnId", simulantfx::sequencer::bankId("sequencerUserSequence", bankIndex));
        directionBox.getProperties().set("midiLearnId", simulantfx::sequencer::bankId("sequencerDirection", bankIndex));
        directionModeBox.getProperties().set("midiLearnId", simulantfx::sequencer::bankId("sequencerDirectionMode", bankIndex));
        hostSync.getProperties().set("midiLearnId", simulantfx::sequencer::bankId("sequencerHostSync", bankIndex));
        rangeLinkButton.getProperties().set("midiLearnId", simulantfx::sequencer::bankId("sequencerRangeLink", bankIndex));
        hostSync.setButtonText("HOST SYNC");
        bipolarButton.setButtonText("UNIPOLAR +");
        animateButton.setButtonText("ANIMATE");
        hostSync.setName("Host Sync");
        bipolarButton.setName("Sequencer Polarity");
        animateButton.setName("Animate");
        waveformBox.setName("Waveform");
        userSequenceBox.setName("User Sequence");
        directionBox.setName("Direction");
        directionModeBox.setName("Direction Mode");
        directionModeBox.setTooltip("Direction Mode: Normal runs continuously; Played runs from the start while MIDI notes are held; Step advances once per MIDI phrase or chord. Env Played runs while the envelope is active; Env Step advances once per envelope trigger (50% on, 45% rearm).");
        rateSlider.setName("Rate");
        startSlider.setName("Start");
        endSlider.setName("End");
        rangeLinkButton.setName("Start / End Link");
        attackSlider.setName("SQ ATT");
        releaseSlider.setName("SQ REL");
        peakSlider.setName("Depth");
        moveSlider.setName("Offset");
        shortGateSlider.setName("Short");
        longGateSlider.setName("Long");
        gateAttackSlider.setName("GT ATT");
        gateReleaseSlider.setName("GT REL");
        grid.setName("Steps");
        targets.setName("Targets");
        for (auto* button : { &hostSync, &bipolarButton,
                              &animateButton })
        {
            button->setClickingTogglesState(true);
            button->setColour(juce::ToggleButton::textColourId,
                              knobLabelColour);
            button->getProperties().set("activeColour",
                                        controlAccentColour.toString());
            button->getProperties().set("sequencerLabelStyle", true);
        }
        hostSync.getProperties().set("activeColour",
                                     juce::Colour(0xffffad42).toString());
        bipolarButton.setClickingTogglesState(false);
        bipolarButton.setToggleState(true, juce::dontSendNotification);
        for (auto* button : { &hostSync, &animateButton, &bipolarButton })
            button->getProperties().set("smallSequencerLed", true);
        const std::array<juce::String, 4> gateModeNames { "INPUT", "EFFECT", "OUTPUT", "OFF" };
        for (std::size_t i = 0; i < gateModeButtons.size(); ++i)
        {
            auto& button = gateModeButtons[i];
            button.setButtonText(gateModeNames[i]);
            button.setName("Gate Mode: " + gateModeNames[i]);
            dca::compactRadio::configure(button);
            button.setClickingTogglesState(false);
            button.getProperties().set("midiLearnId", "sequencerGateMode");
        }
        nudgeLeft.getProperties().set("midiLearnId", simulantfx::sequencer::bankId("sequencerStepNudge", bankIndex));
        nudgeRight.getProperties().set("midiLearnId", simulantfx::sequencer::bankId("sequencerStepNudge", bankIndex));
        gateNudgeLeft.getProperties().set("midiLearnId", "sequencerGateNudge");
        gateNudgeRight.getProperties().set("midiLearnId", "sequencerGateNudge");
        nudgeLeft.setName("Nudge pattern left");
        nudgeRight.setName("Nudge pattern right");
        gateNudgeLeft.setName("Nudge Gates left");
        gateNudgeRight.setName("Nudge Gates right");
        for (auto* button : { &nudgeLeft, &nudgeRight,
                              &gateNudgeLeft, &gateNudgeRight })
            button->setClickingTogglesState(false);
        nudgeLeft.getProperties().set("presetArrowDirection", -1);
        nudgeRight.getProperties().set("presetArrowDirection", 1);
        gateNudgeLeft.getProperties().set("presetArrowDirection", -1);
        gateNudgeRight.getProperties().set("presetArrowDirection", 1);
        for (auto* button : { &nudgeLeft, &nudgeRight,
                              &gateNudgeLeft, &gateNudgeRight })
            button->getProperties().set("compactPresetArrow", true);
        rangeLinkButton.setButtonText({});
        rangeLinkButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
        rangeLinkButton.setClickingTogglesState(true);
        rangeLinkButton.getProperties().set("rangeLinkIcon", true);
        rangeLinkButton.getProperties().set("yellowActive", true);
        rangeLinkButton.getProperties().set("compactRangeLink", true);
        rangeLinkButton.getProperties().set("activeColour",
                                             controlAccentColour.toString());
        nudgeLeft.onClick = [this] { grid.nudge(-1); };
        nudgeRight.onClick = [this] { grid.nudge(1); };
        gateNudgeLeft.onClick = [this] { grid.nudgeGates(-1); };
        gateNudgeRight.onClick = [this] { grid.nudgeGates(1); };

        hostSync.setTooltip("Synchronise the sequencer clock to the host tempo");
        bipolarButton.setTooltip(
            "Cycle target movement between Unipolar +, Bipolar and Unipolar -");
        animateButton.setTooltip(
            "Animate assigned controls without changing their stored values");
        animateButton.onClick = [this]
        {
            updateAnimatedControls();
            if (onAnimateChanged != nullptr)
                onAnimateChanged();
        };
        waveformBox.setTooltip("Replace the steps with a generated waveform");
        userSequenceBox.setTooltip("Load a saved user sequence");
        rateSlider.setTooltip("Set the sequencer rate");
        startSlider.setTooltip("Set the first step in the playback range");
        rangeLinkButton.setTooltip("Link Start and End so the range moves without changing length");
        endSlider.setTooltip("Set the last step in the playback range");
        directionBox.setTooltip("Direction: Choose how the sequence traverses its selected range (Forward, Reverse, Bounce, Random or Once). Once plays one pass; Step + Once holds the last step.");
        attackSlider.setTooltip("Smooth the rising edge between sequence steps");
        releaseSlider.setTooltip("Smooth the falling edge between sequence steps");
        peakSlider.setTooltip("Move all steps toward neutral or full scale; 0% restores the original curve");
        moveSlider.setTooltip("Offset the complete sequence up or down");
        nudgeLeft.setTooltip("Move the step values one position left");
        nudgeRight.setTooltip("Move the step values one position right");
        gateNudgeLeft.setTooltip("Move the Gate states one position left");
        gateNudgeRight.setTooltip("Move the Gate states one position right");
        shortGateSlider.setTooltip(
            "Set how much of a step remains open in Short Gate mode");
        longGateSlider.setTooltip(
            "Set how much of a step remains open in Long Gate mode");
        gateAttackSlider.setTooltip("Smooth the opening edge of each Gate pulse; 0 ms opens instantly");
        gateReleaseSlider.setTooltip("Smooth the closing edge of each Gate pulse; 0 ms closes instantly");
        gateModeButtons[0].setTooltip("Gate the input signal before the effect");
        gateModeButtons[1].setTooltip("Gate the effect signal only");
        gateModeButtons[2].setTooltip("Gate the complete output signal");
        gateModeButtons[3].setTooltip("Bypass Gate processing");

        // These headings are painted, so give them invisible help hit areas
        // with the same descriptions as their corresponding controls.
        const std::array<juce::Component*, 1> headingControls
        {{ &rateSlider }};
        for (size_t i = 0; i < headingControls.size(); ++i)
        {
            auto& heading = headingHelpAreas[i];
            auto* control = headingControls[i];
            heading.setName(control->getName());
            if (auto* tooltip = dynamic_cast<juce::TooltipClient*>(control))
                heading.setTooltip(tooltip->getTooltip());
            heading.setInterceptsMouseClicks(true, false);
            addAndMakeVisible(heading);
        }

        const auto configureTargetLabel = [](ParameterDragLabel& label,
                                             const juce::String& text,
                                             const juce::String& parameterId)
        {
            label.setText(text, juce::dontSendNotification);
            label.setName(text);
            label.setJustificationType(juce::Justification::centred);
            label.setFont(juce::Font(juce::FontOptions(
                10.5f, juce::Font::bold)));
            label.setColour(juce::Label::textColourId, knobLabelColour);
            label.setInterceptsMouseClicks(true, false);
            label.parameterIdProvider = [parameterId] { return parameterId; };
            label.setTooltip("Drag " + text
                             + " onto a sequencer target slot");
        };
        configureTargetLabel(startLabel, "START", simulantfx::sequencer::bankId("sequencerStart", bankIndex));
        configureTargetLabel(endLabel, "END", simulantfx::sequencer::bankId("sequencerEnd", bankIndex));
        configureTargetLabel(attackLabel, "SQ ATT", simulantfx::sequencer::bankId("sequencerAttack", bankIndex));
        configureTargetLabel(releaseLabel, "SQ REL", simulantfx::sequencer::bankId("sequencerRelease", bankIndex));
        configureTargetLabel(peakLabel, "DEPTH", simulantfx::sequencer::bankId("sequencerPeak", bankIndex));
        configureTargetLabel(moveLabel, "OFFSET", simulantfx::sequencer::bankId("sequencerMove", bankIndex));
        configureTargetLabel(shortGateLabel, "SHORT",
                             "sequencerGateShortLength");
        configureTargetLabel(longGateLabel, "LONG",
                             "sequencerGateLongLength");
        configureTargetLabel(gateAttackLabel, "GT ATT", "sequencerGateAttack");
        configureTargetLabel(gateReleaseLabel, "GT REL", "sequencerGateRelease");
        gateAttackLabel.setTooltip(gateAttackSlider.getTooltip());
        gateReleaseLabel.setTooltip(gateReleaseSlider.getTooltip());
        startLabel.setTooltip(startSlider.getTooltip());
        endLabel.setTooltip(endSlider.getTooltip());
        attackLabel.setTooltip(attackSlider.getTooltip());
        releaseLabel.setTooltip(releaseSlider.getTooltip());
        peakLabel.setTooltip(peakSlider.getTooltip());
        moveLabel.setTooltip(moveSlider.getTooltip());
        shortGateLabel.setTooltip(shortGateSlider.getTooltip());
        longGateLabel.setTooltip(longGateSlider.getTooltip());

        waveformBox.addItem("Saw", 1);
        waveformBox.addItem("Saw Double", 2);
        waveformBox.addItem("Saw Down", 3);
        waveformBox.addItem("Saw Down Double", 4);
        waveformBox.addItem("Sine", 5);
        waveformBox.addItem("Sine Double", 6);
        waveformBox.addItem("Triangle", 7);
        waveformBox.addItem("Triangle Double", 8);
        waveformBox.addItem("Pulse 25", 9);
        waveformBox.addItem("Pulse 25 Double", 10);
        waveformBox.addItem("Square", 11);
        waveformBox.addItem("Square Double", 12);
        waveformBox.addItem("Pulse 75", 13);
        waveformBox.addItem("Pulse 75 Double", 14);
        waveformBox.setTextWhenNothingSelected("WAVEFORM");
        waveformBox.onChange = [this]
        {
            processor.selectWaveform(waveformBox.getSelectedItemIndex(), true, bankIndex);
            displayedWaveform = processor.getSelectedWaveform(bankIndex);
            grid.repaint();
        };
        displayedWaveform = processor.getSelectedWaveform(bankIndex);
        waveformBox.setSelectedItemIndex(displayedWaveform, juce::dontSendNotification);

        directionBox.addItem("Bounce", 2);
        directionBox.addItem("Forward", 1);
        directionBox.addItem("Once", 6);
        directionModeBox.addItem("Env Played", 2);
        directionModeBox.addItem("Env Step", 3);
        directionModeBox.addItem("Normal", 1);
        directionModeBox.addItem("Played", 4);
        directionModeBox.addItem("Step", 5);
        directionBox.addItem("Random", 5);
        directionBox.addItem("Reverse", 3);
        const std::array<juce::ComboBox*, 4> sequenceBoxes { &waveformBox, &userSequenceBox, &directionBox, &directionModeBox };
        for (auto* box : sequenceBoxes)
        {
            box->setJustificationType(juce::Justification::centred);
            box->setColour(juce::ComboBox::backgroundColourId,
                           juce::Colour(0xff19151f));
            box->setColour(juce::ComboBox::textColourId, knobValueColour);
            box->setColour(juce::ComboBox::outlineColourId, knobTrackColour);
            box->setColour(juce::ComboBox::arrowColourId,
                           knobIndicatorColour);
            box->setScrollWheelEnabled(true);
            box->getProperties().set("compactClosedCombo", true);
        }
        directionAttachment = std::make_unique<dca::SortedChoiceAttachment>(
            *processor.parameters.getParameter(simulantfx::sequencer::bankId("sequencerDirection", bankIndex)), directionBox, 4, 1);
        directionModeAttachment = std::make_unique<dca::SortedChoiceAttachment>(
            *processor.parameters.getParameter(simulantfx::sequencer::bankId("sequencerDirectionMode", bankIndex)), directionModeBox);
        hostSyncAttachment = std::make_unique<
            juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.parameters, simulantfx::sequencer::bankId("sequencerHostSync", bankIndex), hostSync);
        for (int choice = 0; choice < 3; ++choice)
        {
            const auto index = static_cast<size_t>(choice);
            bankPowerAttachments[index] = std::make_unique<
                juce::AudioProcessorValueTreeState::ButtonAttachment>(
                    processor.parameters, simulantfx::sequencer::bankId("sequencerEnabled", choice), bankPowerButtons[index]);
        }
        bankPowerButtons[static_cast<size_t>(bankIndex)].onStateChange = [this]
        {
            updateSequencerControlEnablement();
        };
        updateSequencerControlEnablement();
        auto* bipolarParameter = processor.parameters.getParameter(
            simulantfx::sequencer::bankId("sequencerBipolar", bankIndex));
        auto* negativeParameter = processor.parameters.getParameter(
            simulantfx::sequencer::bankId("sequencerUnipolarNegative", bankIndex));
        jassert(bipolarParameter != nullptr && negativeParameter != nullptr);
        if (bipolarParameter != nullptr && negativeParameter != nullptr)
        {
            bipolarModeAttachment = std::make_unique<juce::ParameterAttachment>(
                *bipolarParameter,
                [this](float)
                {
                    if (! updatingPolarityParameters)
                        syncPolarityFromParameters();
                }, nullptr);
            negativeModeAttachment = std::make_unique<juce::ParameterAttachment>(
                *negativeParameter,
                [this](float)
                {
                    if (! updatingPolarityParameters)
                        syncPolarityFromParameters();
                }, nullptr);
            bipolarButton.onClick = [this] { cyclePolarityMode(); };
            bipolarModeAttachment->sendInitialUpdate();
            negativeModeAttachment->sendInitialUpdate();
            syncPolarityFromParameters();
        }
        rangeLinkAttachment = std::make_unique<
            juce::AudioProcessorValueTreeState::ButtonAttachment>(
                processor.parameters, simulantfx::sequencer::bankId("sequencerRangeLink", bankIndex), rangeLinkButton);
        if (auto* gateModeParameter = processor.parameters.getParameter(
                "sequencerGateMode"))
        {
            gateModeAttachment = std::make_unique<juce::ParameterAttachment>(
                *gateModeParameter,
                [this](float)
                {
                    if (! updatingGateModeParameter)
                        syncGateModeFromParameter();
                }, nullptr);
            for (std::size_t i = 0; i < gateModeButtons.size(); ++i)
                gateModeButtons[i].onClick = [this, i] { selectGateMode(static_cast<int>(i)); };
            gateModeAttachment->sendInitialUpdate();
            syncGateModeFromParameter();
        }

        configureKnob(rateSlider, 0.0, 13.0, 1.0);
        configureKnob(startSlider, 1.0, 31.0, 1.0);
        configureKnob(endSlider, 2.0, 32.0, 1.0);
        configureKnob(attackSlider, 0.0, 1.0, 0.001);
        configureKnob(releaseSlider, 0.0, 1.0, 0.001);
        attackSlider.textFromValueFunction
            = releaseSlider.textFromValueFunction
            = [](double value)
            {
                return juce::String(juce::roundToInt(value * 100.0)) + "%";
            };
        attackSlider.valueFromTextFunction
            = releaseSlider.valueFromTextFunction
            = [](const juce::String& text)
            {
                const double entered = text.getDoubleValue();
                return juce::jlimit(0.0, 1.0,
                                    entered > 1.0 || text.containsChar('%')
                                        ? entered * 0.01 : entered);
            };
        attackSlider.setTextBoxStyle(
            juce::Slider::TextBoxBelow, false, 52, 14);
        releaseSlider.setTextBoxStyle(
            juce::Slider::TextBoxBelow, false, 52, 14);
        configureKnob(shortGateSlider, 0.10, 0.60, 0.01);
        configureKnob(longGateSlider, 0.65, 0.95, 0.01);
        shortGateSlider.setDoubleClickReturnValue(true, 0.50);
        longGateSlider.setDoubleClickReturnValue(true, 0.90);
        for (auto* slider : { &gateAttackSlider, &gateReleaseSlider })
        {
            configureKnob(*slider, 0.0, 100.0, 0.1);
            slider->setDoubleClickReturnValue(true, 2.0);
            slider->textFromValueFunction = [](double value)
            {
                return juce::String(value, std::abs(value - std::round(value)) < 0.0001 ? 0 : 1) + "ms";
            };
            slider->valueFromTextFunction = [](const juce::String& text) { return text.getDoubleValue(); };
        }
        configureKnob(peakSlider, -1.0, 1.0, 0.001);
        configureKnob(moveSlider, -1.0, 1.0, 0.001);
        peakSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 14);
        moveSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 14);
        peakSlider.setScrollWheelEnabled(true);
        moveSlider.setScrollWheelEnabled(true);
        peakSlider.setDoubleClickReturnValue(true, 0.0);
        rateAttachment = makeSliderAttachment(simulantfx::sequencer::bankId("sequencerRate", bankIndex), rateSlider);
        startAttachment = makeSliderAttachment(simulantfx::sequencer::bankId("sequencerStart", bankIndex), startSlider);
        endAttachment = makeSliderAttachment(simulantfx::sequencer::bankId("sequencerEnd", bankIndex), endSlider);
        attackAttachment = makeSliderAttachment(simulantfx::sequencer::bankId("sequencerAttack", bankIndex), attackSlider);
        releaseAttachment = makeSliderAttachment(simulantfx::sequencer::bankId("sequencerRelease", bankIndex), releaseSlider);
        peakAttachment = makeSliderAttachment(simulantfx::sequencer::bankId("sequencerPeak", bankIndex), peakSlider);
        moveAttachment = makeSliderAttachment(simulantfx::sequencer::bankId("sequencerMove", bankIndex), moveSlider);
        shortGateAttachment = makeSliderAttachment(
            "sequencerGateShortLength", shortGateSlider);
        longGateAttachment = makeSliderAttachment(
            "sequencerGateLongLength", longGateSlider);
        configureSavedReset(rateSlider, simulantfx::sequencer::bankId("sequencerRate", bankIndex));
        configureSavedReset(startSlider, simulantfx::sequencer::bankId("sequencerStart", bankIndex));
        configureSavedReset(endSlider, simulantfx::sequencer::bankId("sequencerEnd", bankIndex));
        configureSavedReset(attackSlider, simulantfx::sequencer::bankId("sequencerAttack", bankIndex));
        configureSavedReset(releaseSlider, simulantfx::sequencer::bankId("sequencerRelease", bankIndex));
        configureSavedReset(peakSlider, simulantfx::sequencer::bankId("sequencerPeak", bankIndex));
        configureSavedReset(moveSlider, simulantfx::sequencer::bankId("sequencerMove", bankIndex));
        configureSavedReset(shortGateSlider, "sequencerGateShortLength");
        configureSavedReset(longGateSlider, "sequencerGateLongLength");
        gateAttackAttachment = makeSliderAttachment("sequencerGateAttack", gateAttackSlider);
        gateReleaseAttachment = makeSliderAttachment("sequencerGateRelease", gateReleaseSlider);
        configureSavedReset(gateAttackSlider, "sequencerGateAttack");
        configureSavedReset(gateReleaseSlider, "sequencerGateRelease");
        gateAttackSlider.updateText();
        gateReleaseSlider.updateText();
        linkedRangeLength = juce::jmax(
            1, juce::roundToInt(endSlider.getValue()
                               - startSlider.getValue()));
        rangeLinkButton.onClick = [this]
        {
            if (rangeLinkButton.getToggleState())
                linkedRangeLength = juce::jmax(
                    1, juce::roundToInt(endSlider.getValue()
                                       - startSlider.getValue()));
        };
        startSlider.onValueChange = [this]
        {
            if (! rangeLinkButton.getToggleState() || updatingLinkedRange)
                return;
            const juce::ScopedValueSetter<bool> guard(updatingLinkedRange, true);
            const int startValue = juce::roundToInt(startSlider.getValue());
            const int requestedEnd = startValue + linkedRangeLength;
            if (requestedEnd <= simulantfx::sequencer::stepCount)
                endSlider.setValue(requestedEnd, juce::sendNotificationSync);
            else
                startSlider.setValue(simulantfx::sequencer::stepCount
                                         - linkedRangeLength,
                                     juce::sendNotificationSync);
        };
        endSlider.onValueChange = [this]
        {
            if (! rangeLinkButton.getToggleState() || updatingLinkedRange)
                return;
            const juce::ScopedValueSetter<bool> guard(updatingLinkedRange, true);
            const int endValue = juce::roundToInt(endSlider.getValue());
            const int requestedStart = endValue - linkedRangeLength;
            if (requestedStart >= 1)
                startSlider.setValue(requestedStart, juce::sendNotificationSync);
            else
                endSlider.setValue(1 + linkedRangeLength,
                                   juce::sendNotificationSync);
        };
        rateSlider.textFromValueFunction = [](double value)
        {
            static const std::array<const char*, 14> names
            { "1/128", "1/64T", "1/64", "1/32T", "1/32", "1/16T",
              "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2T", "1/2", "1/1" };
            return juce::String(names[static_cast<size_t>(juce::jlimit(
                0, 13, juce::roundToInt(value)))]);
        };
        peakSlider.textFromValueFunction = moveSlider.textFromValueFunction
            = [](double value)
            {
                const auto percent = value * 100.0;
                return std::abs(percent) < 0.05
                    ? juce::String("0%")
                    : juce::String(percent, 1) + "%";
            };
        peakSlider.valueFromTextFunction = moveSlider.valueFromTextFunction
            = [](const juce::String& text) { return juce::jlimit(-1.0, 1.0, 0.01 * static_cast<double>(text.getFloatValue())); };
        shortGateSlider.textFromValueFunction
            = longGateSlider.textFromValueFunction
            = [](double value) { return juce::String(value * 100.0, 0) + "%"; };
        attackSlider.updateText();
        releaseSlider.updateText();
        peakSlider.updateText();
        moveSlider.updateText();

        grid.onSaveRequested = [this] { saveUserSequence(); };
        userSequenceBox.setTextWhenNothingSelected("USER");
        userSequenceBox.onChange = [this] { loadSelectedUserSequence(); };
        refreshUserSequences();
        updateAccent();
    }

    ~SequencerPanel() override
    {
        sequenceFileChooser.reset();
        removeMouseListener(this);
        setLookAndFeel(nullptr);
    }

    juce::Colour getAccent() const noexcept { return accent; }
    bool getAnimate() const noexcept
    {
        return animateButton.getToggleState();
    }
    void setAnimate(bool shouldAnimate)
    {
        animateButton.setToggleState(shouldAnimate,
                                     juce::dontSendNotification);
        updateAnimatedControls();
    }
    std::function<void()> onAnimateChanged;
    std::function<void(int)> onBankSelected;
    std::function<void(bool)> onEnvViewChanged;
    void setEnvView(bool enabled)
    {
        envView=enabled;
        envViewButton.setToggleState(enabled,juce::dontSendNotification);
        grid.setVisible(!enabled);
        targets.setEnabled(enabled || sequencerControlsEnabled);
        envTargets.setVisible(enabled); envGraph.setVisible(enabled); envSource.setVisible(enabled);
        for(auto& k:envKnobs) k.setVisible(enabled);
        for(auto& label:envLabels) label.setVisible(enabled);
        if (enabled) envGraph.refresh();
        repaint();
    }
    bool isSequenceChooserActive() const noexcept { return sequenceChooserActive; }

    void refreshComponentTheme(const templateTheme::Palette& palette)
    {
        patternMenuLookAndFeel.setThemePalette(palette);
        updateAccent();
        grid.repaint(); targets.repaint(); envGraph.repaint(); envTargets.repaint(); repaint();
    }

    void updateTargetHighlights()
    {
        const auto update = [this](ParameterDragLabel& label)
        {
            const auto parameterId = label.parameterIdProvider != nullptr
                ? label.parameterIdProvider() : juce::String();
            const int assignedBank = processor.assignedSequencerBank(simulantfx::sequencer::targetChoiceForParameter(parameterId));
            label.setTargetAppearance(assignedBank >= 0, assignedBank >= 0 ? processor.sequencerColour(assignedBank) : accent);
        };
        update(startLabel);
        update(endLabel);
        update(attackLabel);
        update(releaseLabel);
        update(peakLabel);
        update(moveLabel);
        update(shortGateLabel);
        update(longGateLabel);
        update(gateAttackLabel);
        update(gateReleaseLabel);
        for(auto& label:envLabels) update(label);
    }
    void timerTick()
    {
        if (displayedWaveform != processor.getSelectedWaveform(bankIndex))
        {
            displayedWaveform = processor.getSelectedWaveform(bankIndex);
            waveformBox.setSelectedItemIndex(displayedWaveform, juce::dontSendNotification);
        }
        const auto now = juce::Time::getMillisecondCounter();
        if (now - lastUserRefresh >= 500u && !userSequenceBox.isPopupActive())
        {
            lastUserRefresh = now;
            refreshUserSequences();
        }
        if (displayedUserSequence != processor.getSelectedUserSequence(bankIndex))
        {
            displayedUserSequence = processor.getSelectedUserSequence(bankIndex);
            userSequenceBox.setSelectedItemIndex(userSequenceFiles.indexOf(displayedUserSequence), juce::dontSendNotification);
        }
        updateSequencerControlEnablement();
        if (! updatingPolarityParameters)
            syncPolarityFromParameters();
        if (! updatingGateModeParameter)
            syncGateModeFromParameter();
        if (!envView) grid.repaint();
        targets.repaint();
        if (envView) { envTargets.repaint(); envGraph.refresh(); }
        const auto source=processor.getSequencerAnimatedNormalised("envExternal");
        envSource.setButtonText((getAnimate() && source.has_value()?*source>=0.5f:envSource.getToggleState())?"EXT":"INT");
        if(getAnimate() && source.has_value()) envSource.getProperties().set("animatedToggleState",*source>=0.5f);
        else envSource.getProperties().remove("animatedToggleState");
        envSource.repaint();
        auto& props=envPowerButton.getProperties();
        const auto power=processor.getSequencerAnimatedNormalised("envEnabled");
        if(getAnimate() && power.has_value()) props.set("animatedToggleState",*power>=0.5f);
        else props.remove("animatedToggleState");
        envPowerButton.repaint();
        updateAnimatedControls();
    }

    void paint(juce::Graphics& graphics) override
    {
        if (paintSurround != nullptr)
            paintSurround(graphics, getLocalBounds().toFloat());
        const auto panelColour = templateTheme::colour(
            templateTheme::getPalette(getLookAndFeel()), templateTheme::sequencerPanelBackground);
        const auto drawPanel = [this, &graphics, panelColour](juce::Rectangle<float> area)
        {
            graphics.setColour(panelColour);
            graphics.fillRoundedRectangle(area, 8.0f);
            graphics.setColour(templateTheme::ink(*this, knobTrackColour));
            graphics.drawRoundedRectangle(area, 8.0f, 1.0f);
        };
        drawPanel({ 10.0f, 10.0f, static_cast<float>(getWidth() - 20), 68.0f });
        drawPanel({ 10.0f, 84.0f, static_cast<float>(getWidth() - 20), 152.0f });
        if (envView) drawPanel({ 194.0f, 92.0f, 388.0f, 136.0f });
        graphics.setColour(timingControlsEnabled
            ? templateTheme::ink(*this, knobLabelColour) : sequencerDisabledText(*this));
        graphics.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        graphics.drawText("RATE", 301, 11, 52, 13,
                          juce::Justification::centred);
        graphics.setColour(sequencerControlsEnabled
            ? templateTheme::ink(*this, knobLabelColour) : sequencerDisabledText(*this));
        graphics.drawText("STEPS", 12, 190, 58, 13,
                          juce::Justification::centred);
        graphics.setColour(gateControlsEnabled
            ? templateTheme::ink(*this, knobLabelColour) : sequencerDisabledText(*this));
        graphics.drawText("GATE", 70, 190, 62, 13,
                          juce::Justification::centred);
    }

    void resized() override
    {
        for (int choice = 0; choice < 3; ++choice)
        {
            const auto index = static_cast<size_t>(choice);
            bankPowerButtons[index].setBounds(16, 17 + choice * 20, 16, 16);
            bankButtons[index].setBounds(34, 15 + choice * 20, 64, 18);
        }
        envPowerButton.setBounds(100, 17, 16, 16);
        envViewButton.setBounds(118, 15, 80, 18);
        hostSync.setBounds(100, 35, 100, 18);
        animateButton.setBounds(100, 55, 100, 18);
        hostSync.getProperties().set("fixedLedCentreX",8.0f);
        animateButton.getProperties().set("fixedLedCentreX",8.0f);
        waveformBox.setBounds(205, 19, 90, 20);
        userSequenceBox.setBounds(205, 49, 90, 20);
        headingHelpAreas[0].setBounds(301, 11, 52, 13);
        rateSlider.setBounds(305, 26, 44, 48);
        startLabel.setBounds(353, 11, 52, 13);
        startSlider.setBounds(357, 26, 44, 48);
        rangeLinkButton.setBounds(402, 33, 18, 18);
        endLabel.setBounds(419, 11, 52, 13);
        endSlider.setBounds(423, 26, 44, 48);
        directionModeBox.setBounds(477, 19, 90, 20);
        directionBox.setBounds(477, 49, 90, 20);
        shortGateLabel.setBounds(656, 11, 56, 13);
        shortGateSlider.setBounds(662, 26, 44, 48);
        longGateLabel.setBounds(714, 11, 56, 13);
        longGateSlider.setBounds(720, 26, 44, 48);
        gateAttackLabel.setBounds(771, 11, 58, 13);
        gateAttackSlider.setBounds(774, 26, 52, 48);
        gateReleaseLabel.setBounds(829, 11, 58, 13);
        gateReleaseSlider.setBounds(832, 26, 52, 48);
        // Four headerless radio rows before the Gate knobs.
        // The shared 10 px ring and 9 px label stay intact; only row pitch is compacted.
        for (std::size_t i = 0; i < gateModeButtons.size(); ++i)
            gateModeButtons[i].setBounds(586, 12 + static_cast<int>(i) * 16, 68, 16);
        bipolarButton.setBounds(12, 88, 118, 24);
        // Anchor every polarity caption to the centred UNIPOLAR + layout.
        // The LED and text origin must not move as the mode changes.
        const juce::Font polarityFont(juce::FontOptions(10.5f, juce::Font::bold));
        const float polarityCaptionWidth = juce::GlyphArrangement::getStringWidth(
            polarityFont, "UNIPOLAR +");
        const float polarityLedDiameter = dca::compactRadio::labelLedDiameter(bipolarButton);
        const float polarityContentX = static_cast<float>(bipolarButton.getWidth()) * 0.5f
            - (polarityLedDiameter + 5.0f + polarityCaptionWidth) * 0.5f;
        bipolarButton.getProperties().set("fixedLedCentreX",
            polarityContentX + polarityLedDiameter * 0.5f);
        attackLabel.setBounds(12, 118, 58, 13);
        releaseLabel.setBounds(70, 118, 62, 13);
        peakLabel.setBounds(135, 93, 58, 13);
        moveLabel.setBounds(135, 167, 58, 13);
        attackSlider.setBounds(15, 131, 52, 49);
        releaseSlider.setBounds(75, 131, 52, 49);
        peakSlider.setBounds(137, 107, 56, 40);
        moveSlider.setBounds(137, 181, 56, 40);
        nudgeLeft.setBounds(18, 204, 20, 20);
        nudgeRight.setBounds(44, 204, 20, 20);
        gateNudgeLeft.setBounds(78, 204, 20, 20);
        gateNudgeRight.setBounds(104, 204, 20, 20);
        grid.setBounds(194, 92, 554, 136);
        targets.setBounds(754, 92, getWidth() - 772, 136);
        envTargets.setBounds(590,92,158,136);
        envSource.setBounds(198,96,42,18);
        envGraph.setBounds(245,96,333,68);
        for(int i=0;i<static_cast<int>(envKnobs.size());++i)
        {
            int x=198+i*63;
            envLabels[static_cast<size_t>(i)].setBounds(x,164,63,13);
            envKnobs[static_cast<size_t>(i)].setBounds(x+2,177,59,48);
        }
    }

    void visitMidiTargetDials(const std::function<void(juce::Component&, const juce::String&, juce::Rectangle<int>, bool)>& visit)
    { if (targets.isShowing()) targets.visitMidiTargetDials(visit); if(envTargets.isShowing()) envTargets.visitMidiTargetDials(visit); }
private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    void setPolarityMode(int polarityMode)
    {
        polarityMode = juce::jlimit(0, 2, polarityMode);
        displayedPolarityMode = polarityMode;
        grid.setPolarityMode(polarityMode);

        const bool isBipolar = polarityMode == 1;
        const bool isNegative = polarityMode == 2;
        bipolarButton.setButtonText(isBipolar ? "BIPOLAR"
            : (isNegative ? "UNIPOLAR -" : "UNIPOLAR +"));
        bipolarButton.getProperties().set(
            "activeColour",
            (isBipolar ? bipolarLedColour
                       : (isNegative ? unipolarNegativeLedColour
                                     : controlAccentColour)).toString());
        bipolarButton.setToggleState(true, juce::dontSendNotification);
        bipolarButton.repaint();
    }

    void syncPolarityFromParameters()
    {
        const auto* bipolar = processor.parameters.getRawParameterValue(
            simulantfx::sequencer::bankId("sequencerBipolar", bankIndex));
        const auto* negative = processor.parameters.getRawParameterValue(
            simulantfx::sequencer::bankId("sequencerUnipolarNegative", bankIndex));
        const bool isBipolar = bipolar != nullptr && bipolar->load() >= 0.5f;
        const bool isNegative = ! isBipolar && negative != nullptr
            && negative->load() >= 0.5f;
        const int polarityMode = isBipolar ? 1 : (isNegative ? 2 : 0);
        if (displayedPolarityMode == polarityMode)
            return;
        setPolarityMode(polarityMode);
    }

    void cyclePolarityMode()
    {
        if (bipolarModeAttachment == nullptr
            || negativeModeAttachment == nullptr)
            return;

        const int nextMode = (juce::jlimit(0, 2, displayedPolarityMode) + 1) % 3;

        // Advance the label, LED and grid as one state. The two persisted
        // booleans are then written as a canonical pair without exposing the
        // intermediate pair through either attachment callback.
        setPolarityMode(nextMode);
        const juce::ScopedValueSetter<bool> guard(
            updatingPolarityParameters, true);
        negativeModeAttachment->setValueAsCompleteGesture(
            nextMode == 2 ? 1.0f : 0.0f);
        bipolarModeAttachment->setValueAsCompleteGesture(
            nextMode == 1 ? 1.0f : 0.0f);
    }

    void setGateMode(int gateMode)
    {
        gateMode = juce::jlimit(0, 3, gateMode);
        displayedGateMode = gateMode;
        for (std::size_t i = 0; i < gateModeButtons.size(); ++i)
            gateModeButtons[i].setToggleState(static_cast<int>(i) == gateMode,
                                               juce::dontSendNotification);
        updateSequencerControlEnablement();
    }

    void syncGateModeFromParameter()
    {
        const auto* gateMode = processor.parameters.getRawParameterValue(
            "sequencerGateMode");
        const int mode = gateMode != nullptr
            ? juce::jlimit(0, 3, juce::roundToInt(gateMode->load())) : 0;
        if (displayedGateMode != mode)
            setGateMode(mode);
    }

    void selectGateMode(int nextMode)
    {
        if (gateModeAttachment == nullptr || nextMode == displayedGateMode)
            return;

        setGateMode(nextMode);
        const juce::ScopedValueSetter<bool> guard(
            updatingGateModeParameter, true);
        gateModeAttachment->setValueAsCompleteGesture(
            static_cast<float>(nextMode));
    }

    void mouseEnter(const juce::MouseEvent& event) override
    {
        if (showHelp == nullptr)
            return;

        const auto isWithin = [](juce::Component* component,
                                 const juce::Component& owner)
        {
            for (auto* current = component; current != nullptr;
                 current = current->getParentComponent())
                if (current == &owner)
                    return true;
            return false;
        };
        juce::String controlTitle;
        const std::array<juce::Slider*, 11> sequencerSliders
        {{ &rateSlider, &startSlider, &endSlider,
           &attackSlider, &releaseSlider, &peakSlider,
           &moveSlider, &shortGateSlider, &longGateSlider, &gateAttackSlider, &gateReleaseSlider }};
        for (auto* slider : sequencerSliders)
            if (isWithin(event.eventComponent, *slider))
            {
                controlTitle = slider->getName().trim();
                break;
            }

        for (auto* component = event.eventComponent;
             component != nullptr && component != this;
             component = component->getParentComponent())
        {
            if (auto* tooltipClient = dynamic_cast<juce::TooltipClient*>(component))
            {
                const auto tooltip = tooltipClient->getTooltip();
                if (tooltip.isNotEmpty())
                {
                    auto title = controlTitle.isNotEmpty()
                        ? controlTitle : component->getName().trim();
                    if (title.isEmpty())
                        if (auto* label = dynamic_cast<juce::Label*>(component))
                            title = label->getText().trim();
                    if (title.isEmpty())
                        title = "Sequencer";
                    showHelp(parameterHelp(title, tooltip));
                    return;
                }
            }
        }
    }

    void configureKnob(juce::Slider& slider, double minimum,
                       double maximum, double interval)
    {
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 72, 18);
        slider.setRange(minimum, maximum, interval);
        slider.setMouseDragSensitivity(80);
        slider.setColour(juce::Slider::rotarySliderFillColourId,
                         knobIndicatorColour);
        slider.setColour(juce::Slider::textBoxTextColourId, knobValueColour);
        slider.setColour(juce::Slider::textBoxBackgroundColourId,
                         juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::textBoxOutlineColourId,
                         juce::Colours::transparentBlack);
    }

    void updateSequencerControlEnablement()
    {
        const auto* master = processor.parameters.getRawParameterValue("sequencerMasterEnabled");
        const auto* bank = processor.parameters.getRawParameterValue(
            simulantfx::sequencer::bankId("sequencerEnabled", bankIndex));
        const bool shouldEnable = master != nullptr && master->load() >= 0.5f
            && bank != nullptr && bank->load() >= 0.5f;
        const bool gateOn = displayedGateMode >= 0 && displayedGateMode != 3;
        const bool timingOn = shouldEnable || (bankIndex == 0 && gateOn);
        if (controlEnablementInitialized && sequencerControlsEnabled == shouldEnable
            && timingControlsEnabled == timingOn && gateControlsEnabled == gateOn)
            return;

        controlEnablementInitialized = true;
        sequencerControlsEnabled = shouldEnable;
        timingControlsEnabled = timingOn;
        gateControlsEnabled = gateOn;
        const auto setState = [](juce::Component& control, bool editable, bool lit, bool iconOnly = false)
        {
            control.getProperties().set("sequencerDimmed", ! lit);
            control.setEnabled(editable);
            // Text is drawn with the common disabled ink; only icon-only controls
            // use component opacity. Gate controls remain editable even when dim.
            control.setAlpha(! lit && iconOnly ? sequencerDisabledOpacity : 1.0f);
            control.repaint();
        };
        for (auto* control : std::array<juce::Component*, 9> {{
            &hostSync, &directionBox, &directionModeBox, &rateSlider, &startSlider, &endSlider,
            &startLabel, &endLabel, &rangeLinkButton }})
            setState(*control, timingOn, timingOn, control == &rangeLinkButton);
        for (auto* control : std::array<juce::Component*, 14> {{
            &bipolarButton, &waveformBox, &userSequenceBox,
            &attackSlider, &releaseSlider, &peakSlider, &moveSlider,
            &attackLabel, &releaseLabel, &peakLabel, &moveLabel,
            &nudgeLeft, &nudgeRight, &targets }})
            setState(*control, shouldEnable || (control==&targets && envView), shouldEnable,
                     control == &nudgeLeft || control == &nudgeRight);
        for (auto* control : std::array<juce::Component*, 10> {{
            &gateNudgeLeft, &gateNudgeRight, &shortGateLabel, &longGateLabel,
            &shortGateSlider, &longGateSlider, &gateAttackLabel, &gateReleaseLabel,
            &gateAttackSlider, &gateReleaseSlider }})
            setState(*control, true, gateOn,
                     control == &gateNudgeLeft || control == &gateNudgeRight);
        // The shared grid paints its modulation and Gate rows independently.
        for (auto& button : gateModeButtons)
            setState(button, true, true);
        repaint();
    }

    void configureVerticalSlider(juce::Slider& slider, double minimum,
                                 double maximum, double interval)
    {
        slider.setSliderStyle(juce::Slider::LinearVertical);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider.setRange(minimum, maximum, interval);
        slider.setMouseDragSensitivity(80);
        slider.setColour(juce::Slider::rotarySliderFillColourId,
                         knobIndicatorColour);
    }

    std::unique_ptr<SliderAttachment> makeSliderAttachment(
        const juce::String& id, DetentedSlider& slider)
    {
        if (processor.isMidiLearnTarget(id))
            slider.getProperties().set("midiLearnId", id);
        auto attachment = std::make_unique<SliderAttachment>(processor.parameters, id, slider);
        if (auto* parameter = processor.parameters.getParameter(id))
            slider.configureSmoothTravel(*parameter);
        slider.configureBipolarDetent();
        return attachment;
    }

    void configureSavedReset(DetentedSlider& slider, juce::String id)
    {
        if (auto* parameter = processor.parameters.getParameter(id))
        {
            const double initValue = parameter->convertFrom0to1(parameter->getDefaultValue());
            slider.onInitReset = [&slider, initValue]
            {
                slider.setValue(initValue, juce::sendNotificationSync);
            };
        }
        slider.onSavedStateReset = [this, &slider, id = std::move(id)]
        {
            const auto saved = processor.getSavedParameterValue(id);
            if (! saved.has_value())
                return false;
            slider.setValue(*saved, juce::sendNotificationSync);
            return true;
        };
    }

    void updateAccent()
    {
        accent = processor.sequencerColour(bankIndex);
        grid.setAccent(accent);
        updateTargetHighlights();
        repaint();
    }

    void updateAnimatedControls()
    {
        const auto update = [this](DetentedSlider& slider,
                                   const juce::String& parameterId)
        {
            const auto value = animateButton.getToggleState()
                ? processor.getSequencerAnimatedNormalised(parameterId)
                : std::nullopt;
            auto& sliderProperties = slider.getProperties();
            if (value.has_value())
            {
                const float displayPosition = slider.animationPosition(processor.parameters.getParameter(parameterId), *value);
                const bool changed = ! sliderProperties.contains("animatedNormalised")
                    || std::abs(static_cast<float>(
                           sliderProperties["animatedNormalised"]) - displayPosition)
                           > 0.000001f;
                if (changed)
                {
                    sliderProperties.set("animatedNormalised", displayPosition);
                    slider.repaint();
                }
            }
            else if (sliderProperties.contains("animatedNormalised"))
            {
                sliderProperties.remove("animatedNormalised");
                slider.repaint();
            }
        };
        update(attackSlider, simulantfx::sequencer::bankId("sequencerAttack", bankIndex));
        update(releaseSlider, simulantfx::sequencer::bankId("sequencerRelease", bankIndex));
        update(peakSlider, simulantfx::sequencer::bankId("sequencerPeak", bankIndex));
        update(moveSlider, simulantfx::sequencer::bankId("sequencerMove", bankIndex));
        update(startSlider, simulantfx::sequencer::bankId("sequencerStart", bankIndex));
        update(endSlider, simulantfx::sequencer::bankId("sequencerEnd", bankIndex));
        update(shortGateSlider, "sequencerGateShortLength");
        update(longGateSlider, "sequencerGateLongLength");
        update(gateAttackSlider, "sequencerGateAttack");
        update(gateReleaseSlider, "sequencerGateRelease");
        for(size_t i=0;i<envKnobs.size();++i) update(envKnobs[i],envIds[i]);
    }

    void refreshUserSequences()
    {
        auto files = processor.listUserSequences();
        if (files == userSequenceFiles) return;
        userSequenceFiles = std::move(files);
        userSequenceBox.clear(juce::dontSendNotification);
        for (int index = 0; index < userSequenceFiles.size(); ++index)
            userSequenceBox.addItem(userSequenceFiles[index].getFileNameWithoutExtension(), index + 1);
        userSequenceBox.setTextWhenNothingSelected("USER");
        displayedUserSequence = processor.getSelectedUserSequence(bankIndex);
        userSequenceBox.setSelectedItemIndex(userSequenceFiles.indexOf(displayedUserSequence), juce::dontSendNotification);
    }

    void loadSelectedUserSequence()
    {
        const int index = userSequenceBox.getSelectedItemIndex();
        if (juce::isPositiveAndBelow(index, userSequenceFiles.size()))
            processor.selectUserSequence(userSequenceFiles[index], true, bankIndex);
        displayedUserSequence = processor.getSelectedUserSequence(bankIndex);
        userSequenceBox.setSelectedItemIndex(userSequenceFiles.indexOf(displayedUserSequence), juce::dontSendNotification);
        grid.repaint();
    }

    void saveUserSequence()
    {
        if (sequenceChooserActive) return;
        sequenceChooserActive = true;
        sequenceFileChooser = std::make_unique<juce::FileChooser>(
            "Save Simulant User Sequence",
            SimulantAudioProcessor::getSequencesDirectory()
                .getChildFile("New Sequence.simulantseq"), "*.simulantseq");
        const juce::Component::SafePointer<SequencerPanel> safeThis(this);
        sequenceFileChooser->launchAsync(
            juce::FileBrowserComponent::saveMode
                | juce::FileBrowserComponent::canSelectFiles,
            [safeThis](const juce::FileChooser& chooser)
            {
                const auto chosenFile = chooser.getResult();
                juce::MessageManager::callAsync([safeThis, chosenFile]() mutable
                {
                    if (safeThis == nullptr)
                        return;
                    safeThis->sequenceChooserActive = false;
                    safeThis->sequenceFileChooser.reset();
                    auto file = chosenFile;
                    if (file == juce::File())
                        return;
                    if (! file.hasFileExtension(".simulantseq"))
                        file = file.withFileExtension(".simulantseq");
                    auto xml = std::make_unique<juce::XmlElement>(
                        "TemplateSequence");
                    xml->setAttribute("gateShort",
                        safeThis->shortGateSlider.getValue());
                    xml->setAttribute("gateLong",
                        safeThis->longGateSlider.getValue());
                    xml->setAttribute("gateAttack", safeThis->gateAttackSlider.getValue());
                    xml->setAttribute("gateRelease", safeThis->gateReleaseSlider.getValue());
                    for (int step = 0; step < simulantfx::sequencer::stepCount;
                         ++step)
                    {
                        auto* element = xml->createNewChildElement("Step");
                        element->setAttribute("index", step);
                        const auto read = [&safeThis](const juce::String& id)
                        {
                            auto* parameter = safeThis->processor.parameters
                                .getParameter(id);
                            return parameter != nullptr
                                ? parameter->convertFrom0to1(parameter->getValue())
                                : 0.0f;
                        };
                        element->setAttribute("value", read(
                            simulantfx::sequencer::stepParameterId(step, safeThis->bankIndex)));
                        element->setAttribute("gate", read(
                            simulantfx::sequencer::gateStepParameterId(step)));
                    }
                    if (xml->writeTo(file))
                        safeThis->refreshUserSequences();
                });
            });
    }

    SimulantAudioProcessor& processor;
    const int bankIndex;
    std::function<void(juce::Graphics&, juce::Rectangle<float>)> paintSurround;
    std::function<void(const juce::String&)> showHelp;
    LookAndFeel patternMenuLookAndFeel { true };
    StepGrid grid;
    TargetList targets, envTargets;
    EnvelopeGraph envGraph;
    dca::compactRadio::LedLabelToggle envViewButton, envPowerButton;
    juce::ToggleButton envSource;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> envPowerAttachment,envSourceAttachment;
    std::array<DetentedSlider,6> envKnobs;
    std::array<ParameterDragLabel,6> envLabels;
    std::array<std::unique_ptr<SliderAttachment>,6> envAttachments;
    const std::array<const char*,6> envIds {"envSensitivity","envAttack","envRelease","envHP","envLP","envDepth"};
    bool envView=false;
    dca::compactRadio::LedLabelToggle hostSync;
    dca::compactRadio::LedLabelToggle bipolarButton;
    dca::compactRadio::LedLabelToggle animateButton;
    std::array<dca::compactRadio::LedLabelToggle, 4> gateModeButtons;
    std::array<dca::compactRadio::LedLabelToggle, 3> bankButtons, bankPowerButtons;
    CircularTextToggle rangeLinkButton;
    juce::uint32 lastUserRefresh = 0;
    int displayedWaveform = -1;
    juce::File displayedUserSequence;
    SteppedComboBox waveformBox;
    SteppedComboBox userSequenceBox;
    SteppedComboBox directionBox, directionModeBox;
    juce::ToggleButton nudgeLeft;
    juce::ToggleButton nudgeRight;
    juce::ToggleButton gateNudgeLeft;
    juce::ToggleButton gateNudgeRight;
    DetentedSlider rateSlider;
    DetentedSlider startSlider;
    DetentedSlider endSlider;
    DetentedSlider attackSlider;
    DetentedSlider releaseSlider;
    DetentedSlider peakSlider;
    DetentedSlider moveSlider;
    DetentedSlider shortGateSlider;
    DetentedSlider longGateSlider;
    DetentedSlider gateAttackSlider, gateReleaseSlider;
    std::array<juce::Label, 1> headingHelpAreas;
    ParameterDragLabel startLabel;
    ParameterDragLabel endLabel;
    ParameterDragLabel attackLabel;
    ParameterDragLabel releaseLabel;
    ParameterDragLabel peakLabel;
    ParameterDragLabel moveLabel;
    ParameterDragLabel shortGateLabel;
    ParameterDragLabel longGateLabel;
    ParameterDragLabel gateAttackLabel, gateReleaseLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        hostSyncAttachment, rangeLinkAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>, 3> bankPowerAttachments;
    std::unique_ptr<juce::ParameterAttachment> bipolarModeAttachment,
        negativeModeAttachment, gateModeAttachment;
    std::unique_ptr<dca::SortedChoiceAttachment> directionAttachment, directionModeAttachment;
    std::unique_ptr<SliderAttachment> rateAttachment, startAttachment,
        endAttachment, attackAttachment, releaseAttachment, peakAttachment,
        moveAttachment, shortGateAttachment, longGateAttachment, gateAttackAttachment, gateReleaseAttachment;
    juce::Array<juce::File> userSequenceFiles;
    std::unique_ptr<juce::FileChooser> sequenceFileChooser;
    bool sequenceChooserActive = false;
    juce::Colour accent { 0xff34d6c6 };
    int linkedRangeLength = simulantfx::sequencer::stepCount - 1;
    int displayedPolarityMode = -1;
    int displayedGateMode = -1;
    bool updatingPolarityParameters = false;
    bool updatingGateModeParameter = false;
    bool updatingLinkedRange = false;
    bool sequencerControlsEnabled = true;
    bool timingControlsEnabled = true;
    bool gateControlsEnabled = true;
    bool controlEnablementInitialized = false;
};

void SimulantAudioProcessorEditor::PresetDisplayLabel::paint(
    juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced(0.5f);
    g.setColour(findColour(juce::Label::backgroundColourId));
    g.fillRoundedRectangle(bounds, 3.0f);
    g.setColour(findColour(juce::Label::outlineColourId));
    g.drawRoundedRectangle(bounds, 3.0f, 1.0f);
    g.setColour(isEnabled()
        ? findColour(juce::Label::textColourId)
        : findColour(juce::Label::textColourId).darker(0.45f));
    g.setFont(getFont());
    g.drawFittedText(getText(), getLocalBounds().reduced(6, 1),
                     getJustificationType(), 1, 0.72f);
}

void SimulantAudioProcessorEditor::PresetDisplayLabel::mouseDown(
    const juce::MouseEvent& event)
{
    if (isEnabled() && event.mods.isLeftButtonDown() && onShowMenu != nullptr)
        onShowMenu();
}

void SimulantAudioProcessorEditor::PresetDisplayLabel::mouseWheelMove(
    const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    if (! isEnabled() || onStep == nullptr
        || std::abs(wheel.deltaY) < 0.0001f)
        return;

    const int direction = wheel.deltaY > 0.0f ? -1 : 1;
    const auto now = juce::Time::getMillisecondCounter();
    if (direction == lastWheelDirection && now - lastWheelTimeMs < 100u)
        return;

    lastWheelDirection = direction;
    lastWheelTimeMs = now;
    onStep(direction);
}

void SimulantAudioProcessorEditor::ParameterDragLabel::setTargetAppearance(
    bool assigned, juce::Colour accent)
{
    if (targetAssigned == assigned && targetAccent == accent)
        return;

    targetAssigned = assigned;
    targetAccent = accent;
    refreshThemeColour();
    repaint();
}

void SimulantAudioProcessorEditor::ParameterDragLabel::refreshThemeColour()
{
    setColour(juce::Label::textColourId, targetAssigned ? targetAccent : templateTheme::ink(*this,knobLabelColour));
}

void SimulantAudioProcessorEditor::ParameterDragLabel::paint(
    juce::Graphics& graphics)
{
    const auto parameterId = parameterIdProvider != nullptr
        ? parameterIdProvider() : juce::String();
    const bool draggable = simulantfx::sequencer::targetChoiceForParameter(
        parameterId) > 0;
    if (! draggable)
    {
        if (! dragHandleOnly)
            juce::Label::paint(graphics);
        return;
    }

    auto colour = targetAssigned ? targetAccent : templateTheme::ink(*this, knobLabelColour);
    if (sequencerDimmed(*this))
        colour = sequencerDisabledText(*this);
    else if (! isEnabled())
        colour = colour.darker(0.42f);

    const auto caption = dragHandleOnly ? juce::String()
                                        : getText().trim();
    graphics.setColour(colour);
    const auto labelFont = getFont();
    graphics.setFont(labelFont);
    if (caption.isEmpty())
    {
        graphics.drawFittedText("::", getLocalBounds(),
                                juce::Justification::centred, 1, 0.72f);
        return;
    }

    if (static_cast<bool>(getProperties().getWithDefault("compactRadioHeading", false)))
    {
        // Keep the drag marker immediately to the left of the caption,
        // moving both together when a radio heading is centred over its options.
        constexpr int baseInset = 4 + dca::compactRadio::headingInset;
        int captionInset = static_cast<int>(getProperties().getWithDefault(
            "compactRadioCaptionInset", baseInset));
        if (static_cast<bool>(getProperties().getWithDefault("compactRadioMarkerSpace", false)))
        {
            // Measure one font space, just as for the ordinary knob headings.
            // Keep the complete marker inside its component, even at small zooms.
            const float markerAdvance = juce::GlyphArrangement::getStringWidth(labelFont, "::");
            const float gap = juce::GlyphArrangement::getStringWidth(labelFont, " ");
            constexpr float markerPadding = 2.0f;
            captionInset = juce::jmax(captionInset,
                static_cast<int>(std::ceil(markerAdvance + gap + markerPadding)));
            const int markerLeft = juce::roundToInt(
                static_cast<float>(captionInset) - gap - markerAdvance - markerPadding);
            const int markerWidth = juce::jmax(1,
                juce::roundToInt(markerAdvance + markerPadding * 2.0f));
            graphics.drawText("::", markerLeft, 0, markerWidth, getHeight(),
                juce::Justification::centred, false);
            graphics.drawFittedText(caption, getLocalBounds().withTrimmedLeft(captionInset),
                juce::Justification::centredLeft, 1, 0.72f);
            return;
        }
        graphics.drawFittedText(caption, getLocalBounds().withTrimmedLeft(captionInset),
                                juce::Justification::centredLeft, 1, 0.72f);
        graphics.drawFittedText("::", captionInset - baseInset, 0, baseInset - 1, getHeight(),
                                juce::Justification::centredLeft, 1, 0.72f);
        return;
    }

    // Keep the caption itself centred over its knob.  The drag marker belongs
    // to this same label component, but sits one measured space outside the
    // centred caption so it cannot pull the visible control name sideways.
    if (fixedCaptionWidth)
        graphics.drawText(caption, getLocalBounds(), getJustificationType(), false);
    else
        graphics.drawFittedText(caption, getLocalBounds(), getJustificationType(), 1, 0.72f);
    const float captionWidth = juce::GlyphArrangement::getStringWidth(
        labelFont, caption);
    const float markerAdvance = juce::GlyphArrangement::getStringWidth(
        labelFont, "::");
    const float gap = juce::GlyphArrangement::getStringWidth(labelFont, " ");
    const float captionLeft = static_cast<float>(getWidth()) * 0.5f - captionWidth * 0.5f;
    const float markerX = dragHandleRight
        ? captionLeft + captionWidth + gap
        : captionLeft - gap - markerAdvance;
    // Give the glyphs a little drawing room beyond their typographic advance;
    // otherwise JUCE can clip the outer colon at small GUI scales.
    constexpr float markerPadding = 2.0f;
    const int markerLeft = juce::roundToInt(markerX - markerPadding);
    const int markerWidth = juce::jmax(
        1, juce::roundToInt(markerAdvance + markerPadding * 2.0f));
    graphics.drawText("::", markerLeft, 0, markerWidth, getHeight(),
                      getJustificationType(), false);
}

void SimulantAudioProcessorEditor::ParameterDragLabel::mouseDrag(
    const juce::MouseEvent& event)
{
    if (event.getDistanceFromDragStart() < 4)
        return;
    const auto parameterId = parameterIdProvider != nullptr
        ? parameterIdProvider() : juce::String();
    if (simulantfx::sequencer::targetChoiceForParameter(parameterId) <= 0)
        return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor(this))
        if (! container->isDragAndDropActive())
            container->startDragging(
                juce::var(juce::String(sequencerTargetDragPrefix) + parameterId),
                this);
}

SimulantAudioProcessorEditor::LookAndFeel::LookAndFeel(
    bool compactPopupFont, bool zoomPopup)
    : popupBorderColour(simulantAccentColour),
      useCompactPopupFont(compactPopupFont), useZoomPopup(zoomPopup)
{
    setColour(juce::Slider::textBoxTextColourId, knobValueColour);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff14181d));
    setColour(juce::PopupMenu::textColourId, knobValueColour);
    setColour(juce::PopupMenu::highlightedBackgroundColourId,
              juce::Colour(0xff2a3037));
    setColour(juce::PopupMenu::highlightedTextColourId,
              knobValueColour);
}

void SimulantAudioProcessorEditor::LookAndFeel::setThemePalette(const templateTheme::Palette& palette)
{
    componentPalette = &palette;
    setColour(juce::Slider::textBoxTextColourId, templateTheme::colour(palette,templateTheme::value));
    setColour(juce::PopupMenu::backgroundColourId, templateTheme::colour(palette,templateTheme::menuBackground));
    setColour(juce::PopupMenu::textColourId, templateTheme::colour(palette,templateTheme::value));
    setColour(juce::PopupMenu::highlightedBackgroundColourId, templateTheme::colour(palette,templateTheme::menuHighlight));
    setColour(juce::PopupMenu::highlightedTextColourId, templateTheme::colour(palette,templateTheme::value));
}

juce::Font SimulantAudioProcessorEditor::LookAndFeel::getPopupMenuFont()
{
    auto font = juce::LookAndFeel_V4::getPopupMenuFont();
    if (useCompactPopupFont)
        font.setHeight(juce::jmax(9.0f, font.getHeight() - 1.5f));
    return font;
}

juce::Font SimulantAudioProcessorEditor::LookAndFeel::getComboBoxFont(
    juce::ComboBox& box)
{
    auto font = juce::LookAndFeel_V4::getComboBoxFont(box);
    if (static_cast<bool>(box.getProperties().getWithDefault(
            "compactClosedCombo", false)))
        font.setHeight(font.getHeight() * 0.85f);
    return font;
}

void SimulantAudioProcessorEditor::LookAndFeel::drawComboBoxTextWhenNothingSelected(
    juce::Graphics& g, juce::ComboBox& box, juce::Label& label)
{
    // JUCE paints the empty caption in ComboBox coordinates, whereas a
    // selected value is painted at the child label's actual origin.
    if (box.getName() == "User Sequence"
        && static_cast<bool>(box.getProperties().getWithDefault("compactClosedCombo", false)))
    {
        const juce::Graphics::ScopedSaveState saved(g);
        g.setOrigin(label.getX(), label.getY());
        if (sequencerDimmed(box))
        {
            // Match the selected-value label's disabled ink and text bounds.
            // JUCE's native placeholder uses a different shade, so bypass it
            // only while this USER selector is visually dimmed.
            g.setColour(sequencerDisabledText(label));
            g.setFont(label.getFont());
            g.drawFittedText(box.getTextWhenNothingSelected(),
                             label.getBorderSize().subtractedFrom(label.getLocalBounds()),
                             label.getJustificationType(), 1, label.getMinimumHorizontalScale());
        }
        else
            juce::LookAndFeel_V4::drawComboBoxTextWhenNothingSelected(g, box, label);
        return;
    }
    juce::LookAndFeel_V4::drawComboBoxTextWhenNothingSelected(g, box, label);
}

void SimulantAudioProcessorEditor::LookAndFeel::drawLabel(juce::Graphics& g, juce::Label& label)
{
    if (! sequencerDimmed(label) || label.isBeingEdited())
    {
        juce::LookAndFeel_V4::drawLabel(g, label);
        return;
    }
    g.fillAll(label.findColour(juce::Label::backgroundColourId));
    g.setColour(sequencerDisabledText(label));
    g.setFont(label.getFont());
    g.drawFittedText(label.getText(), label.getBorderSize().subtractedFrom(label.getLocalBounds()),
                     label.getJustificationType(), 1, label.getMinimumHorizontalScale());
}

// The compact controls need a much smaller right-hand arrow reservation
// than the native 30 px. Use the same geometry for painting and text layout.
namespace { constexpr int compactComboArrowSpace = 18; }
void SimulantAudioProcessorEditor::LookAndFeel::drawComboBox(
    juce::Graphics& g, int width, int height, bool down, int bx, int by,
    int bw, int bh, juce::ComboBox& box)
{
    const ScopedSequencerGraphicsDim dim(g, box);
    if (!static_cast<bool>(box.getProperties().getWithDefault("compactClosedCombo", false)))
    {
        juce::LookAndFeel_V4::drawComboBox(g,width,height,down,bx,by,bw,bh,box);
        return;
    }
    const juce::Rectangle<float> bounds(0.0f,0.0f,static_cast<float>(width),static_cast<float>(height));
    const float radius = 3.0f;
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle(bounds,radius);
    g.setColour(box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(bounds.reduced(0.5f),radius,1.0f);
    const float x = static_cast<float>(width) - 10.0f, y = static_cast<float>(height) * 0.5f;
    juce::Path chevron;
    chevron.startNewSubPath(x-5.5f,y-2.0f);
    chevron.lineTo(x,y+3.0f);
    chevron.lineTo(x+5.5f,y-2.0f);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId).withAlpha(box.isEnabled()?0.9f:0.2f));
    g.strokePath(chevron,juce::PathStrokeType(2.0f));
}

void SimulantAudioProcessorEditor::LookAndFeel::positionComboBoxText(juce::ComboBox& box, juce::Label& label)
{
    if (!static_cast<bool>(box.getProperties().getWithDefault("compactClosedCombo", false)))
    {
        juce::LookAndFeel_V4::positionComboBoxText(box,label);
        return;
    }
    label.setBounds(2,1,juce::jmax(0,box.getWidth()-compactComboArrowSpace-2),juce::jmax(0,box.getHeight()-2));
    label.setBorderSize(juce::BorderSize<int>(0,1,0,1));
    label.setFont(getComboBoxFont(box));
}

juce::Label* SimulantAudioProcessorEditor::LookAndFeel::createSliderTextBox(juce::Slider& slider)
{
    auto* label = juce::LookAndFeel_V4::createSliderTextBox(slider);
    // Colour changes can recreate this label. Use the same explicit font
    // on every full-size value, independent of colour or creation order.
    const bool standard = static_cast<bool>(slider.getProperties().getWithDefault("standardValueFont", false));
    label->setFont(juce::Font(juce::FontOptions(standard ? 15.0f : 12.5f)));
    if (standard)
    {
        label->setBorderSize(juce::BorderSize<int>(0));
        label->setMinimumHorizontalScale(1.0f);
    }
    return label;
}

void SimulantAudioProcessorEditor::LookAndFeel::drawRotarySlider(
    juce::Graphics& g, int x, int y, int width, int height,
    float position, float startAngle, float endAngle, juce::Slider& slider)
{
    const ScopedSequencerGraphicsDim dim(g, slider);
    if (slider.getProperties().contains("animatedNormalised"))
        position = juce::jlimit(0.0f, 1.0f, static_cast<float>(
            slider.getProperties()["animatedNormalised"]));
    const auto knobExtent = static_cast<float>(juce::jmin(width, height));
    const auto standardRadius = knobExtent * 0.40f + 2.0f;
    const auto radius = static_cast<bool>(slider.getProperties().getWithDefault(
        "afterglowTopBarKnob", false))
        ? juce::jmin(standardRadius, knobExtent * 0.5f - 2.0f)
        : standardRadius;
    const auto centre = juce::Point<float>(static_cast<float>(x + width) * 0.5f,
                                           static_cast<float>(y + height) * 0.5f);
    const auto angle = startAngle + position * (endAngle - startAngle);
    // Gate knobs remain editable in OFF but must use the same disabled
    // palette as an inactive modulation sequencer, not dimmed active ink.
    const bool enabled = slider.isEnabled() && ! sequencerDimmed(slider);
    const auto trackColour = enabled ? templateTheme::ink(*this, knobTrackColour) : templateTheme::ink(*this, juce::Colour(0xff25292e));
    const auto bodyColour = enabled ? templateTheme::ink(*this, knobBodyColour) : templateTheme::ink(*this, juce::Colour(0xff202328));
    auto indicatorColour = enabled ? (static_cast<bool>(slider.getProperties().getWithDefault("themeHsl",false))
            ? slider.findColour(juce::Slider::rotarySliderFillColourId)
            : templateTheme::ink(*this, slider.findColour(juce::Slider::rotarySliderFillColourId)))
                                   : templateTheme::ink(*this, juce::Colour(0xff555b63));

    if (enabled && slider.isMouseOverOrDragging())
        indicatorColour = indicatorColour.brighter(0.10f);

    float fillStartAngle = startAngle;
    float fillEndAngle = angle;
    if (static_cast<bool>(slider.getProperties().getWithDefault("hasCentreDetent", false)))
    {
        const double centreDetent = static_cast<double>(slider.getProperties()
            .getWithDefault("centreDetentValue", 0.0));
        const auto normalisedCentre = static_cast<float>(slider.getNormalisableRange()
            .convertTo0to1(centreDetent));
        const float centreAngle = startAngle + normalisedCentre * (endAngle - startAngle);
        fillStartAngle = juce::jmin(angle, centreAngle);
        fillEndAngle = juce::jmax(angle, centreAngle);
    }

    constexpr float ringThickness = 2.0f;
    juce::Path track;
    track.addCentredArc(centre.x, centre.y, radius, radius,
                        0.0f, startAngle, endAngle, true);
    g.setColour(trackColour);
    g.strokePath(track, juce::PathStrokeType(ringThickness,
                                              juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));

    if (std::abs(fillEndAngle - fillStartAngle) > 0.0001f)
    {
        juce::Path fill;
        fill.addCentredArc(centre.x, centre.y, radius, radius,
                           0.0f, fillStartAngle, fillEndAngle, true);
        g.setColour(indicatorColour);
        g.strokePath(fill, juce::PathStrokeType(ringThickness,
                                                 juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    }

    g.setColour(bodyColour);
    g.fillEllipse(centre.x - radius * 0.72f,
                  centre.y - radius * 0.72f,
                  radius * 1.44f,
                  radius * 1.44f);
    g.setColour(indicatorColour);
    g.drawLine(centre.x, centre.y,
               centre.x + std::sin(angle) * radius * 0.58f,
               centre.y - std::cos(angle) * radius * 0.58f,
               2.0f);
}

void SimulantAudioProcessorEditor::LookAndFeel::drawLinearSlider(
    juce::Graphics& graphics, int x, int y, int width, int height,
    float sliderPosition, float minSliderPosition, float maxSliderPosition,
    juce::Slider::SliderStyle style, juce::Slider& slider)
{
    if (slider.getProperties().contains("animatedNormalised"))
    {
        const float animated = juce::jlimit(
            0.0f, 1.0f, static_cast<float>(
                slider.getProperties()["animatedNormalised"]));
        sliderPosition = style == juce::Slider::LinearVertical
            ? static_cast<float>(y + height - 1)
                - animated * static_cast<float>(height - 2)
            : static_cast<float>(x + 1)
                + animated * static_cast<float>(width - 2);
    }
    if (style != juce::Slider::LinearVertical
        && style != juce::Slider::LinearHorizontal)
    {
        juce::LookAndFeel_V4::drawLinearSlider(
            graphics, x, y, width, height, sliderPosition,
            minSliderPosition, maxSliderPosition, style, slider);
        return;
    }

    const bool enabled = slider.isEnabled();
    const auto accent = enabled
        ? (static_cast<bool>(slider.getProperties().getWithDefault("themeHsl",false))
            ? slider.findColour(juce::Slider::rotarySliderFillColourId)
            : templateTheme::ink(*this, slider.findColour(juce::Slider::rotarySliderFillColourId)))
        : templateTheme::ink(*this, juce::Colour(0xff555b63));
    if (style == juce::Slider::LinearHorizontal)
    {
        const float left = static_cast<float>(x + 1);
        const float right = static_cast<float>(x + width - 1);
        const float centreX = 0.5f * (left + right);
        const float centreY = static_cast<float>(y + height / 2);
        graphics.setColour(enabled
            ? templateTheme::ink(*this, juce::Colour(0xffb5bac0)).withAlpha(0.86f)
            : templateTheme::ink(*this, juce::Colour(0xff555b63)).withAlpha(0.58f));
        graphics.drawLine(left, centreY, right, centreY, 1.25f);
        graphics.drawLine(centreX, centreY - 4.0f,
                          centreX, centreY + 4.0f, 1.0f);
        graphics.setColour(accent);
        graphics.fillRoundedRectangle(sliderPosition - 2.0f,
                                      centreY - 6.0f,
                                      4.0f, 12.0f, 1.0f);
        return;
    }

    const float centreX = static_cast<float>(x + width / 2);
    const float top = static_cast<float>(y + 1);
    const float bottom = static_cast<float>(y + height - 1);
    const float centreY = 0.5f * (top + bottom);
    graphics.setColour(enabled
        ? templateTheme::ink(*this, knobTrackColour).withAlpha(0.90f)
        : templateTheme::ink(*this, juce::Colour(0xff555b63)).withAlpha(0.58f));
    graphics.drawLine(centreX, top, centreX, bottom, 1.25f);
    graphics.setColour(accent.withAlpha(enabled ? 0.92f : 0.42f));
    graphics.drawLine(centreX, centreY, centreX, sliderPosition, 2.6f);
    graphics.setColour(enabled
        ? templateTheme::ink(*this, knobTrackColour).withAlpha(0.90f)
        : templateTheme::ink(*this, juce::Colour(0xff555b63)).withAlpha(0.58f));
    graphics.drawLine(centreX - 4.0f, centreY,
                      centreX + 4.0f, centreY, 1.0f);
    graphics.setColour(accent);
    graphics.fillRoundedRectangle(centreX - 6.0f,
                                  sliderPosition - 2.0f,
                                  12.0f, 4.0f, 1.0f);
}

void SimulantAudioProcessorEditor::LookAndFeel::drawToggleButton(
    juce::Graphics& g, juce::ToggleButton& button,
    bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown)
{
    const auto bounds = button.getLocalBounds().toFloat();
    const bool ledOnly = static_cast<bool>(button.getProperties().getWithDefault("ledOnly", false));
    const bool statusLedOnly = static_cast<bool>(
        button.getProperties().getWithDefault("statusLedOnly", false));
    const bool snowflakeIcon = static_cast<bool>(
        button.getProperties().getWithDefault("snowflakeIcon", false));
    const bool listIcon = static_cast<bool>(
        button.getProperties().getWithDefault("listIcon", false));
    const bool themeGearIcon = static_cast<bool>(
        button.getProperties().getWithDefault("themeGearIcon", false));
    const int presetArrowDirection = static_cast<int>(
        button.getProperties().getWithDefault("presetArrowDirection", 0));
    const bool saveIcon = static_cast<bool>(
        button.getProperties().getWithDefault("saveIcon", false));
    const bool saveAsIcon = static_cast<bool>(
        button.getProperties().getWithDefault("saveAsIcon", false));
    const bool folderIcon = static_cast<bool>(
        button.getProperties().getWithDefault("folderIcon", false));
    const bool rangeLinkIcon = static_cast<bool>(
        button.getProperties().getWithDefault("rangeLinkIcon", false));
    const bool randomIcon = static_cast<bool>(
        button.getProperties().getWithDefault("randomIcon", false));
    const bool mixLockIcon = static_cast<bool>(
        button.getProperties().getWithDefault("mixLockIcon", false));
    const bool sequencerLabelStyle = static_cast<bool>(
        button.getProperties().getWithDefault("sequencerLabelStyle", false));
    const bool standardTextButton = static_cast<bool>(
        button.getProperties().getWithDefault("standardTextButton", false));
    const bool midiIcon = static_cast<bool>(button.getProperties().getWithDefault("midiLearnIcon", false));
    const bool yellowActive = static_cast<bool>(button.getProperties().getWithDefault("yellowActive", false));
    const bool active = static_cast<bool>(button.getProperties().getWithDefault("animatedToggleState",button.getProperties().getWithDefault("sequencedFreeze",button.getToggleState())));
    // Use the visual state for icon colours without disabling Gate editing.
    const bool dimmed = sequencerDimmed(button);
    const bool enabled = button.isEnabled() && ! dimmed;
    if (dimmed)
    {
        shouldDrawButtonAsHighlighted = false;
        shouldDrawButtonAsDown = false;
    }
    if (static_cast<bool>(button.getProperties().getWithDefault("compactRadioToggle", false)))
    {
        dca::compactRadio::draw(g, button, shouldDrawButtonAsHighlighted,
                                shouldDrawButtonAsDown, [this](juce::Colour c) { return templateTheme::ink(*this,c); });
        return;
    }
    auto activeColour = ledOnly ? templateTheme::ink(*this, juce::Colour(0xffff9363)) : templateTheme::ink(*this, controlAccentColour);
    const auto configuredColour = button.getProperties()
        .getWithDefault("activeColour", juce::var()).toString();
    if (configuredColour.isNotEmpty())
        activeColour = templateTheme::ink(*this, juce::Colour::fromString(configuredColour));

    if (shouldDrawButtonAsHighlighted)
        activeColour = activeColour.brighter(0.10f);
    if (shouldDrawButtonAsDown)
        activeColour = activeColour.darker(0.15f);

    const bool freezeModeLed = static_cast<bool>(button.getProperties()
        .getWithDefault("freezeModeLed", false));
    const bool freezeSyncLed = static_cast<bool>(button.getProperties()
        .getWithDefault("freezeSyncLed", false));
    if (freezeModeLed || freezeSyncLed)
    {
        const auto led = juce::Rectangle<float>(
            dca::compactRadio::smallSequencerDiameter,
            dca::compactRadio::smallSequencerDiameter)
            .withCentre({ bounds.getCentreX(), 18.0f });
        if (active && enabled)
        {
            g.setColour(activeColour.withAlpha(0.20f));
            g.fillEllipse(dca::compactRadio::unclippedGlow(led,bounds));
        }
        g.setColour(active && enabled ? activeColour
                                      : templateTheme::ink(*this, juce::Colour(0xff343940)));
        g.fillEllipse(led);
        g.setColour(active && enabled ? activeColour.brighter(0.30f)
                                      : templateTheme::ink(*this, juce::Colour(0xff596069)));
        g.drawEllipse(led, 1.0f);
        g.setColour(templateTheme::ink(*this, knobLabelColour));
        g.setFont(juce::Font(juce::FontOptions(10.5f, juce::Font::bold)));
        g.drawText(freezeSyncLed ? "S" : active ? "T" : "M",
                   0, 0, button.getWidth(), 12,
                   juce::Justification::centred, false);
        return;
    }

    if(rangeLinkIcon)
    {
        paintCircularLinkButton(g,button,active,enabled,shouldDrawButtonAsHighlighted,shouldDrawButtonAsDown);
        return;
    }
    if (snowflakeIcon || listIcon || themeGearIcon || presetArrowDirection != 0
        || saveIcon || saveAsIcon || folderIcon
        || randomIcon || mixLockIcon || standardTextButton || midiIcon)
    {
        const auto buttonBounds = bounds.reduced(0.5f);
        const bool holdCrystal = snowflakeIcon && static_cast<bool>(button.getProperties().getWithDefault("holdCrystal",false));
        if (! mixLockIcon || static_cast<bool>(button.getProperties().getWithDefault("lockSurround", false)))
        {
            g.setColour(holdCrystal && active && enabled ? juce::Colour(0xff253e52) : active && enabled ? (yellowActive ? templateTheme::ink(*this, juce::Colour(0xff47432c)) : activeColour.darker(0.32f))
                                         : templateTheme::ink(*this, juce::Colour(0xff242a30)));
            g.fillRoundedRectangle(buttonBounds, 3.0f);
            g.setColour(holdCrystal && active && enabled ? juce::Colour(0xff69bfff) : active && enabled ? (yellowActive ? templateTheme::ink(*this, knobIndicatorColour) : activeColour.brighter(0.12f))
                                         : (shouldDrawButtonAsHighlighted
                                                ? templateTheme::ink(*this, knobLabelColour)
                                                : templateTheme::ink(*this, juce::Colour(0xff59616a))));
            g.drawRoundedRectangle(buttonBounds, 3.0f, 1.0f);
        }

        const auto iconColour = mixLockIcon && ! yellowActive
            ? (active && enabled ? activeColour
                                 : templateTheme::ink(*this, juce::Colour(0xff69717b)))
            : presetArrowDirection != 0
            ? templateTheme::ink(*this, knobIndicatorColour).withAlpha(enabled ? 0.9f : 0.2f)
            : (enabled
                   ? (active ? (yellowActive ? templateTheme::ink(*this, knobIndicatorColour).brighter(0.12f) : juce::Colours::white) : templateTheme::ink(*this, knobValueColour))
                   : templateTheme::ink(*this, knobLabelColour).darker(0.45f));
        g.setColour(iconColour);
        if (mixLockIcon)
        {
            const auto centre = bounds.getCentre();
            const auto body = juce::Rectangle<float>(10.0f, 8.0f)
                .withCentre(centre.translated(0.0f, 2.5f));
            const auto shackle = juce::Rectangle<float>(7.0f, 8.0f)
                .withCentre(centre.translated(0.0f, -2.0f));
            g.drawRoundedRectangle(shackle, 3.5f, 1.5f);
            g.fillRoundedRectangle(body, 1.5f);
            g.setColour(templateTheme::ink(*this, juce::Colour(0xff242a30)));
            g.fillEllipse(centre.x - 1.0f, centre.y + 1.0f,
                          2.0f, 2.0f);
        }
        else if (midiIcon)
        {
            simulantfx::artwork::drawMidiLearnIcon(g, bounds, iconColour);
        }
        else if (randomIcon)
        {
            g.setFont(juce::Font(juce::FontOptions(
                15.0f, juce::Font::bold)));
            g.drawText("!!!", button.getLocalBounds(),
                       juce::Justification::centred, false);
        }
        else if (standardTextButton)
        {
            const int leftTextInset = static_cast<int>(button.getProperties()
                .getWithDefault("leftTextInset", 0));
            auto textBounds = (static_cast<bool>(button.getProperties().getWithDefault("hasSequencerPower", false))
                ? button.getLocalBounds().withTrimmedLeft(16)
                : button.getLocalBounds()).reduced(5, 2);
            if (leftTextInset > 0)
                textBounds = textBounds.withTrimmedLeft(leftTextInset);
            g.setFont(juce::Font(juce::FontOptions(9.0f, juce::Font::bold)));
            g.drawFittedText(button.getButtonText(), textBounds,
                             juce::Justification::centred, 1);
        }
        else if (rangeLinkIcon)
        {
            const auto centre = bounds.getCentre();
            const float iconScale = static_cast<bool>(
                button.getProperties().getWithDefault(
                    "compactRangeLink", false)) ? 0.75f : 1.0f;
            const auto upper = juce::Rectangle<float>(
                10.0f * iconScale, 7.0f * iconScale)
                .withCentre(centre.translated(-3.5f * iconScale,
                                              -2.5f * iconScale));
            const auto lower = juce::Rectangle<float>(
                10.0f * iconScale, 7.0f * iconScale)
                .withCentre(centre.translated(3.5f * iconScale,
                                              2.5f * iconScale));
            g.drawRoundedRectangle(upper, 3.0f * iconScale,
                                   1.4f * iconScale);
            g.drawRoundedRectangle(lower, 3.0f * iconScale,
                                   1.4f * iconScale);
            g.drawLine(centre.x - 2.0f * iconScale,
                       centre.y - 1.5f * iconScale,
                       centre.x + 2.0f * iconScale,
                       centre.y + 1.5f * iconScale,
                       1.4f * iconScale);
        }
        else if (holdCrystal)
        {
            if (active && enabled)
                g.setColour(juce::Colour(0xffc8ecff));
            const bool inset=static_cast<bool>(button.getProperties().getWithDefault("freezeTargetInset",false));
            const auto centre = (inset?bounds.withTrimmedLeft(16.0f):bounds).getCentre();
            const float radius = (inset?26.0f:juce::jmin(bounds.getWidth(), bounds.getHeight())) * 0.35f;
            juce::Path crystal;
            for (int arm = 0; arm < 6; ++arm)
            {
                const float angle = juce::MathConstants<float>::pi
                    * (static_cast<float>(arm) / 3.0f - 0.5f);
                const juce::Point<float> d(std::cos(angle), std::sin(angle));
                const juce::Point<float> n(-d.y, d.x);
                crystal.startNewSubPath(centre);
                crystal.lineTo(centre + d * radius);
                for (const float fraction : { 0.43f, 0.73f })
                {
                    const auto root = centre + d * (radius * fraction);
                    for (const float side : { -1.0f, 1.0f })
                    {
                        crystal.startNewSubPath(root);
                        crystal.lineTo(root + d * (radius * 0.20f)
                                         + n * (side * radius * 0.22f));
                    }
                }
            }
            g.strokePath(crystal, juce::PathStrokeType(
                1.15f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
        }
        else if (snowflakeIcon)
        {
            const auto centre = bounds.getCentre();
            const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight())
                               * 0.275f;
            for (int axis = 0; axis < 3; ++axis)
            {
                const float angle = static_cast<float>(axis)
                                  * juce::MathConstants<float>::pi / 3.0f;
                const juce::Point<float> direction(std::cos(angle),
                                                    std::sin(angle));
                g.drawLine(centre.x - direction.x * radius,
                           centre.y - direction.y * radius,
                           centre.x + direction.x * radius,
                           centre.y + direction.y * radius, 1.5f);
            }
            g.fillEllipse(centre.x - 1.25f, centre.y - 1.25f, 2.5f, 2.5f);
        }
        else if (themeGearIcon)
        {
            templateTheme::drawGearIcon(g, bounds);
        }
        else if (listIcon)
        {
            const float left = bounds.getX() + bounds.getWidth() * 0.26f;
            const float lineLeft = bounds.getX() + bounds.getWidth() * 0.43f;
            const float lineRight = bounds.getRight() - bounds.getWidth() * 0.22f;
            for (int row = 0; row < 3; ++row)
            {
                const float y = bounds.getY() + bounds.getHeight()
                              * (0.31f + static_cast<float>(row) * 0.19f);
                g.fillEllipse(left - 1.25f, y - 1.25f, 2.5f, 2.5f);
                g.drawLine(lineLeft, y, lineRight, y, 1.5f);
            }
        }
        else if (presetArrowDirection != 0)
        {
            const auto centre = bounds.getCentre();
            const float arrowScale = static_cast<bool>(
                button.getProperties().getWithDefault(
                    "compactPresetArrow", false)) ? 0.75f : 1.0f;
            const float innerOffset = 2.0f * arrowScale;
            const float pointOffset = 3.0f * arrowScale;
            const float halfHeight = 7.0f * arrowScale;
            juce::Path arrow;
            if (presetArrowDirection < 0)
            {
                arrow.startNewSubPath(centre.x + innerOffset,
                                      centre.y - halfHeight);
                arrow.lineTo(centre.x - pointOffset, centre.y);
                arrow.lineTo(centre.x + innerOffset,
                             centre.y + halfHeight);
            }
            else
            {
                arrow.startNewSubPath(centre.x - innerOffset,
                                      centre.y - halfHeight);
                arrow.lineTo(centre.x + pointOffset, centre.y);
                arrow.lineTo(centre.x - innerOffset,
                             centre.y + halfHeight);
            }
            g.strokePath(arrow, juce::PathStrokeType(2.0f * arrowScale));
        }
        else if (folderIcon)
        {
            const auto icon = juce::Rectangle<float>(14.0f, 10.0f)
                .withCentre(bounds.getCentre().translated(0.0f, 1.0f));
            g.fillRoundedRectangle(icon, 1.5f);
            g.fillRect(icon.getX() + 1.5f, icon.getY() - 2.0f,
                       5.0f, 3.0f);
        }
        else
        {
            const auto icon = bounds.withSizeKeepingCentre(14.0f, 14.0f);

            g.drawRoundedRectangle(icon, 1.5f, 1.4f);
            g.fillRect(icon.getX() + 3.0f, icon.getY(),
                       icon.getWidth() - 6.0f, 5.0f);
            g.setColour(templateTheme::ink(*this, juce::Colour(0xff242a30)));
            g.fillRect(icon.getX() + 5.0f, icon.getY() + 1.0f,
                       icon.getWidth() - 9.0f, 3.0f);
            g.setColour(iconColour);
            g.drawRect(icon.getX() + 3.5f, icon.getBottom() - 7.0f,
                       icon.getWidth() - 7.0f, 5.0f, 1.2f);

            if (saveAsIcon)
            {
                const auto pencilStart = juce::Point<float>(
                    icon.getRight() - 4.0f, icon.getBottom() + 2.5f);
                const auto pencilEnd = juce::Point<float>(
                    icon.getRight() + 3.0f, icon.getBottom() - 4.5f);
                g.drawLine({ pencilStart, pencilEnd }, 2.8f);
                g.fillEllipse(pencilEnd.x - 1.6f, pencilEnd.y - 1.6f,
                              3.2f, 3.2f);
                g.drawLine(pencilStart.x - 1.3f, pencilStart.y + 1.3f,
                           pencilStart.x + 1.3f, pencilStart.y - 1.3f,
                           1.3f);
            }
        }
        return;
    }

    const bool centredLed = ledOnly || statusLedOnly;
    const float configuredLedDiameter = static_cast<float>(
        button.getProperties().getWithDefault("ledDiameter", -1.0f));
    const float diameter = configuredLedDiameter > 0.0f
                         ? configuredLedDiameter
                         : statusLedOnly
                           ? dca::compactRadio::smallSequencerDiameter
                           : ledOnly
                             ? juce::jmin(bounds.getWidth(), bounds.getHeight()) - 6.0f
                             : dca::compactRadio::labelLedDiameter(button);
    const juce::Font toggleFont(sequencerLabelStyle
        ? juce::FontOptions(10.5f, juce::Font::bold)
        : juce::FontOptions(11.0f));
    const float textWidth = statusLedOnly ? 0.0f
        : juce::GlyphArrangement::getStringWidth(toggleFont, button.getButtonText());
    const float contentWidth = diameter + 5.0f + textWidth;
    const float contentX = bounds.getCentreX() - contentWidth * 0.5f;
    const float fixedLedCentreX = static_cast<float>(button.getProperties()
        .getWithDefault("fixedLedCentreX", -1.0f));
    const juce::Point<float> centre = centredLed
        ? bounds.getCentre()
        : juce::Point<float>(fixedLedCentreX >= 0.0f
                                 ? fixedLedCentreX
                                 : contentX + diameter * 0.5f,
                             bounds.getCentreY());
    const auto ledBounds = juce::Rectangle<float>(diameter, diameter).withCentre(centre);
    const bool dimLabelLed = ! centredLed && sequencerLabelStyle && sequencerDimmed(button);
    if (dimLabelLed)
        g.beginTransparencyLayer(sequencerDisabledOpacity);
    if (active && enabled)
    {
        g.setColour(activeColour.withAlpha(0.20f));
        g.fillEllipse(dca::compactRadio::unclippedGlow(ledBounds, bounds));
    }

    if (statusLedOnly)
    {
        const bool embeddedStatusLed = static_cast<bool>(button.getProperties()
            .getWithDefault("embeddedStatusLed", false));
        const auto disabledActiveColour = activeColour.darker(0.72f);
        if (embeddedStatusLed)
        {
            g.setColour(templateTheme::ink(*this, juce::Colour(0xff20252b)));
            g.fillEllipse(ledBounds);
        }
        g.setColour(enabled
            ? (active ? activeColour : templateTheme::ink(*this, juce::Colour(0xff343940)))
            : (active ? disabledActiveColour : templateTheme::ink(*this, juce::Colour(0xff282c31))));
        g.fillEllipse(ledBounds.reduced(embeddedStatusLed ? 1.0f : 0.0f));
        g.setColour(enabled
            ? (active ? activeColour.brighter(0.30f) : templateTheme::ink(*this, juce::Colour(0xff596069)))
            : (active ? disabledActiveColour.brighter(0.12f)
                      : templateTheme::ink(*this, juce::Colour(0xff41474e))));
        g.drawEllipse(ledBounds.reduced(embeddedStatusLed ? 1.0f : 0.0f), 1.0f);
        if (button.getButtonText().isNotEmpty())
        {
            g.setColour(enabled
                ? (active ? templateTheme::ink(*this, juce::Colour(0xff17201b)) : templateTheme::ink(*this, knobValueColour))
                : templateTheme::ink(*this, knobValueColour).darker(0.45f));
            g.setFont(juce::Font(juce::FontOptions(8.0f, juce::Font::bold)));
            g.drawText(button.getButtonText(), ledBounds.toNearestInt(),
                       juce::Justification::centred, false);
        }
        return;
    }

    if (ledOnly)
    {
        g.setColour(templateTheme::ink(*this, juce::Colour(0xff24282e)));
        g.fillEllipse(ledBounds);
        g.setColour(active ? activeColour : templateTheme::ink(*this, juce::Colour(0xff69717b)));
        g.drawEllipse(ledBounds, 1.0f);

        const float iconRadius = diameter * 0.285f;
        const float gapAngle = juce::MathConstants<float>::pi * 0.23f;
        juce::Path powerRing;
        powerRing.addCentredArc(centre.x, centre.y, iconRadius, iconRadius, 0.0f,
                               gapAngle,
                               juce::MathConstants<float>::twoPi - gapAngle,
                               true);
        g.strokePath(powerRing, juce::PathStrokeType(1.8f,
                                                     juce::PathStrokeType::curved,
                                                     juce::PathStrokeType::rounded));
        g.drawLine(centre.x, centre.y - iconRadius * 0.82f,
                   centre.x, centre.y + iconRadius * 0.10f, 1.8f);
        return;
    }

    g.setColour(active ? activeColour : templateTheme::ink(*this, juce::Colour(0xff343940)));
    g.fillEllipse(ledBounds);
    g.setColour(active ? activeColour.brighter(0.30f) : templateTheme::ink(*this, juce::Colour(0xff596069)));
    g.drawEllipse(ledBounds, 1.0f);

    if (dimLabelLed)
        g.endTransparencyLayer();
    g.setColour(dimLabelLed ? sequencerDisabledText(button)
        : (button.isEnabled() ? button.findColour(juce::ToggleButton::textColourId)
                              : templateTheme::ink(*this, knobLabelColour).darker(0.35f)));
    g.setFont(toggleFont);
    const int textX = juce::roundToInt(fixedLedCentreX >= 0.0f
        ? centre.x + diameter * 0.5f + 5.0f
        : contentX + diameter + 5.0f);
    g.drawFittedText(button.getButtonText(), textX, 0,
                     juce::jmax(0, button.getWidth() - textX), button.getHeight(),
                     juce::Justification::centredLeft, 1);
}

void SimulantAudioProcessorEditor::LookAndFeel::getIdealPopupMenuSectionHeaderSizeWithOptions(
    const juce::String& text, int standardMenuItemHeight,
    int& idealWidth, int& idealHeight, const juce::PopupMenu::Options& options)
{
    if (!useZoomPopup)
    {
        juce::LookAndFeel_V4::getIdealPopupMenuSectionHeaderSizeWithOptions(
            text, standardMenuItemHeight, idealWidth, idealHeight, options);
        return;
    }
    const int rowHeight = options.getStandardItemHeight() > 0
        ? options.getStandardItemHeight() : standardMenuItemHeight;
    getIdealPopupMenuItemSizeWithOptions(
        text, false, rowHeight,
        idealWidth, idealHeight, options);
    if (rowHeight > 0)
        idealHeight = rowHeight;
}

void SimulantAudioProcessorEditor::LookAndFeel::drawPopupMenuItem(
    juce::Graphics& g, const juce::Rectangle<int>& area,
    bool isSeparator, bool isActive, bool isHighlighted, bool isTicked,
    bool hasSubMenu, const juce::String& text,
    const juce::String& shortcutKeyText, const juce::Drawable* icon,
    const juce::Colour* textColour)
{
    const auto insetArea = area.withTrimmedLeft(3).withTrimmedRight(3);
    juce::LookAndFeel_V4::drawPopupMenuItem(
        g, insetArea, isSeparator, isActive, isHighlighted, isTicked,
        hasSubMenu, text, shortcutKeyText, icon, textColour);
}

void SimulantAudioProcessorEditor::LookAndFeel::drawPopupMenuSectionHeader(
    juce::Graphics& g, const juce::Rectangle<int>& area, const juce::String& sectionName)
{
    if (!useZoomPopup)
    {
        juce::LookAndFeel_V4::drawPopupMenuSectionHeader(g, area, sectionName);
        return;
    }
    auto font = getPopupMenuFont();
    const auto itemTextBounds = area.reduced(1);
    font.setHeight(juce::jmin(
        font.getHeight(),
        static_cast<float>(itemTextBounds.getHeight()) / 1.3f));
    g.setFont(font.boldened());
    g.setColour(findColour(juce::PopupMenu::headerTextColourId));
    g.drawFittedText(sectionName, area.reduced(12, 0),
                     juce::Justification::centredLeft, 1, 1.0f);
}

void SimulantAudioProcessorEditor::LookAndFeel::drawPopupMenuBackground(
    juce::Graphics& g, int width, int height)
{
    g.fillAll(templateTheme::ink(*this, juce::Colour(0xff14181d)));
    g.setColour(getPopupBorderColour());
    g.drawRect(0, 0, width, height, 2);
}

juce::PopupMenu::Options
SimulantAudioProcessorEditor::LookAndFeel::getOptionsForComboBoxPopupMenu(
    juce::ComboBox& box, juce::Label& label)
{
    return juce::PopupMenu::Options()
        .withTargetComponent(&box)
        .withTargetScreenArea(box.getScreenBounds())
        .withPreferredPopupDirection(
            juce::PopupMenu::Options::PopupDirection::downwards)
        .withMinimumWidth(box.getWidth())
        .withMaximumNumColumns(1)
        .withStandardItemHeight(label.getHeight());
}

class SimulantAudioProcessorEditor::MidiLearnOverlay final : public juce::Component
{
public:
    explicit MidiLearnOverlay(SimulantAudioProcessorEditor& e) : editor(e)
    {
        setMouseCursor(juce::MouseCursor::NormalCursor);
    }
    void refresh()
    {
        std::vector<Target> next;
        const auto add = [&](juce::Component& component, const juce::String& id, juce::Rectangle<int> local, bool circle)
        {
            if (id.isEmpty() || !component.isShowing() || !component.isEnabled()
                || !editor.processor.isMidiLearnTarget(id)) return;
            auto b = getLocalArea(&component, local).toFloat();
            if (b.isEmpty()) return;
            for (auto& t : next)
                // The master and bank power LEDs have distinct parameter IDs.
                // Combine deliberate radio/nudge groups only as before.
                if (t.id == id && id != "sequencerEnabled")
                { t.bounds = t.bounds.getUnion(b); t.circle = false; return; }
            next.push_back({ id, b, circle, editor.processor.getMidiLearnCC(id), editor.processor.getArmedMidiLearn() == id });
        };
        const auto scan = [&](const auto& self, juce::Component& parent) -> void
        {
            for (int i = 0; i < parent.getNumChildComponents(); ++i)
            {
                auto* child = parent.getChildComponent(i);
                if (child == this || !child->isShowing()) continue;
                const auto id = child->getProperties().getWithDefault("midiLearnId", juce::var()).toString();
                if (id.isNotEmpty())
                {
                    if (auto* slider = dynamic_cast<juce::Slider*>(child))
                    {
                        const auto style = slider->getSliderStyle();
                        const bool rotary = style == juce::Slider::Rotary || style == juce::Slider::RotaryHorizontalDrag
                            || style == juce::Slider::RotaryVerticalDrag || style == juce::Slider::RotaryHorizontalVerticalDrag;
                        auto b = slider->getLookAndFeel().getSliderLayout(*slider).sliderBounds;
                        if (rotary)
                        {
                            const auto size = juce::jmin(b.getWidth(), b.getHeight());
                            const int diameter = juce::jmin(size, juce::roundToInt(size * 0.8f + 7.0f));
                            b = juce::Rectangle<int>(diameter, diameter).withCentre(b.getCentre());
                        }
                        add(*child, id, b, rotary);
                    }
                    else if (static_cast<bool>(child->getProperties().getWithDefault("sequencerBankPower", false)))
                        add(*child, id, juce::Rectangle<int>(8, 8).withCentre(child->getLocalBounds().getCentre()), true);
                    else add(*child, id, child->getLocalBounds(), false);
                    continue;
                }
                self(self, *child);
            }
        };
        scan(scan, editor.content);
        if (editor.sequencerOpen && editor.sequencerPanel != nullptr) editor.sequencerPanel->visitMidiTargetDials(add);
        if (next != targets)
        {
            targets = std::move(next);
            repaint();
            updateMouseCursor();
        }
    }
    bool hitTest(int, int) override
    {
        // Receive mouse moves across the whole panel so underlying controls
        // cannot show their own hand cursor outside a MIDI target.
        return true;
    }
    juce::MouseCursor getMouseCursor() override
    {
        // JUCE queries this when the mouse moves, including inside a single
        // overlay component. Use the real local outline hit test, not a cached
        // cursor state or the rectangular bounding box of a rotary.
        return juce::MouseCursor(find(getMouseXYRelative().toFloat(), false) != nullptr
            ? juce::MouseCursor::PointingHandCursor
            : juce::MouseCursor::NormalCursor);
    }
    void mouseEnter(const juce::MouseEvent&) override { updateMouseCursor(); }
    void mouseMove(const juce::MouseEvent&) override { updateMouseCursor(); }
    void mouseDrag(const juce::MouseEvent&) override { updateMouseCursor(); }
    void mouseDown(const juce::MouseEvent& event) override
    {
        const auto* target = find(event.position);
        if (target == nullptr) return;
        const auto id = target->id;
        if (event.mods.isRightButtonDown())
        {
            editor.processor.clearMidiLearn(id);
            editor.information.setText("MIDI LEARN | Assignment cleared.", juce::dontSendNotification);
        }
        else if (event.mods.isLeftButtonDown())
        {
            editor.processor.armMidiLearn(id);
            const auto* parameter = editor.processor.parameters.getParameter(id);
            if (simulantfx::sequencer::baseId(id) == "sequencerStepNudge" || id == "sequencerGateNudge")
                editor.information.setText("MIDI LEARN | Turn an absolute MIDI CC knob for "
                    + juce::String(id == "sequencerStepNudge" ? "STEPS" : "GATE") + " nudge.",
                    juce::dontSendNotification);
            else
                editor.information.setText("MIDI LEARN | Move a MIDI controller for " + (parameter != nullptr ? parameter->getName(64) : (id == "sequencerWaveform" ? juce::String("WAVEFORM") : juce::String("USER"))) + ".", juce::dontSendNotification);
        }
        refresh();
    }
    void paint(juce::Graphics& g) override
    {
        for (const auto& target : targets)
        {
            const auto colour = target.armed ? templateTheme::ink(*this, juce::Colour(0xffffd46a)) : templateTheme::ink(*this, juce::Colour(0xff69bfff));
            g.setColour(colour.withAlpha(target.cc >= 0 || target.armed ? 1.0f : 0.7f));
            if (target.circle) g.drawEllipse(target.bounds, 1.5f);
            else g.drawRoundedRectangle(target.bounds, 2.0f, 1.3f);
            if (target.cc >= 0)
            {
                const auto badge = juce::Rectangle<float>(22.0f, 12.0f).withCentre(
                    { target.bounds.getCentreX(), target.bounds.getBottom() - 3.0f });
                g.setColour(templateTheme::ink(*this, juce::Colour(0xff316b9f)));
                g.fillRoundedRectangle(badge, 3.0f);
                g.setColour(templateTheme::ink(*this, juce::Colour(0xffa8d8ff)));
                g.drawRoundedRectangle(badge, 3.0f, 0.8f);
                g.setColour(juce::Colours::white);
                g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
                g.drawText(juce::String(target.cc), badge.toNearestInt(), juce::Justification::centred, false);
            }
        }
    }
private:
    struct Target
    {
        juce::String id;
        juce::Rectangle<float> bounds;
        bool circle;
        int cc;
        bool armed;
        bool operator==(const Target& t) const { return id == t.id && bounds == t.bounds && circle == t.circle && cc == t.cc && armed == t.armed; }
    };
    const Target* find(juce::Point<float> point, bool includeBadge = true) const
    {
        for (auto it = targets.rbegin(); it != targets.rend(); ++it)
        {
            bool inside = it->bounds.contains(point);
            if (inside && it->circle)
            {
                const auto centre = it->bounds.getCentre();
                const auto dx = point.x - centre.x;
                const auto dy = point.y - centre.y;
                const auto radius = it->bounds.getWidth() * 0.5f;
                inside = dx * dx + dy * dy <= radius * radius;
            }
            if (inside || (includeBadge && it->cc >= 0
                && juce::Rectangle<float>(22.0f, 12.0f)
                    .withCentre({ it->bounds.getCentreX(),
                                  it->bounds.getBottom() - 3.0f })
                    .contains(point)))
                return &*it;
        }
        return nullptr;
    }
    SimulantAudioProcessorEditor& editor;
    std::vector<Target> targets;
};

void SimulantAudioProcessorEditor::setMidiLearnOpen(bool open)
{
    if (midiLearnOverlay == nullptr) return;
    midiLearnButton.setToggleState(open, juce::dontSendNotification);
    midiLearnOverlay->setVisible(open);
    if (open)
    {
        midiLearnOverlay->setBounds(content.getLocalBounds());
        midiLearnOverlay->toFront(false);
        // Keep the mode switch available above the full-panel overlay.
        midiLearnButton.toFront(false);
        midiLearnOverlay->refresh();
        information.setText("MIDI LEARN | Click a highlighted control, then move a MIDI CC controller. Right-click to clear.", juce::dontSendNotification);
    }
    else processor.cancelMidiLearn();
    // Refresh even if the pointer is stationary when entering/leaving Learn.
    updateMouseCursor();
}

SimulantAudioProcessorEditor::SimulantAudioProcessorEditor(SimulantAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    processor.serviceComponentTheme(true);
    const auto storedSettings = loadInterfaceSettings();
    const auto presetsDirectory = SimulantAudioProcessor::getPresetsDirectory();
    loadFavouritePresets();
    const auto storedPresetFile = processor.getCurrentPresetFile();
    const auto storedPresetFolder = storedPresetFile.getParentDirectory();
    if (storedPresetFile != juce::File()
        && (storedPresetFolder == presetsDirectory
            || storedPresetFolder.isAChildOf(presetsDirectory)))
    {
        currentPresetFile = storedPresetFile;
        selectedPresetFolder = storedPresetFolder;
    }

    const auto decodeSoftwareArtwork = [](const void* data, size_t size)
    {
        const auto decoded = juce::ImageFileFormat::loadFrom(data, size);
        if (!decoded.isValid()) return juce::Image();
        juce::Image software(decoded.getFormat(), decoded.getWidth(), decoded.getHeight(), true, juce::SoftwareImageType());
        juce::Graphics graphics(software);
        graphics.drawImageAt(decoded, 0, 0);
        return software;
    };
    const auto logo = decodeSoftwareArtwork(BinaryData::logo_png, static_cast<size_t>(BinaryData::logo_pngSize));
    if (logo.isValid())
    {
        auto drawable = std::make_unique<juce::DrawableImage>();
        drawable->setImage(logo);
        logoDrawable = std::move(drawable);
    }
    // PNG canvases may include transparent padding. Measure the visible logo once.
    if (const auto* drawableImage = dynamic_cast<const juce::DrawableImage*>(logoDrawable.get()))
    {
        const auto image = drawableImage->getImage();
        if (image.isValid())
        {
            int left = image.getWidth(), right = 0;
            int top = image.getHeight(), bottom = 0;
            for (int y = 0; y < image.getHeight(); ++y)
                for (int x = 0; x < image.getWidth(); ++x)
                    if (image.getPixelAt(x, y).getAlpha() != 0)
                    {
                        left = juce::jmin(left, x); right = juce::jmax(right, x + 1);
                        top = juce::jmin(top, y); bottom = juce::jmax(bottom, y + 1);
                    }
            if (right > left && bottom > top)
                logoVisibleFraction = { static_cast<float>(left) / static_cast<float>(image.getWidth()),
                    static_cast<float>(top) / static_cast<float>(image.getHeight()),
                    static_cast<float>(right - left) / static_cast<float>(image.getWidth()),
                    static_cast<float>(bottom - top) / static_cast<float>(image.getHeight()) };
        }
    }
#if defined(DCA_HAS_BACKGROUND_PNG) && DCA_HAS_BACKGROUND_PNG
    backgroundImage = decodeSoftwareArtwork(
        BinaryData::background_png, static_cast<size_t>(BinaryData::background_pngSize));
#elif defined(DCA_HAS_BACKGROUND_JPG) && DCA_HAS_BACKGROUND_JPG
    backgroundImage = decodeSoftwareArtwork(
        BinaryData::background_jpg, static_cast<size_t>(BinaryData::background_jpgSize));
#endif
    lookAndFeel.setThemePalette(processor.componentPalette());
    zoomLookAndFeel.setThemePalette(processor.componentPalette());
    lookAndFeel.setPopupBorderColourProvider([this] { return themeAccent(); });
    zoomLookAndFeel.setPopupBorderColourProvider([this] { return themeAccent(); });
    setLookAndFeel(&lookAndFeel);
    addAndMakeVisible(content);
    content.addMouseListener(this, true);
    content.setInterceptsMouseClicks(false, true);

    logoHitArea.setName("Zoom");
    logoHitArea.setTooltip("Choose the interface zoom percentage");
    logoHitArea.setInterceptsMouseClicks(true, false);
    logoHitArea.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    content.addAndMakeVisible(logoHitArea);

    versionLabel.setText("v" + juce::String(JucePlugin_VersionString),
                         juce::dontSendNotification);
    versionLabel.setJustificationType(juce::Justification::centred);
    versionLabel.setColour(juce::Label::textColourId, knobIndicatorColour);
    versionLabel.setFont(juce::Font(juce::FontOptions(8.5f,
                                                     juce::Font::bold)));
    content.addAndMakeVisible(versionLabel);

    mixDial = addDial(
        "mix", "MIX",
        "Blend dry and processed audio.");
    mixDial->slider.setCentreDetent(50.0);
    mixDial->slider.setDoubleClickReturnValue(true, 50.0);
    mixDial->slider.textFromValueFunction = [](double value)
    {
        const double signedValue = 2.0 * value - 100.0;
        return juce::String(signedValue, 1) + "%";
    };
    mixDial->slider.valueFromTextFunction = [](const juce::String& text)
    { return juce::jlimit(0.0, 100.0, 50.0 + 0.5 * static_cast<double>(text.getFloatValue())); };
    mixDial->slider.updateText();
    outputDial = addDial(
        "output", "OUT",
        "Adjust the final output level. 0 dB is unity gain.");
    outputDial->slider.setCentreDetent(0.0);
    outputDial->slider.setDoubleClickReturnValue(true, 0.0);
    themeDial = addDial(
        "", "THEME",
        "Fade from artwork to the selected theme gradient.",
        false);
    themeDial->label.setJustificationType(juce::Justification::centred);
    themeDial->slider.setRange(0.0, 100.0, 0.1);
    themeDial->slider.setValue(processor.componentPalette().themePercent.value_or(50.0),
                               juce::dontSendNotification);
    themeDial->slider.setDoubleClickReturnValue(true, 50.0);
    themeDial->slider.onInitReset = [this]
    {
        themeDial->slider.setValue(50.0, juce::sendNotificationSync);
    };
    themeDial->slider.setTextBoxStyle(
        juce::Slider::NoTextBox, false, 0, 0);
    themeDial->slider.getProperties().set("afterglowTopBarKnob", true);
    themeDial->slider.onValueChange = [this]
    {
        auto& theme = processor.componentPalette();
        const bool pendingExternalRefresh = observedThemeRevision != processor.componentThemeRevision();
        const auto value = themeDial->slider.getValue();
        if (theme.themePercent != value)
        {
            theme.themePercent = value;
            processor.componentThemeChanged();
        }
        if (pendingExternalRefresh)
        {
            refreshComponentTheme();
            if (componentThemeEditor != nullptr) componentThemeEditor->refresh(true);
        }
        else
            observedThemeRevision = processor.componentThemeRevision();
        information.setText(
            "THEME | Fade from artwork to the selected theme gradient.",
            juce::dontSendNotification);
        repaint();
        if (sequencerPanel != nullptr) sequencerPanel->repaint();
    };

    componentThemeEditor = std::make_unique<templateTheme::ComponentThemeEditor>(*this,
        processor.componentPalette(), processor.componentThemeFile(), processor.componentThemeSettings(),
        [this] { processor.componentThemeChanged(); refreshComponentTheme(); },
        [this](const juce::String& message) { information.setText(message, juce::dontSendNotification); },
        [this](bool visible) { componentThemeButton.setToggleState(visible, juce::dontSendNotification); });
    componentThemeButton.setName("Theme Editor");
    componentThemeButton.setTooltip("Customise and share the component colour palette");
    componentThemeButton.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    componentThemeButton.getProperties().set("themeGearIcon", true);
    componentThemeButton.getProperties().set("yellowActive", true);
    componentThemeButton.getProperties().set("activeColour", presetAccentColour.toString());
    componentThemeButton.setClickingTogglesState(false);
    componentThemeButton.onClick = [this]
    {
        componentThemeEditor->setZoomScale(juce::jmin(static_cast<float>(getWidth()) / designWidth,
            static_cast<float>(getHeight()) / activeDesignHeight()));
        componentThemeEditor->show(!componentThemeEditor->isVisible());
    };
    content.addAndMakeVisible(componentThemeButton);

    browserMixDial = addDial(
        "mix", "MIX",
        "Adjust the main Mix level while the preset browser is open.");
    browserMixDial->parameterId.clear();
    browserMixDial->slider.onSavedStateReset = [this]
    {
        const auto saved = processor.getSavedParameterValue("mix");
        if (! saved.has_value()) return false;
        browserMixDial->slider.setValue(*saved, juce::sendNotificationSync);
        return true;
    };
    browserMixDial->label.parameterIdProvider = {};
    browserMixDial->label.setInterceptsMouseClicks(true, false);
    browserMixDial->slider.setTextBoxStyle(
        juce::Slider::NoTextBox, false, 0, 0);
    browserMixDial->slider.getProperties().set("afterglowTopBarKnob", true);
    browserMixDial->slider.setCentreDetent(50.0);
    browserMixDial->slider.setDoubleClickReturnValue(true, 50.0);
    browserMixDial->slider.textFromValueFunction = [](double value)
    {
        const double signedValue = 2.0 * value - 100.0;
        return juce::String(signedValue, 1) + "%";
    };
    browserMixDial->slider.valueFromTextFunction = [](const juce::String& text)
    { return juce::jlimit(0.0, 100.0, 50.0 + 0.5 * static_cast<double>(text.getFloatValue())); };
    browserMixDial->slider.updateText();
    browserMixDial->slider.setVisible(false);
    browserMixDial->label.setVisible(false);

    for (std::size_t i = 0; i < simulantfx::modules::count; ++i)
    {
        const auto& module = simulantfx::modules::info[i];
        auto& selector = moduleSelectors[i];
        auto& power = modulePowerButtons[i];
        selector.setName(module.name);
        selector.setButtonText(module.name);
        selector.setTooltip(module.description);
        selector.setClickingTogglesState(false);
        selector.getProperties().set("standardTextButton", true);
        selector.getProperties().set("yellowActive", true);
        selector.getProperties().set("leftTextInset", module.powerParameter != nullptr ? 16 : 0);
        selector.onClick = [this, i] { selectModule(i); };
        content.addAndMakeVisible(selector);

        if (module.powerParameter != nullptr)
        {
            power.setName(module.name);
            power.setTooltip(module.description);
            power.setClickingTogglesState(true);
            power.getProperties().set("statusLedOnly", true);
            power.getProperties().set("embeddedStatusLed", true);
            power.getProperties().set("activeColour", juce::Colour(0xffffad42).toString());
            power.getProperties().set("midiLearnId", module.powerParameter);
            power.getProperties().set("envDragId", module.powerParameter);
            content.addAndMakeVisible(power);
            modulePowerAttachments[i] = std::make_unique<
                juce::AudioProcessorValueTreeState::ButtonAttachment>(
                    processor.parameters, module.powerParameter, power);

        }

        // Every module owns a separate contextual panel for its future controls.
        modulePanels[i].setInterceptsMouseClicks(false, true);
        content.addChildComponent(modulePanels[i]);
    }
    auto& tapePanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::tape)];
    for (std::size_t i = 0; i < tapeDials.size(); ++i)
    {
        const auto& info = simulantfx::tape::parameters[i];
        auto* dial = addDial(info.id, info.label, info.help);
        tapeDials[i] = dial;
        tapePanel.addAndMakeVisible(dial->slider);
        tapePanel.addAndMakeVisible(dial->label);
        // Keep the full parameter name (not the abbreviated heading) in help.
        dial->slider.setName(info.name);
        dial->label.setName(info.name);
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            dial->slider.textFromValueFunction = [parameter](double value)
            {
                return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
            };
            dial->slider.valueFromTextFunction = [parameter](const juce::String& text)
            {
                return static_cast<double>(parameter->convertFrom0to1(parameter->getValueForText(text)));
            };
            dial->slider.updateText();
        }
        if (info.minimum < 0.0f && info.maximum > 0.0f)
            dial->slider.setCentreDetent(0.0);
    }
    auto& vinylPanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::vinyl)];
    for (std::size_t i = 0; i < vinylDials.size(); ++i)
    {
        if (i == simulantfx::vinyl::rpm)
            continue;
        const auto& info = simulantfx::vinyl::parameters[i];
        auto* dial = addDial(info.id, info.label, info.help);
        vinylDials[i] = dial;
        vinylPanel.addAndMakeVisible(dial->slider);
        vinylPanel.addAndMakeVisible(dial->label);
        // Keep the full parameter name (not the abbreviated heading) in help.
        dial->slider.setName(info.name);
        dial->label.setName(info.name);
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            dial->slider.textFromValueFunction = [parameter](double value)
            {
                return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
            };
            dial->slider.valueFromTextFunction = [parameter](const juce::String& text)
            {
                return static_cast<double>(parameter->convertFrom0to1(parameter->getValueForText(text)));
            };
            dial->slider.updateText();
        }
        if (info.minimum < 0.0f && info.maximum > 0.0f)
            dial->slider.setCentreDetent(0.0);
    }
    const auto vinylDustColour = tempoSyncLedColour;
    const auto vinylScratchColour = juce::Colour(0xffd17b5b);
    const auto vinylSkipColour = juce::Colour(0xffb78cff);
    vinylDials[simulantfx::vinyl::dust]->slider.setColour(juce::Slider::rotarySliderFillColourId, vinylDustColour);
    vinylDials[simulantfx::vinyl::scratch]->slider.setColour(juce::Slider::rotarySliderFillColourId, vinylScratchColour);
    vinylDials[simulantfx::vinyl::skip]->slider.setColour(juce::Slider::rotarySliderFillColourId, vinylSkipColour);
    auto& vhsPanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::vhs)];
    for (std::size_t i = 0; i < vhsDials.size(); ++i)
    {
        if (std::find(vhsRadioControls.begin(), vhsRadioControls.end(), i) != vhsRadioControls.end())
            continue;
        const auto& info = simulantfx::vhs::parameters[i];
        auto* dial = addDial(info.id,
            i == simulantfx::vhs::bandwidth ? "BAND" : info.label, info.help);
        vhsDials[i] = dial;
        vhsPanel.addAndMakeVisible(dial->slider);
        vhsPanel.addAndMakeVisible(dial->label);
        // Keep the full parameter name (not the abbreviated heading) in help.
        dial->slider.setName(info.name);
        dial->label.setName(info.name);
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            dial->slider.textFromValueFunction = [parameter](double value)
            {
                return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
            };
            dial->slider.valueFromTextFunction = [parameter](const juce::String& text)
            {
                return static_cast<double>(parameter->convertFrom0to1(parameter->getValueForText(text)));
            };
            dial->slider.updateText();
        }
        if (info.minimum < 0.0f && info.maximum > 0.0f)
            dial->slider.setCentreDetent(0.0);
    }
    // Match the actual VHS dropout-depth trace, independently of target heading colour.
    vhsDials[simulantfx::vhs::dropout]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, mediaDropoutColour);
    // Share the approved Dusk radio renderer and real parameter bindings.
    // Choice values need not start at zero (ECHO HEADS runs from 1 to 3).
    const auto configureRadioGroup = [this](ParameterRadioGroup& group, const auto& info,
                                            juce::Component& panel, int groupId)
    {
        const juce::String id(info.id);
        group.heading.setText(info.label, juce::dontSendNotification);
        group.heading.setName(info.name);
        group.heading.setTooltip(info.help);
        dca::compactRadio::configureHeading(group.heading);
        group.heading.dragHandleRight = false;
        group.heading.setInterceptsMouseClicks(true, false);
        group.heading.parameterIdProvider = [id] { return id; };
        panel.addAndMakeVisible(group.heading);
        const int first = static_cast<int>(info.minimum);
        const int options = static_cast<int>(info.maximum) - first + 1;
        jassert(options == 2 || options == 3);
        for (int option = 0; option < options; ++option)
        {
            const int value = first + option;
            auto& button = group.options[static_cast<std::size_t>(option)];
            if (auto* parameter = processor.parameters.getParameter(id))
                button.setButtonText(parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0).toUpperCase());
            button.setName(info.name);
            button.setTooltip(info.help);
            button.setClickingTogglesState(false);
            button.setRadioGroupId(groupId, juce::dontSendNotification);
            dca::compactRadio::configure(button);
            button.getProperties().set("midiLearnId", id);
            button.onClick = [this, id, value]
            {
                if (auto* parameter = processor.parameters.getParameter(id))
                    if (parameter->convertFrom0to1(parameter->getValue()) != static_cast<float>(value))
                        setParameterActualValue(parameter, static_cast<float>(value));
                updateParameterRadioGroups();
            };
            panel.addAndMakeVisible(button);
        }
    };
    for (std::size_t i = 0; i < vhsRadioGroups.size(); ++i)
    {
        configureRadioGroup(vhsRadioGroups[i], simulantfx::vhs::parameters[vhsRadioControls[i]],
                            vhsPanel, 1300 + static_cast<int>(i));
        vhsRadioGroups[i].heading.getProperties().set("compactRadioMarkerSpace", true);
    }
    configureRadioGroup(vinylRpmRadioGroup, simulantfx::vinyl::parameters[simulantfx::vinyl::rpm],
                        vinylPanel, 1303);
    configureRadioGroup(echoHeadsRadioGroup, simulantfx::echo::parameters[simulantfx::echo::heads],
                        modulePanels[simulantfx::modules::index(simulantfx::modules::Id::echo)], 1304);
    echoHeadsRadioGroup.heading.getProperties().set("compactRadioMarkerSpace", true);
    echoHeadsRadioGroup.options[0].setColour(juce::ToggleButton::textColourId, juce::Colour(0xff65cbb9));
    echoHeadsRadioGroup.options[1].setColour(juce::ToggleButton::textColourId, tempoSyncLedColour);
    echoHeadsRadioGroup.options[2].setColour(juce::ToggleButton::textColourId, juce::Colour(0xff9b79d1));
    configureRadioGroup(playbackDirectionGroup, simulantfx::creative::parameters[simulantfx::creative::direction],
                        modulePanels[simulantfx::modules::index(simulantfx::modules::Id::playback)], 1305);
    const auto configureSync = [this](juce::ToggleButton& button, const auto& info, juce::Component& panel)
    {
        const juce::String id(info.id);
        button.setButtonText("SYNC");
        button.setName(info.name);
        button.setTooltip(info.help);
        button.setClickingTogglesState(false);
        button.setColour(juce::ToggleButton::textColourId, knobLabelColour);
        button.getProperties().set("activeColour", tempoSyncLedColour.toString());
        button.getProperties().set("sequencerLabelStyle", true);
        button.getProperties().set("midiLearnId", id);
        button.onClick = [this, id]
        {
            if (auto* p = processor.parameters.getParameter(id))
                setParameterActualValue(p, p->convertFrom0to1(p->getValue()) >= .5f ? 0.0f : 1.0f);
            updateContextualTimingControls();
        };
        panel.addAndMakeVisible(button);
    };
    configureSync(echoSyncButton, simulantfx::echo::parameters[simulantfx::echo::sync],
                  modulePanels[simulantfx::modules::index(simulantfx::modules::Id::echo)]);
    configureSync(playbackSyncButton, simulantfx::creative::parameters[simulantfx::creative::timing],
                  modulePanels[simulantfx::modules::index(simulantfx::modules::Id::playback)]);
    updateParameterRadioGroups();
    auto& motionPanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::motion)];
    for (std::size_t i = 0; i < motionDials.size(); ++i)
    {
        const auto& info = simulantfx::motion::parameters[i];
        auto* dial = addDial(info.id, info.label, info.help);
        motionDials[i] = dial;
        motionPanel.addAndMakeVisible(dial->slider);
        motionPanel.addAndMakeVisible(dial->label);
        // Keep the full parameter name (not the abbreviated heading) in help.
        dial->slider.setName(info.name);
        dial->label.setName(info.name);
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            dial->slider.textFromValueFunction = [parameter](double value)
            {
                return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
            };
            dial->slider.valueFromTextFunction = [parameter](const juce::String& text)
            {
                return static_cast<double>(parameter->convertFrom0to1(parameter->getValueForText(text)));
            };
            dial->slider.updateText();
        }
        if (info.minimum < 0.0f && info.maximum > 0.0f)
            dial->slider.setCentreDetent(0.0);
    }
    auto& wearPanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::wear)];
    for (std::size_t i = 0; i < wearDials.size(); ++i)
    {
        const auto& info = simulantfx::wear::parameters[i];
        auto* dial = addDial(info.id, info.label, info.help);
        wearDials[i] = dial;
        wearPanel.addAndMakeVisible(dial->slider);
        wearPanel.addAndMakeVisible(dial->label);
        // Keep the full parameter name (not the abbreviated heading) in help.
        dial->slider.setName(info.name);
        dial->label.setName(info.name);
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            dial->slider.textFromValueFunction = [parameter](double value)
            {
                return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
            };
            dial->slider.valueFromTextFunction = [parameter](const juce::String& text)
            {
                return static_cast<double>(parameter->convertFrom0to1(parameter->getValueForText(text)));
            };
            dial->slider.updateText();
        }
        if (info.minimum < 0.0f && info.maximum > 0.0f)
            dial->slider.setCentreDetent(0.0);
    }
    auto& noisePanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::noise)];
    for (std::size_t i = 0; i < noiseDials.size(); ++i)
    {
        const auto& info = simulantfx::noise::parameters[i];
        auto* dial = addDial(info.id, info.label, info.help);
        noiseDials[i] = dial;
        noisePanel.addAndMakeVisible(dial->slider);
        noisePanel.addAndMakeVisible(dial->label);
        // Keep the full parameter name (not the abbreviated heading) in help.
        dial->slider.setName(info.name);
        dial->label.setName(info.name);
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            dial->slider.textFromValueFunction = [parameter](double value)
            {
                return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
            };
            dial->slider.valueFromTextFunction = [parameter](const juce::String& text)
            {
                return static_cast<double>(parameter->convertFrom0to1(parameter->getValueForText(text)));
            };
            dial->slider.updateText();
        }
        if (info.minimum < 0.0f && info.maximum > 0.0f)
            dial->slider.setCentreDetent(0.0);
    }
    auto& digitalPanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::digital)];
    for (std::size_t i = 0; i < digitalDials.size(); ++i)
    {
        const auto& info = simulantfx::digital::parameters[i];
        auto* dial = addDial(info.id, info.label, info.help);
        digitalDials[i] = dial;
        digitalPanel.addAndMakeVisible(dial->slider);
        digitalPanel.addAndMakeVisible(dial->label);
        // Keep the full parameter name (not the abbreviated heading) in help.
        dial->slider.setName(info.name);
        dial->label.setName(info.name);
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            dial->slider.textFromValueFunction = [parameter](double value)
            {
                return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
            };
            dial->slider.valueFromTextFunction = [parameter](const juce::String& text)
            {
                return static_cast<double>(parameter->convertFrom0to1(parameter->getValueForText(text)));
            };
            dial->slider.updateText();
        }
        if (info.minimum < 0.0f && info.maximum > 0.0f)
            dial->slider.setCentreDetent(0.0);
    }
    // HOLD and RATE both shape the green sample-and-hold trace in the DIGITAL header,
    // while ERROR matches the red error indicator.
    digitalDials[simulantfx::digital::hold]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, tempoSyncLedColour);
    digitalDials[simulantfx::digital::rate]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, tempoSyncLedColour);
    digitalDials[simulantfx::digital::error]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, mediaDropoutColour);
    auto& tonePanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::tone)];
    for (std::size_t i = 0; i < toneDials.size(); ++i)
    {
        const auto& info = simulantfx::tone::parameters[i];
        auto* dial = addDial(info.id, i == simulantfx::tone::lowcut ? "LO CUT" :
            i == simulantfx::tone::highcut ? "HI CUT" : info.label, info.help);
        toneDials[i] = dial;
        tonePanel.addAndMakeVisible(dial->slider);
        tonePanel.addAndMakeVisible(dial->label);
        // Keep the full parameter name (not the abbreviated heading) in help.
        dial->slider.setName(info.name);
        dial->label.setName(info.name);
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            dial->slider.textFromValueFunction = [parameter](double value)
            {
                return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
            };
            dial->slider.valueFromTextFunction = [parameter](const juce::String& text)
            {
                return static_cast<double>(parameter->convertFrom0to1(parameter->getValueForText(text)));
            };
            dial->slider.updateText();
        }
        if (info.minimum < 0.0f && info.maximum > 0.0f)
            dial->slider.setCentreDetent(0.0);
    }
    auto& dynamicsPanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::dynamics)];
    for (std::size_t i = 0; i < dynamicsDials.size(); ++i)
    {
        const auto& info = simulantfx::dynamics::parameters[i];
        auto* dial = addDial(info.id, info.label, info.help);
        dynamicsDials[i] = dial;
        dynamicsPanel.addAndMakeVisible(dial->slider);
        dynamicsPanel.addAndMakeVisible(dial->label);
        // Keep the full parameter name (not the abbreviated heading) in help.
        dial->slider.setName(info.name);
        dial->label.setName(info.name);
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            dial->slider.textFromValueFunction = [parameter](double value)
            {
                return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
            };
            dial->slider.valueFromTextFunction = [parameter](const juce::String& text)
            {
                return static_cast<double>(parameter->convertFrom0to1(parameter->getValueForText(text)));
            };
            dial->slider.updateText();
        }
        if (info.minimum < 0.0f && info.maximum > 0.0f)
            dial->slider.setCentreDetent(0.0);
    }
    auto& spacePanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::space)];
    for (std::size_t i = 0; i < spaceDials.size(); ++i)
    {
        const auto& info = simulantfx::space::parameters[i];
        auto* dial = addDial(info.id, info.label, info.help);
        spaceDials[i] = dial;
        spacePanel.addAndMakeVisible(dial->slider);
        spacePanel.addAndMakeVisible(dial->label);
        // Keep the full parameter name (not the abbreviated heading) in help.
        dial->slider.setName(info.name);
        dial->label.setName(info.name);
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            dial->slider.textFromValueFunction = [parameter](double value)
            {
                return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
            };
            dial->slider.valueFromTextFunction = [parameter](const juce::String& text)
            {
                return static_cast<double>(parameter->convertFrom0to1(parameter->getValueForText(text)));
            };
            dial->slider.updateText();
        }
        if (info.minimum < 0.0f && info.maximum > 0.0f)
            dial->slider.setCentreDetent(0.0);
    }
    // SPACE rotary accents match the acoustic response legend.
    spaceDials[simulantfx::space::predelay]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, juce::Colour(0xff9aa2ad));
    spaceDials[simulantfx::space::early]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, spaceEarlyColour);
    spaceDials[simulantfx::space::decay]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, linkLedColour);
    spaceDials[simulantfx::space::spring]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, mediaDropoutColour);
    auto& echoPanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::echo)];
    for (std::size_t i = 0; i < echoDials.size(); ++i)
    {
        if (i == simulantfx::echo::heads || i == simulantfx::echo::sync)
            continue;
        const auto& info = simulantfx::echo::parameters[i];
        auto* dial = addDial(info.id,
            i == simulantfx::echo::feedback ? "FDBK" : info.label, info.help);
        echoDials[i] = dial;
        echoPanel.addAndMakeVisible(dial->slider);
        echoPanel.addAndMakeVisible(dial->label);
        // Keep the full parameter name (not the abbreviated heading) in help.
        dial->slider.setName(info.name);
        dial->label.setName(info.name);
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            dial->slider.textFromValueFunction = [parameter](double value)
            {
                return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
            };
            dial->slider.valueFromTextFunction = [parameter](const juce::String& text)
            {
                return static_cast<double>(parameter->convertFrom0to1(parameter->getValueForText(text)));
            };
            dial->slider.updateText();
        }
        if (info.minimum < 0.0f && info.maximum > 0.0f)
            dial->slider.setCentreDetent(0.0);
    }
    // Match ECHO control accents to the display: TIME orange, FDBK red.
    echoDials[simulantfx::echo::time]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, linkLedColour);
    echoDials[simulantfx::echo::division]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, linkLedColour);
    echoDials[simulantfx::echo::feedback]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, mediaDropoutColour);
    // Match DYNAMICS CEILING to the red limiter line in the display.
    dynamicsDials[simulantfx::dynamics::ceiling]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, mediaDropoutColour);
    transportPanel = std::make_unique<SimulantTransportPanel>(processor.transport, lookAndFeel, [this](const juce::String& id) { return processor.getSavedParameterValue(id); });
    modulePanels[simulantfx::modules::index(simulantfx::modules::Id::transport)].addAndMakeVisible(*transportPanel);
    auto& creativePanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::playback)];
    const auto configurePlaybackAction = [this, &creativePanel](juce::ToggleButton& button, const char* name, const char* help, unsigned action)
    {
        button.setButtonText(name); button.setName(name); button.setTooltip(help);
        button.setClickingTogglesState(false);
        button.getProperties().set("standardTextButton", true);
        button.onClick = [this, action] { processor.requestPlaybackAction(action); };
        creativePanel.addAndMakeVisible(button);
    };
    configurePlaybackAction(playbackCaptureButton, "CAPTURE", "Record a fresh audio window from the trigger point; follows QUANTISE.", simulantfx::creative::captureAction);
    configurePlaybackAction(playbackRetrigButton, "RETRIG", "Restart the captured segment without replacing its audio; follows QUANTISE.", simulantfx::creative::retrigAction);
    for (std::size_t i = 0; i < creativeDials.size(); ++i)
    {
        if (i == simulantfx::creative::timing || i == simulantfx::creative::direction) continue;
        const auto& info = simulantfx::creative::parameters[i];
        // Both timing modes keep the same visible LENGTH heading; the
        // actual parameter ID, full tooltip and saved value remain distinct.
        auto* dial = addDial(info.id,
            i == simulantfx::creative::division ? "LENGTH" : info.label, info.help);
        creativeDials[i] = dial;
        creativePanel.addAndMakeVisible(dial->slider);
        creativePanel.addAndMakeVisible(dial->label);
        // Keep the full parameter name (not the abbreviated heading) in help.
        dial->slider.setName(info.name);
        dial->label.setName(info.name);
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            dial->slider.textFromValueFunction = [parameter](double value)
            {
                return parameter->getText(parameter->convertTo0to1(static_cast<float>(value)), 0);
            };
            dial->slider.valueFromTextFunction = [parameter](const juce::String& text)
            {
                return static_cast<double>(parameter->convertFrom0to1(parameter->getValueForText(text)));
            };
            dial->slider.updateText();
        }
        if (info.minimum < 0.0f && info.maximum > 0.0f)
            dial->slider.setCentreDetent(0.0);
    }
    // PLAYBACK colours follow the zone, playhead and crossfade diagram.
    creativeDials[simulantfx::creative::length]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, linkLedColour);
    creativeDials[simulantfx::creative::division]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, linkLedColour);
    creativeDials[simulantfx::creative::speed]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, tempoSyncLedColour);
    creativeDials[simulantfx::creative::fade]->slider.setColour(
        juce::Slider::rotarySliderFillColourId, mediaDropoutColour);
    updateContextualTimingControls();
    auto& routingPanel = modulePanels[simulantfx::modules::index(simulantfx::modules::Id::routing)];
    const auto configureRouteButton = [&routingPanel](juce::ToggleButton& button)
    {
        button.setClickingTogglesState(false);
        button.getProperties().set("standardTextButton", true);
        button.getProperties().set("yellowActive", true);
        routingPanel.addAndMakeVisible(button);
    };
    for (std::size_t i = 0; i < routingSlots.size(); ++i)
    {
        configureRouteButton(routingSlots[i]);
        routingSlots[i].onClick = [this, i]
        {
            routingSelection = processor.getRoutingOrder()[i];
            updateRoutingControls();
        };
        routingSlots[i].onOrderDrag=[this,i](const juce::MouseEvent& event,bool firstMove)
        { moveRoutingDrag(event,i,firstMove); };
        routingSlots[i].onOrderDrop=[this](const juce::MouseEvent& event)
        { finishRoutingDrag(event); };
    }
    configureRouteButton(routingReset);
    configureRouteButton(routingMainButton);
    for(auto* button:{&routingSerial,&routingParallelButton})
    {
        dca::compactRadio::configure(*button);
        button->setClickingTogglesState(false);
        routingPanel.addAndMakeVisible(*button);
    }
    routingSerial.setButtonText("SERIAL");
    routingParallelButton.setButtonText("PARALLEL");
    routingMainButton.setButtonText("MAIN");
    routingSerial.setName("SERIAL");
    routingParallelButton.setName("PARALLEL");
    routingSerial.setTooltip("Each output contains its own effect plus the preceding effects. MAIN carries the complete chain.");
    routingParallelButton.setTooltip("Each effect receives the original input independently. MAIN mixes the active branches; individual outputs work even with MAIN off.");
    routingDiagram.setInterceptsMouseClicks(false,false);
    routingPanel.addAndMakeVisible(routingDiagram);
    routingMainButton.setTooltip("Enable the main stereo output. Turn off when monitoring only individual outputs.");
    const auto setRoutingBool=[this](const char* id,bool value)
    {
        if(auto* p=processor.parameters.getParameter(id))
        {
            p->beginChangeGesture(); p->setValueNotifyingHost(value?1.0f:0.0f); p->endChangeGesture();
        }
        updateRoutingControls();
    };
    routingSerial.onClick=[setRoutingBool]{setRoutingBool("routing_parallel",false);};
    routingParallelButton.onClick=[setRoutingBool]{setRoutingBool("routing_parallel",true);};
    routingMainButton.onClick=[this,setRoutingBool]{setRoutingBool("routing_main",!routingMainButton.getToggleState());};
    // Use the same compact radio renderer as TAPESTOP MODE and the
    // exact compact sequencer rotary/value styling, not native controls.
    dca::compactRadio::configureHeading(routingSCLabel);
    routingSCLabel.setText("SIDECHAIN",juce::dontSendNotification);
    routingSCLabel.setJustificationType(juce::Justification::centred);
    routingPanel.addAndMakeVisible(routingSCLabel);
    for(std::size_t i=0;i<routingSCOptions.size();++i)
    {
        auto& button=routingSCOptions[i];
        dca::compactRadio::configure(button);
        button.setClickingTogglesState(false);
        button.setName("Sidechain Mode");
        button.onClick=[this,i]
        {
            const int value=routingSCOptionValues[i];
            if(value<0 || routingSCBound>=simulantfx::routing::count) return;
            if(auto* parameter=processor.parameters.getParameter(processor.sidechainParameterId(routingSCBound,"mode")))
                if(parameter->convertFrom0to1(parameter->getValue())!=static_cast<float>(value))
                    setParameterActualValue(parameter,static_cast<float>(value));
            updateRoutingControls();
        };
        routingPanel.addChildComponent(button);
    }
    const std::array<const char*,4> names{{"THRESHOLD","AMOUNT","ATTACK","RELEASE"}};
    for(std::size_t i=0;i<routingSCSliders.size();++i)
    {
        auto& slider=routingSCSliders[i];
        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow,false,72,18);
        slider.setMouseDragSensitivity(80);
        slider.setColour(juce::Slider::rotarySliderFillColourId,knobIndicatorColour);
        slider.setColour(juce::Slider::textBoxTextColourId,knobValueColour);
        slider.setColour(juce::Slider::textBoxBackgroundColourId,juce::Colours::transparentBlack);
        slider.setColour(juce::Slider::textBoxOutlineColourId,juce::Colours::transparentBlack);
        slider.setName(names[i]); slider.setTooltip(juce::String("Sidechain ")+names[i]);
        routingPanel.addAndMakeVisible(slider);
        auto& label=routingSCLabels[i];
        label.setText(i==0?"THRESH":names[i],juce::dontSendNotification);
        label.setFont(juce::Font(juce::FontOptions(10.5f,juce::Font::bold)));
        label.setColour(juce::Label::textColourId,knobLabelColour);
        label.setBorderSize(juce::BorderSize<int>(0));
        label.setJustificationType(juce::Justification::centred);
        routingPanel.addAndMakeVisible(label);
    }
    routingReset.setButtonText("RESET ORDER");
    routingReset.setName("Reset Order");
    routingReset.setTooltip("Restore the factory serial signal chain without changing effect settings.");
    routingReset.onClick = [this]
    {
        processor.setRoutingOrder(simulantfx::routing::factoryOrder);
        updateRoutingControls();
    };
    updateRoutingControls();
    selectedModule = juce::jmin(processor.editorSelectedModule.load(), simulantfx::modules::count - 1);
    updateModuleVisibility();

    const auto trackLockedMix = [this](Dial& dial)
    {
        const auto existing = dial.slider.onValueChange;
        dial.slider.onValueChange = [this, &dial, existing]
        {
            if (existing != nullptr)
                existing();
            if (mixLockButton.getToggleState() && ! restoringLockedMix)
                lockedMixValue = dial.slider.getValue();
        };
    };
    trackLockedMix(*mixDial);
    trackLockedMix(*browserMixDial);
    mixLockButton.setClickingTogglesState(true);
    mixLockButton.setName("Mix Lock");
    mixLockButton.getProperties().set("mixLockIcon", true);
    mixLockButton.getProperties().set(
        "activeColour", knobIndicatorColour.toString());
    mixLockButton.setTooltip(
        "Lock the current Mix level so loading presets cannot change it");
    mixLockButton.onClick = [this]
    {
        if (mixLockButton.getToggleState() && mixDial != nullptr)
            lockedMixValue = mixDial->slider.getValue();
        information.setText(
            mixLockButton.getToggleState()
                ? "MIX LOCK: ON | Presets retain the current Mix level."
                : "MIX LOCK: OFF | Presets can load their saved Mix level.",
            juce::dontSendNotification);
    };
    content.addAndMakeVisible(mixLockButton);

    bypassButton.getProperties().set("midiLearnId", "bypass");
    bypassButton.setName("Power");
    bypassButton.setTooltip("Switch Simulant processing on or off");
    bypassButton.getProperties().set("ledOnly", true);
    bypassButton.getProperties().set("ledDiameter", 24.0f);
    bypassButton.getProperties().set(
        "activeColour", powerLedColour.toString());
    content.addAndMakeVisible(bypassButton);
    if (auto* parameter = processor.parameters.getParameter("bypass"))
        bypassAttachment = std::make_unique<juce::ParameterAttachment>(
            *parameter,
            [this](float value)
            {
                bypassButton.setToggleState(
                    value < 0.5f, juce::dontSendNotification);
            });
    bypassButton.onClick = [this]
    {
        // The host parameter is Bypass, while the UI presents Power.
        if (auto* parameter = processor.parameters.getParameter("bypass"))
        {
            parameter->beginChangeGesture();
            parameter->setValueNotifyingHost(
                bypassButton.getToggleState() ? 0.0f : 1.0f);
            parameter->endChangeGesture();
        }
    };
    if (bypassAttachment != nullptr)
        bypassAttachment->sendInitialUpdate();

    presetBrowserButton.setName("Preset Browser");
    presetBrowserButton.setTooltip("Open or close the preset browser");
    presetBrowserButton.getProperties().set("listIcon", true);
    presetBrowserButton.getProperties().set("yellowActive", true);
    presetBrowserButton.getProperties().set(
        "activeColour", presetAccentColour.toString());
    presetBrowserButton.setClickingTogglesState(true);
    presetBrowserButton.onClick = [this]
    {
        setPresetBrowserOpen(presetBrowserButton.getToggleState());
    };
    content.addAndMakeVisible(presetBrowserButton);

    const auto configurePresetStepButton = [this](
        juce::ToggleButton& button, int direction,
        const juce::String& description)
    {
        button.setName(description);
        button.setTooltip(description);
        button.getProperties().set("presetArrowDirection", direction);
        button.setClickingTogglesState(false);
        content.addAndMakeVisible(button);
    };
    configurePresetStepButton(previousPresetButton, -1, "Previous preset");
    configurePresetStepButton(nextPresetButton, 1, "Next preset");
    previousPresetButton.onClick = [this] { stepPreset(-1); };
    nextPresetButton.onClick = [this] { stepPreset(1); };

    currentPresetLabel.setJustificationType(juce::Justification::centred);
    currentPresetLabel.setColour(juce::Label::backgroundColourId,
                                 juce::Colour(0xff14181d));
    currentPresetLabel.setColour(juce::Label::outlineColourId,
                                 knobTrackColour);
    currentPresetLabel.setColour(juce::Label::textColourId,
                                 knobValueColour);
    currentPresetLabel.setFont(juce::Font(
        juce::FontOptions(10.0f, juce::Font::bold)));
    currentPresetLabel.setMinimumHorizontalScale(0.68f);
    currentPresetLabel.setInterceptsMouseClicks(true, false);
    currentPresetLabel.setName("Current Preset");
    currentPresetLabel.onStep = [this](int direction) { stepPreset(direction); };
    currentPresetLabel.onShowMenu = [this] { showPresetQuickMenu(); };
    content.addAndMakeVisible(currentPresetLabel);

    const auto configureBrowserHeading = [this](
        juce::Label& label, const juce::String& text)
    {
        label.setText(text, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centredLeft);
        label.setColour(juce::Label::textColourId, knobLabelColour);
        label.setFont(juce::Font(juce::FontOptions(
            9.5f, juce::Font::bold)));
        content.addChildComponent(label);
    };
    configureBrowserHeading(presetFolderLabel, "FOLDERS");
    configureBrowserHeading(presetListLabel, "PRESETS");
    presetFolderTree.setRootItemVisible(false);
    presetFolderTree.setDefaultOpenness(false);
    presetFolderTree.setIndentSize(14);
    presetFolderTree.setColour(juce::TreeView::backgroundColourId,
                               juce::Colour(0xff11151a));
    presetFolderTree.setColour(juce::TreeView::linesColourId,
                               knobTrackColour);
    presetFolderTree.setColour(
        juce::TreeView::selectedItemBackgroundColourId,
        juce::Colours::transparentBlack);
    content.addChildComponent(presetFolderTree);
    presetList.setRowHeight(22);
    presetList.setColour(juce::ListBox::backgroundColourId,
                         juce::Colour(0xff11151a));
    presetList.setColour(juce::ListBox::outlineColourId, knobTrackColour);
    presetList.setOutlineThickness(1);
    presetList.onHorizontalStep = [this](int direction)
    {
        return handlePresetCursorKey(direction);
    };
    content.addChildComponent(presetList);

    const auto configureBrowserActionButton = [this](
        juce::ToggleButton& button, const juce::String& name,
        const juce::Identifier& icon)
    {
        button.setName(name);
        button.setTooltip(name);
        button.getProperties().set(icon, true);
        button.getProperties().set(
            "activeColour", presetAccentColour.toString());
        button.setClickingTogglesState(false);
        content.addChildComponent(button);
    };
    configureBrowserActionButton(
        presetSaveButton, "Save preset", juce::Identifier("saveIcon"));
    configureBrowserActionButton(
        presetSaveAsButton, "Save preset as", juce::Identifier("saveAsIcon"));
    configureBrowserActionButton(
        presetOpenFolderButton, "Open current preset folder",
        juce::Identifier("folderIcon"));
    presetSaveButton.onClick = [this] { saveCurrentPreset(); };
    presetSaveAsButton.onClick = [this] { showPresetSaveAs(); };
    presetOpenFolderButton.onClick = [this]
    {
        const auto root = SimulantAudioProcessor::getPresetsDirectory();
        auto folder = selectedPresetFolder;
        if (! folder.isDirectory()
            || (folder != root && ! folder.isAChildOf(root)))
            folder = root;
        if (! folder.startAsProcess())
            information.setText(
                "PRESET FOLDER | The current folder could not be opened.",
                juce::dontSendNotification);
    };

    midiLearnButton.setName("MIDI LEARN");
    midiLearnButton.setTooltip("Click a highlighted control, then move a MIDI CC controller; right-click to clear its assignment.");
    midiLearnButton.setClickingTogglesState(true);
    midiLearnButton.getProperties().set("midiLearnIcon", true);
    midiLearnButton.getProperties().set("yellowActive", true);
    midiLearnButton.onClick = [this] { setMidiLearnOpen(midiLearnButton.getToggleState()); };
    content.addAndMakeVisible(midiLearnButton);

    randomButton.setClickingTogglesState(false);
    randomButton.setName("Randomise");
    randomButton.getProperties().set("randomIcon", true);
    randomButton.getProperties().set(
        "activeColour", knobIndicatorColour.toString());
    randomButton.setTooltip(
        "Randomise the output trim. Module power, Mix and sequencer stay unchanged.");
    randomButton.onClick = [this] { randomiseEffectParameters(); };
    content.addAndMakeVisible(randomButton);

    information.setText(
        juce::String(JucePlugin_Name).toUpperCase() + " "
            + JucePlugin_VersionString + " | Module framework",
        juce::dontSendNotification);
    information.setColour(juce::Label::textColourId,
                          juce::Colours::lightgrey);
    information.setJustificationType(juce::Justification::centredLeft);
    information.setFont(juce::FontOptions(11.5f));
    information.setMinimumHorizontalScale(0.82f);
    content.addAndMakeVisible(information);

    int lowerPanelState = processor.getEditorLowerPanelState();
    if (lowerPanelState < 0)
        lowerPanelState = storedSettings.sequencerOpen ? 1 : 0;
    sequencerOpen = (lowerPanelState & 1) != 0;
    envelopeViewSelected = (lowerPanelState & 2) != 0;
    selectedSequencerBank = lowerPanelState >> 2;
    processor.setEditorLowerPanelState(lowerPanelState);
    for (int bank = 0; bank < simulantfx::sequencer::bankCount; ++bank)
    {
        auto& panel = sequencerPanels[static_cast<size_t>(bank)];
        panel = std::make_unique<SequencerPanel>(
            processor, lookAndFeel,
            [this](juce::Graphics& g, juce::Rectangle<float> area)
            {
                paintPanelSurround(g, area, static_cast<float>(collapsedDesignHeight));
            },
            [this](const juce::String& helpText)
            {
                information.setText(helpText, juce::dontSendNotification);
            },
            [this] { return colourBarColour(); }, bank);
        content.addChildComponent(*panel);
        panel->setAnimate(storedSettings.sequencerAnimate);
        panel->setEnvView(envelopeViewSelected);
        panel->onEnvViewChanged=[this](bool enabled)
        {
            envelopeViewSelected = enabled;
            for(auto& other:sequencerPanels) if(other) other->setEnvView(enabled);
            storeLowerPanelState();
            updateSequencerTargetHighlights();
        };

        panel->onBankSelected = [this](int choice)
        {
            if (sequencerPanel == sequencerPanels[static_cast<size_t>(choice)].get()) return;
            if (sequencerPanel != nullptr) sequencerPanel->setVisible(false);
            selectedSequencerBank = choice;
            sequencerPanel = sequencerPanels[static_cast<size_t>(choice)].get();
            storeLowerPanelState();
            sequencerPanel->setVisible(sequencerOpen);
            sequencerPanel->timerTick();
            updateSequencerTargetHighlights();
            updateAnimatedParameterDisplays();
        };
        panel->onAnimateChanged = [this]
        {
            if (sequencerPanel == nullptr) return;
            for (auto& other : sequencerPanels) if (other != nullptr) other->setAnimate(sequencerPanel->getAnimate());
            updateAnimatedParameterDisplays();
            saveInterfaceSettings();
        };
    }
    sequencerPanel = sequencerPanels[static_cast<size_t>(selectedSequencerBank)].get();
    sequencerPanel->setVisible(sequencerOpen);

    sequencerButton.setClickingTogglesState(true);
    sequencerButton.setName("Sequencer");
    sequencerButton.setToggleState(sequencerOpen,
                                   juce::dontSendNotification);
    sequencerButton.getProperties().set("standardTextButton", true);
    sequencerButton.getProperties().set("yellowActive", true);
    sequencerButton.getProperties().set(
        "activeColour", controlAccentColour.toString());
    sequencerButton.setTooltip("Show or hide the sequencer");
    sequencerButton.onClick = [this]
    {
        setSequencerOpen(sequencerButton.getToggleState());
    };
    content.addAndMakeVisible(sequencerButton);
    sequencerButton.getProperties().set("hasSequencerPower", true);
    sequencerPowerButton.setName("Sequencer Master On");
    sequencerPowerButton.setTooltip("Enable or disable all three modulation sequencers");
    sequencerPowerButton.setClickingTogglesState(true);
    sequencerPowerButton.getProperties().set("midiLearnId", "sequencerMasterEnabled");
    sequencerPowerButton.getProperties().set("statusLedOnly", true);
    sequencerPowerButton.getProperties().set("activeColour", powerLedColour.toString());
    sequencerButton.addAndMakeVisible(sequencerPowerButton);
    sequencerPowerAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        processor.parameters, "sequencerMasterEnabled", sequencerPowerButton);

    midiLearnOverlay = std::make_unique<MidiLearnOverlay>(*this);
    content.addChildComponent(*midiLearnOverlay);
    midiLearnOverlay->setVisible(false);

    updateSequencerTargetHighlights();
    updatePresetNavigationDisplay();
    updatePresetBrowserVisibility();
    refreshComponentTheme();
    setResizable(true, true);
    updateZoomLimits();
    const float scale = static_cast<float>(processor.getInstanceZoom()) * 0.01f;
    setSize(juce::roundToInt(static_cast<float>(designWidth) * scale),
            juce::roundToInt(static_cast<float>(activeDesignHeight()) * scale));
    zoomReady = true;
    observedEditorWidth = getWidth();
    observedThemeValue = themeDial->slider.getValue();
    saveInterfaceSettings();
    startTimerHz(30);
}

SimulantAudioProcessorEditor::~SimulantAudioProcessorEditor()
{
    closingEditor = true;
    stopTimer();
    componentThemeEditor.reset();
    processor.flushComponentTheme();
    processor.requestDynamicsDisplay(false);
    processor.requestMediaDisplay(-1);
    juce::PopupMenu::dismissAllActiveMenus();
    presetFileChooser.reset();
    if (presetOverwriteWindow != nullptr)
    {
        presetOverwriteWindow->exitModalState(0);
        presetOverwriteWindow->setLookAndFeel(nullptr);
        presetOverwriteWindow.reset();
    }
    if (presetDeleteWindow != nullptr)
    {
        presetDeleteWindow->exitModalState(0);
        presetDeleteWindow->setLookAndFeel(nullptr);
        presetDeleteWindow.reset();
    }
    processor.cancelMidiLearn();
    midiLearnOverlay.reset();
    transportPanel.reset();
    saveInterfaceSettings();
    if (presetFolderNameWindow != nullptr)
    {
        presetFolderNameWindow->exitModalState(0);
        presetFolderNameWindow->setLookAndFeel(nullptr);
        presetFolderNameWindow.reset();
    }
    content.removeMouseListener(this);
    presetFolderTree.setRootItem(nullptr);
    presetFolderRoot.reset();
    sequencerPanel = nullptr;
    for (auto& panel : sequencerPanels) panel.reset();
    logoDrawable.reset();
    backgroundImage = juce::Image();
    for (auto& dial : dials) dial->slider.setLookAndFeel(nullptr);
    setLookAndFeel(nullptr);
}

bool SimulantAudioProcessorEditor::keyPressed(const juce::KeyPress& key)
{
    if (key.getKeyCode() == juce::KeyPress::leftKey)
        return handlePresetCursorKey(-1);
    if (key.getKeyCode() == juce::KeyPress::rightKey)
        return handlePresetCursorKey(1);
    return juce::AudioProcessorEditor::keyPressed(key);
}

void SimulantAudioProcessorEditor::mouseDown(const juce::MouseEvent& event)
{
    if (event.eventComponent == &logoHitArea && event.mods.isLeftButtonDown())
    {
        showZoomMenu();
        return;
    }
    if (! presetBrowserOpen || ! event.mods.isPopupMenu())
        return;
    for (auto* component = event.eventComponent; component != nullptr;
         component = component->getParentComponent())
    {
        if (component != &presetList)
            continue;
        const auto relative = event.getEventRelativeTo(&presetList);
        const int row = presetList.getRowContainingPosition(
            juce::roundToInt(relative.position.x),
            juce::roundToInt(relative.position.y));
        if (row < 0)
            showPresetContextMenu({}, event.getScreenPosition());
        return;
    }
}

void SimulantAudioProcessorEditor::mouseDrag(const juce::MouseEvent& event)
{
    // The existing editor listener observes child controls. Start the same
    // target-list drag as a parameter heading, without changing a normal click.
    if (!event.mods.isLeftButtonDown() || event.getDistanceFromDragStart() < 4
        || !sequencerOpen || isDragAndDropActive()
        || (midiLearnOverlay != nullptr && midiLearnOverlay->isVisible()))
        return;

    const auto* source = event.eventComponent;
    juce::String parameterId;
    if (source == &bypassButton) parameterId = "bypass";
    else if (source != nullptr) parameterId=source->getProperties().getWithDefault("envDragId",juce::var()).toString();
    if (simulantfx::sequencer::targetChoiceForParameter(parameterId) <= 0)
        return;

    startDragging(juce::var(juce::String(sequencerTargetDragPrefix) + parameterId),
                  event.eventComponent);
}

void SimulantAudioProcessorEditor::mouseEnter(const juce::MouseEvent& event)
{
    const auto isWithin = [](juce::Component* component,
                             const juce::Component& owner)
    {
        for (auto* current = component; current != nullptr;
             current = current->getParentComponent())
            if (current == &owner)
                return true;
        return false;
    };
    for (const auto& dial : dials)
        if (isWithin(event.eventComponent, dial->slider)
            || isWithin(event.eventComponent, dial->label))
        {
            information.setText(
                parameterHelp(dial->label.getName(), dial->help),
                juce::dontSendNotification);
            return;
        }
    if (sequencerPanel != nullptr
        && isWithin(event.eventComponent, *sequencerPanel))
        return;
    if (transportPanel != nullptr && isWithin(event.eventComponent, *transportPanel))
        for (auto* component = event.eventComponent; component != nullptr && component != transportPanel.get();
             component = component->getParentComponent())
            if (auto* slider = dynamic_cast<juce::Slider*>(component))
            {
                information.setText(parameterHelp(slider->getName(), slider->getTooltip()), juce::dontSendNotification);
                return;
            }
    for (auto* component = event.eventComponent;
         component != nullptr && component != &content;
         component = component->getParentComponent())
        if (auto* tooltip = dynamic_cast<juce::TooltipClient*>(component))
            if (tooltip->getTooltip().isNotEmpty())
            {
                auto title = component->getName().trim();
                if (title.isEmpty())
                    title = "Simulant";
                information.setText(
                    parameterHelp(title, tooltip->getTooltip()),
                    juce::dontSendNotification);
                return;
            }
}

SimulantAudioProcessorEditor::Dial* SimulantAudioProcessorEditor::addDial(
    const char* id, const char* caption, const char* description,
    bool attachToParameter)
{
    auto dial = std::make_unique<Dial>();
    dial->help = description;
    dial->parameterId = attachToParameter ? juce::String(id)
                                          : juce::String();
    dial->slider.getProperties().set("standardValueFont", true);
    dial->slider.setLookAndFeel(&lookAndFeel);
    dial->slider.setSliderStyle(
        juce::Slider::RotaryHorizontalVerticalDrag);
    dial->slider.setTextBoxStyle(
        juce::Slider::TextBoxBelow, false, 72, 18);
    dial->slider.setMouseDragSensitivity(80);
    dial->slider.setColour(
        juce::Slider::rotarySliderFillColourId, knobIndicatorColour);
    dial->slider.setColour(
        juce::Slider::textBoxTextColourId, knobValueColour);
    dial->slider.setColour(juce::Slider::textBoxBackgroundColourId,
                           juce::Colours::transparentBlack);
    dial->slider.setColour(juce::Slider::textBoxOutlineColourId,
                           juce::Colours::transparentBlack);
    dial->label.setText(caption, juce::dontSendNotification);
    auto* pointer = dial.get();
    dial->label.parameterIdProvider = [pointer]
    {
        return pointer->parameterId;
    };
    dial->slider.setName(caption);
    if (attachToParameter) dial->slider.getProperties().set("midiLearnId", id);
    dial->slider.setTooltip(description);
    dial->label.setName(caption);
    dial->label.setTooltip(description);
    dial->label.setJustificationType(juce::Justification::centredTop);
    dial->label.setInterceptsMouseClicks(true, false);
    dial->label.setColour(juce::Label::textColourId, knobLabelColour);
    dial->label.setFont(juce::Font(juce::FontOptions(
        10.5f, juce::Font::bold)));
    content.addAndMakeVisible(dial->slider);
    content.addAndMakeVisible(dial->label);
    if (attachToParameter)
        dial->attachment = std::make_unique<SliderAttachment>(
            processor.parameters, id, dial->slider);
    if (attachToParameter)
    {
        if (auto* parameter = processor.parameters.getParameter(id))
        {
            pointer->slider.configureSmoothTravel(*parameter);
            pointer->slider.configureBipolarDetent();
            const double initValue = parameter->convertFrom0to1(parameter->getDefaultValue());
            pointer->slider.onInitReset = [pointer, initValue]
            {
                pointer->slider.setValue(initValue, juce::sendNotificationSync);
            };
        }
        pointer->slider.onSavedStateReset = [this, pointer]
        {
            return restoreDialFromSavedState(*pointer);
        };
    }
    pointer->slider.onValueChange = [this, pointer]
    {
        information.setText(
            parameterHelp(pointer->label.getName(), pointer->help),
            juce::dontSendNotification);
    };
    dials.push_back(std::move(dial));
    return pointer;
}

bool SimulantAudioProcessorEditor::restoreDialFromSavedState(Dial& dial)
{
    if (dial.parameterId.isEmpty())
        return false;
    const auto saved = processor.getSavedParameterValue(dial.parameterId);
    if (! saved.has_value())
        return false;
    dial.slider.setValue(*saved, juce::sendNotificationSync);
    information.setText(
        "RESTORED: " + dial.label.getText() + " = "
            + dial.slider.getTextFromValue(dial.slider.getValue())
            + "\nReturned to the value stored in the current saved state.",
        juce::dontSendNotification);
    return true;
}

void SimulantAudioProcessorEditor::refreshComponentTheme()
{
    const auto& palette = processor.componentPalette();
    observedThemeRevision = processor.componentThemeRevision();
    lookAndFeel.setThemePalette(palette);
    zoomLookAndFeel.setThemePalette(palette);
    routingDiagram.repaint();
    if (themeDial != nullptr)
    {
        // Refresh from the complete global theme without writing stale local UI values.
        themeDial->slider.setValue(palette.themePercent.value_or(50.0), juce::dontSendNotification);
    }
    for (auto& panel : sequencerPanels) if (panel != nullptr) panel->refreshComponentTheme(palette);
    const auto apply = [&](const auto& self, juce::Component& component) -> void
    {
        const auto update = [&](int id)
        {
            if (!component.isColourSpecified(id)) return;
            const juce::Identifier key("themeFactory_" + juce::String(id));
            auto& properties = component.getProperties();
            if (!properties.contains(key)) properties.set(key, component.findColour(id).toString());
            const auto base = juce::Colour::fromString(properties[key].toString());
            component.setColour(id,templateTheme::mapColour(palette,base));
        };
        if (auto* label = dynamic_cast<ParameterDragLabel*>(&component)) label->refreshThemeColour();
        else if (dynamic_cast<juce::Label*>(&component) != nullptr)
        {
            update(juce::Label::textColourId); update(juce::Label::backgroundColourId); update(juce::Label::outlineColourId);
        }
        if (dynamic_cast<juce::Slider*>(&component) != nullptr)
        {
            update(juce::Slider::textBoxTextColourId); update(juce::Slider::textBoxBackgroundColourId); update(juce::Slider::textBoxOutlineColourId);
        }
        else if (dynamic_cast<juce::ComboBox*>(&component) != nullptr)
        {
            update(juce::ComboBox::backgroundColourId); update(juce::ComboBox::textColourId);
            update(juce::ComboBox::outlineColourId); update(juce::ComboBox::arrowColourId);
        }
        else
        {
            if (dynamic_cast<juce::ToggleButton*>(&component) != nullptr) update(juce::ToggleButton::textColourId);
            if (dynamic_cast<juce::ListBox*>(&component) != nullptr)
            { update(juce::ListBox::backgroundColourId); update(juce::ListBox::outlineColourId); }
            else if (dynamic_cast<juce::TreeView*>(&component) != nullptr)
            { update(juce::TreeView::backgroundColourId); update(juce::TreeView::linesColourId); }
            else
                for (int i=0;i<component.getNumChildComponents();++i) self(self,*component.getChildComponent(i));
        }
        component.repaint();
    };
    apply(apply,content);
    updateSequencerTargetHighlights();
    repaint();
}

juce::Colour SimulantAudioProcessorEditor::themeAccent() const
{
    return templateTheme::colour(processor.componentPalette(), templateTheme::effectAccent);
}

juce::Colour SimulantAudioProcessorEditor::colourBarColour() const
{
    return templateTheme::colour(processor.componentPalette(), templateTheme::effectTop);
}

void SimulantAudioProcessorEditor::paintPanelSurround(
    juce::Graphics& g, juce::Rectangle<float> area, float globalY) const
{
    const float theme = themeDial != nullptr
        ? static_cast<float>(themeDial->slider.getValue()) : 50.0f;
    templateTheme::paintSurround(g,area,globalY,designWidth,expandedDesignHeight,
                                  backgroundImage,theme,processor.componentPalette());
}

void SimulantAudioProcessorEditor::RoutingDiagram::paint(juce::Graphics& g)
{
    // Compact vector rendition of the illustrated three-effect example.
    // Use the reference amber/blue/grey colours at the factory theme;
    // preserve the semantic colour roles for custom themes.
    const auto& palette=templateTheme::getPalette(getLookAndFeel());
    const auto neutral=templateTheme::resolve(palette,templateTheme::headerBorder,juce::Colour(0xff767676));
    const auto amber=templateTheme::resolve(palette,templateTheme::indicator,juce::Colour(0xffa99b56));
    const auto blue=templateTheme::resolve(palette,templateTheme::effectAccent,juce::Colour(0xff76a7ba));
    const auto neutralFill=templateTheme::resolve(palette,templateTheme::headerFill,juce::Colour(0xff232323));
    const auto effectFill=neutralFill.interpolatedWith(amber,0.12f);
    const auto outputFill=neutralFill.interpolatedWith(blue,0.12f);
    const auto caption=templateTheme::resolve(palette,templateTheme::value,juce::Colour(0xffe6e6e6));

    const auto line=[&](float x1,float y1,float x2,float y2,juce::Colour colour)
    {
        g.setColour(colour);
        g.drawLine(x1,y1,x2,y2,1.0f);
    };
    const auto block=[&](int x,int y,int w,int h,const juce::String& text,
                         juce::Colour edge,juce::Colour fill,bool bold=false)
    {
        const auto box=juce::Rectangle<float>(static_cast<float>(x),static_cast<float>(y),
            static_cast<float>(w),static_cast<float>(h));
        g.setColour(fill); g.fillRoundedRectangle(box,3.0f);
        g.setColour(edge); g.drawRoundedRectangle(box.reduced(.5f),3.0f,1.0f);
        g.setColour(caption);
        g.setFont(juce::FontOptions(8.5f,bold?juce::Font::bold:juce::Font::plain));
        g.drawFittedText(text,x+2,y,w-4,h,juce::Justification::centred,1,1.0f);
    };
    const std::array<const char*,3> names{{"TAPE","VINYL","TAPESTOP"}};
    if(!parallel)
    {
        // Serial taps contain the current stage and everything upstream.
        constexpr std::array<int,3> xs{{31,84,137}};
        line(24,17,31,17,neutral);
        line(79,17,84,17,neutral);
        line(132,17,137,17,neutral);
        for(int x:xs) line(static_cast<float>(x+24),26.0f,static_cast<float>(x+24),45.0f,blue);
        // Main is fed by the final stage, not by the host's OUT 3 bus.
        line(161,35,190,35,neutral);
        line(190,35,190,70,neutral);
        line(190,70,161,70,neutral);
        line(161,70,161,77,neutral);
        block(2,8,22,18,"IN",neutral,neutralFill);
        for(std::size_t i=0;i<xs.size();++i)
        {
            block(xs[i],8,48,18,names[i],amber,effectFill,true);
            block(xs[i],45,48,17,"OUT "+juce::String(static_cast<int>(i)+1),blue,outputFill);
        }
        block(137,77,48,17,"MAIN OUT",neutral,neutralFill);
    }
    else
    {
        // Parallel taps and the main mix branch from the same post-FX
        // signal. The main lines bypass the individual output boxes, since
        // enabling a host output bus is not required for the main mix.
        constexpr std::array<int,3> xs{{3,67,131}};
        // Input centre aligns exactly with the middle (FX2) block.
        line(92,16,92,20,neutral);
        line(28,20,156,20,neutral);
        for(int x:xs)
        {
            const float centre=static_cast<float>(x+25);
            // The 14 px gap between blocks gives each return rail a
            // 7 px clearance from the preceding and following boxes.
            // Continue the same spacing beyond OUT 3.
            const float busX=static_cast<float>(x+57);
            line(centre,20,centre,24,neutral);
            line(centre,40,centre,51,blue);
            line(centre,44,busX,44,neutral);
            line(busX,44,busX,73,neutral);
        }
        line(60,73,188,73,neutral);
        line(92,73,92,79,neutral);
        block(67,2,50,14,"INPUT",neutral,neutralFill);
        for(std::size_t i=0;i<xs.size();++i)
        {
            block(xs[i],24,50,16,names[i],amber,effectFill,true);
            block(xs[i],51,50,17,"OUT "+juce::String(static_cast<int>(i)+1),blue,outputFill);
        }
        block(67,79,50,15,"MAIN MIX",neutral,neutralFill);
    }
}

void SimulantAudioProcessorEditor::updateRoutingControls()
{
    const auto order = processor.getRoutingOrder();
    for (std::size_t i = 0; i < order.size(); ++i)
    {
        const auto& info = simulantfx::modules::info[simulantfx::modules::index(order[i])];
        auto& slot = routingSlots[i];
        const auto name = juce::String(info.name);
        const auto label = juce::String(static_cast<int>(i + 1)).paddedLeft('0', 2) + " " + name;
        if (slot.getButtonText() != label)
        {
            slot.setButtonText(label);
            slot.setName(name);
            slot.setTooltip(juce::String(info.description)+" Click to select Sidechain settings; drag between effects to insert in the serial order.");
        }
        const bool isSelected = order[i] == routingSelection;
        slot.setToggleState(isSelected, juce::dontSendNotification);
        slot.setAlpha(isSelected || processor.isModuleEnabled(order[i]) ? 1.0f : 0.55f);
    }
    const bool parallel=processor.isRoutingParallel();
    routingSerial.setToggleState(!parallel,juce::dontSendNotification);
    routingParallelButton.setToggleState(parallel,juce::dontSendNotification);
    // Hover is a visual preview only: neither the radio state nor APVTS
    // routing parameters are written by this path.
    routingDiagram.setParallel(routingParallelButton.isMouseOver()?true:
        routingSerial.isMouseOver()?false:parallel);
    routingMainButton.setToggleState(processor.parameters.getRawParameterValue("routing_main")->load()>=.5f,juce::dontSendNotification);
    routingReset.setEnabled(!parallel && order != simulantfx::routing::factoryOrder);
    if(routingDragFrom>=0 && (parallel || routingDragOrder!=simulantfx::routing::pack(order)))
        cancelRoutingDrag();
    const auto module=simulantfx::modules::index(routingSelection);
    if(module!=routingSCBound)
    {
        for(auto& attachment:routingSCAttachments) attachment.reset();
        routingSCBound=module;
        const auto choices=processor.sidechainChoices(module);
        auto sorted=choices; sorted.sort(true);
        // OFF always leads the group; keep the other choices alphabetical
        // without changing the persisted parameter choice IDs.
        const int offIndex=sorted.indexOf("Off");
        if(offIndex>=0)
        {
            sorted.remove(offIndex);
            sorted.insert(0,"Off");
        }
        const int headingY=56+(5-sorted.size())*8;
        routingSCLabel.setBounds(284,headingY,73,13);
        for(std::size_t i=0;i<routingSCOptions.size();++i)
        {
            auto& button=routingSCOptions[i];
            const bool available=static_cast<int>(i)<sorted.size();
            routingSCOptionValues[i]=available?choices.indexOf(sorted[static_cast<int>(i)]):-1;
            button.setVisible(available);
            if(available)
            {
                const auto name=sorted[static_cast<int>(i)];
                button.setButtonText(name.toUpperCase());
                button.setTooltip("Sidechain: "+name);
                button.setBounds(285,headingY+15+static_cast<int>(i)*16,73,16);
            }
            else button.setToggleState(false,juce::dontSendNotification);
        }
        const std::array<const char*,4> fields{{"threshold","amount","attack","release"}};
        const std::array<const char*,4> units{{"dB","%","ms","ms"}};
        for(std::size_t i=0;i<fields.size();++i)
        {
            auto& slider=routingSCSliders[i];
            const auto id=processor.sidechainParameterId(module,fields[i]);
            routingSCAttachments[i]=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                processor.parameters,id,slider);
            if(auto* parameter=processor.parameters.getParameter(id)) slider.configureSmoothTravel(*parameter);
            slider.configureBipolarDetent();
            // Attachments install the parameter's formatter. Override after
            // rebinding, exactly as on the sequencer's Gate time controls.
            const auto unit=juce::String(units[i]);
            slider.textFromValueFunction=[i,unit](double value)
            {
                const int decimals=i>=2 && value<10.0 && std::abs(value-std::round(value))>=0.05?1:0;
                return juce::String(value,decimals)+unit;
            };
            slider.valueFromTextFunction=[](const juce::String& value){return value.getDoubleValue();};
            slider.updateText();
            slider.onInitReset=[this,i,id]
            {
                if(auto* parameter=processor.parameters.getParameter(id))
                    routingSCSliders[i].setValue(parameter->convertFrom0to1(parameter->getDefaultValue()),juce::sendNotificationSync);
            };
            slider.onSavedStateReset=[this,i,id]
            {
                if(const auto value=processor.getSavedParameterValue(id))
                {
                    routingSCSliders[i].setValue(*value,juce::sendNotificationSync);
                    return true;
                }
                return false;
            };
        }
    }
    const int mode=juce::roundToInt(processor.parameters.getRawParameterValue(processor.sidechainParameterId(module,"mode"))->load());
    for(std::size_t i=0;i<routingSCOptions.size();++i)
        routingSCOptions[i].setToggleState(routingSCOptionValues[i]>=0 && routingSCOptionValues[i]==mode,juce::dontSendNotification);
    const bool detector=module==simulantfx::modules::index(simulantfx::modules::Id::dynamics) && mode==3;
    // Bus availability is not the selected effect's sidechain state. Keep
    // this detail in contextual help instead of an always-on status caption.
    routingSCLabel.setTooltip(juce::String(simulantfx::modules::info[module].name)+" Sidechain — "+
        (mode==0?"Off":!processor.hasSidechainInput()?"host sidechain input unavailable":detector?"uses Dynamics detector":"host sidechain input available"));
    for(std::size_t i=0;i<routingSCSliders.size();++i)
    {
        const bool enabled=mode!=0 && !detector && (i!=1 || mode<=2);
        auto& slider=routingSCSliders[i];
        auto& label=routingSCLabels[i];
        slider.getProperties().set("sequencerDimmed",!enabled);
        label.getProperties().set("sequencerDimmed",!enabled);
        if(slider.isEnabled()!=enabled)
        {
            slider.setEnabled(enabled);
            slider.repaint();
            label.repaint();
        }
    }
}

bool SimulantAudioProcessorEditor::canDragRouting() const
{
    return isShowing() && !presetBrowserOpen && !processor.isRoutingParallel()
        && selectedModule==simulantfx::modules::index(simulantfx::modules::Id::routing)
        && (midiLearnOverlay==nullptr || !midiLearnOverlay->isVisible());
}

void SimulantAudioProcessorEditor::updateRoutingInsertion(juce::Point<int> point)
{
    routingDragInsertion=-1;
    routingDragMarker={};
    // Treat the slots as one continuous chain across two rows. The marker
    // sits in a gap rather than outlining an effect. The final RESET cell
    // is not an effect and cannot be dragged or dropped onto.
    constexpr int left=10, pitch=84, width=80, height=23, firstY=3, rowPitch=26;
    if(point.y<firstY || point.y>=firstY+rowPitch+height) return;
    const int row=point.y<firstY+rowPitch?0:1;
    const int columns=row==0?7:6;
    const int right=left+(columns-1)*pitch+width;
    if(point.x<left-8 || point.x>=right+4) return;
    const int gap=juce::jlimit(0,columns,(point.x-left+pitch-width/2)/pitch);
    routingDragInsertion=row*7+gap;
    const int markerX=left+gap*pitch-2;
    const int destination=routingDragInsertion>routingDragFrom?routingDragInsertion-1:routingDragInsertion;
    if(destination==routingDragFrom) { routingDragInsertion=-1; return; }
    routingDragMarker=juce::Rectangle<int>(markerX-1,firstY+row*rowPitch,3,height);
}

void SimulantAudioProcessorEditor::moveRoutingDrag(const juce::MouseEvent& event,std::size_t slot,bool firstMove)
{
    if(!canDragRouting()) { cancelRoutingDrag(); return; }
    auto& panel=modulePanels[simulantfx::modules::index(simulantfx::modules::Id::routing)];
    const auto order=processor.getRoutingOrder();
    if(firstMove)
    {
        cancelRoutingDrag();
        if(slot>=order.size()) return;
        routingDragOrder=simulantfx::routing::pack(order);
        routingDragFrom=static_cast<int>(slot);
        routingDragImage=panel.createComponentSnapshot(routingSlots[slot].getBounds());
    }
    if(routingDragFrom<0 || routingDragOrder!=simulantfx::routing::pack(order))
    { cancelRoutingDrag(); return; }
    routingDragPoint=event.getEventRelativeTo(&panel).getPosition();
    updateRoutingInsertion(routingDragPoint);
    repaint();
}

void SimulantAudioProcessorEditor::finishRoutingDrag(const juce::MouseEvent& event)
{
    if(!canDragRouting() || routingDragFrom<0)
    { cancelRoutingDrag(); return; }
    auto& panel=modulePanels[simulantfx::modules::index(simulantfx::modules::Id::routing)];
    const auto point=event.getEventRelativeTo(&panel).getPosition();
    updateRoutingInsertion(point);
    const int from=routingDragFrom, insertion=routingDragInsertion;
    const auto dragOrder=routingDragOrder;
    cancelRoutingDrag();
    const auto order=processor.getRoutingOrder();
    if(insertion<0 || dragOrder!=simulantfx::routing::pack(order)) return;
    const int to=insertion>from?insertion-1:insertion;
    if(to<0 || to>=static_cast<int>(order.size()) || to==from) return;
    processor.setRoutingOrder(simulantfx::routing::moved(order,static_cast<std::size_t>(from),static_cast<std::size_t>(to)));
    updateRoutingControls();
}

void SimulantAudioProcessorEditor::cancelRoutingDrag()
{
    if(routingDragFrom<0) return;
    routingDragFrom=routingDragInsertion=-1;
    routingDragImage=juce::Image();
    routingDragMarker={};
    repaint();
}

void SimulantAudioProcessorEditor::selectModule(std::size_t index)
{
    if (index >= simulantfx::modules::count)
        return;
    selectedModule = index;
    if (index == simulantfx::modules::index(simulantfx::modules::Id::routing))
        updateRoutingControls();
    if (processor.editorSelectedModule.exchange(index) != index)
        processor.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    updateModuleVisibility();
    const auto& module = simulantfx::modules::info[index];
    information.setText(parameterHelp(module.name, module.description),
                        juce::dontSendNotification);
    if (midiLearnOverlay != nullptr && midiLearnOverlay->isVisible())
        midiLearnOverlay->refresh();
    repaint();
}

void SimulantAudioProcessorEditor::updateModuleVisibility()
{
    if(!canDragRouting()) cancelRoutingDrag();
    processor.requestMediaDisplay(-1);
    mediaCaptureSlot = -1;
    mediaDisplay = {};
    if (presetBrowserOpen || selectedModule != simulantfx::modules::index(simulantfx::modules::Id::dynamics))
    {
        processor.requestDynamicsDisplay(false);
        dynamicsCaptureRequested = false;
        dynamicsDisplay = {};
        // Keep the last publication tag so a quick switch cannot revive the old history.
    }
    for (std::size_t i = 0; i < simulantfx::modules::count; ++i)
    {
        moduleSelectors[i].setVisible(!presetBrowserOpen);
        modulePowerButtons[i].setVisible(!presetBrowserOpen && simulantfx::modules::info[i].powerParameter != nullptr);
        moduleSelectors[i].setToggleState(i == selectedModule,
                                         juce::dontSendNotification);
        modulePanels[i].setVisible(!presetBrowserOpen && i == selectedModule);
    }
    layoutMasterControls();
}

void SimulantAudioProcessorEditor::layoutMasterControls()
{
    // Match the final grid column on every page, without changing knob sizes or y positions.
    const auto place = [](Dial* dial, int y)
    {
        if (dial == nullptr) return;
        constexpr int x = effectGrid::masterKnobX;
        dial->label.setBounds(x - (effectGrid::labelWidth - effectGrid::knobWidth) / 2,
                              y, effectGrid::labelWidth, 13);
        dial->slider.setBounds(x, y + 13, effectGrid::knobWidth, 57);
    };
    place(mixDial, 67);
    place(outputDial, 154);
    mixLockButton.setBounds(effectGrid::masterKnobX + 46, 66, 14, 14);
}

void SimulantAudioProcessorEditor::setPresetBrowserOpen(bool shouldOpen)
{
    presetBrowserOpen = shouldOpen;
    presetBrowserButton.setToggleState(shouldOpen,
                                       juce::dontSendNotification);
    if (shouldOpen)
    {
        const auto root = SimulantAudioProcessor::getPresetsDirectory();
        root.createDirectory();
        if (! selectedPresetFolder.isDirectory()
            || (selectedPresetFolder != root
                && ! selectedPresetFolder.isAChildOf(root)))
            selectedPresetFolder = root;
        rebuildPresetFolderTree();
        information.setText(
            "PRESET BROWSER | Choose a folder, then click a preset to load it.\nSAVE confirms before overwriting; SAVE AS creates a new preset or copy.",
            juce::dontSendNotification);
    }
    updatePresetBrowserVisibility();
}

void SimulantAudioProcessorEditor::updatePresetBrowserVisibility()
{
    for (const auto& dial : dials)
    {
        const bool visible = dial.get() == themeDial
            ? ! presetBrowserOpen
            : (dial.get() == browserMixDial
                ? presetBrowserOpen : ! presetBrowserOpen);
        dial->slider.setVisible(visible);
        dial->label.setVisible(visible);
    }

    updateModuleVisibility();
    information.setVisible(! presetBrowserOpen);
    if (presetBrowserOpen) setMidiLearnOpen(false);
    midiLearnButton.setVisible(!presetBrowserOpen);
    randomButton.setVisible(! presetBrowserOpen);
    mixLockButton.setVisible(! presetBrowserOpen);
    presetFolderLabel.setVisible(presetBrowserOpen);
    presetListLabel.setVisible(presetBrowserOpen);
    presetFolderTree.setVisible(presetBrowserOpen);
    presetList.setVisible(presetBrowserOpen);
    presetSaveButton.setVisible(presetBrowserOpen);
    presetSaveAsButton.setVisible(presetBrowserOpen);
    presetOpenFolderButton.setVisible(presetBrowserOpen);
    resized();
    repaint();
}

void SimulantAudioProcessorEditor::updateZoomLimits()
{
    const auto height = activeDesignHeight();
    if (auto* zoomConstrainer = getConstrainer())
        zoomConstrainer->setFixedAspectRatio(
            static_cast<double>(designWidth) / static_cast<double>(height));
    setResizeLimits(juce::roundToInt(designWidth * 0.75f),
                    juce::roundToInt(height * 0.75f),
                    designWidth * 3, height * 3);
}

void SimulantAudioProcessorEditor::setZoomPercent(int percent)
{
    processor.setInstanceZoom(percent);
    const auto scale = juce::jlimit(75, 300, percent) * 0.01f;
    setSize(juce::roundToInt(designWidth * scale),
            juce::roundToInt(activeDesignHeight() * scale));
    saveInterfaceSettings();
}

void SimulantAudioProcessorEditor::showZoomMenu()
{
    if (zoomMenuOpen) { juce::PopupMenu::dismissAllActiveMenus(); return; }
    zoomMenuOpen = true;
    juce::PopupMenu menu;
    menu.setLookAndFeel(&zoomLookAndFeel);
    const int current = juce::jlimit(
        75, 300, juce::roundToInt(
            100.0f * static_cast<float>(getWidth())
                / static_cast<float>(designWidth)));
    const auto zoomHeading = "GUI Zoom: " + juce::String(current) + "%";
    menu.addSectionHeader(zoomHeading);
    for (int percent = 75; percent <= 300; percent += 25)
        menu.addItem(percent, juce::String(percent) + "%", true,
                     percent == current);
    menu.addSeparator();
    menu.addItem(301, "Set as Default");

    const juce::Component::SafePointer<SimulantAudioProcessorEditor> safeThis(this);
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetComponent(&logoHitArea)
            .withTargetScreenArea(logoHitArea.getScreenBounds())
            .withPreferredPopupDirection(
                juce::PopupMenu::Options::PopupDirection::downwards)
            .withMinimumWidth(75)
            .withMaximumNumColumns(1)
            .withStandardItemHeight(19),
        [safeThis](int result)
        {
            if (safeThis == nullptr || safeThis->closingEditor) return;
            safeThis->zoomMenuOpen = false;
            if (result == 301) safeThis->processor.saveDefaultZoom();
            else if (result >= 75 && result <= 300) safeThis->setZoomPercent(result);
        });
}

void SimulantAudioProcessorEditor::storeLowerPanelState()
{
    const auto state = (selectedSequencerBank << 2) | (envelopeViewSelected ? 2 : 0)
        | (sequencerOpen ? 1 : 0);
    if (processor.getEditorLowerPanelState() != state)
    {
        processor.setEditorLowerPanelState(state);
        processor.updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    }
}

void SimulantAudioProcessorEditor::restoreLowerPanelView()
{
    const auto state = processor.getEditorLowerPanelState();
    if (state < 0) return;
    const int bank = state >> 2;
    const bool env = (state & 2) != 0;
    if (env == envelopeViewSelected && bank == selectedSequencerBank
        && sequencerOpen == ((state & 1) != 0)) return;
    if (sequencerPanel != nullptr) sequencerPanel->setVisible(false);
    envelopeViewSelected = env;
    selectedSequencerBank = bank;
    for (auto& panel : sequencerPanels) if (panel) panel->setEnvView(env);
    sequencerPanel = sequencerPanels[static_cast<size_t>(bank)].get();
    setSequencerOpen((state & 1) != 0);
    if (sequencerPanel != nullptr) sequencerPanel->setVisible(sequencerOpen);
    updateSequencerTargetHighlights();
}

void SimulantAudioProcessorEditor::setSequencerOpen(bool shouldOpen)
{
    if (sequencerOpen == shouldOpen)
        return;

    const float scale = juce::jlimit(
        0.75f, 3.0f,
        static_cast<float>(getWidth()) / static_cast<float>(designWidth));
    sequencerOpen = shouldOpen;
    storeLowerPanelState();
    sequencerButton.setToggleState(shouldOpen, juce::dontSendNotification);
    if (sequencerPanel != nullptr)
        sequencerPanel->setVisible(shouldOpen);
    updateZoomLimits();
    setSize(juce::roundToInt(static_cast<float>(designWidth) * scale),
            juce::roundToInt(static_cast<float>(activeDesignHeight()) * scale));
    saveInterfaceSettings();
    resized();
    repaint();
}

void SimulantAudioProcessorEditor::updateSequencerTargetHighlights()
{
    if (sequencerPanel == nullptr) return;
    const auto update = [this](ParameterDragLabel& label, const juce::String& id)
    {
        const int choice=simulantfx::sequencer::targetChoiceForParameter(id);
        const int bank=processor.assignedSequencerBank(choice);
        const bool env=processor.isEnvelopeTargetAssigned(choice);
        label.setTargetAppearance(bank>=0||env,bank>=0?processor.sequencerColour(bank):processor.envelopeColour());
    };
    for (const auto& dial : dials)
        update(dial->label, dial->label.parameterIdProvider != nullptr ? dial->label.parameterIdProvider() : juce::String());
    for (std::size_t i = 0; i < vhsRadioGroups.size(); ++i)
        update(vhsRadioGroups[i].heading, simulantfx::vhs::parameters[vhsRadioControls[i]].id);
    update(vinylRpmRadioGroup.heading, simulantfx::vinyl::parameters[simulantfx::vinyl::rpm].id);
    update(echoHeadsRadioGroup.heading, simulantfx::echo::parameters[simulantfx::echo::heads].id);
    update(playbackDirectionGroup.heading, simulantfx::creative::parameters[simulantfx::creative::direction].id);
    if (transportPanel != nullptr)
        transportPanel->updateTargetHighlights([this](const juce::String& id) -> std::optional<juce::Colour>
        {
            const int bank = processor.assignedSequencerBank(simulantfx::sequencer::targetChoiceForParameter(id));
            if (bank >= 0) return processor.sequencerColour(bank);
            if(processor.isEnvelopeTargetAssigned(simulantfx::sequencer::targetChoiceForParameter(id))) return processor.envelopeColour();
            return std::nullopt;
        });
    sequencerPanel->updateTargetHighlights();
}

void SimulantAudioProcessorEditor::updateParameterRadioGroups()
{
    const bool animate = sequencerPanel != nullptr && sequencerPanel->getAnimate();
    const auto updateGroup = [this, animate](ParameterRadioGroup& group, const auto& info)
    {
        if (auto* parameter = processor.parameters.getParameter(info.id))
        {
            const auto animated = animate ? processor.getSequencerAnimatedNormalised(info.id) : std::nullopt;
            const float normalised = animated.value_or(parameter->getValue());
            const int first = static_cast<int>(info.minimum);
            const int last = static_cast<int>(info.maximum);
            const int selected = juce::jlimit(first, last,
                juce::roundToInt(parameter->convertFrom0to1(normalised)));
            for (int value = first; value <= last; ++value)
                group.options[static_cast<std::size_t>(value - first)].setToggleState(
                    value == selected, juce::dontSendNotification);
        }
    };
    for (std::size_t i = 0; i < vhsRadioGroups.size(); ++i)
        updateGroup(vhsRadioGroups[i], simulantfx::vhs::parameters[vhsRadioControls[i]]);
    updateGroup(vinylRpmRadioGroup, simulantfx::vinyl::parameters[simulantfx::vinyl::rpm]);
    updateGroup(echoHeadsRadioGroup, simulantfx::echo::parameters[simulantfx::echo::heads]);
    updateGroup(playbackDirectionGroup, simulantfx::creative::parameters[simulantfx::creative::direction]);
}

void SimulantAudioProcessorEditor::updateContextualTimingControls()
{
    namespace p = simulantfx::creative;
    namespace e = simulantfx::echo;
    const auto value = [this](const auto& info)
    {
        if (auto* param = processor.parameters.getParameter(info.id))
            return param->convertFrom0to1(processor.getSequencerAnimatedNormalised(info.id).value_or(param->getValue()));
        return info.initial;
    };
    const bool echoSync = value(e::parameters[e::sync]) >= .5f;
    const bool playSync = value(p::parameters[p::timing]) >= .5f;
    echoSyncButton.setToggleState(echoSync, juce::dontSendNotification);
    playbackSyncButton.setToggleState(playSync, juce::dontSendNotification);
    const auto show = [](Dial* dial, bool visible)
    {
        if (dial != nullptr)
        {
            dial->slider.setVisible(visible);
            dial->label.setVisible(visible);
        }
    };
    show(echoDials[e::time], !echoSync);
    show(echoDials[e::division], echoSync);
    show(creativeDials[p::length], !playSync);
    show(creativeDials[p::division], playSync);
    const int mode = juce::jlimit(0, 8, juce::roundToInt(value(p::parameters[p::mode])));
    for (std::size_t i=0; i<creativeDials.size(); ++i)
        if (auto* dial=creativeDials[i])
        {
            const float alpha = p::usesControl(mode, static_cast<p::Control>(i)) ? 1.0f : .32f;
            dial->slider.setAlpha(alpha);
            dial->label.setAlpha(alpha);
        }
    playbackSyncButton.setAlpha(p::usesLength(mode) ? 1.0f : .32f);
    playbackDirectionGroup.heading.setAlpha(mode>=7 ? 1.0f : .32f);
    for (auto& button : playbackDirectionGroup.options) button.setAlpha(mode>=7 ? 1.0f : .32f);
    const bool actionsEnabled = mode>=6 && processor.isModuleEnabled(simulantfx::modules::Id::playback);
    for (auto* button : { &playbackCaptureButton, &playbackRetrigButton })
    {
        button->setEnabled(actionsEnabled); button->setAlpha(actionsEnabled ? 1.0f : .32f);
    }
}

void SimulantAudioProcessorEditor::updateAnimatedParameterDisplays()
{
    updateParameterRadioGroups();
    updateContextualTimingControls();
    const bool animate = sequencerPanel != nullptr
                      && sequencerPanel->getAnimate();
    if (transportPanel != nullptr)
        transportPanel->updateAnimatedDisplays([this,animate](const juce::String& id) -> std::optional<float>
        {
            return animate && id.isNotEmpty() ? processor.getSequencerAnimatedNormalised(id) : std::nullopt;
        });
    for (const auto& dial : dials)
    {
        const auto parameterId = dial->label.parameterIdProvider != nullptr
            ? dial->label.parameterIdProvider() : juce::String();
        const auto value = animate && parameterId.isNotEmpty()
            ? processor.getSequencerAnimatedNormalised(parameterId)
            : std::nullopt;
        auto& sliderProperties = dial->slider.getProperties();
        if (value.has_value())
        {
            const float displayPosition=dial->slider.animationPosition(processor.parameters.getParameter(parameterId),*value);
            const bool changed = ! sliderProperties.contains("animatedNormalised")
                || std::abs(static_cast<float>(
                       sliderProperties["animatedNormalised"]) - displayPosition)
                       > 0.000001f;
            if (changed)
            {
                sliderProperties.set("animatedNormalised", displayPosition);
                dial->slider.repaint();
            }
        }
        else if (sliderProperties.contains("animatedNormalised"))
        {
            sliderProperties.remove("animatedNormalised");
            dial->slider.repaint();
        }
    }
    const auto showPower=[&](juce::ToggleButton& button,const juce::String& id,bool inverted)
    {
        const auto value=animate?processor.getSequencerAnimatedNormalised(id):std::nullopt;
        auto& props=button.getProperties();
        if(value.has_value())
        {
            const bool active=(*value>=.5f)!=inverted;
            if (!props.contains("animatedToggleState") || static_cast<bool>(props["animatedToggleState"])!=active)
            {
                props.set("animatedToggleState",active);
                button.repaint();
            }
        }
        else if (props.contains("animatedToggleState"))
        {
            props.remove("animatedToggleState");
            button.repaint();
        }
    };
    showPower(bypassButton,"bypass",true);
    for(std::size_t i=0;i<modulePowerButtons.size();++i)
        if(const auto* id=simulantfx::modules::info[i].powerParameter) showPower(modulePowerButtons[i],id,false);
}

void SimulantAudioProcessorEditor::randomiseEffectParameters()
{
    juce::Random random;
    setParameterActualValue(
        processor.parameters.getParameter("output"),
        -6.0f + random.nextFloat() * 6.0f);
    information.setText(
        "RANDOMISE | Output trim randomised. Module power, MIX and sequencer unchanged.",
        juce::dontSendNotification);
}

void SimulantAudioProcessorEditor::loadFavouritePresets()
{
    favouritePresetPaths.clear();
    const auto file = SimulantAudioProcessor::getSettingsDirectory()
        .getChildFile("Favourites.ini");
    if (! file.existsAsFile())
        return;

    juce::StringArray lines;
    lines.addLines(file.loadFileAsString());
    bool inFavourites = false;
    for (auto line : lines)
    {
        line = line.trim();
        if (line.startsWithChar('['))
        {
            inFavourites = line.equalsIgnoreCase("[Favourites]");
            continue;
        }
        if (! inFavourites || ! line.startsWithIgnoreCase("Preset="))
            continue;

        auto relativePath = line.substring(7).trim()
            .replaceCharacter('\\', '/');
        if (relativePath.isNotEmpty()
            && ! favouritePresetPaths.contains(relativePath, true))
            favouritePresetPaths.add(relativePath);
    }
}

void SimulantAudioProcessorEditor::saveFavouritePresets() const
{
    const auto settingsDirectory =
        SimulantAudioProcessor::getSettingsDirectory();
    settingsDirectory.createDirectory();
    juce::String contents("[Favourites]\r\n");
    for (const auto& relativePath : favouritePresetPaths)
        contents += "Preset=" + relativePath + "\r\n";
    settingsDirectory.getChildFile("Favourites.ini")
        .replaceWithText(contents, false, false, "\r\n");
}

bool SimulantAudioProcessorEditor::isPresetFavourite(
    const juce::File& file) const
{
    const auto root = SimulantAudioProcessor::getPresetsDirectory();
    if (! file.existsAsFile()
        || (file.getParentDirectory() != root
            && ! file.isAChildOf(root)))
        return false;

    const auto relativePath = file.getRelativePathFrom(root)
        .replaceCharacter('\\', '/');
    return favouritePresetPaths.contains(relativePath, true);
}

juce::Array<juce::File>
SimulantAudioProcessorEditor::favouritePresetFiles() const
{
    const auto root = SimulantAudioProcessor::getPresetsDirectory();
    juce::Array<juce::File> files;
    for (const auto& relativePath : favouritePresetPaths)
    {
        const auto file = root.getChildFile(relativePath);
        if (file.existsAsFile() && file.hasFileExtension(presetFileExtension)
            && (file.getParentDirectory() == root || file.isAChildOf(root)))
            files.addIfNotAlreadyThere(file);
    }
    std::sort(files.begin(), files.end(),
              [](const juce::File& first, const juce::File& second)
              {
                  const int nameOrder = first.getFileNameWithoutExtension()
                      .compareNatural(second.getFileNameWithoutExtension(),
                                      true);
                  return nameOrder != 0
                      ? nameOrder < 0
                      : first.getFullPathName().compareNatural(
                            second.getFullPathName(), true) < 0;
              });
    return files;
}

juce::Array<juce::File>
SimulantAudioProcessorEditor::navigationPresetFiles() const
{
    if (favouritesViewSelected)
        return favouritePresetFiles();

    const auto root = SimulantAudioProcessor::getPresetsDirectory();
    auto folder = currentPresetFile.existsAsFile()
        ? currentPresetFile.getParentDirectory()
        : selectedPresetFolder;
    if (! folder.isDirectory()
        || (folder != root && ! folder.isAChildOf(root)))
        folder = root;
    return presetFilesInFolder(folder);
}

void SimulantAudioProcessorEditor::togglePresetFavourite(
    const juce::File& file)
{
    const auto root = SimulantAudioProcessor::getPresetsDirectory();
    if (! file.existsAsFile()
        || (file.getParentDirectory() != root && ! file.isAChildOf(root)))
        return;

    const auto relativePath = file.getRelativePathFrom(root)
        .replaceCharacter('\\', '/');
    const int existing = favouritePresetPaths.indexOf(relativePath, true);
    if (existing >= 0)
        favouritePresetPaths.remove(existing);
    else
        favouritePresetPaths.add(relativePath);
    saveFavouritePresets();
    refreshPresetList();
}

void SimulantAudioProcessorEditor::copyPreset(const juce::File& file)
{
    if (! file.existsAsFile() || ! file.hasFileExtension(presetFileExtension))
        return;
    copiedPresetFile = file;
    information.setText(
        "PRESET COPIED: " + file.getFileNameWithoutExtension()
            + "\nRight-click a real preset folder and choose Paste preset here, or right-click the preset list and choose Paste.",
        juce::dontSendNotification);
}

void SimulantAudioProcessorEditor::pastePresetIntoFolder(
    const juce::File& folder)
{
    const auto root = SimulantAudioProcessor::getPresetsDirectory();
    if (! copiedPresetFile.existsAsFile() || ! folder.isDirectory()
        || (folder != root && ! folder.isAChildOf(root)))
        return;

    const auto baseName = copiedPresetFile.getFileNameWithoutExtension();
    auto destination = folder.getChildFile(
        baseName + presetFileExtension);
    if (destination.exists())
    {
        destination = folder.getChildFile(
            baseName + " Copy" + presetFileExtension);
        int copyNumber = 2;
        while (destination.exists())
            destination = folder.getChildFile(
                baseName + " Copy " + juce::String(copyNumber++)
                    + presetFileExtension);
    }

    if (! copiedPresetFile.copyFileTo(destination))
    {
        information.setText(
            "PRESET PASTE FAILED | The preset file could not be copied.",
            juce::dontSendNotification);
        return;
    }

    selectedPresetFolder = folder;
    favouritesViewSelected = false;
    rebuildPresetFolderTree();
    information.setText(
        "PRESET PASTED: " + destination.getFileNameWithoutExtension()
            + "\nThe copy is independent of the original and can be edited or saved normally.",
        juce::dontSendNotification);
}

void SimulantAudioProcessorEditor::showPresetContextMenu(
    const juce::File& file, juce::Point<int> position)
{
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);
    if (file.existsAsFile())
        menu.addItem(1, "Copy");
    menu.addItem(2, "Paste",
                 copiedPresetFile.existsAsFile()
                    && ! favouritesViewSelected
                    && selectedPresetFolder.isDirectory());
    if (file.existsAsFile() && file.hasFileExtension(presetFileExtension))
    {
        menu.addSeparator();
        menu.addItem(3, "Delete");
    }
    const auto safeThis = juce::Component::SafePointer<
        SimulantAudioProcessorEditor>(this);
    const auto destinationFolder = selectedPresetFolder;
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetScreenArea({ position.x, position.y, 1, 1 })
            .withMinimumWidth(150),
        [safeThis, file, destinationFolder](int result)
        {
            if (auto* editor = safeThis.getComponent())
            {
                if (result == 1)
                    editor->copyPreset(file);
                else if (result == 2)
                    editor->pastePresetIntoFolder(destinationFolder);
                else if (result == 3)
                    editor->confirmDeletePreset(file);
            }
        });
}

void SimulantAudioProcessorEditor::confirmDeletePreset(const juce::File& file)
{
    const auto root = SimulantAudioProcessor::getPresetsDirectory();
    if (closingEditor || presetDeleteWindow != nullptr
        || presetOverwriteWindow != nullptr
        || ! file.existsAsFile() || ! file.hasFileExtension(presetFileExtension)
        || ! file.isAChildOf(root))
        return;

    if (componentThemeEditor != nullptr) componentThemeEditor->setExternalDialogActive(true);
    presetDeleteWindow = std::make_unique<juce::AlertWindow>(
        "Delete Preset?",
        "Are you sure you want to delete the preset '" + file.getFileNameWithoutExtension()
            + "'?\n\nThe preset will be moved to the system Recycle Bin or Trash.",
        juce::AlertWindow::WarningIcon, this);
    presetDeleteWindow->setLookAndFeel(&lookAndFeel);
    presetDeleteWindow->addButton("Cancel", 0,
        juce::KeyPress(juce::KeyPress::escapeKey, 0, 0));
    presetDeleteWindow->addButton("Delete", 1);

    const auto safeThis = juce::Component::SafePointer<
        SimulantAudioProcessorEditor>(this);
    presetDeleteWindow->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safeThis, file](int result)
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || editor->closingEditor
                    || editor->presetDeleteWindow == nullptr)
                    return;

                editor->presetDeleteWindow->setLookAndFeel(nullptr);
                editor->presetDeleteWindow.reset();
                if (result != 1)
                    return;

                const auto rootDirectory = SimulantAudioProcessor::getPresetsDirectory();
                if (! file.existsAsFile() || ! file.hasFileExtension(presetFileExtension)
                    || ! file.isAChildOf(rootDirectory) || ! file.moveToTrash())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Preset Deletion Failed",
                        "The preset could not be moved to the system Recycle Bin or Trash.",
                        "OK", editor);
                    return;
                }

                const auto relativePath = file.getRelativePathFrom(rootDirectory)
                    .replaceCharacter('\\', '/');
                const int favouriteIndex = editor->favouritePresetPaths.indexOf(relativePath, true);
                if (favouriteIndex >= 0)
                {
                    editor->favouritePresetPaths.remove(favouriteIndex);
                    editor->saveFavouritePresets();
                }
                if (editor->copiedPresetFile == file)
                    editor->copiedPresetFile = juce::File();
                if (editor->processor.getCurrentPresetFile() == file)
                    editor->processor.parameters.state.removeProperty("currentPresetPath", nullptr);
                if (editor->currentPresetFile == file)
                    editor->currentPresetFile = juce::File();

                editor->refreshPresetList();
                editor->information.setText(
                    "PRESET DELETED: " + file.getFileNameWithoutExtension()
                        + "\nThe preset has been moved to the system Recycle Bin or Trash.",
                    juce::dontSendNotification);
            }),
        false);
}

void SimulantAudioProcessorEditor::showCreatePresetFolderDialog(
    const juce::File& parentFolder)
{
    const auto root = SimulantAudioProcessor::getPresetsDirectory();
    if (! parentFolder.isDirectory()
        || (parentFolder != root && ! parentFolder.isAChildOf(root)))
        return;

    if (componentThemeEditor != nullptr) componentThemeEditor->setExternalDialogActive(true);
    presetFolderNameWindow = std::make_unique<juce::AlertWindow>(
        "New Preset Folder",
        "Enter a name for the new folder inside "
            + (parentFolder == root ? juce::String("Presets")
                                    : parentFolder.getFileName()) + ".",
        juce::AlertWindow::NoIcon);
    presetFolderNameWindow->setLookAndFeel(&lookAndFeel);
    presetFolderNameWindow->addTextEditor(
        "folderName", {}, "Folder name:");
    presetFolderNameWindow->addButton(
        "Create", 1,
        juce::KeyPress(juce::KeyPress::returnKey, 0, 0));
    presetFolderNameWindow->addButton(
        "Cancel", 0,
        juce::KeyPress(juce::KeyPress::escapeKey, 0, 0));

    const auto safeThis = juce::Component::SafePointer<
        SimulantAudioProcessorEditor>(this);
    presetFolderNameWindow->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safeThis, parentFolder](int result)
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || editor->presetFolderNameWindow == nullptr)
                    return;

                const auto name = editor->presetFolderNameWindow
                    ->getTextEditorContents("folderName").trim();
                editor->presetFolderNameWindow->setLookAndFeel(nullptr);
                editor->presetFolderNameWindow.reset();
                if (result != 1)
                    return;

                if (name.isEmpty() || name == "." || name == ".."
                    || name.containsAnyOf("\\/:*?\"<>|")
                    || name.endsWithChar('.') || name.endsWithChar(' '))
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Invalid Folder Name",
                        "Please use a normal folder name without \\ / : * ? \" < > | or a trailing dot.",
                        "OK", editor);
                    return;
                }

                const auto folder = parentFolder.getChildFile(name);
                if (folder.exists())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Folder Already Exists",
                        "A file or folder with that name already exists.",
                        "OK", editor);
                    return;
                }

                const auto createResult = folder.createDirectory();
                if (createResult.failed())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Folder Creation Failed",
                        createResult.getErrorMessage(), "OK", editor);
                    return;
                }

                editor->selectedPresetFolder = folder;
                editor->favouritesViewSelected = false;
                editor->rebuildPresetFolderTree();
            }),
        false);
}

void SimulantAudioProcessorEditor::confirmDeletePresetFolder(
    const juce::File& folder)
{
    if (folderDeleteDialogActive) return;
    const auto root = SimulantAudioProcessor::getPresetsDirectory();
    if (! folder.isDirectory() || folder == root
        || ! folder.isAChildOf(root))
        return;

    const bool hasContents = folder.getNumberOfChildFiles(
        juce::File::findFilesAndDirectories) > 0;
    const auto message = hasContents
        ? "Delete the folder '" + folder.getFileName()
            + "' and everything inside it?\n\nThis moves the folder, presets and subfolders to the system Recycle Bin or Trash."
        : "Delete the empty folder '" + folder.getFileName()
            + "'?\n\nThis moves it to the system Recycle Bin or Trash.";
    const auto safeThis = juce::Component::SafePointer<
        SimulantAudioProcessorEditor>(this);
    folderDeleteDialogActive = true;
    if (componentThemeEditor != nullptr) componentThemeEditor->setExternalDialogActive(true);
    juce::AlertWindow::showOkCancelBox(
        juce::AlertWindow::WarningIcon,
        "Delete Preset Folder", message,
        "Delete", "Cancel", this,
        juce::ModalCallbackFunction::create(
            [safeThis, folder](int result)
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || editor->closingEditor)
                    return;
                editor->folderDeleteDialogActive = false;
                if (result != 1)
                    return;

                const bool containedCurrentPreset =
                    editor->currentPresetFile.existsAsFile()
                    && editor->currentPresetFile.isAChildOf(folder);
                const bool containedCopiedPreset =
                    editor->copiedPresetFile.existsAsFile()
                    && editor->copiedPresetFile.isAChildOf(folder);
                if (! folder.moveToTrash())
                {
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Folder Deletion Failed",
                        "The preset folder could not be moved to the system Recycle Bin or Trash.",
                        "OK", editor);
                    return;
                }

                const auto rootDirectory =
                    SimulantAudioProcessor::getPresetsDirectory();
                bool favouritesChanged = false;
                for (int index = editor->favouritePresetPaths.size();
                     --index >= 0;)
                {
                    const auto favouriteFile = rootDirectory.getChildFile(
                        editor->favouritePresetPaths[index]);
                    if (favouriteFile.isAChildOf(folder))
                    {
                        editor->favouritePresetPaths.remove(index);
                        favouritesChanged = true;
                    }
                }
                if (favouritesChanged)
                    editor->saveFavouritePresets();
                if (containedCopiedPreset)
                    editor->copiedPresetFile = juce::File();
                if (containedCurrentPreset)
                {
                    editor->currentPresetFile = juce::File();
                    editor->processor.parameters.state.removeProperty(
                        "currentPresetPath", nullptr);
                }

                editor->selectedPresetFolder = rootDirectory;
                editor->favouritesViewSelected = false;
                editor->rebuildPresetFolderTree();
                editor->updatePresetNavigationDisplay();
            }));
}

void SimulantAudioProcessorEditor::showPresetFolderContextMenu(
    const juce::File& folder, bool favourites, juce::Point<int> position)
{
    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);
    menu.addItem(1, "New folder...");
    menu.addItem(2, "Delete folder...",
                 ! favourites
                    && folder != SimulantAudioProcessor::getPresetsDirectory()
                    && folder.isDirectory());
    menu.addSeparator();
    menu.addItem(3, "Paste preset here",
                 ! favourites && copiedPresetFile.existsAsFile()
                    && folder.isDirectory());
    const auto safeThis = juce::Component::SafePointer<
        SimulantAudioProcessorEditor>(this);
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetScreenArea({ position.x, position.y, 1, 1 })
            .withMinimumWidth(150),
        [safeThis, folder, favourites](int result)
        {
            if (auto* editor = safeThis.getComponent())
            {
                if (result == 1)
                    editor->showCreatePresetFolderDialog(
                        favourites
                            ? SimulantAudioProcessor::getPresetsDirectory()
                            : folder);
                else if (result == 2)
                    editor->confirmDeletePresetFolder(folder);
                else if (result == 3)
                    editor->pastePresetIntoFolder(folder);
            }
        });
}

void SimulantAudioProcessorEditor::rebuildPresetFolderTree()
{
    const auto root = SimulantAudioProcessor::getPresetsDirectory();
    root.createDirectory();
    presetFolderTree.setRootItem(nullptr);
    presetFolderRoot.reset();
    presetFolderRoot = std::make_unique<FolderTreeItem>(
        root,
        [this](const juce::File& folder, bool favourites)
        {
            if (favourites)
                selectFavouritePresets();
            else
                selectPresetFolder(folder);
        },
        [this](const juce::File& folder, bool favourites,
               juce::Point<int> position)
        {
            showPresetFolderContextMenu(folder, favourites, position);
        });
    presetFolderTree.setRootItem(presetFolderRoot.get());
    presetFolderRoot->setOpen(true);

    auto target = selectedPresetFolder;
    if (! target.isDirectory()
        || (target != root && ! target.isAChildOf(root)))
        target = root;

    if (auto* item = presetFolderRoot->findItemForDirectory(
            target, favouritesViewSelected))
    {
        for (auto* parent = item->getParentItem(); parent != nullptr;
             parent = parent->getParentItem())
            parent->setOpen(true);
        item->setSelected(true, true, juce::sendNotification);
        presetFolderTree.scrollToKeepItemVisible(item);
    }
    else
    {
        selectedPresetFolder = root;
        presetFolderRoot->setSelected(true, true, juce::sendNotification);
    }
}

void SimulantAudioProcessorEditor::selectPresetFolder(
    const juce::File& folder)
{
    const auto root = SimulantAudioProcessor::getPresetsDirectory();
    if (! folder.isDirectory()
        || (folder != root && ! folder.isAChildOf(root)))
        return;

    favouritesViewSelected = false;
    selectedPresetFolder = folder;
    refreshPresetList();
}

void SimulantAudioProcessorEditor::selectFavouritePresets()
{
    favouritesViewSelected = true;
    refreshPresetList();
}

void SimulantAudioProcessorEditor::refreshPresetList()
{
    visiblePresetFiles = favouritesViewSelected
        ? favouritePresetFiles()
        : presetFilesInFolder(selectedPresetFolder);

    presetList.updateContent();
    presetList.deselectAllRows();
    if ((favouritesViewSelected && isPresetFavourite(currentPresetFile))
        || (! favouritesViewSelected
            && currentPresetFile.getParentDirectory() == selectedPresetFolder))
        for (int index = 0; index < visiblePresetFiles.size(); ++index)
            if (visiblePresetFiles[index] == currentPresetFile)
            {
                selectedPresetBrowserColumn = index % 2;
                presetList.selectRow(index / 2);
                break;
            }
    presetList.repaint();
    updatePresetNavigationDisplay();
}

void SimulantAudioProcessorEditor::updatePresetNavigationDisplay()
{
    const auto files = navigationPresetFiles();
    const bool hasPresets = ! files.isEmpty();
    previousPresetButton.setEnabled(hasPresets);
    nextPresetButton.setEnabled(hasPresets);

    if (currentPresetFile != juce::File())
    {
        currentPresetLabel.setText(
            currentPresetFile.getFileNameWithoutExtension(),
            juce::dontSendNotification);
        currentPresetLabel.setTooltip(currentPresetFile.getFullPathName());
    }
    else
    {
        currentPresetLabel.setText("NO PRESET", juce::dontSendNotification);
        currentPresetLabel.setTooltip({});
    }
}

bool SimulantAudioProcessorEditor::handlePresetCursorKey(int direction)
{
    auto& keyDown = direction < 0
        ? previousPresetKeyDown : nextPresetKeyDown;
    if (! keyDown)
        stepPreset(direction);
    keyDown = true;
    return true;
}

void SimulantAudioProcessorEditor::stepPreset(int direction)
{
    const auto files = navigationPresetFiles();
    if (files.isEmpty())
    {
        information.setText(
            "PRESET NAVIGATION | No presets are available in the selected folder.",
            juce::dontSendNotification);
        updatePresetNavigationDisplay();
        return;
    }

    int currentIndex = files.indexOf(currentPresetFile);
    if (currentIndex < 0)
        currentIndex = direction >= 0 ? -1 : 0;
    const int nextIndex = (currentIndex + (direction >= 0 ? 1 : -1)
                           + files.size()) % files.size();
    loadPresetFile(files[nextIndex]);
}

void SimulantAudioProcessorEditor::showPresetQuickMenu()
{
    const auto files = navigationPresetFiles();
    if (files.isEmpty())
    {
        information.setText(
            "PRESET MENU | No presets are available in the current folder.",
            juce::dontSendNotification);
        return;
    }

    const auto safeThis = juce::Component::SafePointer<
        SimulantAudioProcessorEditor>(this);
    auto quickList = std::make_unique<PresetPopupList>(
        files, currentPresetFile, processor.componentPalette(),
        [safeThis](const juce::File& file)
        {
            if (auto* editor = safeThis.getComponent())
                editor->loadPresetFile(file);
        });

    juce::PopupMenu menu;
    menu.setLookAndFeel(&lookAndFeel);
    menu.addCustomItem(1, std::move(quickList), nullptr, "Preset list");
    menu.showMenuAsync(
        juce::PopupMenu::Options()
            .withTargetComponent(&currentPresetLabel)
            .withTargetScreenArea(currentPresetLabel.getScreenBounds())
            .withPreferredPopupDirection(
                juce::PopupMenu::Options::PopupDirection::downwards)
            .withMinimumWidth(220)
            .withMaximumNumColumns(1));
}

int SimulantAudioProcessorEditor::getNumRows()
{
    return (visiblePresetFiles.size() + 1) / 2;
}

void SimulantAudioProcessorEditor::paintListBoxItem(
    int row, juce::Graphics& g, int width, int height, bool rowIsSelected)
{
    const int firstColumnWidth = width / 2;
    for (int column = 0; column < 2; ++column)
    {
        const int index = row * 2 + column;
        if (! juce::isPositiveAndBelow(index, visiblePresetFiles.size()))
            continue;

        const int cellX = column == 0 ? 0 : firstColumnWidth;
        const int cellWidth = column == 0
            ? firstColumnWidth : width - firstColumnWidth;
        const auto& file = visiblePresetFiles.getReference(index);
        const bool isSelected = rowIsSelected
                             && column == selectedPresetBrowserColumn;
        if (isSelected)
        {
            g.setColour(templateTheme::ink(*this, presetAccentColour).withAlpha(0.30f));
            g.fillRoundedRectangle(static_cast<float>(cellX + 2), 1.0f,
                                   static_cast<float>(cellWidth - 4),
                                   static_cast<float>(height - 2), 3.0f);
        }

        const bool isCurrent = file == currentPresetFile;
        const bool isFavourite = isPresetFavourite(file);
        g.setColour(isFavourite ? templateTheme::ink(*this, knobIndicatorColour)
                                : templateTheme::ink(*this, knobLabelColour).darker(0.25f));
        g.fillPath(makeStarPath({ static_cast<float>(cellX + 7),
                                 static_cast<float>(height) * 0.5f - 5.0f,
                                 10.0f, 10.0f }));
        g.setColour(isCurrent ? templateTheme::ink(*this, knobIndicatorColour) : templateTheme::ink(*this, knobValueColour));
        g.setFont(juce::Font(juce::FontOptions(
            11.0f, isCurrent ? juce::Font::bold : juce::Font::plain)));
        g.drawFittedText(file.getFileNameWithoutExtension(), cellX + 24, 0,
                         juce::jmax(0, cellWidth - 48), height,
                         juce::Justification::centredLeft, 1);
        if (isCurrent)
        {
            g.setColour(templateTheme::ink(*this, knobIndicatorColour));
            g.fillEllipse(static_cast<float>(cellX + cellWidth - 18),
                          static_cast<float>(height) * 0.5f - 3.0f,
                          6.0f, 6.0f);
        }
    }
}

void SimulantAudioProcessorEditor::listBoxItemClicked(
    int row, const juce::MouseEvent& event)
{
    const int eventWidth = event.eventComponent != nullptr
        ? event.eventComponent->getWidth() : presetList.getWidth();
    const int clickedColumn = event.position.x
        >= static_cast<float>(eventWidth) * 0.5f ? 1 : 0;
    const int clickedIndex = row * 2 + clickedColumn;
    if (! juce::isPositiveAndBelow(clickedIndex, visiblePresetFiles.size()))
    {
        if (event.mods.isPopupMenu())
            showPresetContextMenu({}, event.getScreenPosition());
        return;
    }
    selectedPresetBrowserColumn = clickedColumn;
    presetList.repaintRow(row);
    const int index = row * 2 + selectedPresetBrowserColumn;
    if (! juce::isPositiveAndBelow(index, visiblePresetFiles.size()))
        return;

    const int firstColumnWidth = eventWidth / 2;
    const int cellX = selectedPresetBrowserColumn == 0
        ? 0 : firstColumnWidth;
    const float positionInCell = event.position.x
        - static_cast<float>(cellX);
    const auto file = visiblePresetFiles[index];
    if (event.mods.isPopupMenu())
    {
        showPresetContextMenu(file, event.getScreenPosition());
        return;
    }
    if (positionInCell >= 3.0f && positionInCell <= 22.0f)
    {
        togglePresetFavourite(file);
        return;
    }
    loadPresetFile(file);
}

void SimulantAudioProcessorEditor::returnKeyPressed(int row)
{
    loadPresetAtBrowserCell(row, selectedPresetBrowserColumn);
}

void SimulantAudioProcessorEditor::selectedRowsChanged(int row)
{
    if (row < 0)
        return;

    if (! juce::isPositiveAndBelow(
            row * 2 + selectedPresetBrowserColumn,
            visiblePresetFiles.size()))
        selectedPresetBrowserColumn = 0;

    presetList.repaintRow(row);
}

void SimulantAudioProcessorEditor::loadPresetAtBrowserCell(
    int row, int column)
{
    const int index = row * 2 + juce::jlimit(0, 1, column);
    if (! juce::isPositiveAndBelow(index, visiblePresetFiles.size()))
        return;

    loadPresetFile(visiblePresetFiles[index]);
}

void SimulantAudioProcessorEditor::loadPresetFile(const juce::File& file)
{
    const bool preserveMix = mixLockButton.getToggleState();
    const double mixToPreserve = lockedMixValue;
    const juce::ScopedValueSetter<bool> mixRestoreGuard(
        restoringLockedMix, preserveMix);
    const auto result = processor.loadPresetFromFile(file);
    if (result.failed())
    {
        information.setText("PRESET LOAD FAILED | " + result.getErrorMessage(),
                            juce::dontSendNotification);
        return;
    }

    if (preserveMix)
    {
        setParameterActualValue(
            processor.parameters.getParameter("mix"),
            static_cast<float>(mixToPreserve));
        lockedMixValue = mixToPreserve;
    }

    currentPresetFile = file;
    selectedPresetFolder = file.getParentDirectory();
    if (presetBrowserOpen)
        refreshPresetList();
    else
        updatePresetNavigationDisplay();
    information.setText(
        "PRESET LOADED: " + file.getFileNameWithoutExtension()
            + "\nClick another preset to load it, or use the Save As... button to save a copy.",
        juce::dontSendNotification);
}

void SimulantAudioProcessorEditor::saveCurrentPreset()
{
    if (currentPresetFile == juce::File())
    {
        showPresetSaveAs();
        return;
    }

    requestPresetSave(currentPresetFile, false);
}

void SimulantAudioProcessorEditor::requestPresetSave(const juce::File& file, bool saveAs)
{
    if (closingEditor || presetOverwriteWindow != nullptr
        || presetDeleteWindow != nullptr)
        return;

    if (! file.existsAsFile())
    {
        writePresetFile(file, saveAs, false);
        return;
    }

    if (componentThemeEditor != nullptr) componentThemeEditor->setExternalDialogActive(true);
    presetOverwriteWindow = std::make_unique<juce::AlertWindow>(
        "Overwrite Preset?",
        "Are you sure you want to overwrite the preset '" + file.getFileNameWithoutExtension()
            + "'?\n\nThe existing preset will be replaced with the current settings.",
        juce::AlertWindow::WarningIcon, this);
    presetOverwriteWindow->setLookAndFeel(&lookAndFeel);
    presetOverwriteWindow->addButton("Cancel", 0,
        juce::KeyPress(juce::KeyPress::escapeKey, 0, 0));
    presetOverwriteWindow->addButton("Overwrite", 1);

    const auto safeThis = juce::Component::SafePointer<
        SimulantAudioProcessorEditor>(this);
    presetOverwriteWindow->enterModalState(
        true,
        juce::ModalCallbackFunction::create(
            [safeThis, file, saveAs](int result)
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || editor->closingEditor
                    || editor->presetOverwriteWindow == nullptr)
                    return;

                editor->presetOverwriteWindow->setLookAndFeel(nullptr);
                editor->presetOverwriteWindow.reset();
                if (result == 1)
                    editor->writePresetFile(file, saveAs, true);
            }),
        false);
}

void SimulantAudioProcessorEditor::writePresetFile(const juce::File& file, bool saveAs,
                                          bool overwriteConfirmed)
{
    // Recheck the destination before writing, in case a new file appeared.
    if (! overwriteConfirmed && file.existsAsFile())
    {
        requestPresetSave(file, saveAs);
        return;
    }

    const auto result = processor.savePresetToFile(file);
    if (result.failed())
    {
        information.setText("PRESET SAVE FAILED | " + result.getErrorMessage(),
                            juce::dontSendNotification);
        return;
    }

    if (saveAs)
    {
        currentPresetFile = file;
        selectedPresetFolder = file.getParentDirectory();
        rebuildPresetFolderTree();
    }
    else
    {
        refreshPresetList();
    }
    updatePresetNavigationDisplay();
    information.setText(
        juce::String(saveAs ? "PRESET SAVED AS: " : "PRESET SAVED: ")
            + file.getFileNameWithoutExtension()
            + (overwriteConfirmed
                ? "\nThe preset file has been overwritten with the latest settings."
                : "\nThe preset has been saved."),
        juce::dontSendNotification);
}

void SimulantAudioProcessorEditor::showPresetSaveAs()
{
    if (presetChooserActive) return;
    const auto root = SimulantAudioProcessor::getPresetsDirectory();
    root.createDirectory();
    auto destinationFolder = selectedPresetFolder;
    if (! destinationFolder.isDirectory()
        || (destinationFolder != root
            && ! destinationFolder.isAChildOf(root)))
        destinationFolder = root;

    const auto suggestedName = currentPresetFile == juce::File()
        ? juce::String("New Preset")
        : currentPresetFile.getFileNameWithoutExtension();
    const auto suggestedFile = destinationFolder.getChildFile(
        suggestedName + presetFileExtension);
    presetChooserActive = true;
    if (componentThemeEditor != nullptr) componentThemeEditor->setExternalDialogActive(true);
    presetFileChooser = std::make_unique<juce::FileChooser>(
        "Save Simulant Preset As", suggestedFile,
        "*" + juce::String(presetFileExtension), true, false, this);
    const auto safeThis = juce::Component::SafePointer<
        SimulantAudioProcessorEditor>(this);
    presetFileChooser->launchAsync(
        juce::FileBrowserComponent::saveMode
            | juce::FileBrowserComponent::canSelectFiles,
        [safeThis](const juce::FileChooser& chooser)
        {
            const auto chosenFile = chooser.getResult();
            juce::MessageManager::callAsync([safeThis, chosenFile]() mutable
            {
                auto* editor = safeThis.getComponent();
                if (editor == nullptr || editor->closingEditor)
                    return;
                editor->presetChooserActive = false;
                editor->presetFileChooser.reset();
                auto file = chosenFile;
                if (file == juce::File())
                    return;
                if (! file.hasFileExtension(presetFileExtension))
                    file = file.withFileExtension(presetFileExtension);

                const auto rootDirectory =
                    SimulantAudioProcessor::getPresetsDirectory();
                const auto parentDirectory = file.getParentDirectory();
                if (parentDirectory != rootDirectory
                    && ! parentDirectory.isAChildOf(rootDirectory))
                {
                    editor->information.setText(
                        "PRESET SAVE FAILED | Presets must be saved inside the Simulant Presets folder.",
                        juce::dontSendNotification);
                    return;
                }

                editor->requestPresetSave(file, true);
            });
        });
}

void SimulantAudioProcessorEditor::paintVinylHeader(juce::Graphics& g) const
{
    namespace v = simulantfx::vinyl;
    const auto d = v::unpackDisplay(processor.getVinylDisplayWord());
    const auto active = d.mode != v::DisplayMode::off;
    const auto locked = d.mode == v::DisplayMode::locked || d.mode == v::DisplayMode::releasing;
    const auto themeAccent = this->themeAccent();
    const auto skipAccent = templateTheme::ink(lookAndFeel, juce::Colour(0xffb78cff));
    const auto scratchAccent = templateTheme::ink(lookAndFeel, juce::Colour(0xffd17b5b));
    const auto dustAccent = templateTheme::ink(lookAndFeel, tempoSyncLedColour);
    const auto statusColour = skipAccent.withAlpha(active ? 1.0f : .35f);
    const auto positionColour = themeAccent.withAlpha(active ? 1.0f : .35f);
    const auto base = templateTheme::colour(processor.componentPalette(), templateTheme::mainPanelBackground);
    g.setColour(base);
    g.fillRoundedRectangle(310.0f, 5.0f, 314.0f, 43.0f, 5.0f);
    g.setColour(templateTheme::ink(lookAndFeel, knobTrackColour));
    g.drawRoundedRectangle(310.0f, 5.0f, 314.0f, 43.0f, 5.0f, 1.0f);
    constexpr float cx = 332.0f, cy = 26.5f, radius = 16.0f;
    constexpr float tau = juce::MathConstants<float>::twoPi;
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff30353b)));
    g.fillEllipse(cx - radius, cy - radius, radius * 2, radius * 2);
    g.setColour(templateTheme::ink(lookAndFeel, knobTrackColour));
    for (float r : { 7.0f, 10.0f, 13.0f, 16.0f })
        g.drawEllipse(cx - r, cy - r, r * 2, r * 2, .7f);
    if (d.span > 0.0f)
    {
        juce::Path arc;
        const float start = locked ? 0.0f : v::retraceStart;
        arc.addCentredArc(cx, cy, 14.0f, 14.0f, 0.0f, start * tau, (start + d.span) * tau, true);
        g.setColour(statusColour.withAlpha(.65f));
        g.strokePath(arc, juce::PathStrokeType(2.5f));
    }
    const auto marker = [&](float phase, float r0, float r1, juce::Colour c) {
        const auto angle = phase * tau;
        g.setColour(c);
        g.drawLine(cx + std::sin(angle) * r0, cy - std::cos(angle) * r0,
                   cx + std::sin(angle) * r1, cy - std::cos(angle) * r1, 1.4f);
    };
    if (!locked && d.dust) for (float a : { .047f, .129f, .281f, .394f, .573f, .694f, .913f })
        marker(a, 10.0f, 12.0f, dustAccent);
    if (!locked && d.scratch) marker(.217f, 8.0f, 15.0f, scratchAccent);
    marker(d.phase, 3.0f, 15.0f, positionColour);
    // One revolution, with the actual DSP replay window and position.
    constexpr float x = 356.0f, w = 186.0f;
    g.setFont(juce::FontOptions(10.0f));
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colours::lightgrey).withAlpha(active ? .9f : .4f));
    g.drawText("GROOVE", 356, 6, 74, 12, juce::Justification::centredLeft);
    g.drawText(locked ? "LOCKED GROOVE" : "RETRACE WINDOW", 430, 6, 112, 12, juce::Justification::centredRight);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff30353b)));
    g.fillRoundedRectangle(x, 20.0f, w, 9.0f, 2.0f);
    if (d.span > 0.0f)
    {
        const float start = locked ? 0.0f : v::retraceStart;
        g.setColour(statusColour.withAlpha(.35f + .55f * d.amount));
        g.fillRoundedRectangle(x + w * start, 20.0f, w * d.span, 9.0f, 2.0f);
    }
    g.setColour(positionColour);
    g.drawLine(x + w * d.phase, 18.0f, x + w * d.phase, 31.0f, 1.5f);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colours::lightgrey).withAlpha(.65f));
    g.drawText("ONE REVOLUTION", 356, 32, 186, 12, juce::Justification::centred);
    const char* status = "Normal";
    switch (d.mode)
    {
        case v::DisplayMode::off: status = "Idle"; break;
        case v::DisplayMode::buffering: status = "Buffering"; break;
        case v::DisplayMode::retrace: status = "Retrace"; break;
        case v::DisplayMode::locked: status = "Locked"; break;
        case v::DisplayMode::releasing: status = "Releasing"; break;
        default: break;
    }
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.setColour(statusColour);
    g.drawText(status, 546, 8, 74, 16, juce::Justification::centred);
    g.setFont(juce::FontOptions(10.0f));
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colours::lightgrey).withAlpha(active ? .8f : .4f));
    g.drawText(juce::String(juce::roundToInt(d.amount * 100.0f)) + "% replay",
               546, 26, 74, 15, juce::Justification::centred);
}

void SimulantAudioProcessorEditor::paintDynamicsHeader(juce::Graphics& g) const
{
    using namespace simulantfx::dynamics::display;
    const auto inputColour = templateTheme::ink(lookAndFeel, juce::Colour(0xff69717b));
    const auto outputColour = templateTheme::ink(lookAndFeel, tempoSyncLedColour);
    const auto grColour = templateTheme::ink(lookAndFeel, linkLedColour);
    const auto ceilingColour = templateTheme::ink(lookAndFeel, juce::Colour(0xffd95757));
    g.setColour(templateTheme::colour(processor.componentPalette(), templateTheme::mainPanelBackground));
    g.fillRoundedRectangle(310.0f, 5.0f, 314.0f, 43.0f, 5.0f);
    g.setColour(templateTheme::ink(lookAndFeel, knobTrackColour));
    g.drawRoundedRectangle(310.0f, 5.0f, 314.0f, 43.0f, 5.0f, 1.0f);
    constexpr float x=375.0f, w=188.0f, top=8.0f, bottom=45.0f;
    constexpr float centre=(top+bottom)*0.5f, radius=(bottom-top)*0.5f;
    constexpr float dx=w/static_cast<float>(frameCount);
    const auto amplitude = [radius](float peak) noexcept { return radius*std::sqrt(std::clamp(peak/peakScale,0.0f,1.0f)); };
    g.setColour(templateTheme::ink(lookAndFeel, knobTrackColour));
    g.drawHorizontalLine(static_cast<int>(centre), x, x+w);
    g.drawVerticalLine(370, 9.0f, 44.0f);
    g.drawVerticalLine(568, 9.0f, 44.0f);
    const auto count = dynamicsDisplay.count;
    if (count != 0)
    {
        juce::Path reductionTrace;
        for (std::size_t i=0; i<count; ++i)
        {
            const auto& f = dynamicsDisplay.frames[i];
            const float px=x+(static_cast<float>(frameCount-count+i)+0.5f)*dx;
            const float in=amplitude(f.input), out=amplitude(f.output);
            g.setColour(inputColour);
            g.drawLine(px, centre-in, px, centre+in, dx*0.92f);
            g.setColour(outputColour.withAlpha(0.9f));
            g.drawLine(px, centre-out, px, centre+out, dx*0.60f);
            const float ry=top+(bottom-top)*std::clamp(f.reduction/24.0f,0.0f,1.0f);
            if (i==0) reductionTrace.startNewSubPath(px,ry);
            else reductionTrace.lineTo(px,ry);
        }
        const float cy=centre-amplitude(dynamicsDisplay.frames[count-1].ceiling);
        g.setColour(ceilingColour.withAlpha(0.9f));
        g.drawLine(x, cy, x + w, cy, 1.1f);
        g.setColour(grColour);
        if (count==1)
        {
            const float ry=top+(bottom-top)*std::clamp(dynamicsDisplay.frames[0].reduction/24.0f,0.0f,1.0f);
            g.fillEllipse(x+w-dx,ry-0.8f,1.6f,1.6f);
        }
        else g.strokePath(reductionTrace, juce::PathStrokeType(1.3f));
    }
    const auto legend = [this, &g](int rowY, const juce::String& text, juce::Colour colour)
    {
        g.setColour(colour);
        g.fillRect(316, rowY+4, 7, 3);
        g.setColour(templateTheme::ink(lookAndFeel, knobValueColour));
        g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        g.drawText(text,328,rowY,39,10,juce::Justification::centredLeft);
    };
    legend(7,"IN",inputColour);
    legend(17,"OUT",outputColour);
    legend(27,"GR",grColour);
    legend(37,"CEIL",ceilingColour);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7)));
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("GR",571,6,49,13,juce::Justification::centred);
    g.setColour(grColour);
    g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    const auto value = count != 0 ? dynamicsDisplay.frames[count-1].reduction : 0.0f;
    const juce::String readout = count == 0 ? juce::String("--") : juce::String(value>0.0f?-value:0.0f,1);
    g.drawText(readout,571,18,49,17,juce::Justification::centred);
    g.setColour(templateTheme::ink(lookAndFeel, knobLabelColour));
    g.setFont(juce::FontOptions(9.0f));
    g.drawText("dB",571,35,49,10,juce::Justification::centred);
}


void SimulantAudioProcessorEditor::paintSpaceHeader(juce::Graphics& g) const
{
    using namespace simulantfx;
    const auto* preVal = processor.parameters.getRawParameterValue(space::parameters[space::predelay].id);
    const auto* sizeVal = processor.parameters.getRawParameterValue(space::parameters[space::size].id);
    const auto* decayVal = processor.parameters.getRawParameterValue(space::parameters[space::decay].id);
    const auto* earlyVal = processor.parameters.getRawParameterValue(space::parameters[space::early].id);
    const auto* diffuseVal = processor.parameters.getRawParameterValue(space::parameters[space::diffusion].id);
    const auto* dampVal = processor.parameters.getRawParameterValue(space::parameters[space::damp].id);
    const auto* springVal = processor.parameters.getRawParameterValue(space::parameters[space::spring].id);
    const auto* grainVal = processor.parameters.getRawParameterValue(space::parameters[space::grain].id);

    const float preMs = preVal != nullptr ? preVal->load() : 10.0f;
    const auto* profileVal = processor.parameters.getRawParameterValue(space::parameters[space::profile].id);
    const auto& responseProfile = space::profiles[static_cast<std::size_t>(juce::jlimit(0, 5,
        juce::roundToInt(profileVal != nullptr ? profileVal->load() : 0.0f)))];
    const float sizePct = std::clamp((sizeVal != nullptr ? sizeVal->load() : 100.0f) * responseProfile.size, 15.0f, 300.0f);
    const float decaySeconds = decayVal != nullptr ? decayVal->load() : 3.5f;
    const float earlyPct = earlyVal != nullptr ? earlyVal->load() : 0.0f;
    const float diffusePct = std::min(100.0f, (diffuseVal != nullptr ? diffuseVal->load() : 85.0f) * responseProfile.diffusion);
    const float dampPct = dampVal != nullptr ? dampVal->load() : 30.0f;
    const float springPct = media::mix(springVal != nullptr ? springVal->load() : 0.0f, 100.0f, responseProfile.spring);
    const float grainPct = media::mix(grainVal != nullptr ? grainVal->load() : 0.0f, 100.0f, responseProfile.grain);

    const auto preColour = templateTheme::ink(lookAndFeel, juce::Colour(0xff9aa2ad));
    const auto earlyColour = templateTheme::ink(lookAndFeel, spaceEarlyColour);
    const auto tailColour = templateTheme::ink(lookAndFeel, juce::Colour(0xff55c96b));
    const auto springColour = templateTheme::ink(lookAndFeel, juce::Colour(0xffd95757));
    const auto separatorColour = templateTheme::ink(lookAndFeel, juce::Colour(0xff41464e));
    const auto base = templateTheme::colour(processor.componentPalette(), templateTheme::mainPanelBackground);
    g.setColour(base);
    g.fillRoundedRectangle(310.0f, 5.0f, 314.0f, 43.0f, 5.0f);
    g.setColour(templateTheme::ink(lookAndFeel, knobTrackColour));
    g.drawRoundedRectangle(310.0f, 5.0f, 314.0f, 43.0f, 5.0f, 1.0f);

    constexpr int leftSepX = 370;
    constexpr int rightSepX = 568;
    g.setColour(separatorColour);
    g.drawVerticalLine(leftSepX, 9.0f, 44.0f);
    g.drawVerticalLine(rightSepX, 9.0f, 44.0f);

    struct LegendItem { const char* text; juce::Colour colour; int y; };
    const LegendItem items[] { { "PRE", preColour, 11 }, { "EARLY", earlyColour, 20 }, { "TAIL", tailColour, 29 }, { "SPRING", springColour, 38 } };
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    for (const auto& item : items)
    {
        g.setColour(item.colour);
        g.fillRect(318.0f, static_cast<float>(item.y), 6.0f, 2.0f);
        g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7)));
        g.drawText(item.text, 328, item.y - 4, 39, 10, juce::Justification::centredLeft);
    }

    const float x = static_cast<float>(leftSepX + 5);
    const float w = static_cast<float>(rightSepX - leftSepX - 10);
    const float y = 9.0f;
    const float h = 35.0f;
    const float centre = y + h * 0.5f;
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff0f1318)));
    g.fillRoundedRectangle(x, y, w, h, 2.0f);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff343940)));
    g.drawRoundedRectangle(x, y, w, h, 2.0f, 0.8f);

    const float preNorm = juce::jlimit(0.0f, 1.0f, preMs / 200.0f);
    const float preWidth = w * (0.08f + 0.24f * preNorm);
    g.setColour(preColour.withAlpha(0.12f));
    g.fillRoundedRectangle(x, y, preWidth, h, 2.0f);

    const float earlyAmt = juce::jlimit(0.0f, 1.0f, earlyPct / 100.0f);
    if (earlyAmt > 0.001f)
    {
        g.setColour(earlyColour.withAlpha(0.95f));
        const int spikes = 3 + juce::roundToInt(3.0f * earlyAmt);
        for (int i = 0; i < spikes; ++i)
        {
            const float t = static_cast<float>(i + 1) / static_cast<float>(spikes + 1);
            const float px = x + preWidth + 5.0f + t * (w * 0.22f + w * 0.08f * earlyAmt);
            const float amp = h * (0.18f + 0.18f * (1.0f - t)) * (0.45f + 0.55f * earlyAmt);
            g.drawLine(px, centre - amp * 0.55f, px, centre + amp * 0.25f, 1.2f);
        }
    }

    const float decayNorm = juce::jlimit(0.0f, 1.0f, (decaySeconds * responseProfile.decay - 0.1f) / (24.0f - 0.1f));
    const float sizeNorm = juce::jlimit(0.0f, 1.0f, (sizePct - 15.0f) / (300.0f - 15.0f));
    const float diffuseNorm = juce::jlimit(0.0f, 1.0f, diffusePct / 100.0f);
    const float dampNorm = juce::jlimit(0.0f, 1.0f, dampPct / 100.0f);
    const float grainNorm = juce::jlimit(0.0f, 1.0f, grainPct / 100.0f);
    juce::Path tailPath;
    const float startX = x + preWidth + 2.0f;
    const float decayReach = std::min(w * (0.42f + 0.48f * decayNorm), x + w - startX - 1.0f);
    for (int i = 0; i <= 96; ++i)
    {
        const float t = static_cast<float>(i) / 96.0f;
        const float px = startX + t * juce::jmax(8.0f, decayReach);
        const float env = std::exp(-t * (1.8f + 4.5f * (1.0f - decayNorm)));
        const float density = 0.55f + 0.45f * diffuseNorm;
        const float modulation = std::sin(t * juce::MathConstants<float>::twoPi * (5.0f + 11.0f * density));
        const float jag = (0.10f + 0.22f * grainNorm) * modulation * env;
        const float amp = h * (0.32f + 0.14f * sizeNorm) * env * (1.0f - 0.28f * dampNorm);
        const float py = centre - amp * (0.55f + jag);
        if (i == 0) tailPath.startNewSubPath(px, py); else tailPath.lineTo(px, py);
    }
    g.setColour(tailColour.withAlpha(0.95f));
    g.strokePath(tailPath, juce::PathStrokeType(1.6f));

    const float springAmt = juce::jlimit(0.0f, 1.0f, springPct / 100.0f);
    if (springAmt > 0.001f)
    {
        juce::Path springPath;
        for (int i = 0; i <= 96; ++i)
        {
            const float t = static_cast<float>(i) / 96.0f;
            const float px = startX + t * juce::jmax(8.0f, decayReach);
            const float env = std::exp(-t * (2.2f + 3.2f * (1.0f - decayNorm)));
            const float osc = std::sin(t * juce::MathConstants<float>::twoPi * (9.0f + 12.0f * springAmt));
            const float amp = h * 0.18f * springAmt * env;
            const float py = centre + osc * amp;
            if (i == 0) springPath.startNewSubPath(px, py); else springPath.lineTo(px, py);
        }
        g.setColour(springColour.withAlpha(0.92f));
        g.strokePath(springPath, juce::PathStrokeType(1.25f));
    }

    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff6f7782)).withAlpha(0.45f));
    g.drawHorizontalLine(juce::roundToInt(centre), x, x + w);

    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7)));
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("DECAY", 571, 6, 50, 13, juce::Justification::centred);
    g.setColour(templateTheme::ink(lookAndFeel, linkLedColour));
    g.setFont(juce::FontOptions(16.0f, juce::Font::bold));
    g.drawText(juce::String(decaySeconds, 1), 574, 18, 44, 14, juce::Justification::centred);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff8d949e)));
    g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    g.drawText("s", 574, 32, 44, 9, juce::Justification::centred);
}

void SimulantAudioProcessorEditor::paintEchoHeader(juce::Graphics& g) const
{
    using namespace simulantfx;
    const auto value = [this](const auto& info)
    {
        if (auto* param = processor.parameters.getParameter(info.id))
            return param->convertFrom0to1(processor.getSequencerAnimatedNormalised(info.id).value_or(param->getValue()));
        return info.initial;
    };

    namespace e = simulantfx::echo;
    const bool sync = value(e::parameters[e::sync]) >= 0.5f;
    const float baseMs = sync
        ? e::syncedTimeMs(value(e::parameters[e::division]), processor.getCurrentBpm())
        : value(e::parameters[e::time]);
    const int headCount = juce::jlimit(1, 3, juce::roundToInt(value(e::parameters[e::heads])));
    const float spacing = juce::jlimit(0.0f, 1.0f, value(e::parameters[e::spacing]) / 100.0f);
    const float feedback = juce::jlimit(0.0f, 1.0f, value(e::parameters[e::feedback]) / 100.0f);
    const float smear = juce::jlimit(0.0f, 1.0f, value(e::parameters[e::smear]) / 100.0f);
    const float wow = juce::jlimit(0.0f, 1.0f, value(e::parameters[e::wow]) / 100.0f);
    const float flutter = juce::jlimit(0.0f, 1.0f, value(e::parameters[e::flutter]) / 100.0f);
    const juce::String timeText = sync
        ? juce::String(e::divisionNames[static_cast<std::size_t>(juce::jlimit(0, 8, juce::roundToInt(value(e::parameters[e::division]))))])
        : juce::String(juce::roundToInt(baseMs)) + " ms";

    const auto head1 = templateTheme::ink(lookAndFeel, juce::Colour(0xff65cbb9));
    const auto head2 = templateTheme::ink(lookAndFeel, juce::Colour(0xff55c96b));
    const auto head3 = templateTheme::ink(lookAndFeel, juce::Colour(0xff9b79d1));
    const auto separatorColour = templateTheme::ink(lookAndFeel, juce::Colour(0xff41464e));
    g.setColour(templateTheme::colour(processor.componentPalette(), templateTheme::mainPanelBackground));
    g.fillRoundedRectangle(310.0f, 5.0f, 314.0f, 43.0f, 5.0f);
    g.setColour(templateTheme::ink(lookAndFeel, knobTrackColour));
    g.drawRoundedRectangle(310.0f, 5.0f, 314.0f, 43.0f, 5.0f, 1.0f);
    constexpr int leftSepX = 370;
    constexpr int rightSepX = 568;
    g.setColour(separatorColour);
    g.drawVerticalLine(leftSepX, 9.0f, 44.0f);
    g.drawVerticalLine(rightSepX, 9.0f, 44.0f);

    struct LegendItem { const char* text; juce::Colour colour; int y; };
    const LegendItem items[] { { "H1", head1, 11 }, { "H2", head2, 20 }, { "H3", head3, 29 }, { "FB", templateTheme::ink(lookAndFeel, juce::Colour(0xffd95757)), 38 } };
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    for (const auto& item : items)
    {
        g.setColour(item.colour);
        g.fillRect(318.0f, static_cast<float>(item.y), 6.0f, 2.0f);
        g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7)));
        g.drawText(item.text, 328, item.y - 4, 39, 10, juce::Justification::centredLeft);
    }

    const float x = static_cast<float>(leftSepX + 5);
    const float w = static_cast<float>(rightSepX - leftSepX - 10);
    const float y = 9.0f;
    const float h = 35.0f;
    const float centre = y + h * 0.5f;
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff0f1318)));
    g.fillRoundedRectangle(x, y, w, h, 2.0f);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff343940)));
    g.drawRoundedRectangle(x, y, w, h, 2.0f, 0.8f);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff6f7782)).withAlpha(0.35f));
    g.drawHorizontalLine(juce::roundToInt(centre), x, x + w);

    const float intervals[] { 1.0f, juce::jmax(0.08f, 1.0f - 0.32f * spacing), juce::jmax(0.05f, 1.0f - 0.64f * spacing) };
    const juce::Colour colours[] { head1, head2, head3 };
    for (int i = 0; i < headCount; ++i)
    {
        const float tapPos = x + (intervals[i] * 0.78f + 0.08f) * w;
        const float amp = h * (0.38f - 0.08f * static_cast<float>(i));
        g.setColour(colours[i].withAlpha(0.95f));
        g.drawLine(tapPos, centre - amp * 0.65f, tapPos, centre + amp * 0.65f, 1.4f);
        // smear trail
        if (smear > 0.001f)
        {
            g.setColour(colours[i].withAlpha(0.20f + 0.35f * smear));
            const float trail = 8.0f + 20.0f * smear;
            g.drawLine(tapPos, centre, juce::jmin(x + w, tapPos + trail), centre, 1.1f + smear * 0.8f);
        }
    }
    // feedback path
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffd95757)).withAlpha(0.55f + 0.35f * feedback));
    juce::Path fb;
    fb.startNewSubPath(x + w * 0.90f, centre + h * 0.28f);
    fb.quadraticTo(x + w * 0.65f, centre + h * 0.42f, x + w * 0.18f, centre + h * 0.24f);
    g.strokePath(fb, juce::PathStrokeType(1.0f + feedback * 1.2f));
    // wow/flutter modulation ribbon
    const float instability = juce::jlimit(0.0f, 1.0f, wow * 0.65f + flutter * 0.35f);
    if (instability > 0.001f)
    {
        juce::Path mod;
        for (int i = 0; i <= 48; ++i)
        {
            const float t = static_cast<float>(i) / 48.0f;
            const float px = x + t * w;
            const float py = centre - h * 0.30f - std::sin(t * juce::MathConstants<float>::twoPi * (3.0f + 3.0f * flutter)) * (2.0f + 4.0f * instability);
            if (i == 0) mod.startNewSubPath(px, py); else mod.lineTo(px, py);
        }
        g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff8d949e)).withAlpha(0.30f + 0.35f * instability));
        g.strokePath(mod, juce::PathStrokeType(1.0f));
    }

    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7)));
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText(sync ? "DIV" : "TIME", 571, 6, 50, 13, juce::Justification::centred);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffffad42)));
    g.setFont(juce::FontOptions(sync ? 12.5f : 13.0f, juce::Font::bold));
    g.drawText(timeText, 570, 19, 52, 12, juce::Justification::centred);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff8d949e)));
    g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    g.drawText(sync ? "SYNC" : "FREE", 574, 33, 44, 8, juce::Justification::centred);
}

void SimulantAudioProcessorEditor::paintPlaybackHeader(juce::Graphics& g) const
{
    using namespace simulantfx;
    namespace p = simulantfx::creative;
    const auto value = [this](const auto& info)
    {
        if (auto* param = processor.parameters.getParameter(info.id))
            return param->convertFrom0to1(processor.getSequencerAnimatedNormalised(info.id).value_or(param->getValue()));
        return info.initial;
    };

    const int mode = juce::jlimit(0, 8, juce::roundToInt(value(p::parameters[p::mode])));
    const bool sync = value(p::parameters[p::timing]) >= 0.5f;
    const float effectiveMs = sync
        ? static_cast<float>(p::syncedLengthMs(value(p::parameters[p::division]), processor.getCurrentBpm()))
        : value(p::parameters[p::length]);
    const float position = juce::jlimit(0.0f, 1.0f, value(p::parameters[p::position]) / 100.0f);
    const float fade = juce::jlimit(0.0f, 1.0f, value(p::parameters[p::fade]) / 100.0f);
    const float speed = juce::jlimit(-2.0f, 2.0f, value(p::parameters[p::speed]) / 100.0f);
    const float pitch = juce::jlimit(-12.0f, 12.0f, value(p::parameters[p::pitch]));

    const auto srcColour = templateTheme::ink(lookAndFeel, juce::Colour(0xff9aa2ad));
    const auto zoneColour = templateTheme::ink(lookAndFeel, juce::Colour(0xffffad42));
    const auto headColour = templateTheme::ink(lookAndFeel, tempoSyncLedColour);
    const auto fadeColour = templateTheme::ink(lookAndFeel, juce::Colour(0xffd95757));
    const auto separatorColour = templateTheme::ink(lookAndFeel, juce::Colour(0xff41464e));
    g.setColour(templateTheme::colour(processor.componentPalette(), templateTheme::mainPanelBackground));
    g.fillRoundedRectangle(310.0f, 5.0f, 314.0f, 43.0f, 5.0f);
    g.setColour(templateTheme::ink(lookAndFeel, knobTrackColour));
    g.drawRoundedRectangle(310.0f, 5.0f, 314.0f, 43.0f, 5.0f, 1.0f);
    constexpr int leftSepX = 370;
    constexpr int rightSepX = 568;
    g.setColour(separatorColour);
    g.drawVerticalLine(leftSepX, 9.0f, 44.0f);
    g.drawVerticalLine(rightSepX, 9.0f, 44.0f);
    struct LegendItem { const char* text; juce::Colour colour; int y; };
    const LegendItem items[] { { "SRC", srcColour, 11 }, { "ZONE", zoneColour, 20 }, { "HEAD", headColour, 29 }, { "XFD", fadeColour, 38 } };
    g.setFont(juce::FontOptions(10.0f, juce::Font::bold));
    for (const auto& item : items)
    {
        g.setColour(item.colour);
        g.fillRect(318.0f, static_cast<float>(item.y), 6.0f, 2.0f);
        g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7)));
        g.drawText(item.text, 328, item.y - 4, 39, 10, juce::Justification::centredLeft);
    }

    const float x = static_cast<float>(leftSepX + 5);
    const float w = static_cast<float>(rightSepX - leftSepX - 10);
    const float y = 9.0f;
    const float h = 35.0f;
    const float centre = y + h * 0.5f;
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff0f1318)));
    g.fillRoundedRectangle(x, y, w, h, 2.0f);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff343940)));
    g.drawRoundedRectangle(x, y, w, h, 2.0f, 0.8f);

    // full source timeline
    g.setColour(srcColour.withAlpha(0.18f));
    g.fillRoundedRectangle(x + 4.0f, centre - 7.0f, w - 8.0f, 14.0f, 2.0f);
    g.setColour(srcColour.withAlpha(0.50f));
    g.drawHorizontalLine(juce::roundToInt(centre), x + 6.0f, x + w - 6.0f);

    const bool usesWindow = p::usesLength(mode);
    const float zoneWidth = usesWindow ? juce::jlimit(0.10f, 0.92f, effectiveMs / 2200.0f) : 0.38f;
    const float zoneStart = usesWindow ? juce::jlimit(0.03f, std::max(0.03f, 0.95f - zoneWidth), (1.0f - zoneWidth) * position) : 0.31f;
    const float zoneX = x + 6.0f + zoneStart * (w - 12.0f);
    const float zoneW = (w - 12.0f) * zoneWidth;
    g.setColour(zoneColour.withAlpha(0.16f));
    g.fillRoundedRectangle(zoneX, centre - 10.0f, zoneW, 20.0f, 2.5f);
    g.setColour(zoneColour.withAlpha(0.92f));
    g.drawRoundedRectangle(zoneX, centre - 10.0f, zoneW, 20.0f, 2.5f, 1.1f);

    const float crossW = juce::jlimit(2.0f, zoneW * 0.45f, zoneW * (0.05f + 0.25f * fade));
    if (crossW > 2.2f)
    {
        g.setColour(fadeColour.withAlpha(0.55f));
        g.drawVerticalLine(juce::roundToInt(zoneX + crossW), centre - 10.0f, centre + 10.0f);
        g.drawVerticalLine(juce::roundToInt(zoneX + zoneW - crossW), centre - 10.0f, centre + 10.0f);
    }

    float headPos = zoneStart;
    switch (mode)
    {
        case 0: case 4: case 5:
            headPos = juce::jlimit(0.0f, 1.0f, zoneStart + zoneWidth * (speed < 0.0f ? 0.72f : 0.28f));
            break;
        case 1: headPos = zoneStart + zoneWidth * 0.5f; break;
        case 2: headPos = zoneStart + zoneWidth * 0.25f; break;
        case 3: headPos = zoneStart + zoneWidth * 0.78f; break;
        case 6: headPos = zoneStart + zoneWidth * position; break;
        case 7: headPos = zoneStart + zoneWidth * 0.42f; break;
        case 8: headPos = zoneStart + zoneWidth * 0.12f; break;
    }
    const float headX = x + 6.0f + juce::jlimit(0.0f, 1.0f, headPos) * (w - 12.0f);
    g.setColour(headColour.withAlpha(0.95f));
    g.drawVerticalLine(juce::roundToInt(headX), centre - 12.0f, centre + 12.0f);
    juce::Path arrow;
    arrow.startNewSubPath(headX - 3.5f, centre - 13.5f);
    arrow.lineTo(headX + 3.5f, centre - 13.5f);
    arrow.lineTo(headX, centre - 16.0f);
    arrow.closeSubPath();
    g.fillPath(arrow);

    if (mode == 5)
    {
        g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff8d949e)).withAlpha(0.65f));
        g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
        g.drawText((pitch > 0.0f ? "+" : "") + juce::String(juce::roundToInt(pitch)) + " st", juce::Rectangle<int>(static_cast<int>(zoneX), static_cast<int>(y+1), static_cast<int>(zoneW), 9), juce::Justification::centredTop);
    }
    else if (!p::usesControl(mode, p::pitch) && (mode == 1 || mode == 2 || mode == 3))
    {
        g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff8d949e)).withAlpha(0.6f));
        g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
        g.drawText(mode == 1 ? "1/2" : mode == 2 ? "1/4" : "REV", juce::Rectangle<int>(static_cast<int>(zoneX), static_cast<int>(y+1), static_cast<int>(zoneW), 9), juce::Justification::centredTop);
    }

    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7)));
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText("MODE", 571, 6, 50, 13, juce::Justification::centred);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffffad42)));
    g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    g.drawText(p::modeNames[static_cast<std::size_t>(mode)], 571, 19, 50, 13, juce::Justification::centred);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff8d949e)));
    g.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    const juce::String timingText = sync
        ? juce::String(p::divisionNames[static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(p::divisionNames.size()) - 1, juce::roundToInt(value(p::parameters[p::division]))))])
        : juce::String(juce::roundToInt(effectiveMs)) + " ms";
    g.drawText(usesWindow ? timingText : juce::String(juce::roundToInt(value(p::parameters[p::grain]))) + " ms G", 571, 33, 50, 11, juce::Justification::centred);
}



void SimulantAudioProcessorEditor::paintSignalHeader(juce::Graphics& g) const
{
    using Id = simulantfx::modules::Id;
    const auto id = static_cast<Id>(selectedModule);
    const bool dropout = id==Id::vhs || id==Id::wear;
    const bool noise = id==Id::noise;
    const char* detail = dropout ? "DROP" : noise ? "NOISE" : "CHANGE";
    const std::array<juce::Colour,3> colours {{templateTheme::ink(lookAndFeel, juce::Colour(0xff9aa2ad)),templateTheme::ink(lookAndFeel, tempoSyncLedColour),
        dropout ? templateTheme::ink(lookAndFeel, mediaDropoutColour) : templateTheme::ink(lookAndFeel, linkLedColour)}};
    const std::array<const char*,3> labels {{"IN","OUT",detail}};
    g.setColour(templateTheme::colour(processor.componentPalette(), templateTheme::mainPanelBackground));
    g.fillRoundedRectangle(310.0f,5.0f,314.0f,43.0f,5.0f);
    g.setColour(templateTheme::ink(lookAndFeel, knobTrackColour));
    g.drawRoundedRectangle(310.0f,5.0f,314.0f,43.0f,5.0f,1.0f);
    g.drawVerticalLine(370,9.0f,44.0f);
    g.drawVerticalLine(568,9.0f,44.0f);
    constexpr float x=375.0f,w=188.0f,dx=w/static_cast<float>(simulantfx::mediaDisplay::frameCount);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff0f1318)));
    g.fillRoundedRectangle(x,9.0f,w,35.0f,2.0f);
    for (std::size_t lane=0;lane<3;++lane)
    {
        const int y=9+static_cast<int>(lane)*12;
        g.setColour(colours[lane]); g.fillRect(318,y+4,6,2);
        g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7))); g.setFont(juce::FontOptions(10.0f,juce::Font::bold));
        g.drawFittedText(labels[lane],328,y,39,10,juce::Justification::centredLeft,1);
        const float baseline=static_cast<float>(y+10);
        g.setColour(templateTheme::ink(lookAndFeel, knobTrackColour)); g.drawHorizontalLine(juce::roundToInt(baseline),x,x+w);
        g.setColour(colours[lane]);
        for (std::size_t i=0;i<mediaDisplay.count;++i)
        {
            const auto& f=mediaDisplay.frames[i];
            const float peak=lane==0 ? f.input : lane==1 ? f.output : f.detail;
            // Square-root amplitude scaling for audio, linear for dropout depth.
            const float normalised=lane==2 && dropout ? std::clamp(peak,0.0f,1.0f)
                : std::sqrt(std::clamp(peak/(lane==2 && noise ? .25f : 2.0f),0.0f,1.0f));
            const float px=x+(static_cast<float>(simulantfx::mediaDisplay::frameCount-mediaDisplay.count+i)+.5f)*dx;
            if (normalised>0.0f) g.drawLine(px,baseline,px,baseline-9.0f*normalised,dx*.83f);
        }
    }
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7))); g.setFont(juce::FontOptions(10.0f,juce::Font::bold));
    g.drawFittedText(detail,571,6,50,13,juce::Justification::centred,1);
    const bool valid=mediaDisplay.count!=0;
    const float peak=valid ? mediaDisplay.frames[mediaDisplay.count-1].detail : 0.0f;
    const juce::String text=!valid ? juce::String("--") : dropout ? juce::String(juce::roundToInt(100.0f*peak))
        : peak>0.0f ? juce::String(20.0f*std::log10(peak),1) : juce::String("-inf");
    g.setColour(colours[2]); g.setFont(juce::FontOptions(13.0f,juce::Font::bold));
    g.drawFittedText(text,571,19,50,13,juce::Justification::centred,1);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7))); g.setFont(juce::FontOptions(9.0f,juce::Font::bold));
    g.drawFittedText(dropout ? "%" : "dBFS",571,33,50,11,juce::Justification::centred,1);
}

void SimulantAudioProcessorEditor::paintMediaHeader(juce::Graphics& g) const
{
    using namespace simulantfx;
    using Id = modules::Id;
    if (simulantfx::mediaDisplay::slot(static_cast<Id>(selectedModule)) >= 0)
    {
        paintSignalHeader(g);
        return;
    }
    const auto value = [this](const auto& info)
    {
        if (auto* param = processor.parameters.getParameter(info.id))
            return param->convertFrom0to1(processor.getSequencerAnimatedNormalised(info.id).value_or(param->getValue()));
        return info.initial;
    };
    const auto choice = [&value](const auto& spec, const auto& names)
    {
        return juce::String(names[static_cast<std::size_t>(juce::jlimit(0, static_cast<int>(names.size()) - 1,
            juce::roundToInt(value(spec))))]);
    };
    const std::array<juce::Colour,4> colours {{ templateTheme::ink(lookAndFeel, juce::Colour(0xff9aa2ad)), templateTheme::ink(lookAndFeel, linkLedColour), templateTheme::ink(lookAndFeel, tempoSyncLedColour), templateTheme::ink(lookAndFeel, juce::Colour(0xffd95757)) }};
    constexpr float x=375.0f, w=188.0f, top=9.0f, bottom=44.0f;
    constexpr float mid=(top+bottom)*.5f;
    g.setColour(templateTheme::colour(processor.componentPalette(), templateTheme::mainPanelBackground));
    g.fillRoundedRectangle(310.0f, 5.0f, 314.0f, 43.0f, 5.0f);
    g.setColour(templateTheme::ink(lookAndFeel, knobTrackColour));
    g.drawRoundedRectangle(310.0f, 5.0f, 314.0f, 43.0f, 5.0f, 1.0f);
    g.drawVerticalLine(370,9.0f,44.0f);
    g.drawVerticalLine(568,9.0f,44.0f);
    g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xff0f1318)));
    g.fillRoundedRectangle(x,top,w,bottom-top,2.0f);
    const auto legend = [this,&g,&colours](const std::array<const char*,4>& names)
    {
        g.setFont(juce::FontOptions(10.0f,juce::Font::bold));
        for (std::size_t i=0;i<names.size();++i)
        {
            if(names[i][0]=='\0') continue;
            const int y=7+static_cast<int>(i)*10;
            g.setColour(colours[i]); g.fillRect(318,y+4,6,2);
            g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7)));
            g.drawFittedText(names[i],328,y,39,10,juce::Justification::centredLeft,1);
        }
    };
    const auto readout = [this, &g](const juce::String& title,const juce::String& text,const juce::String& sub)
    {
        g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7))); g.setFont(juce::FontOptions(10.0f,juce::Font::bold));
        g.drawFittedText(title,571,6,50,13,juce::Justification::centred,1);
        g.setColour(templateTheme::ink(lookAndFeel, linkLedColour)); g.setFont(juce::FontOptions(11.0f,juce::Font::bold));
        g.drawFittedText(text,571,19,50,13,juce::Justification::centred,1);
        g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7))); g.setFont(juce::FontOptions(9.0f,juce::Font::bold));
        g.drawFittedText(sub,571,33,50,11,juce::Justification::centred,1);
    };
    const auto pct = [&value](const auto& spec) {return value(spec)*.01f;};
    if(selectedModule==modules::index(Id::motion))
    {
        namespace m=simulantfx::motion;
        legend({{"WOW","FLUTTER","DRIFT","FLUX"}});
        const int model=juce::jlimit(0,5,juce::roundToInt(value(m::parameters[m::profile])));
        const auto& profile=m::profiles[static_cast<std::size_t>(model)];
        const std::array<float,4> amounts {{pct(m::parameters[m::wow])*profile[0],pct(m::parameters[m::flutter])*profile[1],pct(m::parameters[m::drift])*profile[2],pct(m::parameters[m::flux])*profile[3]}};
        const std::array<float,4> rates {{value(m::parameters[m::wowRate]),value(m::parameters[m::flutterRate]),value(m::parameters[m::driftRate]),value(m::parameters[m::fluxRate])}};
        const float shape=pct(m::parameters[m::shape]);
        // Two-second nominal periodic traces; random drift/flux shown as setting depth bands.
        for(std::size_t k=0;k<amounts.size();++k)
        {
            const float y=13.0f+static_cast<float>(k)*9.0f;
            const float amp=3.7f*std::clamp(amounts[k],0.0f,1.0f);
            g.setColour(colours[k]);
            if(k>=2){g.fillRect(x,y-amp,w,2.0f*amp);continue;}
            juce::Path path;
            for(int i=0;i<=188;++i)
            {
                const float t=static_cast<float>(i)/188.0f;
                const float phase=t*2.0f*rates[k];
                const float sine=std::sin(juce::MathConstants<float>::twoPi*phase);
                const float triangle=1.0f-4.0f*std::abs((phase-std::floor(phase))-.5f);
                const float wave=media::mix(media::mix(sine,triangle,shape),std::sin(2.0f*juce::MathConstants<float>::twoPi*phase),profile[4]);
                const float yy=y-amp*wave;
                if(i==0) path.startNewSubPath(x,yy); else path.lineTo(x+w*t,yy);
            }
            g.strokePath(path,juce::PathStrokeType(1.0f));
        }
        readout("PROFILE",choice(m::parameters[m::profile],m::profileNames),juce::String(rates[0],1)+" Hz");
    }
    else if(selectedModule==modules::index(Id::digital))
    {
        namespace d=simulantfx::digital;
        legend({{"IN","SAMPLE","HOLD","ERROR"}});
        const int model=juce::jlimit(0,5,juce::roundToInt(value(d::parameters[d::profile])));
        const auto& prof=d::profiles[static_cast<std::size_t>(model)];
        const float rate=std::min(static_cast<float>(media::rate(processor.getSampleRate())),value(d::parameters[d::rate])*prof.clockScale);
        const int bits=juce::roundToInt(value(d::parameters[d::bits]));
        // Reference sine, not incoming audio; illustrative converter geometry.
        const int steps=juce::jlimit(4,96,juce::roundToInt(rate/500.0f));
        const float levels=std::exp2(static_cast<float>(bits-1));
        const float hold=std::clamp(pct(d::parameters[d::hold])*prof.holdScale,0.0f,1.0f);
        const auto sample=[levels](float t) {return std::round(std::sin(t*juce::MathConstants<float>::twoPi*2.0f)*levels)/levels;};
        juce::Path reference, reconstructed;
        for(int i=0;i<=188;++i)
        {
            const float t=static_cast<float>(i)/188.0f;
            const float yy=mid-12.0f*std::sin(t*juce::MathConstants<float>::twoPi*2.0f);
            if(i==0)reference.startNewSubPath(x,yy);else reference.lineTo(x+w*t,yy);
        }
        for(int i=0;i<=steps;++i)
        {
            const float t=static_cast<float>(i)/static_cast<float>(steps);
            const float yy=mid-12.0f*sample(t);
            if(i==0)reconstructed.startNewSubPath(x,yy);
            else {const float before=mid-12.0f*media::mix(sample(t),sample(static_cast<float>(i-1)/static_cast<float>(steps)),hold);reconstructed.lineTo(x+w*t,before);reconstructed.lineTo(x+w*t,yy);}
            g.setColour(colours[1]);g.fillEllipse(x+w*t-1.0f,yy-1.0f,2.0f,2.0f);
        }
        g.setColour(colours[0].withAlpha(.6f));g.strokePath(reference,juce::PathStrokeType(.8f));
        g.setColour(colours[2]);g.strokePath(reconstructed,juce::PathStrokeType(1.1f));
        g.setColour(colours[3]);g.fillRect(x,42.0f,w*pct(d::parameters[d::error]),2.0f);
        readout("BITS",juce::String(bits),juce::String(rate/1000.0f,1)+" kHz");
    }
    else if(selectedModule==modules::index(Id::tone))
    {
        namespace t=simulantfx::tone;
        legend({{"ZERO","EQ","",""}});
        const int model=juce::jlimit(0,5,juce::roundToInt(value(t::parameters[t::profile])));
        const auto& prof=t::profiles[static_cast<std::size_t>(model)];
        const double sr=media::rate(processor.getSampleRate());
        const auto gain=[](float db){return static_cast<double>(media::gain(db));};
        g.setColour(colours[0].withAlpha(.6f));g.drawHorizontalLine(juce::roundToInt(mid),x,x+w);
        t::Controls controls{};
        for(std::size_t i=0;i<controls.size();++i) controls[i]=value(t::parameters[i]);
        const auto get=[&controls](t::Control c){return controls[c];};
        const float half=std::exp2(get(t::midwidth)*.5f);
        const double tilt=gain(get(t::tilt)*.5f);
        const double bassGain=gain(get(t::bass))-1.0, midGain=gain(get(t::mid))-1.0, trebleGain=gain(get(t::treble))-1.0, presenceGain=gain(get(t::presence))-1.0;
        juce::Path response;
        for(int i=0;i<=188;++i)
        {
            const double f=20.0*std::pow(std::min(20000.0,sr*.49)/20.0,static_cast<double>(i)/188.0);
            const auto z=std::polar(1.0,-2.0*juce::MathConstants<double>::pi*f/sr);
            const auto lp=[&z,sr](float hz){const double a=media::pole(sr,hz);return a/(1.0-(1.0-a)*z);};
            const auto hp=[&lp](float hz){return 1.0-lp(hz);};
            std::complex<double> h=1.0+bassGain*lp(get(t::bassfreq))+midGain*(lp(get(t::midfreq)*half)-lp(get(t::midfreq)/half))+trebleGain*hp(get(t::treblefreq))+presenceGain*(lp(5000.0f)-lp(1800.0f));
            if(get(t::lowcut)>10.0f)h*=hp(get(t::lowcut));
            if(get(t::highcut)<20000.0f)h*=lp(get(t::highcut));
            if(model!=0)h*=hp(prof.lowHz)*hp(prof.lowHz)*lp(prof.highHz)*lp(prof.highHz)*(1.0+static_cast<double>(prof.emphasis)*(lp(prof.midHighHz)-lp(prof.midLowHz)))*static_cast<double>(prof.gain);
            h*=lp(1000.0f)/tilt+hp(1000.0f)*tilt;
            const float db=static_cast<float>(20.0*std::log10(std::max(1e-8,std::abs(h))));
            const float yy=mid-15.0f*std::clamp(db/24.0f,-1.0f,1.0f);
            if(i==0)response.startNewSubPath(x,yy);else response.lineTo(x+static_cast<float>(i),yy);
        }
        g.setColour(colours[1]);g.strokePath(response,juce::PathStrokeType(1.3f));
        readout("PROFILE",choice(t::parameters[t::profile],t::profileNames),"WET EQ");
    }
    else if(selectedModule==modules::index(Id::transport))
    {
        const std::array<const char*,4> names {{"TRAVEL","STOP","START","GATE"}};
        const std::array<juce::Colour,4> directionColours {{templateTheme::ink(lookAndFeel, juce::Colour(0xff73b8d1)),templateTheme::ink(lookAndFeel, juce::Colour(0xffd95757)),templateTheme::ink(lookAndFeel, tempoSyncLedColour),colours[1]}};
        g.setFont(juce::FontOptions(10.0f,juce::Font::bold));
        for(std::size_t i=0;i<names.size();++i)
        {
            const int y=7+static_cast<int>(i)*10;
            g.setColour(directionColours[i]);g.fillRect(318,y+4,6,2);
            g.setColour(templateTheme::ink(lookAndFeel, juce::Colour(0xffc7ced7)));g.drawFittedText(names[i],328,y,39,10,juce::Justification::centredLeft,1);
        }
        const auto travel=processor.transport.getTravelDisplay();
        const auto direction=travel.manual ? SimulantTransport::MotionDirection::inactive
                                           : processor.transport.getMotionDirection();
        const float position=std::clamp(travel.position,0.0f,1.0f);
        const bool gate=processor.transport.isSequencerGateActive();
        const bool down=direction==SimulantTransport::MotionDirection::down;
        const bool up=direction==SimulantTransport::MotionDirection::up;
        g.setColour(templateTheme::ink(lookAndFeel, knobTrackColour));g.fillRoundedRectangle(x,mid-5.0f,w,10.0f,2.0f);
        const auto c=down?directionColours[1]:up?directionColours[2]:colours[0];
        if(position>0.0f){g.setColour(c.withAlpha(.7f));g.fillRoundedRectangle(x,mid-5.0f,w*position,10.0f,2.0f);}
        g.setColour(directionColours[0]);g.drawLine(x+w*position,top+2.0f,x+w*position,bottom-2.0f,1.5f);
        if(gate){g.setColour(directionColours[3]);g.fillRect(x,bottom-3.0f,w,2.0f);}
        readout("TRAVEL","",juce::String(juce::roundToInt(position*100.0f))+"%");
        g.setColour(c);g.setFont(juce::FontOptions(11.0f,juce::Font::bold));
        g.drawFittedText(travel.manual?"POS":down?"STOP":up?"START":"IDLE",571,19,50,13,juce::Justification::centred,1);
    }
}

void SimulantAudioProcessorEditor::paint(juce::Graphics& g)
{
    const int designHeight = activeDesignHeight();
    g.fillAll(templateTheme::ink(*this, juce::Colour(0xff1b2026)));
    const float scale = juce::jmin(
        static_cast<float>(getWidth()) / static_cast<float>(designWidth),
        static_cast<float>(getHeight()) / static_cast<float>(designHeight));
    const float offsetX = 0.5f * (static_cast<float>(getWidth())
        - static_cast<float>(designWidth) * scale);
    const float offsetY = 0.5f * (static_cast<float>(getHeight())
        - static_cast<float>(designHeight) * scale);
    g.saveState();
    g.addTransform(
        juce::AffineTransform::scale(scale).translated(offsetX, offsetY));

    paintPanelSurround(g, { 8.0f, 52.0f,
                           static_cast<float>(designWidth - 16), 216.0f }, 0.0f);

    const auto drawControlPanel = [this, &g](float x, float y,
                                       float width, float height)
    {
        g.setColour(templateTheme::colour(processor.componentPalette(), templateTheme::mainPanelBackground));
        g.fillRoundedRectangle(x, y, width, height, 8.0f);
        g.setColour(templateTheme::ink(*this, knobTrackColour));
        g.drawRoundedRectangle(x, y, width, height, 8.0f, 1.0f);
    };

    if (presetBrowserOpen)
    {
        drawControlPanel(18.0f, 62.0f, 890.0f, 196.0f);
        g.setColour(templateTheme::ink(*this, knobTrackColour));
        g.drawLine(288.0f, 70.0f, 288.0f, 250.0f, 1.0f);
    }
    else
    {
        // Independent module selector and contextual control panels.
        drawControlPanel(18.0f, 62.0f, 196.0f, 170.0f);
        if (effectGrid::regular(selectedModule))
        {
            const auto group = [&drawControlPanel](int firstColumn, int columns)
            {
                drawControlPanel(static_cast<float>(effectGrid::panelX(firstColumn)), 62.0f,
                    static_cast<float>(effectGrid::panelWidth(columns)), 170.0f);
            };
            if (selectedModule == simulantfx::modules::index(simulantfx::modules::Id::tone))
            {
                group(0, 1); group(1, 4); group(5, 1); group(6, 1);
            }
            else if (selectedModule == simulantfx::modules::index(simulantfx::modules::Id::vinyl))
            {
                group(0, 2); group(2, 5);
            }
            else if (selectedModule == simulantfx::modules::index(simulantfx::modules::Id::tape))
            {
                group(0, 2); group(2, 2); group(4, 3);
            }
            else if (selectedModule == simulantfx::modules::index(simulantfx::modules::Id::vhs))
            {
                group(0, 3);
                // Keep both rows on the shared grid; divide only their surround.
                constexpr float halfHeight = (170.0f - effectGrid::gap) * 0.5f;
                drawControlPanel(effectGrid::panelX(3), 62.0f,
                    effectGrid::panelWidth(4), halfHeight);
                drawControlPanel(effectGrid::panelX(3), 62.0f + halfHeight + effectGrid::gap,
                    effectGrid::panelWidth(4), halfHeight);
            }
            else if (selectedModule == simulantfx::modules::index(simulantfx::modules::Id::wear))
            {
                // Split the first six columns into upper/lower panels, keeping
                // column seven full-height and all control positions unchanged.
                constexpr float halfHeight = (170.0f - effectGrid::gap) * 0.5f;
                drawControlPanel(effectGrid::panelX(0), 62.0f,
                    effectGrid::panelWidth(6), halfHeight);
                drawControlPanel(effectGrid::panelX(0), 62.0f + halfHeight + effectGrid::gap,
                    effectGrid::panelWidth(6), halfHeight);
                group(6, 1);
            }
            else if (selectedModule == simulantfx::modules::index(simulantfx::modules::Id::noise))
            {
                group(0, 1); group(1, 4); group(5, 2);
            }
            else if (selectedModule == simulantfx::modules::index(simulantfx::modules::Id::space))
            {
                group(0, 5); group(5, 1); group(6, 1);
            }
            else if (selectedModule == simulantfx::modules::index(simulantfx::modules::Id::digital))
            {
                group(0, 3); group(3, 4);
            }
            else if (selectedModule == simulantfx::modules::index(simulantfx::modules::Id::motion))
            {
                group(0, 2);
                for (int column = 2; column < effectGrid::mainColumns; ++column)
                    group(column, 1);
            }
            else if (selectedModule == simulantfx::modules::index(simulantfx::modules::Id::dynamics)
                     || selectedModule == simulantfx::modules::index(simulantfx::modules::Id::playback))
            {
                constexpr float halfHeight = (170.0f - effectGrid::gap) * 0.5f;
                drawControlPanel(effectGrid::panelX(0), 62.0f,
                    effectGrid::panelWidth(7), halfHeight);
                drawControlPanel(effectGrid::panelX(0), 62.0f + halfHeight + effectGrid::gap,
                    effectGrid::panelWidth(7), halfHeight);
            }
            else if (selectedModule == simulantfx::modules::index(simulantfx::modules::Id::echo))
            {
                group(0, 2);
                constexpr float halfHeight = (170.0f - effectGrid::gap) * 0.5f;
                drawControlPanel(effectGrid::panelX(2), 62.0f,
                    effectGrid::panelWidth(5), halfHeight);
                drawControlPanel(effectGrid::panelX(2), 62.0f + halfHeight + effectGrid::gap,
                    effectGrid::panelWidth(5), halfHeight);
            }
            else
                group(0, effectGrid::mainColumns);
            group(7, 1); // BLEND / GAIN
        }
        else
        {
            drawControlPanel(static_cast<float>(effectGrid::origin), 62.0f,
                effectGrid::panelWidth(effectGrid::masterColumn), 170.0f);
        }
        // The master is the same single-column panel on every FX page.
        drawControlPanel(effectGrid::panelX(effectGrid::masterColumn), 62.0f,
            effectGrid::panelWidth(1), 170.0f);
    }

    const juce::Rectangle<float> typeStrip(
        18.0f, 53.0f, static_cast<float>(designWidth - 36), 7.0f);
    templateTheme::paintColourBar(g, typeStrip, processor.componentPalette());

    if (logoDrawable != nullptr)
        logoDrawable->drawWithin(
            g, juce::Rectangle<float>(22.0f, 5.0f, 280.0f, 43.0f),
            juce::RectanglePlacement::xLeft
                | juce::RectanglePlacement::yMid
                | juce::RectanglePlacement::onlyReduceInSize,
            1.0f);
    else
    {
        g.setColour(templateTheme::ink(*this, juce::Colours::lightgrey));
        g.setFont(juce::FontOptions(20.0f, juce::Font::bold));
        g.drawText(juce::String(JucePlugin_Name).toUpperCase(),
                   22, 5, 280, 43, juce::Justification::centredLeft);
    }
    // The Template header places the preset field at x=614. Keep every
    // Simulant graph inside x=310..610 without changing module geometry.
    g.saveState();
    constexpr float headerScale = 300.0f / 314.0f;
    g.addTransform(juce::AffineTransform::scale(headerScale, 1.0f)
        .translated(310.0f * (1.0f - headerScale), 0.0f));
    if (!presetBrowserOpen && selectedModule == simulantfx::modules::index(simulantfx::modules::Id::vinyl))
        paintVinylHeader(g);
    if (!presetBrowserOpen && selectedModule == simulantfx::modules::index(simulantfx::modules::Id::dynamics))
        paintDynamicsHeader(g);
    if (!presetBrowserOpen && selectedModule == simulantfx::modules::index(simulantfx::modules::Id::space))
        paintSpaceHeader(g);
    if (!presetBrowserOpen && selectedModule == simulantfx::modules::index(simulantfx::modules::Id::echo))
        paintEchoHeader(g);
    if (!presetBrowserOpen && selectedModule == simulantfx::modules::index(simulantfx::modules::Id::playback))
        paintPlaybackHeader(g);
    if (!presetBrowserOpen
        && (selectedModule == simulantfx::modules::index(simulantfx::modules::Id::tape)
            || selectedModule == simulantfx::modules::index(simulantfx::modules::Id::vhs)
            || selectedModule == simulantfx::modules::index(simulantfx::modules::Id::motion)
            || selectedModule == simulantfx::modules::index(simulantfx::modules::Id::wear)
            || selectedModule == simulantfx::modules::index(simulantfx::modules::Id::noise)
            || selectedModule == simulantfx::modules::index(simulantfx::modules::Id::digital)
            || selectedModule == simulantfx::modules::index(simulantfx::modules::Id::tone)
            || selectedModule == simulantfx::modules::index(simulantfx::modules::Id::transport)))
        paintMediaHeader(g);
    g.restoreState();
    g.restoreState();
}

void SimulantAudioProcessorEditor::paintOverChildren(juce::Graphics& g)
{
    if(routingDragFrom<0 || !canDragRouting()) return;
    auto& panel=modulePanels[simulantfx::modules::index(simulantfx::modules::Id::routing)];
    if(routingDragInsertion>=0)
    {
        const auto marker=getLocalArea(&panel,routingDragMarker).toFloat();
        g.setColour(templateTheme::ink(*this,knobIndicatorColour));
        g.fillRoundedRectangle(marker,1.0f);
    }
    if(routingDragImage.isValid())
    {
        const auto ghost=getLocalArea(&panel,juce::Rectangle<int>(routingDragPoint.x-40,routingDragPoint.y+14,80,23));
        g.setOpacity(0.84f);
        g.drawImageWithin(routingDragImage,ghost.getX(),ghost.getY(),ghost.getWidth(),ghost.getHeight(),
                          juce::RectanglePlacement::stretchToFit);
        g.setOpacity(1.0f);
    }
}

void SimulantAudioProcessorEditor::resized()
{
    cancelRoutingDrag();
    if (zoomReady)
        processor.setInstanceZoom(juce::roundToInt(100.0f * getWidth() / designWidth));
    const int designHeight = activeDesignHeight();
    content.setTransform(juce::AffineTransform());
    content.setBounds(0, 0, designWidth, designHeight);
    const float scale = juce::jmin(
        static_cast<float>(getWidth()) / static_cast<float>(designWidth),
        static_cast<float>(getHeight()) / static_cast<float>(designHeight));
    const float offsetX = 0.5f * (static_cast<float>(getWidth())
        - static_cast<float>(designWidth) * scale);
    const float offsetY = 0.5f * (static_cast<float>(getHeight())
        - static_cast<float>(designHeight) * scale);
    content.setTransform(
        juce::AffineTransform::scale(scale).translated(offsetX, offsetY));
    if (componentThemeEditor != nullptr) componentThemeEditor->setZoomScale(scale);

    constexpr int knobWidth = effectGrid::knobWidth;
    constexpr int labelWidth = effectGrid::labelWidth;
    const auto placeDial = [knobWidth, labelWidth](
        Dial* dial, int knobX, int labelY)
    {
        if (dial == nullptr)
            return;
        dial->label.setBounds(
            knobX - (labelWidth - knobWidth) / 2,
            labelY, labelWidth, 13);
        dial->slider.setBounds(knobX, labelY + 13, knobWidth, 57);
    };

    for (std::size_t i = 0; i < simulantfx::modules::count; ++i)
    {
        const int x = 25 + static_cast<int>(i % 2) * 96;
        const int y = 69 + static_cast<int>(i / 2) * 23;
        moduleSelectors[i].setBounds(x, y, 86, 19);
        modulePowerButtons[i].setBounds(x + 5, y + 2, 14, 15);
        const bool aligned = i == simulantfx::modules::index(simulantfx::modules::Id::transport)
                          || i == simulantfx::modules::index(simulantfx::modules::Id::tape)
                          || i == simulantfx::modules::index(simulantfx::modules::Id::vinyl)
                          || i == simulantfx::modules::index(simulantfx::modules::Id::vhs)
                          || i == simulantfx::modules::index(simulantfx::modules::Id::motion)
                          || i == simulantfx::modules::index(simulantfx::modules::Id::wear)
                          || i == simulantfx::modules::index(simulantfx::modules::Id::noise)
                          || i == simulantfx::modules::index(simulantfx::modules::Id::digital)
                          || i == simulantfx::modules::index(simulantfx::modules::Id::tone)
                          || i == simulantfx::modules::index(simulantfx::modules::Id::dynamics)
                          || i == simulantfx::modules::index(simulantfx::modules::Id::space)
                          || i == simulantfx::modules::index(simulantfx::modules::Id::echo)
                          || i == simulantfx::modules::index(simulantfx::modules::Id::playback);
        const bool separateLocal = effectGrid::regular(i);
        modulePanels[i].setBounds(separateLocal ? effectGrid::componentOrigin : 226, aligned ? 67 : 68,
            separateLocal ? effectGrid::componentWidth : 604, aligned ? 159 : 158);
    }
    if (transportPanel != nullptr)
        transportPanel->setBounds(modulePanels[simulantfx::modules::index(simulantfx::modules::Id::transport)].getLocalBounds());
    // Numbered serial slots read left-to-right, top-to-bottom.
    for (std::size_t i = 0; i < routingSlots.size(); ++i)
        routingSlots[i].setBounds(10 + static_cast<int>(i % 7) * 84,
                                 3 + static_cast<int>(i / 7) * 26, 80, 23);
    routingMainButton.setBounds(10,70,41,23);
    routingSerial.setBounds(10,97,72,18);
    routingParallelButton.setBounds(10,117,72,18);
    routingReset.setBounds(10+6*84,29,80,23);
    routingDiagram.setBounds(82,57,194,96);
    // Radio bounds are set when the selected effect changes, so three,
    // four or five options fit without either scrolling or changing the panel.
    for(std::size_t i=0;i<routingSCSliders.size();++i)
    {
        const int center=389+static_cast<int>(i)*60;
        routingSCLabels[i].setBounds(center-29,85,58,13);
        routingSCSliders[i].setBounds(center-26,100,52,48);
    }
    namespace tapeModel = simulantfx::tape;
    constexpr std::array<std::size_t, tapeModel::count - 2> tapeOrder {{
        tapeModel::machine, tapeModel::formula, tapeModel::recordEq, tapeModel::calibration,
        tapeModel::azimuth, tapeModel::bias, tapeModel::hysteresis,
        tapeModel::speed, tapeModel::bump, tapeModel::playbackEq, tapeModel::drive,
        tapeModel::gap, tapeModel::crosstalk, tapeModel::noiseReduction
    }};
    for (std::size_t i = 0; i < tapeOrder.size(); ++i)
        placeDial(tapeDials[tapeOrder[i]], effectGrid::knobX(static_cast<int>(i % 7)),
                  static_cast<int>(i / 7) * 87);
    placeDial(tapeDials[tapeModel::blend], effectGrid::knobX(7), 0);
    placeDial(tapeDials[tapeModel::output], effectGrid::knobX(7), 87);
    namespace vinylModel = simulantfx::vinyl;
    constexpr std::array<std::size_t, vinylModel::count - 2> vinylOrder {{
        vinylModel::pressing, vinylModel::cartridge, vinylModel::stylus, vinylModel::groove,
        vinylModel::warp, vinylModel::wear, vinylModel::dust, vinylModel::rpm,
        vinylModel::width, vinylModel::scratch, vinylModel::crackle, vinylModel::rumble,
        vinylModel::skip, vinylModel::drive
    }};
    for (std::size_t i = 0; i < vinylOrder.size(); ++i)
        placeDial(vinylDials[vinylOrder[i]], effectGrid::knobX(static_cast<int>(i % 7)),
                  static_cast<int>(i / 7) * 87);
    placeDial(vinylDials[vinylModel::blend], effectGrid::knobX(7), 0);
    placeDial(vinylDials[vinylModel::output], effectGrid::knobX(7), 87);
    namespace vhsModel = simulantfx::vhs;
    constexpr std::array<std::size_t, vhsModel::count - 2> vhsOrder {{
        vhsModel::mode, vhsModel::speed, vhsModel::field, vhsModel::compression,
        vhsModel::drive, vhsModel::bandwidth, vhsModel::width,
        vhsModel::format, vhsModel::deck, vhsModel::tracking, vhsModel::switching,
        vhsModel::jitter, vhsModel::hiss, vhsModel::dropout
    }};
    for (std::size_t i = 0; i < vhsOrder.size(); ++i)
        placeDial(vhsDials[vhsOrder[i]], effectGrid::knobX(static_cast<int>(i % 7)),
                  static_cast<int>(i / 7) * 87);
    placeDial(vhsDials[vhsModel::blend], effectGrid::knobX(7), 0);
    placeDial(vhsDials[vhsModel::output], effectGrid::knobX(7), 87);
    const auto placeRadioGroup = [](ParameterRadioGroup& group, int x, int options, bool centreHeading)
    {
        group.heading.setBounds(x - 4, 0, 74, dca::compactRadio::headingHeight);
        // Centre MODE and FIELD above the actual visible ring-and-text block.
        // SPEED is already visually aligned; keep its approved position.
        constexpr int baseInset = 4 + dca::compactRadio::headingInset;
        int captionInset = baseInset;
        if (centreHeading)
        {
            const juce::Font optionFont(juce::FontOptions(
                dca::compactRadio::optionFontSize, juce::Font::bold));
            float widestOption = 0.0f;
            for (int option = 0; option < options; ++option)
                widestOption = juce::jmax(widestOption, juce::GlyphArrangement::getStringWidth(
                    optionFont, group.options[static_cast<std::size_t>(option)].getButtonText()));
            const float textX = dca::compactRadio::centreX + dca::compactRadio::diameter * 0.5f + 5.0f;
            const float groupWidth = textX - dca::compactRadio::headingInset + widestOption;
            const float headingWidth = juce::GlyphArrangement::getStringWidth(
                group.heading.getFont(), group.heading.getText());
            captionInset += juce::jmax(0, juce::roundToInt((groupWidth - headingWidth) * 0.5f));
        }
        group.heading.getProperties().set("compactRadioCaptionInset", captionInset);
        for (int option = 0; option < options; ++option)
            group.options[static_cast<std::size_t>(option)].setBounds(
                x, dca::compactRadio::firstRowOffset + option * dca::compactRadio::rowPitch,
                70, dca::compactRadio::rowHeight);
    };
    for (std::size_t i = 0; i < vhsRadioGroups.size(); ++i)
        placeRadioGroup(vhsRadioGroups[i], effectGrid::columnOffset(static_cast<int>(i)) + 7,
                        static_cast<int>(vhsModel::parameters[vhsRadioControls[i]].maximum) + 1,
                        vhsRadioControls[i] != vhsModel::speed);
    // Centre the complete new radio columns within the former knob cells,
    // even when a heading is wider than its options (e.g. HEADS: 1/2/3).
    const auto placeNewRadioGroup = [](ParameterRadioGroup& group, int left, int width)
    {
        const juce::Font optionFont(juce::FontOptions(
            dca::compactRadio::optionFontSize, juce::Font::bold));
        float widestOption = 0.0f;
        for (const auto& button : group.options)
            widestOption = juce::jmax(widestOption, juce::GlyphArrangement::getStringWidth(
                optionFont, button.getButtonText()));
        const float textX = dca::compactRadio::centreX + dca::compactRadio::diameter * 0.5f + 5.0f;
        const float groupWidth = textX - dca::compactRadio::headingInset + widestOption;
        const float headingWidth = juce::GlyphArrangement::getStringWidth(
            group.heading.getFont(), group.heading.getText());
        constexpr int baseInset = 4 + dca::compactRadio::headingInset;
        const int captionInset = juce::jmax(baseInset, juce::roundToInt((width - headingWidth) * 0.5f));
        group.heading.setBounds(left, 0, width, dca::compactRadio::headingHeight);
        group.heading.getProperties().set("compactRadioCaptionInset", captionInset);
        const int x = left + juce::jmax(0, juce::roundToInt((width - groupWidth) * 0.5f)
                                            - dca::compactRadio::headingInset);
        for (std::size_t option = 0; option < group.options.size(); ++option)
            group.options[option].setBounds(x,
                dca::compactRadio::firstRowOffset + static_cast<int>(option) * dca::compactRadio::rowPitch,
                left + width - x, dca::compactRadio::rowHeight);
    };
    placeNewRadioGroup(vinylRpmRadioGroup, effectGrid::columnOffset(0), effectGrid::radioWidth(1));
    vinylRpmRadioGroup.heading.setTopLeftPosition(vinylRpmRadioGroup.heading.getX(), 87);
    for (auto& option : vinylRpmRadioGroup.options)
        option.setTopLeftPosition(option.getX(), option.getY()+87);
    placeNewRadioGroup(echoHeadsRadioGroup, effectGrid::columnOffset(0), effectGrid::radioWidth(1));
    echoHeadsRadioGroup.heading.setTopLeftPosition(echoHeadsRadioGroup.heading.getX(), 87);
    for (auto& option : echoHeadsRadioGroup.options)
        option.setTopLeftPosition(option.getX(), option.getY()+87);
    namespace motionModel = simulantfx::motion;
    constexpr std::array<std::size_t, motionModel::count - 2> motionOrder {{
        motionModel::profile, motionModel::scrapeFlutter, motionModel::wow, motionModel::flutter,
        motionModel::drift, motionModel::flux, motionModel::chorus, motionModel::shape,
        motionModel::stereo, motionModel::wowRate, motionModel::flutterRate, motionModel::driftRate,
        motionModel::fluxRate, motionModel::chorusRate
    }};
    for (std::size_t i = 0; i < motionOrder.size(); ++i)
        placeDial(motionDials[motionOrder[i]], effectGrid::knobX(static_cast<int>(i % 7)),
                  static_cast<int>(i / 7) * 87);
    placeDial(motionDials[motionModel::blend], effectGrid::knobX(7), 0);
    placeDial(motionDials[motionModel::output], effectGrid::knobX(7), 87);
    namespace wearModel = simulantfx::wear;
    constexpr std::array<std::size_t, wearModel::count - 2> wearOrder {{
        wearModel::profile, wearModel::rate, wearModel::depth, wearModel::length,
        wearModel::recovery, wearModel::cluster, wearModel::oxide, wearModel::age,
        wearModel::damage, wearModel::sensitivity, wearModel::scrape, wearModel::flake,
        wearModel::spread, wearModel::tone
    }};
    for (std::size_t i = 0; i < wearOrder.size(); ++i)
        placeDial(wearDials[wearOrder[i]], effectGrid::knobX(static_cast<int>(i % 7)),
                  static_cast<int>(i / 7) * 87);
    placeDial(wearDials[wearModel::blend], effectGrid::knobX(7), 0);
    placeDial(wearDials[wearModel::output], effectGrid::knobX(7), 87);
    namespace noiseModel = simulantfx::noise;
    constexpr std::array<std::size_t, noiseModel::count - 2> noiseOrder {{
        noiseModel::profile, noiseModel::hiss, noiseModel::hum, noiseModel::frequency,
        noiseModel::buzz, noiseModel::attack, noiseModel::tone, noiseModel::follow,
        noiseModel::crackle, noiseModel::rumble, noiseModel::interference, noiseModel::staticAmount,
        noiseModel::release, noiseModel::width
    }};
    for (std::size_t i = 0; i < noiseOrder.size(); ++i)
        placeDial(noiseDials[noiseOrder[i]], effectGrid::knobX(static_cast<int>(i % 7)),
                  static_cast<int>(i / 7) * 87);
    placeDial(noiseDials[noiseModel::blend], effectGrid::knobX(7), 0);
    placeDial(noiseDials[noiseModel::output], effectGrid::knobX(7), 87);
    namespace digitalModel = simulantfx::digital;
    constexpr std::array<std::size_t, digitalModel::count - 2> digitalOrder {{
        digitalModel::profile, digitalModel::bits, digitalModel::rate, digitalModel::compand,
        digitalModel::dither, digitalModel::jitter, digitalModel::alias, digitalModel::hold,
        digitalModel::bias, digitalModel::error, digitalModel::glitch, digitalModel::drive,
        digitalModel::tone, digitalModel::spread
    }};
    for (std::size_t i = 0; i < digitalOrder.size(); ++i)
        placeDial(digitalDials[digitalOrder[i]], effectGrid::knobX(static_cast<int>(i % 7)),
                  static_cast<int>(i / 7) * 87);
    placeDial(digitalDials[digitalModel::blend], effectGrid::knobX(7), 0);
    placeDial(digitalDials[digitalModel::output], effectGrid::knobX(7), 87);
    namespace toneModel = simulantfx::tone;
    constexpr std::array<std::size_t, toneModel::count - 2> toneOrder {{
        toneModel::profile, toneModel::bassfreq, toneModel::midfreq, toneModel::midwidth,
        toneModel::treblefreq, toneModel::lowcut, toneModel::drive,
        toneModel::tilt, toneModel::bass, toneModel::mid, toneModel::presence,
        toneModel::treble, toneModel::highcut, toneModel::width
    }};
    for (std::size_t i = 0; i < toneOrder.size(); ++i)
        placeDial(toneDials[toneOrder[i]], effectGrid::knobX(static_cast<int>(i % 7)),
                  static_cast<int>(i / 7) * 87);
    placeDial(toneDials[toneModel::blend], effectGrid::knobX(7), 0);
    placeDial(toneDials[toneModel::output], effectGrid::knobX(7), 87);
    namespace playbackModel = simulantfx::creative;
    constexpr std::array<std::size_t, 3> playbackTop {{ playbackModel::mode, playbackModel::grain,
        playbackModel::length }};
    constexpr std::array<std::size_t, 4> playbackBottom {{ playbackModel::position, playbackModel::speed,
        playbackModel::pitch, playbackModel::fade }};
    // Use the same seven-column pitch as the other effect pages.
    constexpr int playbackLengthX = effectGrid::knobX(2);
    for (std::size_t i = 0; i < playbackTop.size(); ++i)
        placeDial(creativeDials[playbackTop[i]], effectGrid::knobX(static_cast<int>(i)), 0);
    placeDial(creativeDials[playbackModel::division], playbackLengthX, 0);
    for (std::size_t i = 0; i < playbackBottom.size(); ++i)
        placeDial(creativeDials[playbackBottom[i]], effectGrid::knobX(static_cast<int>(i)), 87);
    // Retain the original vertical centre from LENGTH, but align the visible
    // SYNC span with the actual drawn FADE rotary centre (not its cell centre).
    if (auto* dial = creativeDials[playbackModel::length])
    {
        const auto rotary = dial->slider.getLookAndFeel().getSliderLayout(dial->slider).sliderBounds;
        const int centreY = dial->slider.getY() + juce::roundToInt(static_cast<float>(rotary.getY()+rotary.getHeight())*.5f);
        int syncX = effectGrid::knobX(3);
        if (auto* fadeDial = creativeDials[playbackModel::fade])
        {
            const auto fadeRotary = fadeDial->slider.getLookAndFeel().getSliderLayout(fadeDial->slider).sliderBounds;
            // Match LookAndFeel::drawRotarySlider's centre calculation exactly.
            syncX = fadeDial->slider.getX() + juce::roundToInt(static_cast<float>(fadeRotary.getRight()) * 0.5f) - 30;
        }
        // A small leftward optical correction is required even when the
        // layout rectangle is nominally centred (as seen in the host).
        syncX = juce::jmin(syncX, effectGrid::knobX(3) - 2);
        playbackSyncButton.setBounds(syncX, centreY-7, 60, 14);
    }
    placeDial(creativeDials[playbackModel::quantise], effectGrid::knobX(4), 0);
    // Give the direction group the remaining two top-row grid cells.
    placeNewRadioGroup(playbackDirectionGroup, effectGrid::columnOffset(5), effectGrid::radioWidth(2));
    placeDial(creativeDials[playbackModel::scatter], effectGrid::knobX(4), 87);
    placeDial(creativeDials[playbackModel::spread], effectGrid::knobX(5), 87);
    playbackCaptureButton.setBounds(effectGrid::knobX(6), 101, 60, 24);
    playbackRetrigButton.setBounds(effectGrid::knobX(6), 130, 60, 24);
    placeDial(creativeDials[playbackModel::blend], effectGrid::knobX(7), 0);
    placeDial(creativeDials[playbackModel::output], effectGrid::knobX(7), 87);
    namespace dynamicsModel = simulantfx::dynamics;
    constexpr std::array<std::size_t, dynamicsModel::count - 2> dynamicsOrder {{
        dynamicsModel::profile, dynamicsModel::threshold, dynamicsModel::ratio, dynamicsModel::knee,
        dynamicsModel::attack, dynamicsModel::release, dynamicsModel::ceiling, dynamicsModel::detector,
        dynamicsModel::scfreq, dynamicsModel::link, dynamicsModel::punch, dynamicsModel::warmth,
        dynamicsModel::adapt, dynamicsModel::makeup
    }};
    for (std::size_t i = 0; i < dynamicsOrder.size(); ++i)
        placeDial(dynamicsDials[dynamicsOrder[i]], effectGrid::knobX(static_cast<int>(i % 7)),
                  static_cast<int>(i / 7) * 87);
    placeDial(dynamicsDials[dynamicsModel::blend], effectGrid::knobX(7), 0);
    placeDial(dynamicsDials[dynamicsModel::output], effectGrid::knobX(7), 87);
    namespace spaceModel = simulantfx::space;
    constexpr std::array<std::size_t, spaceModel::count - 2> spaceOrder {{
        spaceModel::profile, spaceModel::predelay, spaceModel::size, spaceModel::decay,
        spaceModel::modulation, spaceModel::lowcut, spaceModel::damp, spaceModel::diffusion,
        spaceModel::early, spaceModel::spring, spaceModel::grain, spaceModel::rate,
        spaceModel::highcut, spaceModel::width
    }};
    for (std::size_t i = 0; i < spaceOrder.size(); ++i)
        placeDial(spaceDials[spaceOrder[i]], effectGrid::knobX(static_cast<int>(i % 7)),
                  static_cast<int>(i / 7) * 87);
    placeDial(spaceDials[spaceModel::blend], effectGrid::knobX(7), 0);
    placeDial(spaceDials[spaceModel::output], effectGrid::knobX(7), 87);
    namespace echoModel = simulantfx::echo;
    constexpr std::array<std::size_t, 13> echoTopBottomOrder {{
        echoModel::profile, echoModel::time, echoModel::spacing, echoModel::feedback,
        echoModel::smear, echoModel::wow, echoModel::flutter,
        echoModel::drive, echoModel::age, echoModel::lowcut, echoModel::highcut,
        echoModel::cross, echoModel::width
    }};
    for (std::size_t i = 0; i < 7; ++i)
        placeDial(echoDials[echoTopBottomOrder[i]], effectGrid::knobX(static_cast<int>(i)), 0);
    for (std::size_t i = 0; i < 6; ++i)
        placeDial(echoDials[echoTopBottomOrder[7 + i]], effectGrid::knobX(static_cast<int>(i + 1)), 87);
    placeDial(echoDials[echoModel::blend], effectGrid::knobX(7), 0);
    placeDial(echoDials[echoModel::output], effectGrid::knobX(7), 87);
    placeDial(echoDials[echoModel::division], effectGrid::knobX(1), 0);
    echoSyncButton.setBounds(effectGrid::knobX(1), 71, 60, 14);
    layoutMasterControls();

    // Match the actual fitted drawable, not the full available logo space.
    const juce::Rectangle<float> logoArea(22.0f, 5.0f, 280.0f, 43.0f);
    const juce::RectanglePlacement placement(
        juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid
        | juce::RectanglePlacement::onlyReduceInSize);
    if (logoDrawable != nullptr)
    {
        const auto fitted = placement.appliedTo(logoDrawable->getDrawableBounds(), logoArea);
        logoHitArea.setBounds(juce::Rectangle<float>(
            fitted.getX() + fitted.getWidth() * logoVisibleFraction.getX(),
            fitted.getY() + fitted.getHeight() * logoVisibleFraction.getY(),
            fitted.getWidth() * logoVisibleFraction.getWidth(),
            fitted.getHeight() * logoVisibleFraction.getHeight()).getSmallestIntegerContainer());
    }
    else
    {
        const juce::Font fallbackFont(juce::FontOptions(20.0f, juce::Font::bold));
        const auto width = juce::GlyphArrangement::getStringWidth(fallbackFont, juce::String(JucePlugin_Name).toUpperCase());
        logoHitArea.setBounds(logoArea.withWidth(juce::jmin(logoArea.getWidth(), width)).getSmallestIntegerContainer());
    }
    dca::sharedHeader::layout(currentPresetLabel, previousPresetButton,
        nextPresetButton, presetBrowserButton, componentThemeButton,
        bypassButton, versionLabel,
        themeDial != nullptr ? &themeDial->label : nullptr,
        themeDial != nullptr ? &themeDial->slider : nullptr,
        browserMixDial != nullptr ? &browserMixDial->label : nullptr,
        browserMixDial != nullptr ? &browserMixDial->slider : nullptr);

    presetFolderLabel.setBounds(28, 66, 252, 14);
    presetListLabel.setBounds(298, 66, 544, 14);
    presetFolderTree.setBounds(26, 82, 256, 168);
    presetList.setBounds(296, 82, 548, 168);
    presetSaveButton.setBounds(870, 85, 26, 26);
    presetSaveAsButton.setBounds(870, 130, 26, 26);
    presetOpenFolderButton.setBounds(870, 175, 26, 26);

    information.setBounds(25, 236, 676, 28);
    midiLearnButton.setBounds(790, 236, 26, 26);
    randomButton.setBounds(826, 236, 26, 26);
    sequencerButton.setBounds(presetBrowserOpen ? 855 : 862,
                              presetBrowserOpen ? 220 : 236,
                              46, 26);
    sequencerPowerButton.setBounds(2, 3, 16, 20);
    for (auto& panel : sequencerPanels)
        if (panel != nullptr) panel->setBounds(
            8, collapsedDesignHeight, designWidth - 16,
            expandedDesignHeight - collapsedDesignHeight - 8);

    if (midiLearnOverlay != nullptr)
    {
        midiLearnOverlay->setBounds(content.getLocalBounds());
        if (midiLearnOverlay->isVisible()) midiLearnOverlay->refresh();
    }

    if (isShowing() && ! presetBrowserOpen
        && getWidth() != observedEditorWidth)
    {
        const int scalePercent = juce::jlimit(
            75, 300, juce::roundToInt(
                100.0f * static_cast<float>(getWidth())
                    / static_cast<float>(designWidth)));
        information.setText(
            "ZOOM | " + juce::String(scalePercent) + "%",
            juce::dontSendNotification);
    }
}

void SimulantAudioProcessorEditor::timerCallback()
{
    restoreLowerPanelView();
    if(routingDragFrom>=0 && !canDragRouting()) cancelRoutingDrag();
    const auto restoredModule=processor.editorSelectedModule.load();
    if (restoredModule!=selectedModule) selectModule(restoredModule);
    processor.serviceComponentTheme();
    if (observedThemeRevision != processor.componentThemeRevision())
    {
        refreshComponentTheme();
        if (componentThemeEditor != nullptr) componentThemeEditor->refresh(true);
    }
    if (componentThemeEditor != nullptr)
        componentThemeEditor->setExternalDialogActive(presetChooserActive || folderDeleteDialogActive || presetOverwriteWindow != nullptr
            || presetDeleteWindow != nullptr || presetFolderNameWindow != nullptr
            || (sequencerPanel != nullptr && sequencerPanel->isSequenceChooserActive()));
    const int desiredMedia = isShowing() && !presetBrowserOpen
        ? simulantfx::mediaDisplay::slot(static_cast<simulantfx::modules::Id>(selectedModule)) : -1;
    if (desiredMedia != mediaCaptureSlot)
    {
        mediaCaptureSlot = desiredMedia;
        mediaDisplay = {};
        lastMediaPublication = desiredMedia>=0 ? processor.getMediaHistory(static_cast<std::size_t>(desiredMedia)).publication() : 0;
        processor.requestMediaDisplay(desiredMedia);
    }
    if (desiredMedia>=0)
    {
        const auto& history = processor.getMediaHistory(static_cast<std::size_t>(desiredMedia));
        const auto word = history.publication();
        const auto now = juce::Time::getMillisecondCounter();
        if (!processor.isModuleEnabled(static_cast<simulantfx::modules::Id>(selectedModule)) || !bypassButton.getToggleState())
        {
            mediaDisplay = {};
            lastMediaPublication = word;
        }
        else if (word != lastMediaPublication)
        {
            lastMediaPublication = word;
            mediaDisplay = history.read(word);
            lastMediaUpdateMs = now;
        }
        else if (mediaDisplay.count != 0 && now-lastMediaUpdateMs>500u)
            mediaDisplay = {};
    }
    const bool showDynamics = isShowing() && !presetBrowserOpen
        && selectedModule == simulantfx::modules::index(simulantfx::modules::Id::dynamics);
    if (showDynamics != dynamicsCaptureRequested)
    {
        dynamicsCaptureRequested = showDynamics;
        lastDynamicsPublication = processor.getDynamicsHistory().publication();
        processor.requestDynamicsDisplay(showDynamics);
        dynamicsDisplay = {};
        if (showDynamics) repaint(getLocalArea(&content, juce::Rectangle<int>(309, 4, 316, 45)));
    }
    if (showDynamics)
    {
        const auto& history = processor.getDynamicsHistory();
        const auto word = history.publication();
        const auto now = juce::Time::getMillisecondCounter();
        bool changed = false;
        if (!processor.isModuleEnabled(simulantfx::modules::Id::dynamics))
        {
            changed = dynamicsDisplay.count != 0;
            dynamicsDisplay = {};
            lastDynamicsPublication = word;
        }
        else if (word != lastDynamicsPublication)
        {
            lastDynamicsPublication = word;
            dynamicsDisplay = history.read(word);
            lastDynamicsUpdateMs = now;
            changed = true;
        }
        else if (dynamicsDisplay.count != 0 && now-lastDynamicsUpdateMs > 500u)
        {
            // The host may suspend audio callbacks entirely on stop/bypass.
            dynamicsDisplay = {};
            changed = true;
        }
        if (changed) repaint(getLocalArea(&content, juce::Rectangle<int>(309, 4, 316, 45)));
    }
    else if (dynamicsDisplay.count != 0) dynamicsDisplay = {};
    if (isShowing() && !presetBrowserOpen
        && selectedModule != simulantfx::modules::index(simulantfx::modules::Id::dynamics)
        && selectedModule != simulantfx::modules::index(simulantfx::modules::Id::vinyl)
        && selectedModule != simulantfx::modules::index(simulantfx::modules::Id::routing))
        repaint(getLocalArea(&content, juce::Rectangle<int>(309, 4, 316, 45)));
    if (!presetBrowserOpen && selectedModule == simulantfx::modules::index(simulantfx::modules::Id::vinyl))
    {
        const auto word = processor.getVinylDisplayWord();
        if (word != lastVinylDisplayWord)
        {
            lastVinylDisplayWord = word;
            repaint(getLocalArea(&content, juce::Rectangle<int>(309, 4, 316, 45)));
        }
    }
    if (zoomReady && processor.getInstanceZoom() != juce::jlimit(75, 300, juce::roundToInt(100.0f * getWidth() / designWidth)))
        setZoomPercent(processor.getInstanceZoom());
    if (!presetBrowserOpen && selectedModule == simulantfx::modules::index(simulantfx::modules::Id::routing))
        updateRoutingControls();
    if (midiLearnOverlay != nullptr && midiLearnOverlay->isVisible()) midiLearnOverlay->refresh();
    const bool leftKeyDown = isShowing()
        && juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::leftKey);
    const bool rightKeyDown = isShowing()
        && juce::KeyPress::isKeyCurrentlyDown(juce::KeyPress::rightKey);
    if (leftKeyDown && ! previousPresetKeyDown)
        stepPreset(-1);
    if (rightKeyDown && ! nextPresetKeyDown)
        stepPreset(1);
    previousPresetKeyDown = leftKeyDown;
    nextPresetKeyDown = rightKeyDown;

    updateSequencerTargetHighlights();
    if (sequencerOpen && sequencerPanel != nullptr)
        sequencerPanel->timerTick();
    updateAnimatedParameterDisplays();

    const auto processorPresetFile = processor.getCurrentPresetFile();
    if (processorPresetFile != currentPresetFile)
    {
        const auto root = SimulantAudioProcessor::getPresetsDirectory();
        const auto parent = processorPresetFile.getParentDirectory();
        if (processorPresetFile != juce::File()
            && (parent == root || parent.isAChildOf(root)))
        {
            currentPresetFile = processorPresetFile;
            selectedPresetFolder = parent;
        }
        else
            currentPresetFile = juce::File();
        if (presetBrowserOpen)
            rebuildPresetFolderTree();
        else
            updatePresetNavigationDisplay();
    }

    const int currentWidth = getWidth();
    const double currentTheme = themeDial != nullptr
        ? themeDial->slider.getValue() : 50.0;
    if (currentWidth != observedEditorWidth
        || std::abs(currentTheme - observedThemeValue) > 0.0001)
    {
        observedEditorWidth = currentWidth;
        observedThemeValue = currentTheme;
        stableSettingsTicks = 0;
        settingsDirty = true;
    }
    else if (settingsDirty && ++stableSettingsTicks >= 5)
    {
        saveInterfaceSettings();
        stableSettingsTicks = 0;
        settingsDirty = false;
    }
}

void SimulantAudioProcessorEditor::saveInterfaceSettings() const
{
    const auto directory = SimulantAudioProcessor::getSettingsDirectory();
    if (! directory.isDirectory() && directory.createDirectory().failed())
        return;
    // Legacy INI mirrors the shared setting, never the previous editor's local slider.
    const double themePercent = processor.componentPalette().themePercent.value_or(50.0);
    juce::String text;
    text << "; Simulant interface settings\r\n"
         << "[GUI]\r\n"
         << "ThemePercent=" << juce::String(themePercent, 1) << "\r\n"
         << "SequencerOpen=" << (sequencerOpen ? 1 : 0) << "\r\n"
         << "SequencerAnimate="
         << (sequencerPanel != nullptr && sequencerPanel->getAnimate()
                 ? 1 : 0)
         << "\r\n";
    directory.getChildFile("Settings.ini").replaceWithText(text);
}




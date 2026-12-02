#pragma once
// =====================================================================
//  Vega Productions — shared editor for the Vega House Suite
//  Same top bar, knobs, switches and colours as Vega Mastering (VP-1).
// =====================================================================
#include "VegaCommon.h"
#include "VegaLookAndFeel.h"

// ---------------------------------------------------------------- labelled controls
class KnobWithLabel : public juce::Component
{
public:
    KnobWithLabel (APVTS& state, const juce::String& paramId, const juce::String& title, bool big = false,
                   const juce::String& stepLabels = {})
    {
        label.setText (title, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (VegaFonts::ui (big ? 12.5f : 11.5f));
        label.setColour (juce::Label::textColourId, VegaColours::text);
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.setTextBoxStyle (stepLabels.isNotEmpty() ? juce::Slider::NoTextBox : juce::Slider::TextBoxBelow, false, 90, 16);
        slider.setMouseDragSensitivity (big ? 320 : 220);
        slider.getProperties().set ("big", big);
        if (stepLabels.isNotEmpty()) slider.getProperties().set ("stepLabels", stepLabels);
        addAndMakeVisible (slider);
        attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, slider);
        auto* p = state.getParameter (paramId);
        slider.setDoubleClickReturnValue (true, (double) p->convertFrom0to1 (p->getDefaultValue()));
    }
    void resized() override
    {
        auto b = getLocalBounds();
        label.setBounds (b.removeFromTop (16));
        slider.setBounds (b);
    }
    juce::Slider slider;
    juce::Label label;
private:
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

class FaderWithLabel : public juce::Component
{
public:
    FaderWithLabel (APVTS& state, const juce::String& paramId, const juce::String& title, juce::Colour capColour)
    {
        label.setText (title, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (VegaFonts::ui (11.0f, true));
        label.setColour (juce::Label::textColourId, capColour);
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        slider.setSliderStyle (juce::Slider::LinearVertical);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 44, 16);
        addAndMakeVisible (slider);
        attachment = std::make_unique<APVTS::SliderAttachment> (state, paramId, slider);
        auto* p = state.getParameter (paramId);
        slider.setDoubleClickReturnValue (true, (double) p->convertFrom0to1 (p->getDefaultValue()));
    }
    void resized() override
    {
        auto b = getLocalBounds();
        label.setBounds (b.removeFromTop (16));
        slider.setBounds (b);
    }
    juce::Slider slider;
    juce::Label label;
private:
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

class ToggleWithLabel : public juce::Component
{
public:
    ToggleWithLabel (APVTS& state, const juce::String& paramId, const juce::String& title,
                     const juce::String& switchLabels = {})
    {
        label.setText (title, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (VegaFonts::ui (11.5f));
        label.setColour (juce::Label::textColourId, VegaColours::text);
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        isSwitch = switchLabels.isNotEmpty();
        if (isSwitch) { button.getProperties().set ("switch", true); button.setButtonText (switchLabels); }
        addAndMakeVisible (button);
        attachment = std::make_unique<APVTS::ButtonAttachment> (state, paramId, button);
    }
    void resized() override
    {
        auto b = getLocalBounds();
        label.setBounds (b.removeFromTop (16));
        if (isSwitch)
            button.setBounds (b.withSizeKeepingCentre (std::min (b.getWidth(), 76), 34).translated (8, 0));
        else
            button.setBounds (b.withSizeKeepingCentre (34, 52).withY (b.getY() + 8));
    }
    juce::ToggleButton button;
    juce::Label label;
private:
    bool isSwitch = false;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

class ChoiceWithLabel : public juce::Component
{
public:
    ChoiceWithLabel (APVTS& state, const juce::String& paramId, const juce::String& title)
    {
        label.setText (title, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
        label.setFont (VegaFonts::ui (11.5f));
        label.setColour (juce::Label::textColourId, VegaColours::text);
        label.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (label);

        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (paramId)))
            box.addItemList (c->choices, 1);
        addAndMakeVisible (box);
        attachment = std::make_unique<APVTS::ComboBoxAttachment> (state, paramId, box);
    }
    void resized() override
    {
        auto b = getLocalBounds();
        label.setBounds (b.removeFromTop (16));
        box.setBounds (b.withSizeKeepingCentre (std::min (b.getWidth() - 8, 96), 22).withY (b.getY() + 14));
    }
    juce::ComboBox box;
    juce::Label label;
private:
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

// ---------------------------------------------------------------- layout description
struct VegaControl
{
    enum Type { Knob, BigKnob, Steps, Toggle, Switch, Choice, Fader };
    Type type;
    juce::String id, title, extra {};   // extra: step labels ("20|30|60") or switch labels ("Slow|Fast") or fader colour ("white", "black", "brown")
};

struct VegaSectionSpec
{
    juce::String title;
    int cols = 2, rows = 2, cellW = 84;
    std::vector<VegaControl> controls;
};

struct VegaEditorSpec
{
    juce::String product;      // e.g. "KEYS  VK-73"
    std::vector<VegaSectionSpec> sections;
    int topViewHeight = 0;     // optional display above the sections (e.g. EQ curve)
    bool keyboard = false;     // on-screen keyboard for synths
};

// ---------------------------------------------------------------- the editor
class VegaEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    VegaEditor (VegaProcessorBase& p, VegaEditorSpec s, std::unique_ptr<juce::Component> topView = nullptr)
        : juce::AudioProcessorEditor (p), proc (p), spec (std::move (s)), top (std::move (topView)),
          keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
    {
        setLookAndFeel (&lnf);

        for (auto& sec : spec.sections)
            for (auto& c : sec.controls)
                controls.push_back (makeControl (c));
        for (auto& c : controls) addAndMakeVisible (*c);

        if (top != nullptr) addAndMakeVisible (*top);

        for (int i = 0; i < (int) proc.getPresets().size(); ++i)
            presetBox.addItem (proc.getPresets()[(size_t) i].name, i + 1);
        presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
        presetBox.onChange = [this] { proc.loadPreset (presetBox.getSelectedId() - 1); };
        addAndMakeVisible (presetBox);

        if (spec.keyboard)
        {
            keyboard.setAvailableRange (36, 96);   // C2 - C7
            keyboard.setLowestVisibleKey (36);
            keyboard.setScrollButtonsVisible (false);
            keyboard.setOctaveForMiddleC (4);
            keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, VegaColours::accent.withAlpha (0.6f));
            keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, VegaColours::accent.withAlpha (0.25f));
            keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha (0.4f));
            keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonBackgroundColourId, VegaColours::panel);
            keyboard.setColour (juce::MidiKeyboardComponent::upDownButtonArrowColourId, VegaColours::textDim);
            addAndMakeVisible (keyboard);
        }

        int w = pad * 2;
        for (auto& sec : spec.sections) w += sec.cols * sec.cellW + gap;
        w -= gap;
        const int h = topBarH + (spec.topViewHeight > 0 ? spec.topViewHeight + 10 : 0) + titleH + bodyH + footerH
                      + (spec.keyboard ? keyboardH : 0);
        setSize (juce::jmax (w, 560), h);
        startTimerHz (4);
    }
    ~VegaEditor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        using namespace VegaColours;
        const int W = getWidth();
        g.fillAll (background);

        const int bodyTop = topBarH;
        const int bodyBottom = sectionsTop() + titleH + bodyH + 8;
        g.setGradientFill (juce::ColourGradient (panelLight, 0, (float) bodyTop, panel, 0, (float) bodyBottom, false));
        g.fillRect (0, bodyTop, W, bodyBottom - bodyTop);

        // top bar + logo (identical to Vega Mastering)
        g.setColour (bar);
        g.fillRect (0, 0, W, topBarH);
        g.setColour (line);
        g.drawHorizontalLine (topBarH, 0, (float) W);
        {
            const juce::Point<float> c (22.0f, 17.0f);
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawEllipse (c.x - 9, c.y - 9, 18, 18, 1.4f);
            juce::Path v;
            v.startNewSubPath (c.x - 4.5f, c.y - 4); v.lineTo (c.x, c.y + 4.5f); v.lineTo (c.x + 4.5f, c.y - 4);
            g.strokePath (v, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setFont (VegaFonts::ui (14.5f, true));
            g.drawText ("Vega Productions", 38, 0, 160, topBarH, juce::Justification::centredLeft);
            g.setFont (VegaFonts::ui (10.0f));
            g.setColour (textDim);
            g.drawText (spec.product, 182, 0, 220, topBarH, juce::Justification::centredLeft);
            g.setFont (VegaFonts::ui (9.5f, true));
            g.setColour (gold.withAlpha (0.85f));
            g.drawText ("HOUSE SUITE", W - 330, 0, 100, topBarH, juce::Justification::centredRight);
        }

        // sections
        g.setFont (VegaFonts::ui (9.5f, true));
        int x = pad;
        for (size_t i = 0; i < spec.sections.size(); ++i)
        {
            const auto& sec = spec.sections[i];
            const int sw = sec.cols * sec.cellW;
            if (i > 0)
            {
                g.setColour (line);
                g.drawVerticalLine (x - gap / 2, (float) sectionsTop() + 4.0f, (float) (sectionsTop() + titleH + bodyH));
            }
            g.setColour (textDim.withAlpha (0.7f));
            g.drawText (sec.title, x, sectionsTop() + 4, sw, 14, juce::Justification::centred);
            x += sw + gap;
        }

        // brand plate
        g.setColour (textDim.withAlpha (0.35f));
        g.setFont (VegaFonts::ui (10.0f, true));
        g.drawText ("V E G A   P R O D U C T I O N S", pad, bodyBottom + 2, 300, footerH - 8, juce::Justification::centredLeft);
    }

    void resized() override
    {
        presetBox.setBounds (getWidth() - 220, 6, 208, 22);
        if (top != nullptr)
            top->setBounds (pad, topBarH + 10, getWidth() - pad * 2, spec.topViewHeight);

        int x = pad;
        size_t ci = 0;
        for (auto& sec : spec.sections)
        {
            const int cellH = bodyH / sec.rows;
            for (size_t k = 0; k < sec.controls.size(); ++k, ++ci)
            {
                const int col = (int) k % sec.cols, row = (int) k / sec.cols;
                controls[ci]->setBounds (x + col * sec.cellW, sectionsTop() + titleH + row * cellH, sec.cellW, cellH - 4);
            }
            x += sec.cols * sec.cellW + gap;
        }
        if (spec.keyboard)
        {
            keyboard.setBounds (0, getHeight() - keyboardH, getWidth(), keyboardH);
            keyboard.setKeyWidth ((float) getWidth() / 36.0f);   // 36 white keys from C2 to C7
        }
    }

private:
    void timerCallback() override
    {
        if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1)
            presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    }

    int sectionsTop() const { return topBarH + (spec.topViewHeight > 0 ? spec.topViewHeight + 10 : 0); }

    std::unique_ptr<juce::Component> makeControl (const VegaControl& c)
    {
        auto& st = proc.apvts;
        switch (c.type)
        {
            case VegaControl::BigKnob: return std::make_unique<KnobWithLabel> (st, c.id, c.title, true);
            case VegaControl::Steps:   return std::make_unique<KnobWithLabel> (st, c.id, c.title, false, c.extra);
            case VegaControl::Toggle:  return std::make_unique<ToggleWithLabel> (st, c.id, c.title);
            case VegaControl::Switch:  return std::make_unique<ToggleWithLabel> (st, c.id, c.title, c.extra);
            case VegaControl::Choice:  return std::make_unique<ChoiceWithLabel> (st, c.id, c.title);
            case VegaControl::Fader:
            {
                const auto col = c.extra == "black" ? juce::Colour (0xff9a9a9a)
                               : c.extra == "brown" ? juce::Colour (0xffc08a5a)
                                                    : juce::Colours::white;
                return std::make_unique<FaderWithLabel> (st, c.id, c.title, col);
            }
            case VegaControl::Knob:
            default:                   return std::make_unique<KnobWithLabel> (st, c.id, c.title);
        }
    }

    static constexpr int pad = 14, gap = 14, topBarH = 34, titleH = 24, bodyH = 216, footerH = 26, keyboardH = 70;

    VegaProcessorBase& proc;
    VegaEditorSpec spec;
    VegaLookAndFeel lnf;
    std::unique_ptr<juce::Component> top;
    std::vector<std::unique_ptr<juce::Component>> controls;
    juce::ComboBox presetBox;
    juce::MidiKeyboardComponent keyboard;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VegaEditor)
};

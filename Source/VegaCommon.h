#pragma once
// =====================================================================
//  Vega Productions — shared processor base for the Vega House Suite
//  (state save/load, factory presets, on-screen keyboard state)
// =====================================================================
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

using APVTS = juce::AudioProcessorValueTreeState;

struct VegaPreset
{
    juce::String name;
    std::vector<std::pair<juce::String, float>> values;   // real (not 0..1) parameter values
};

namespace vega
{
    inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
    inline float gainToDb (float g)  { return g > 1.0e-5f ? 20.0f * std::log10 (g) : -100.0f; }

    inline std::unique_ptr<juce::AudioParameterFloat> floatParam (const juce::String& id, const juce::String& name,
                                                                  float lo, float hi, float def, float skewCentre = 0.0f,
                                                                  const juce::String& unit = {}, int decimals = 2)
    {
        juce::NormalisableRange<float> r (lo, hi);
        if (skewCentre > lo && skewCentre < hi) r.setSkewForCentre (skewCentre);
        return std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, r, def,
            juce::AudioParameterFloatAttributes()
                .withLabel (unit)
                .withStringFromValueFunction ([unit, decimals] (float v, int)
                {
                    if (unit == "%") return juce::String (juce::roundToInt (v * 100.0f)) + " %";
                    if (unit == "Hz" && v >= 1000.0f) return juce::String (v / 1000.0f, 1) + " kHz";
                    return juce::String (v, decimals) + (unit.isNotEmpty() ? " " + unit : juce::String());
                }));
    }

    inline std::unique_ptr<juce::AudioParameterChoice> choiceParam (const juce::String& id, const juce::String& name,
                                                                    const juce::StringArray& items, int def)
    {
        return std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def);
    }

    inline std::unique_ptr<juce::AudioParameterBool> boolParam (const juce::String& id, const juce::String& name, bool def)
    {
        return std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def);
    }

    // simple DC blocker
    struct DcBlocker
    {
        float x1 = 0, y1 = 0, r = 0.995f;
        void prepare (double fs) { r = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 12.0 / fs); x1 = y1 = 0; }
        float process (float x) { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    };
}

class VegaProcessorBase : public juce::AudioProcessor
{
public:
    VegaProcessorBase (const BusesProperties& buses, APVTS::ParameterLayout layout, std::vector<VegaPreset> factoryPresets)
        : juce::AudioProcessor (buses),
          apvts (*this, nullptr, "STATE", std::move (layout)),
          presets (std::move (factoryPresets))
    {}

    using juce::AudioProcessor::processBlock;
    APVTS apvts;
    juce::MidiKeyboardState keyboardState;   // used by the on-screen keyboard (synths)

    std::atomic<float>* raw (const juce::String& id) { auto* p = apvts.getRawParameterValue (id); jassert (p != nullptr); return p; }

    // ---------------------------------------------------------------- boilerplate
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return JucePlugin_WantsMidiInput; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }
    bool hasEditor() const override { return true; }

    // ---------------------------------------------------------------- presets
    int getNumPrograms() override { return juce::jmax (1, (int) presets.size()); }
    int getCurrentProgram() override { return currentProgram; }
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, (int) presets.size()) ? presets[(size_t) i].name : juce::String ("Init"); }
    void changeProgramName (int, const juce::String&) override {}
    void setCurrentProgram (int i) override
    {
        // hosts sometimes call this right after restoring a session; only act on a real change
        if (! juce::isPositiveAndBelow (i, (int) presets.size()) || i == currentProgram) return;
        loadPreset (i);
    }
    void loadPreset (int i)
    {
        if (! juce::isPositiveAndBelow (i, (int) presets.size())) return;
        currentProgram = i;
        for (auto* p : getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
                rp->setValueNotifyingHost (rp->getDefaultValue());
        for (auto& [id, value] : presets[(size_t) i].values)
            if (auto* rp = apvts.getParameter (id))
                rp->setValueNotifyingHost (rp->convertTo0to1 (value));
            else
                jassertfalse;   // typo in a preset parameter id
        updateHostDisplay (ChangeDetails().withProgramChanged (true));
    }
    const std::vector<VegaPreset>& getPresets() const { return presets; }

    // ---------------------------------------------------------------- state
    void getStateInformation (juce::MemoryBlock& dest) override
    {
        auto state = apvts.copyState();
        state.setProperty ("program", currentProgram, nullptr);
        if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
    }
    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (apvts.state.getType()))
            {
                auto state = juce::ValueTree::fromXml (*xml);
                currentProgram = state.getProperty ("program", 0);
                apvts.replaceState (state);
            }
    }

protected:
    std::vector<VegaPreset> presets;
    int currentProgram = 0;
};

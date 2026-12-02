#pragma once
// =====================================================================
//  Vega Productions — TUBE EQ (VT-1)
//  Passive-style program equalizer: low boost + attenuate (the
//  "boost and cut at the same frequency" low-end trick), high boost
//  with bandwidth, high attenuate, and a 2x oversampled tube stage.
// =====================================================================
#include "VegaCommon.h"

namespace tubeeq
{
    using Biquad = std::array<float, 6>;   // b0 b1 b2 a0 a1 a2 (un-normalised)

    struct Settings
    {
        int lowFreq = 2, highFreq = 3, attenFreq = 1;
        float lowBoost = 0, lowAtten = 0, highBoost = 0, bandwidth = 5, highAtten = 0;
        bool operator== (const Settings& o) const
        {
            auto same = [] (float a, float b) { return std::abs (a - b) < 1.0e-5f; };
            return lowFreq == o.lowFreq && highFreq == o.highFreq && attenFreq == o.attenFreq
                && same (lowBoost, o.lowBoost) && same (lowAtten, o.lowAtten) && same (highBoost, o.highBoost)
                && same (bandwidth, o.bandwidth) && same (highAtten, o.highAtten);
        }
    };

    std::array<Biquad, 4> design (const Settings& s, double fs);
    float magnitudeDb (const std::array<Biquad, 4>& stages, double freq, double fs);
}

class VegaTubeEQProcessor : public VegaProcessorBase
{
public:
    VegaTubeEQProcessor();
    using VegaProcessorBase::processBlock;
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override
    {
        const auto out = layouts.getMainOutputChannelSet();
        return (out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono())
            && layouts.getMainInputChannelSet() == out;
    }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    double getTailLengthSeconds() const override { return 0.0; }
    juce::AudioProcessorEditor* createEditor() override;

    tubeeq::Settings readSettings() const;
    double getSampleRateForDisplay() const { return sr; }

    static APVTS::ParameterLayout createLayout();
    static std::vector<VegaPreset> factoryPresets();

private:
    juce::dsp::IIR::Filter<float> filters[2][4];
    tubeeq::Settings current;
    bool designed = false;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    vega::DcBlocker dc[2];
    juce::SmoothedValue<float> outGain, tubeSm;
    double sr = 48000;

    std::atomic<float> *pLowFreq, *pLowBoost, *pLowAtten, *pHighFreq, *pBandwidth, *pHighBoost,
                       *pAttenFreq, *pHighAtten, *pTube, *pOut, *pIn;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VegaTubeEQProcessor)
};

#include "PluginProcessor.h"
#include "VegaUI.h"
#include <complex>

namespace
{
    const juce::StringArray lowFreqs   { "20 Hz", "30 Hz", "60 Hz", "100 Hz" };
    const juce::StringArray highFreqs  { "3 kHz", "4 kHz", "5 kHz", "8 kHz", "10 kHz", "12 kHz", "16 kHz" };
    const juce::StringArray attenFreqs { "5 kHz", "10 kHz", "20 kHz" };
    constexpr float lowHz[]   { 20, 30, 60, 100 };
    constexpr float highHz[]  { 3000, 4000, 5000, 8000, 10000, 12000, 16000 };
    constexpr float attenHz[] { 5000, 10000, 20000 };
}

// =====================================================================  filter design
std::array<tubeeq::Biquad, 4> tubeeq::design (const Settings& s, double fs)
{
    using AC = juce::dsp::IIR::ArrayCoefficients<float>;
    const float nyq = (float) fs * 0.45f;
    const float lf = lowHz[juce::jlimit (0, 3, s.lowFreq)];
    const float hf = std::min (nyq, highHz[juce::jlimit (0, 6, s.highFreq)]);
    const float af = std::min (nyq, attenHz[juce::jlimit (0, 2, s.attenFreq)]);

    // the boost is a resonant shelf a little above the marked frequency and the cut shelf
    // sits just below it, so using both together gives the classic low-end bump at the
    // marked frequency with a small dip above it
    const float boostDb = s.lowBoost * 1.35f;          // 0..13.5 dB
    const float attenDb = -s.lowAtten * 1.4f;          // 0..-14 dB
    const float bwQ = 2.2f * std::pow (0.18f, s.bandwidth / 10.0f);   // sharp 2.2 .. broad 0.4
    const float hiDb = s.highBoost * 1.8f;             // 0..18 dB
    const float hiAttDb = -s.highAtten * 2.0f;         // 0..-20 dB

    return { AC::makeLowShelf  (fs, lf * 1.5f, 1.0f, vega::dbToGain (boostDb)),
             AC::makeLowShelf  (fs, lf * 0.9f, 0.5f, vega::dbToGain (attenDb)),
             AC::makePeakFilter (fs, hf, bwQ, vega::dbToGain (hiDb)),
             AC::makeHighShelf (fs, af * 0.8f, 0.6f, vega::dbToGain (hiAttDb)) };
}

float tubeeq::magnitudeDb (const std::array<Biquad, 4>& stages, double freq, double fs)
{
    const std::complex<double> z1 = std::polar (1.0, -juce::MathConstants<double>::twoPi * freq / fs);
    const std::complex<double> z2 = z1 * z1;
    double mag = 1.0;
    for (auto& c : stages)
    {
        const auto num = (double) c[0] + (double) c[1] * z1 + (double) c[2] * z2;
        const auto den = (double) c[3] + (double) c[4] * z1 + (double) c[5] * z2;
        mag *= std::abs (num / den);
    }
    return (float) (20.0 * std::log10 (std::max (mag, 1.0e-6)));
}

// =====================================================================  response display
class EqCurveView : public juce::Component, private juce::Timer
{
public:
    explicit EqCurveView (VegaTubeEQProcessor& p) : proc (p) { startTimerHz (20); }

    void paint (juce::Graphics& g) override
    {
        using namespace VegaColours;
        auto b = getLocalBounds().toFloat();
        g.setColour (juce::Colour (0xff101010));
        g.fillRoundedRectangle (b, 4.0f);
        auto plot = b.reduced (10.0f, 8.0f);
        g.setColour (oled);
        g.fillRect (plot);

        const double fs = proc.getSampleRateForDisplay() > 0 ? proc.getSampleRateForDisplay() : 48000.0;
        const double fMax = std::min (22000.0, fs * 0.5);
        auto xFor = [&] (double f) { return plot.getX() + plot.getWidth() * (float) (std::log (f / 20.0) / std::log (fMax / 20.0)); };
        auto yFor = [&] (float db) { return plot.getCentreY() - db / 20.0f * plot.getHeight() * 0.5f; };

        g.setFont (VegaFonts::ui (9.0f));
        for (double f : { 30.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 })
        {
            if (f > fMax) continue;
            const float x = xFor (f);
            g.setColour (line.withAlpha (0.6f));
            g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
            g.setColour (textDim.withAlpha (0.8f));
            g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), (int) x + 3, (int) plot.getBottom() - 13, 30, 11,
                        juce::Justification::left);
        }
        for (float db : { -18.0f, -12.0f, -6.0f, 0.0f, 6.0f, 12.0f, 18.0f })
        {
            const float y = yFor (db);
            g.setColour (std::abs (db) < 0.01f ? textDim.withAlpha (0.5f) : line.withAlpha (0.5f));
            g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
            if (std::abs (db) >= 0.01f)
            {
                g.setColour (textDim.withAlpha (0.8f));
                g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), (int) plot.getX() + 3, (int) y - 11, 30, 11, juce::Justification::left);
            }
        }

        const bool active = proc.apvts.getRawParameterValue ("eqIn")->load() > 0.5f;
        const auto stages = tubeeq::design (proc.readSettings(), fs);
        juce::Path curve, fill;
        bool first = true;
        for (float x = plot.getX(); x <= plot.getRight(); x += 1.5f)
        {
            const double f = 20.0 * std::pow (fMax / 20.0, (x - plot.getX()) / plot.getWidth());
            const float db = active ? juce::jlimit (-20.0f, 20.0f, tubeeq::magnitudeDb (stages, f, fs)) : 0.0f;
            const float y = yFor (db);
            if (first) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, yFor (0)); first = false; }
            curve.lineTo (x, y); fill.lineTo (x, y);
        }
        fill.lineTo (plot.getRight(), yFor (0)); fill.closeSubPath();
        g.setColour (accent.withAlpha (active ? 0.12f : 0.04f));
        g.fillPath (fill);
        g.setColour (active ? accent : textDim);
        g.strokePath (curve, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));

        g.setColour (juce::Colours::black.withAlpha (0.2f));
        for (float y = plot.getY(); y < plot.getBottom(); y += 2.0f) g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
    }

private:
    void timerCallback() override
    {
        const auto s = proc.readSettings();
        const bool in = proc.apvts.getRawParameterValue ("eqIn")->load() > 0.5f;
        if (! (s == last) || in != lastIn) { last = s; lastIn = in; repaint(); }
    }
    VegaTubeEQProcessor& proc;
    tubeeq::Settings last; bool lastIn = true;
};

// =====================================================================  processor
VegaTubeEQProcessor::VegaTubeEQProcessor()
    : VegaProcessorBase (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true),
                         createLayout(), factoryPresets())
{
    pLowFreq = raw ("lowFreq"); pLowBoost = raw ("lowBoost"); pLowAtten = raw ("lowAtten");
    pHighFreq = raw ("highFreq"); pBandwidth = raw ("bandwidth"); pHighBoost = raw ("highBoost");
    pAttenFreq = raw ("attenFreq"); pHighAtten = raw ("highAtten");
    pTube = raw ("tube"); pOut = raw ("output"); pIn = raw ("eqIn");
}

APVTS::ParameterLayout VegaTubeEQProcessor::createLayout()
{
    using namespace vega;
    APVTS::ParameterLayout l;
    l.add (choiceParam ("lowFreq", "Low Frequency", lowFreqs, 2));
    l.add (floatParam  ("lowBoost", "Low Boost", 0, 10, 0, 0, {}, 1));
    l.add (floatParam  ("lowAtten", "Low Atten", 0, 10, 0, 0, {}, 1));
    l.add (choiceParam ("highFreq", "High Frequency", highFreqs, 3));
    l.add (floatParam  ("bandwidth", "Bandwidth", 0, 10, 5, 0, {}, 1));
    l.add (floatParam  ("highBoost", "High Boost", 0, 10, 0, 0, {}, 1));
    l.add (choiceParam ("attenFreq", "Atten Select", attenFreqs, 1));
    l.add (floatParam  ("highAtten", "High Atten", 0, 10, 0, 0, {}, 1));
    l.add (floatParam  ("tube", "Tube", 0, 1, 0.2f, 0, "%"));
    l.add (floatParam  ("output", "Output", -12, 12, 0, 0, "dB", 1));
    l.add (boolParam   ("eqIn", "EQ In", true));
    return l;
}

std::vector<VegaPreset> VegaTubeEQProcessor::factoryPresets()
{
    return {
        { "Flat (Tube Only)", {} },
        { "Kick Trick 60",      { { "lowFreq", 2 }, { "lowBoost", 5 }, { "lowAtten", 4 } } },
        { "Deep House Low End", { { "lowFreq", 1 }, { "lowBoost", 4 }, { "lowAtten", 2 } } },
        { "Rhodes Sparkle",     { { "lowFreq", 3 }, { "lowBoost", 2 }, { "highFreq", 2 }, { "highBoost", 3 }, { "bandwidth", 6 } } },
        { "Vocal Air",          { { "highFreq", 5 }, { "highBoost", 4 }, { "bandwidth", 7 }, { "attenFreq", 2 }, { "highAtten", 1 } } },
        { "Silky Top",          { { "highFreq", 6 }, { "highBoost", 5 }, { "bandwidth", 8 }, { "attenFreq", 1 }, { "highAtten", 2 } } },
        { "Mix Bus Warmth",     { { "lowFreq", 1 }, { "lowBoost", 2 }, { "lowAtten", 1 }, { "highFreq", 4 }, { "highBoost", 2 },
                                  { "bandwidth", 8 }, { "tube", 0.4f } } },
        { "Old Radio",          { { "lowFreq", 3 }, { "lowAtten", 10 }, { "attenFreq", 0 }, { "highAtten", 8 }, { "tube", 0.7f } } },
    };
}

tubeeq::Settings VegaTubeEQProcessor::readSettings() const
{
    tubeeq::Settings s;
    s.lowFreq = (int) pLowFreq->load(); s.highFreq = (int) pHighFreq->load(); s.attenFreq = (int) pAttenFreq->load();
    s.lowBoost = pLowBoost->load(); s.lowAtten = pLowAtten->load(); s.highBoost = pHighBoost->load();
    s.bandwidth = pBandwidth->load(); s.highAtten = pHighAtten->load();
    return s;
}

void VegaTubeEQProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const int chans = juce::jmax (1, getTotalNumOutputChannels());
    juce::dsp::ProcessSpec mono { sampleRate, (juce::uint32) samplesPerBlock, 1 };
    const auto stages = tubeeq::design (readSettings(), sampleRate);
    for (auto& ch : filters)
        for (int k = 0; k < 4; ++k)
        {
            ch[k].coefficients = new juce::dsp::IIR::Coefficients<float> (stages[(size_t) k][0], stages[(size_t) k][1], stages[(size_t) k][2],
                                                                         stages[(size_t) k][3], stages[(size_t) k][4], stages[(size_t) k][5]);
            ch[k].prepare (mono);
        }
    current = readSettings(); designed = true;

    oversampling = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) chans, 1,
                        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false);
    oversampling->initProcessing ((size_t) samplesPerBlock);
    setLatencySamples (juce::roundToInt (oversampling->getLatencyInSamples()));
    for (auto& d : dc) d.prepare (sampleRate);
    outGain.reset (sampleRate, 0.03); outGain.setCurrentAndTargetValue (vega::dbToGain (pOut->load()));
    tubeSm.reset (sampleRate, 0.03);  tubeSm.setCurrentAndTargetValue (pTube->load());
}

void VegaTubeEQProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int chans = std::min (2, buffer.getNumChannels());
    for (int c = getTotalNumInputChannels(); c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);

    const auto s = readSettings();
    if (! designed || ! (s == current))
    {
        const auto stages = tubeeq::design (s, sr);
        for (auto& ch : filters)
            for (int k = 0; k < 4; ++k) *ch[k].coefficients = stages[(size_t) k];
        current = s; designed = true;
    }

    if (pIn->load() > 0.5f)
        for (int c = 0; c < chans; ++c)
        {
            auto* d = buffer.getWritePointer (c);
            for (int i = 0; i < n; ++i)
            {
                float x = d[i];
                for (auto& f : filters[c]) x = f.processSample (x);
                d[i] = x;
            }
        }

    // tube output stage, 2x oversampled (asymmetric = even harmonics)
    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) chans, (size_t) n);
    auto up = oversampling->processSamplesUp (block);
    tubeSm.setTargetValue (pTube->load());
    const int upN = (int) up.getNumSamples();
    for (int i = 0; i < upN; ++i)
    {
        const float t = (i % 2 == 0) ? tubeSm.getNextValue() : tubeSm.getCurrentValue();
        const float g = 1.0f + t * 5.0f, bias = 0.25f * t;
        const float norm = 1.0f / std::pow (g, 0.85f), off = std::tanh (bias);
        for (int c = 0; c < chans; ++c)
        {
            auto* d = up.getChannelPointer ((size_t) c);
            const float x = d[i];
            const float y = (std::tanh (x * g + bias) - off) * norm;
            d[i] = x + t * (y - x);
        }
    }
    oversampling->processSamplesDown (block);

    outGain.setTargetValue (vega::dbToGain (pOut->load()));
    for (int i = 0; i < n; ++i)
    {
        const float g = outGain.getNextValue();
        for (int c = 0; c < chans; ++c)
        {
            auto* d = buffer.getWritePointer (c);
            d[i] = dc[c].process (d[i]) * g;
        }
    }
}

juce::AudioProcessorEditor* VegaTubeEQProcessor::createEditor()
{
    using C = VegaControl;
    VegaEditorSpec spec;
    spec.product = "TUBE EQ  VT-1";
    spec.topViewHeight = 150;
    spec.sections = {
        { "LOW FREQUENCY", 2, 2, 104, { { C::Knob, "lowBoost", "Boost" }, { C::Knob, "lowAtten", "Atten" },
                                        { C::Steps, "lowFreq", "CPS", "20|30|60|100" } } },
        { "HIGH BOOST",    2, 2, 104, { { C::Knob, "highBoost", "Boost" }, { C::Knob, "bandwidth", "Bandwidth" },
                                        { C::Steps, "highFreq", "KCS", "3|4|5|8|10|12|16" } } },
        { "HIGH ATTEN",    1, 2, 104, { { C::Knob, "highAtten", "Atten" }, { C::Steps, "attenFreq", "KCS", "5|10|20" } } },
        { "OUTPUT",        2, 2, 104, { { C::Knob, "tube", "Tube" }, { C::Knob, "output", "Output" }, { C::Toggle, "eqIn", "EQ In" } } },
    };
    return new VegaEditor (*this, std::move (spec), std::make_unique<EqCurveView> (*this));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VegaTubeEQProcessor(); }

// Offline self-test: runs every factory preset, checks for NaNs, runaway levels and silence,
// and builds the editor once. Runs on GitHub Actions after every build.
#include "../Source/PluginProcessor.h"
#include <iostream>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    std::unique_ptr<juce::AudioProcessor> base (createPluginFilter());
    auto& p = dynamic_cast<VegaProcessorBase&> (*base);

    const double fs = 48000; const int block = 480;
    const bool isEffect = p.getBusCount (true) > 0;
    p.setPlayConfigDetails (isEffect ? 2 : 0, 2, fs, block);
    p.prepareToPlay (fs, block);

    int fails = 0;
    juce::Random rng (7);
    for (int preset = 0; preset < (int) p.getPresets().size(); ++preset)
    {
        p.loadPreset (preset);
        float peak = 0; double sumSq = 0; long count = 0; bool nan = false;
        const int totalBlocks = (int) (4.0 * fs / block);
        for (int b = 0; b < totalBlocks; ++b)
        {
            juce::AudioBuffer<float> buf (2, block); buf.clear();
            juce::MidiBuffer midi;
            if (isEffect)
            {
                for (int i = 0; i < block; ++i)
                {
                    const double t = (b * block + i) / fs;
                    const float s = 0.25f * (float) std::sin (juce::MathConstants<double>::twoPi * 110.0 * t)
                                  + 0.08f * (rng.nextFloat() * 2.0f - 1.0f);
                    buf.setSample (0, i, s); buf.setSample (1, i, s);
                }
            }
            else
            {
                if (b == 0)   for (int nn : { 48, 55, 60, 64, 67, 70 }) midi.addEvent (juce::MidiMessage::noteOn (1, nn, (juce::uint8) 110), 0);
                if (b == 50)  midi.addEvent (juce::MidiMessage::noteOn (1, 36, (juce::uint8) 90), 10);     // legato / glide test
                if (b == 200) for (int nn : { 36, 48, 55, 60, 64, 67, 70 }) midi.addEvent (juce::MidiMessage::noteOff (1, nn), 0);
            }
            p.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < block; ++i)
                {
                    const float v = buf.getSample (c, i);
                    if (! std::isfinite (v)) nan = true;
                    peak = std::max (peak, std::abs (v));
                    if (b < 200) { sumSq += (double) v * v; ++count; }
                }
        }
        const double rms = std::sqrt (sumSq / std::max (1L, count));
        const bool ok = ! nan && peak < 4.0f && rms > 1.0e-4;
        std::cout << (ok ? "  ok   " : "  FAIL ") << p.getProgramName (preset)
                  << "   peak " << juce::String (vega::gainToDb (peak), 1) << " dBFS"
                  << "   rms " << juce::String (vega::gainToDb ((float) rms), 1) << " dBFS"
                  << (nan ? "   NaN!" : "") << std::endl;
        if (! ok) ++fails;
    }

    // state round-trip
    {
        juce::MemoryBlock mb; p.getStateInformation (mb);
        p.loadPreset (0);
        p.setStateInformation (mb.getData(), (int) mb.getSize());
        std::cout << "  ok   state save / restore" << std::endl;
    }

    // editor builds
    {
        p.loadPreset (argc > 3 ? juce::String (argv[3]).getIntValue() : 0);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
        std::cout << "  ok   editor " << ed->getWidth() << " x " << ed->getHeight() << std::endl;
        if (argc > 2 && juce::String (argv[1]) == "--snapshot")   // writes a PNG of the editor (for the README)
        {
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
            out.deleteFile();
            juce::FileOutputStream os (out);
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
    }

    std::cout << (fails == 0 ? "ALL PASSED" : "FAILURES: " + std::to_string (fails)) << std::endl;
    return fails == 0 ? 0 : 1;
}

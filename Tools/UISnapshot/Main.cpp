// zygote_ui_snapshot - renders the plugin editor off-screen to a PNG after processing synthetic
// vocal-like audio, so the interface can be reviewed without a host.
//
//   zygote_ui_snapshot <out.png> [width height [dynamics|syllable|distance]]

#include "PluginEditor/PluginEditor.h"
#include "PluginProcessor/PluginProcessor.h"

#include <cmath>

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf ("usage: zygote_ui_snapshot <out.png> [width height]\n");
        return 2;
    }
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    const int width = argc >= 4 ? std::atoi (argv[2]) : 1120;
    const int height = argc >= 4 ? std::atoi (argv[3]) : 740;
    const juce::String pageName = argc >= 5 ? juce::String (argv[4]) : juce::String ("dynamics");

    juce::ScopedJuceInitialiser_GUI juceInit;
    zygote::ZygoteCompProcessor processor;
    auto set = [&processor] (const char* pid, float v) {
        if (auto* p = processor.getValueTreeState().getParameter (pid))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    };
    set (zygote::params::id::threshold, -34.0f);
    set (zygote::params::id::syllable, 0.6f);
    set (zygote::params::id::distance, 0.5f);
    set (zygote::params::id::lookahead, 3.0f); // 20 ms
    set (zygote::params::id::breath, 8.0f);
    set (zygote::params::id::room, 0.4f);
    set (zygote::params::id::loudnessTarget, 3.0f); // -16 LUFS
    set (zygote::params::id::truePeak, 1.0f);
    const double fs = 48000.0;
    const int block = 480; // 10 ms
    processor.setPlayConfigDetails (2, 2, fs, block);
    processor.prepareToPlay (fs, block);

    std::unique_ptr<juce::AudioProcessorEditor> editorBase (processor.createEditorAndMakeActive());
    auto* editor = dynamic_cast<zygote::ZygoteCompEditor*> (editorBase.get());
    if (editor == nullptr)
        return 1;
    editor->setSize (width, height);
    if (pageName == "syllable")
        editor->showPage (zygote::ZygoteCompEditor::Page::Syllable);
    else if (pageName == "distance")
        editor->showPage (zygote::ZygoteCompEditor::Page::Distance);
    else if (pageName == "delivery")
        editor->showPage (zygote::ZygoteCompEditor::Page::Delivery);

    // ~6 s of syllables: vowels with varying level, a sibilant burst and a low pop now and then.
    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    juce::Random rng (42);
    double phase = 0.0;
    const int totalBlocks = 600;
    for (int b = 0; b < totalBlocks; ++b)
    {
        const double t0 = b * block / fs;
        const double syllable = std::fmod (t0, 0.25);
        // Phrase variation plus a strong/weak syllable alternation and, after 3 s, a talker who
        // steps back from the microphone (-10 dB).
        const double stress = (std::fmod (t0, 0.5) < 0.25) ? 1.0 : 0.45;
        const double away = t0 > 3.0 ? 0.32 : 1.0;
        const double phraseGain = 0.25 * (1.0 + 0.3 * std::sin (t0 * 1.3)) * stress * away;
        const bool inPause = std::fmod (t0, 2.0) > 1.6;
        for (int i = 0; i < block; ++i)
        {
            const double t = t0 + i / fs;
            double v = 0.0;
            if (! inPause)
            {
                phase += 2.0 * juce::MathConstants<double>::pi * 160.0 / fs;
                for (int k = 1; k < 20; ++k)
                    v += std::sin (k * phase) / k;
                v *= phraseGain * std::sin (juce::MathConstants<double>::pi * juce::jmin (1.0, syllable / 0.2));
                if (std::fmod (t, 1.0) < 0.08)
                    v += 0.15 * (rng.nextFloat() * 2.0f - 1.0f); // sibilant-like noise
                if (std::fmod (t + 0.5, 3.0) < 0.05)
                    v += 0.6 * std::sin (2.0 * juce::MathConstants<double>::pi * 45.0 * std::fmod (t + 0.5, 3.0));
            }
            v += 0.0005 * (rng.nextFloat() * 2.0f - 1.0f);
            buffer.setSample (0, i, (float) v);
            buffer.setSample (1, i, (float) v);
        }
        processor.processBlock (buffer, midi);
        if (b % 2 == 0)
            editor->refreshFromProcessor();
    }

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, 1.0f);
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat png;
    if (! stream.openedOk() || ! png.writeImageToStream (image, stream))
        return 1;
    std::printf ("wrote %s (%dx%d)\n", out.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    editorBase.reset();
    return 0;
}

// zygote_ui_snapshot - renders the plugin editor off-screen to a PNG after processing synthetic
// vocal-like audio, so the interface can be reviewed without a host.
//
//   zygote_ui_snapshot <out.png> [width height [dynamics|syllable|distance|delivery|take|assistant [scale]]]
//   ("take-empty" and "assistant-idle" show those pages as they open)
//
// "take" reads the material on a fake host timeline first and shows it playing again; "assistant" lets the assistant
// listen to it and sets its second proposal.

#include "PluginEditor/PluginEditor.h"
#include "PluginProcessor/PluginProcessor.h"

#include <cmath>

namespace
{
/** A host that plays. */
struct FakeHost final : juce::AudioPlayHead
{
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setIsPlaying (playing);
        i.setTimeInSamples (sample);
        return i;
    }
    bool playing = true;
    juce::int64 sample = 0;
};
} // namespace

int main (int argc, char** argv)
{
    if (argc < 2)
    {
        std::printf ("usage: zygote_ui_snapshot <out.png> [width height [page [scale]]]\n");
        return 2;
    }
    const juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    const int width = argc >= 4 ? std::atoi (argv[2]) : 1120;
    const int height = argc >= 4 ? std::atoi (argv[3]) : 740;
    const juce::String pageName = argc >= 5 ? juce::String (argv[4]) : juce::String ("dynamics");
    const float scale = argc >= 6 ? (float) std::atof (argv[5]) : 1.0f;
    const bool takePage = pageName == "take", assistantPage = pageName == "assistant";

    juce::ScopedJuceInitialiser_GUI juceInit;
    zygote::ZygoteCompProcessor processor;
    auto set = [&processor] (const char* pid, float v) {
        if (auto* p = processor.getValueTreeState().getParameter (pid))
            p->setValueNotifyingHost (p->convertTo0to1 (v));
    };
    set (zygote::params::id::threshold, takePage ? -22.0f : -34.0f);
    set (zygote::params::id::syllable, takePage ? 0.3f : 0.6f);
    set (zygote::params::id::distance, 0.5f);
    set (zygote::params::id::lookahead, 3.0f); // 20 ms
    set (zygote::params::id::breath, 8.0f);
    set (zygote::params::id::room, 0.4f);
    set (zygote::params::id::loudnessTarget, 3.0f); // -16 LUFS
    set (zygote::params::id::truePeak, 1.0f);
    set (zygote::params::id::loudness, 1.0f);
    const double fs = 48000.0;
    FakeHost host;
    processor.setPlayHead (&host);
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
    else if (pageName.startsWith ("take"))
        editor->showPage (zygote::ZygoteCompEditor::Page::Take);
    else if (pageName.startsWith ("assistant"))
        editor->showPage (zygote::ZygoteCompEditor::Page::Assistant);

    // Syllables: vowels with varying level, a sibilant burst and a low pop now and then. 6 s, or a longer take that is read
    // (or listened to) first and then plays again.
    juce::AudioBuffer<float> buffer (2, block);
    juce::MidiBuffer midi;
    juce::Random rng (42);
    double phase = 0.0;
    const int firstPass = takePage ? 3600 : assistantPage ? 2400 : 0; // blocks
    const int totalBlocks = firstPass + (takePage ? 2100 : 600);
    auto& take = processor.getTakeController();
    auto& assistant = processor.getAssistantController();
    if (takePage)
        take.startReading();
    if (assistantPage)
        assistant.listen();
    for (int b = 0; b < totalBlocks; ++b)
    {
        if (b == firstPass && firstPass > 0)
        {
            if (takePage)
            {
                take.stopReading();
                take.finish();
            }
            else
            {
                if (assistant.getPhase() == zygote::AssistantController::Phase::Listening)
                    assistant.stop();
                assistant.finish();
                for (const auto& line : assistant.getResult().diagnosis().lines)
                    std::printf ("  %s\n", line.c_str());
                assistant.apply (zygote::dsp::Assistant::Even);
            }
        }
        host.sample = (juce::int64) (b >= firstPass ? b - firstPass : b) * block;
        if (b % 10 == 0)
        {
            take.poll();
            assistant.poll();
        }
        const double t0 = (b >= firstPass ? b - firstPass : b) * block / fs;
        const double syllable = std::fmod (t0, 0.25);
        // Phrase variation plus a strong/weak syllable alternation and, after 3 s, a talker who
        // steps back from the microphone (-10 dB).
        const double stress = (std::fmod (t0, 0.5) < 0.25) ? 1.0 : 0.45;
        const double away = t0 > 3.0 ? 0.32 : 1.0;
        // The long takes: phrases of 2 s at very different levels.
        constexpr double levels[] = { 0.8, 0.35, 1.0, 0.22, 0.6, 0.9, 0.3, 0.75, 0.18, 1.0, 0.5, 0.28 };
        const double phraseGain = firstPass > 0 ? 0.25 * stress * levels[(size_t) (t0 / 2.0) % std::size (levels)]
                                                : 0.25 * (1.0 + 0.3 * std::sin (t0 * 1.3)) * stress * away;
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
        if (b == totalBlocks - 600) // what the meters gathered before the part that is drawn
        {
            auto& m = const_cast<zygote::MeterState&> (processor.getMeters());
            for (auto* a : { &m.grLeveler, &m.grPeak, &m.grBroadband, &m.grSibilance, &m.grPlosive, &m.lift, &m.syllableBoost, &m.syllableCut })
                a->store (0.0f);
        }
        processor.processBlock (buffer, midi);
        if (b % 2 == 0 && b >= totalBlocks - 600)
            editor->refreshFromProcessor();
    }

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat png;
    if (! stream.openedOk() || ! png.writeImageToStream (image, stream))
        return 1;
    std::printf ("wrote %s (%dx%d)\n", out.getFullPathName().toRawUTF8(), image.getWidth(), image.getHeight());
    editorBase.reset();
    return 0;
}

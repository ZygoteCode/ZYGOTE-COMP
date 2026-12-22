// zygote_bench_host - renders audio files offline through any installed VST3 plug-in, so that the
// measurement harness can compare ZYGOTE COMP with other processors on the same material.
//
//   zygote_bench_host --scan <plugin.vst3> --cache classes.xml
//       enumerates the module's classes once and stores their descriptions (shells such as Waves'
//       hold hundreds: scanning them takes minutes, loading one class from the cache does not)
//   zygote_bench_host --list <plugin.vst3> [--class <name>] [--cache classes.xml]
//       prints the plug-in classes of the module and, for the chosen one, every parameter (JSON lines)
//   zygote_bench_host --render <plugin.vst3> [--class <name>] --in in.wav --out out.wav
//                     [--set "Parameter=value"]... [--block N] [--meta meta.json] [--cache classes.xml]
//       "value" is the text the plug-in shows ("-24", "4:1", "On"); a number is matched by bisection on
//       the parameter's own text when the plug-in does not convert text itself.
//
// The input is processed in non-real-time mode as a stereo signal (a mono file is sent to both
// channels), with the plug-in's reported latency removed from the output, which is written as
// 32-bit float. The sidecar JSON holds the latency, the parameter values as the plug-in reads them
// back, and the processing time. Nothing is changed in the plug-in's own files or settings.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include <algorithm>
#include <atomic>
#include <functional>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <map>
#include <limits>
#include <numeric>
#include <thread>
#include <vector>

namespace
{
juce::String jsonEscape (const juce::String& s)
{
    return s.replace ("\\", "\\\\").replace ("\"", "\\\"").replace ("\n", " ").replace ("\r", " ");
}

/** Finds the classes of a module on a worker thread while this (message) thread keeps dispatching:
    some shells call back into the host's message thread while they enumerate. */
void scanTypes (const juce::String& path, juce::OwnedArray<juce::PluginDescription>& types)
{
    juce::VST3PluginFormat format;
    if (juce::MessageManager::getInstance()->isThisTheMessageThread())
    {
        std::atomic<bool> done { false };
        juce::Thread::launch ([&] { format.findAllTypesForFile (types, path); done = true; });
        while (! done)
            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    }
    else
    {
        format.findAllTypesForFile (types, path); // already on a worker thread, with the message thread pumping
    }
}

juce::String cachePath; // optional class cache (XML list of plug-in descriptions)
bool realtimePacing = false; // --realtime: real-time mode, blocks paced at the audio rate
double prerollSeconds = 0.0; // --preroll S: run S seconds of the input first, then set the parameters again

void findTypes (const juce::String& path, juce::OwnedArray<juce::PluginDescription>& types)
{
    if (cachePath.isNotEmpty())
        if (auto xml = juce::XmlDocument::parse (juce::File (cachePath)))
        {
            for (auto* e : xml->getChildIterator())
            {
                auto d = std::make_unique<juce::PluginDescription>();
                if (d->loadFromXml (*e) && d->fileOrIdentifier == path)
                    types.add (d.release());
            }
            if (! types.isEmpty())
                return;
        }
    scanTypes (path, types);
}

std::unique_ptr<juce::AudioPluginInstance> load (const juce::String& path, const juce::String& cls, double fs, int block,
                                                 juce::String& name, juce::String& error)
{
    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> types;
    findTypes (path, types);
    if (types.isEmpty())
    {
        error = "no plug-in class found in " + path;
        return {};
    }
    const juce::PluginDescription* pick = nullptr;
    for (auto* t : types) // exact name first, then a substring, preferring stereo classes
        if (cls.isNotEmpty() && t->name.equalsIgnoreCase (cls))
            pick = t;
    for (auto* t : types)
        if (pick == nullptr && cls.isNotEmpty() && t->name.containsIgnoreCase (cls) && t->name.containsIgnoreCase ("stereo"))
            pick = t;
    for (auto* t : types)
        if (pick == nullptr && (cls.isEmpty() || t->name.containsIgnoreCase (cls)))
            pick = t;
    if (pick == nullptr)
    {
        error = "class not found: " + cls;
        return {};
    }
    name = pick->name;
    return format.createInstanceFromDescription (*pick, fs, block, error);
}

double leadingNumber (const juce::String& text, bool& ok)
{
    auto t = text.trim().replaceCharacter (',', '.');
    // "-Inf dB", "inf": the ends of a gain control, ordered like numbers.
    if (t.startsWithIgnoreCase ("-inf") || t.startsWithIgnoreCase (juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92")) + "inf"))
    {
        ok = true;
        return -std::numeric_limits<double>::infinity();
    }
    if (t.startsWithIgnoreCase ("inf") || t.startsWithIgnoreCase ("+inf"))
    {
        ok = true;
        return std::numeric_limits<double>::infinity();
    }
    const auto start = t.indexOfAnyOf ("-+.0123456789");
    ok = start >= 0;
    if (! ok)
        return 0.0;
    auto s = t.substring (start);
    if (s.startsWith ("+"))
        s = s.substring (1);
    const bool negative = s.startsWith ("-") || t.substring (0, start).containsChar (0x2212);
    return (negative && ! s.startsWith ("-") ? -1.0 : 1.0) * s.getDoubleValue();
}

/** Sets a parameter from text: the plug-in's own conversion when it round-trips, otherwise a bisection on
    the number shown by the parameter. Returns the text read back. */
juce::String setFromText (juce::AudioProcessorParameter& p, const juce::String& wanted)
{
    const float direct = p.getValueForText (wanted);
    p.setValue (direct);
    const auto shown = p.getText (p.getValue(), 64);
    bool okWanted = false, okShown = false;
    const double target = leadingNumber (wanted, okWanted), got = leadingNumber (shown, okShown);
    if (shown.trim().equalsIgnoreCase (wanted.trim()) || ! okWanted)
        return shown;
    if (okShown && std::abs (got - target) <= 1.0e-3 * std::max (1.0, std::abs (target)))
        return shown;
    // Bisection on the displayed number (monotonic parameters).
    auto numberAt = [&] (float v) { bool ok = false; const double x = leadingNumber (p.getText (v, 64), ok); return ok ? x : std::nan (""); };
    float lo = 0.0f, hi = 1.0f;
    // Infinite ends ("-Inf dB") are kept as ends: the bisection orders them like numbers.
    const double a = numberAt (lo), b = numberAt (hi);
    if (std::isnan (a) || std::isnan (b) || a == b)
        return shown;
    const bool rising = b > a;
    for (int i = 0; i < 40; ++i)
    {
        const float mid = 0.5f * (lo + hi);
        const double x = numberAt (mid);
        if (std::isnan (x))
            break;
        if ((x < target) == rising)
            lo = mid;
        else
            hi = mid;
    }
    const float best = std::abs (numberAt (lo) - target) <= std::abs (numberAt (hi) - target) ? lo : hi;
    p.setValue (best);
    return p.getText (p.getValue(), 64);
}

juce::AudioProcessorParameter* findParameter (juce::AudioPluginInstance& plugin, const juce::String& name)
{
    for (auto* p : plugin.getParameters())
        if (p->getName (128).trim().equalsIgnoreCase (name.trim()))
            return p;
    for (auto* p : plugin.getParameters())
        if (p->getName (128).containsIgnoreCase (name.trim()))
            return p;
    return nullptr;
}

int scan (const juce::String& path)
{
    juce::OwnedArray<juce::PluginDescription> types;
    scanTypes (path, types);
    juce::XmlElement root ("CLASSES");
    if (auto old = juce::XmlDocument::parse (juce::File (cachePath)))
        for (auto* e : old->getChildIterator())
            if (e->getStringAttribute ("file") != path)
                root.addChildElement (new juce::XmlElement (*e));
    for (auto* t : types)
        root.addChildElement (t->createXml().release());
    root.writeTo (juce::File (cachePath));
    std::cout << types.size() << " classes cached\n";
    return types.isEmpty() ? 1 : 0;
}

int list (const juce::String& path, const juce::String& cls)
{
    juce::OwnedArray<juce::PluginDescription> types;
    findTypes (path, types);
    for (auto* t : types)
        std::cout << "{\"class\":\"" << jsonEscape (t->name) << "\",\"vendor\":\"" << jsonEscape (t->manufacturerName)
                  << "\",\"version\":\"" << jsonEscape (t->version) << "\",\"inputs\":" << t->numInputChannels << "}\n";
    juce::String name, error;
    auto plugin = load (path, cls, 48000.0, 512, name, error);
    if (plugin == nullptr)
    {
        std::cerr << "error: " << error << "\n";
        return 1;
    }
    for (auto* p : plugin->getParameters())
    {
        std::cout << "{\"parameter\":\"" << jsonEscape (p->getName (128)) << "\",\"default\":\"" << jsonEscape (p->getText (p->getDefaultValue(), 64))
                  << "\",\"min\":\"" << jsonEscape (p->getText (0.0f, 64)) << "\",\"mid\":\"" << jsonEscape (p->getText (0.5f, 64))
                  << "\",\"max\":\"" << jsonEscape (p->getText (1.0f, 64)) << "\",\"steps\":" << p->getNumSteps()
                  << ",\"label\":\"" << jsonEscape (p->getLabel()) << "\"";
        if (p->getNumSteps() >= 2 && p->getNumSteps() <= 64) // discrete: every choice the plug-in shows
        {
            std::cout << ",\"choices\":[";
            for (int k = 0; k < p->getNumSteps(); ++k)
                std::cout << (k ? "," : "") << "\"" << jsonEscape (p->getText ((float) k / (float) (p->getNumSteps() - 1), 64)) << "\"";
            std::cout << "]";
        }
        std::cout << "}\n";
    }
    return 0;
}

int render (const juce::String& path, const juce::String& cls, const juce::File& in, const juce::File& out,
            const std::vector<std::pair<juce::String, juce::String>>& sets, int block, const juce::File& meta)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (in));
    if (reader == nullptr)
    {
        std::cerr << "error: cannot read " << in.getFullPathName() << "\n";
        return 1;
    }
    const double fs = reader->sampleRate;
    const int n = (int) reader->lengthInSamples;
    juce::AudioBuffer<float> source ((int) reader->numChannels, n);
    reader->read (&source, 0, n, 0, true, true);

    juce::String name, error;
    auto plugin = load (path, cls, fs, block, name, error);
    if (plugin == nullptr)
    {
        std::cerr << "error: " << error << "\n";
        return 1;
    }
    plugin->enableAllBuses();
    auto layout = plugin->getBusesLayout();
    if (layout.inputBuses.size() > 0)
        layout.inputBuses.getReference (0) = juce::AudioChannelSet::stereo();
    if (layout.outputBuses.size() > 0)
        layout.outputBuses.getReference (0) = juce::AudioChannelSet::stereo();
    for (int b = 1; b < layout.inputBuses.size(); ++b) // side-chain inputs stay silent and disabled where possible
        layout.inputBuses.getReference (b) = juce::AudioChannelSet::disabled();
    if (! plugin->setBusesLayout (layout))
        plugin->setPlayConfigDetails (2, 2, fs, block);

    std::vector<std::pair<juce::String, juce::String>> readBack;
    for (const auto& [key, value] : sets)
    {
        auto* p = findParameter (*plugin, key);
        if (p == nullptr)
        {
            std::cerr << "error: parameter not found: " << key << "\n";
            return 2;
        }
        readBack.emplace_back (p->getName (128), setFromText (*p, value));
    }
    plugin->setNonRealtime (! realtimePacing);
    plugin->prepareToPlay (fs, block);
    juce::Thread::sleep (100); // the message thread keeps running: let controller/processor messages settle
    const int latency = std::max (0, plugin->getLatencySamples());

    const int numIn = std::max (2, plugin->getTotalNumInputChannels()), numOut = std::max (2, plugin->getTotalNumOutputChannels());
    const int channels = std::max (numIn, numOut);
    const int total = n + latency;
    juce::AudioBuffer<float> result (2, total);
    juce::AudioBuffer<float> work (channels, block);
    juce::MidiBuffer midi;

    // Pre-roll: some plug-ins analyse the first seconds of audio and then rewrite their own
    // settings (an automatic learning pass). The pre-roll lets that happen on the input itself;
    // the requested settings are then applied again, and the render starts from that state.
    if (prerollSeconds > 0.0 && n > 0)
    {
        const int prerollSamples = (int) (prerollSeconds * fs);
        for (int done = 0; done < prerollSamples; done += block)
        {
            work.setSize (channels, block, false, false, true);
            work.clear();
            for (int i = 0; i < block; ++i)
                for (int c = 0; c < 2; ++c)
                    work.setSample (c, i, source.getSample (std::min (c, source.getNumChannels() - 1), (done + i) % n));
            midi.clear();
            plugin->processBlock (work, midi);
        }
        juce::Thread::sleep (200);
        for (const auto& [key, value] : sets)
            if (auto* p = findParameter (*plugin, key))
                setFromText (*p, value);
        juce::Thread::sleep (100);
        // Silence flushes what the pre-roll left in the processor's memory before the render.
        for (int done = 0; done < (int) fs; done += block)
        {
            work.setSize (channels, block, false, false, true);
            work.clear();
            midi.clear();
            plugin->processBlock (work, midi);
        }
    }
    std::vector<double> microseconds;
    microseconds.reserve ((std::size_t) (total / block + 2));
    const auto renderStart = std::chrono::steady_clock::now();
    for (int offset = 0; offset < total; offset += block)
    {
        if (realtimePacing) // a block is due when the previous one would have finished playing
            std::this_thread::sleep_until (renderStart + std::chrono::duration<double> ((double) offset / fs));
        const int len = std::min (block, total - offset);
        work.setSize (channels, len, false, false, true);
        work.clear();
        for (int c = 0; c < 2; ++c)
            if (offset < n)
                work.copyFrom (c, 0, source, std::min (c, source.getNumChannels() - 1), offset, std::min (len, n - offset));
        midi.clear();
        const auto t0 = std::chrono::steady_clock::now();
        plugin->processBlock (work, midi);
        const auto t1 = std::chrono::steady_clock::now();
        microseconds.push_back (std::chrono::duration<double, std::micro> (t1 - t0).count());
        for (int c = 0; c < 2; ++c)
            result.copyFrom (c, offset, work, std::min (c, work.getNumChannels() - 1), 0, len);
    }
    // The values at the end of the render: a plug-in that changes its own parameters while it runs
    // (a deferred state load, an automatic mode) shows up here.
    std::vector<juce::String> endValues;
    for (const auto& [key, value] : sets)
        if (auto* p = findParameter (*plugin, key))
            endValues.push_back (p->getText (p->getValue(), 128));
    plugin->releaseResources();

    juce::AudioBuffer<float> aligned (2, n);
    for (int c = 0; c < 2; ++c)
        aligned.copyFrom (c, 0, result, c, latency, n);
    out.deleteFile();
    std::unique_ptr<juce::FileOutputStream> stream (out.createOutputStream());
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), fs, 2, 32, {}, 0));
    if (writer == nullptr)
    {
        std::cerr << "error: cannot write " << out.getFullPathName() << "\n";
        return 1;
    }
    stream.release();
    writer->writeFromAudioSampleBuffer (aligned, 0, n);
    writer.reset();

    std::sort (microseconds.begin(), microseconds.end());
    const double median = microseconds[microseconds.size() / 2], p99 = microseconds[(std::size_t) (0.99 * (double) (microseconds.size() - 1))];
    const double totalUs = std::accumulate (microseconds.begin(), microseconds.end(), 0.0);
    juce::String json = "{\"plugin\":\"" + jsonEscape (name) + "\",\"path\":\"" + jsonEscape (path) + "\",\"latency_samples\":" + juce::String (latency)
                        + ",\"sample_rate\":" + juce::String (fs) + ",\"block\":" + juce::String (block)
                        + ",\"median_block_us\":" + juce::String (median, 2) + ",\"p99_block_us\":" + juce::String (p99, 2)
                        + ",\"realtime_load\":" + juce::String (totalUs * 1.0e-6 / ((double) total / fs), 5) + ",\"parameters\":{";
    for (std::size_t i = 0; i < readBack.size(); ++i)
        json << (i ? "," : "") << "\"" << jsonEscape (readBack[i].first) << "\":\"" << jsonEscape (readBack[i].second) << "\"";
    json << "},\"parameters_end\":{";
    for (std::size_t i = 0; i < readBack.size() && i < endValues.size(); ++i)
        json << (i ? "," : "") << "\"" << jsonEscape (readBack[i].first) << "\":\"" << jsonEscape (endValues[i]) << "\"";
    json << "}}";
    if (meta != juce::File())
        meta.replaceWithText (json);
    std::cout << json << "\n";
    return 0;
}
/** Runs fn on a worker thread while this thread keeps dispatching messages: some plug-ins (Waves)
    call back into the message thread while they are created or prepared and wait for the answer. */
int withMessagePump (std::function<int()> fn)
{
    std::atomic<bool> done { false };
    int result = 1;
    juce::Thread::launch ([&] { result = fn(); done = true; });
    while (! done)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (10);
    return result;
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    juce::String mode, path, cls, inPath, outPath, metaPath;
    std::vector<std::pair<juce::String, juce::String>> sets;
    int block = 512;
    for (int i = 1; i < argc; ++i)
    {
        const juce::String a (argv[i]);
        auto next = [&]() { return (i + 1 < argc) ? juce::String (argv[++i]) : juce::String(); };
        if (a == "--list" || a == "--render" || a == "--scan") { mode = a; path = next(); }
        else if (a == "--cache") cachePath = next();
        else if (a == "--class") cls = next();
        else if (a == "--in") inPath = next();
        else if (a == "--out") outPath = next();
        else if (a == "--meta") metaPath = next();
        else if (a == "--block") block = std::max (16, next().getIntValue());
        else if (a == "--realtime") realtimePacing = true;
        else if (a == "--preroll") prerollSeconds = std::max (0.0, next().getDoubleValue());
        else if (a == "--set")
        {
            const auto kv = next();
            const auto eq = kv.lastIndexOfChar ('=');
            if (eq <= 0) { std::cerr << "error: --set expects Name=value\n"; return 2; }
            sets.emplace_back (kv.substring (0, eq), kv.substring (eq + 1));
        }
        else { std::cerr << "unknown argument: " << a << "\n"; return 2; }
    }
    if (mode == "--scan" && cachePath.isNotEmpty())
        return scan (path); // scanTypes pumps the message thread itself
    if (mode == "--list")
        return withMessagePump ([&] { return list (path, cls); });
    if (mode == "--render" && inPath.isNotEmpty() && outPath.isNotEmpty())
        return withMessagePump ([&] { return render (path, cls, juce::File (inPath), juce::File (outPath), sets, block,
                                                     metaPath.isNotEmpty() ? juce::File (metaPath) : juce::File()); });
    std::cerr << "usage: zygote_bench_host --list <plugin.vst3> [--class name]\n"
                 "       zygote_bench_host --render <plugin.vst3> [--class name] --in in.wav --out out.wav [--set Name=value]... [--block N] [--meta m.json]\n";
    return 2;
}

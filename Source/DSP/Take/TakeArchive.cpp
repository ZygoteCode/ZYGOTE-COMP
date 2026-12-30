#include "DSP/Take/TakeArchive.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace zygote::dsp
{
namespace
{
    constexpr std::uint32_t kMagic = 0x4b54435a; // "ZCTK"
    constexpr std::uint32_t kVersion = 1;

    class Writer
    {
    public:
        explicit Writer (std::vector<std::uint8_t>& b) : bytes (b) {}
        template <typename T> void put (T v)
        {
            std::uint8_t raw[sizeof (T)];
            std::memcpy (raw, &v, sizeof (T));
            bytes.insert (bytes.end(), raw, raw + sizeof (T));
        }
    private:
        std::vector<std::uint8_t>& bytes;
    };

    class Reader
    {
    public:
        Reader (const std::uint8_t* d, std::size_t n) : data (d), size (n) {}
        template <typename T> T get()
        {
            T v {};
            if (at + sizeof (T) > size)
            {
                ok = false;
                return v;
            }
            std::memcpy (&v, data + at, sizeof (T));
            at += sizeof (T);
            return v;
        }
        [[nodiscard]] bool good() const noexcept { return ok; }
        [[nodiscard]] std::size_t left() const noexcept { return size - at; }
    private:
        const std::uint8_t* data;
        std::size_t size, at = 0;
        bool ok = true;
    };

    std::int16_t fine (float db) noexcept { return (std::int16_t) std::lround (std::clamp ((double) db, -320.0, 320.0) * 100.0); }
    std::uint8_t coarse (float db) noexcept { return (std::uint8_t) std::clamp ((int) std::lround (-2.0 * (double) db), 0, 255); } // 0 .. -127.5 dB

    /** Every field that is a level in hundredths of a dB, in a fixed order. */
    template <typename Frame, typename Fn> void fineColumns (Fn&& fn)
    {
        fn ([] (Frame& f) -> decltype (auto) { return (f.in.inputDb); });
        fn ([] (Frame& f) -> decltype (auto) { return (f.in.levelDb); });
        fn ([] (Frame& f) -> decltype (auto) { return (f.in.tiltDb); });
        fn ([] (Frame& f) -> decltype (auto) { return (f.in.detectorDb); });
        fn ([] (Frame& f) -> decltype (auto) { return (f.out.loudnessDb); });
        fn ([] (Frame& f) -> decltype (auto) { return (f.out.powerDb); });
        fn ([] (Frame& f) -> decltype (auto) { return (f.out.peakDb); });
    }
    template <typename Frame, typename Fn> void coarseColumns (Fn&& fn)
    {
        fn ([] (Frame& f) -> decltype (auto) { return (f.in.noiseDb); });
        fn ([] (Frame& f) -> decltype (auto) { return (f.in.floorDb); });
        fn ([] (Frame& f) -> decltype (auto) { return (f.in.phraseDb); });
        fn ([] (Frame& f) -> decltype (auto) { return (f.in.phraseBodyDb); });
        fn ([] (Frame& f) -> decltype (auto) { return (f.in.voiceDb); });
        fn ([] (Frame& f) -> decltype (auto) { return (f.in.syllableDb); });
    }

    template <typename Fn> void settingsFields (TakeSettings& s, Fn&& fn)
    {
        for (double* v : { &s.amount, &s.thresholdDb, &s.ratio, &s.kneeDb, &s.inputGainDb, &s.outputGainDb, &s.mix, &s.distance,
                           &s.distanceMaxGainDb, &s.distanceGuard, &s.loudness, &s.targetLufs, &s.ceilingDb, &s.pinnedLevelDb,
                           &s.pinnedSemitones, &s.pinnedTiltDb })
            fn (*v);
    }
} // namespace

std::vector<std::uint8_t> TakeArchive::write (const TakeStore& take)
{
    std::vector<std::uint8_t> bytes;
    if (take.isEmpty())
        return bytes;
    const auto& frames = take.all();
    bytes.reserve (frames.size() * 30 + 1024);
    Writer w (bytes);
    w.put (kMagic);
    w.put (kVersion);
    w.put ((std::int32_t) take.tickSamples());
    w.put (take.sampleRate());
    w.put (take.firstTick());
    w.put ((std::uint64_t) frames.size());
    w.put ((std::uint32_t) take.allReadings().size());
    for (auto s : take.allReadings())
    {
        settingsFields (s, [&w] (double v) { w.put (v); });
        w.put ((std::uint8_t) (s.truePeak ? 1 : 0));
    }
    fineColumns<const TakeFrame> ([&] (auto field) {
        std::int16_t last = 0;
        for (const auto& f : frames)
        {
            const std::int16_t v = fine (field (f));
            w.put ((std::int16_t) (std::uint16_t) ((std::uint16_t) v - (std::uint16_t) last));
            last = v;
        }
    });
    coarseColumns<const TakeFrame> ([&] (auto field) {
        for (const auto& f : frames)
            w.put (coarse (field (f)));
    });
    for (const auto& f : frames)
        w.put (std::isfinite (f.in.semitones) ? (std::uint8_t) std::clamp ((int) std::lround (4.0 * ((double) f.in.semitones + 20.0)), 0, 254) : (std::uint8_t) 255);
    for (const auto& f : frames)
        w.put ((std::uint8_t) std::clamp ((int) std::lround (8.0 * (double) f.in.distanceDb), 0, 255));
    for (const auto& f : frames)
        w.put ((std::uint8_t) std::clamp ((int) std::lround (255.0 * (double) f.in.share), 0, 255));
    for (const auto& f : frames)
        w.put ((std::uint8_t) std::clamp ((int) std::lround (10.0 * (double) f.in.syllableSpreadDb), 0, 255));
    for (const auto& f : frames)
        w.put (f.in.vowel);
    for (const auto& f : frames)
        w.put ((std::uint8_t) ((f.in.usable ? 1 : 0) | (f.in.syllableKnown ? 2 : 0) | (f.in.voiceKnown ? 4 : 0) | (f.hasInput ? 8 : 0) | (f.hasOutput ? 16 : 0)));
    for (const auto i : take.allSettingsIndex())
        w.put (i);
    return bytes;
}

bool TakeArchive::read (const std::uint8_t* data, std::size_t size, TakeStore& take)
{
    take.clear();
    if (data == nullptr || size == 0)
        return false;
    Reader r (data, size);
    if (r.get<std::uint32_t>() != kMagic || r.get<std::uint32_t>() != kVersion)
        return false;
    const auto tickSamples = r.get<std::int32_t>();
    const auto rate = r.get<double>();
    const auto first = r.get<std::int64_t>();
    const auto count = r.get<std::uint64_t>();
    const auto numReadings = r.get<std::uint32_t>();
    if (! r.good() || tickSamples < 1 || tickSamples > 100000 || ! (rate > 0.0) || count == 0 || count > (std::uint64_t) TakeStore::kMaxTicks
        || numReadings == 0 || numReadings > 255 || r.left() < count * 27)
        return false;
    std::vector<TakeSettings> readings (numReadings);
    for (auto& s : readings)
    {
        settingsFields (s, [&r] (double& v) { v = r.get<double>(); });
        s.truePeak = r.get<std::uint8_t>() != 0;
    }
    std::vector<TakeFrame> frames ((std::size_t) count);
    fineColumns<TakeFrame> ([&] (auto field) {
        std::uint16_t last = 0;
        for (auto& f : frames)
        {
            last = (std::uint16_t) (last + (std::uint16_t) r.get<std::int16_t>());
            field (f) = (float) (std::int16_t) last / 100.0f;
        }
    });
    coarseColumns<TakeFrame> ([&] (auto field) {
        for (auto& f : frames)
            field (f) = -0.5f * (float) r.get<std::uint8_t>();
    });
    for (auto& f : frames)
    {
        const auto v = r.get<std::uint8_t>();
        f.in.semitones = v == 255 ? std::numeric_limits<float>::quiet_NaN() : (float) v / 4.0f - 20.0f;
    }
    for (auto& f : frames)
        f.in.distanceDb = (float) r.get<std::uint8_t>() / 8.0f;
    for (auto& f : frames)
        f.in.share = (float) r.get<std::uint8_t>() / 255.0f;
    for (auto& f : frames)
        f.in.syllableSpreadDb = (float) r.get<std::uint8_t>() / 10.0f;
    for (auto& f : frames)
        f.in.vowel = r.get<std::int8_t>();
    for (auto& f : frames)
    {
        const auto v = r.get<std::uint8_t>();
        f.in.usable = (v & 1) != 0;
        f.in.syllableKnown = (v & 2) != 0;
        f.in.voiceKnown = (v & 4) != 0;
        f.hasInput = (v & 8) != 0;
        f.hasOutput = (v & 16) != 0;
    }
    std::vector<std::uint8_t> index ((std::size_t) count);
    for (auto& i : index)
        i = std::min<std::uint8_t> (r.get<std::uint8_t>(), (std::uint8_t) (numReadings - 1));
    if (! r.good())
        return false;
    take.assign (std::move (frames), std::move (index), std::move (readings), first, tickSamples, rate);
    return true;
}

} // namespace zygote::dsp

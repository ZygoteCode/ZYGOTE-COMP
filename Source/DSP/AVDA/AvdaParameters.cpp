#include "DSP/AVDA/AvdaParameters.h"

namespace zygote::dsp
{
const char* modeName (AvdaMode mode) noexcept
{
    switch (mode)
    {
        case AvdaMode::Natural:     return "Natural";
        case AvdaMode::Studio:      return "Studio";
        case AvdaMode::Intimate:    return "Intimate";
        case AvdaMode::Broadcast:   return "Broadcast";
        case AvdaMode::Singing:     return "Singing";
        case AvdaMode::PowerVocal:  return "Power Vocal";
        case AvdaMode::Transparent: return "Transparent";
        case AvdaMode::Count:       break;
    }
    return "Studio";
}

const char* characterName (CharacterType type) noexcept
{
    switch (type)
    {
        case CharacterType::Off:                 return "Off";
        case CharacterType::FetInspired:         return "FET-Inspired";
        case CharacterType::TransformerInspired: return "Transformer-Inspired";
        case CharacterType::Count:               break;
    }
    return "Off";
}

ModeStrategy strategyFor (AvdaMode mode) noexcept
{
    //                 rms   mem    memTau frz   relA  relMax pkR   pkW  pkAtt pkRel dens  artA  artK  safe  liftA
    switch (mode)
    {
        case AvdaMode::Natural:     return { 40.0, true,  1.8, 0.8, 0.7, 3.0, 6.0,  6.0, 0.20, 60.0, 3.0, 5.0, 0.9, 6.0, 0.5 };
        case AvdaMode::Studio:      return { 25.0, true,  1.2, 0.8, 0.5, 3.0, 10.0, 4.0, 0.10, 40.0, 2.0, 4.0, 0.8, 6.0, 0.5 };
        case AvdaMode::Intimate:    return { 30.0, true,  1.5, 1.0, 0.5, 3.0, 8.0,  4.0, 0.10, 50.0, 2.0, 4.0, 0.8, 6.0, 0.6 };
        case AvdaMode::Broadcast:   return { 20.0, true,  1.0, 1.0, 0.3, 2.0, 20.0, 2.0, 0.05, 30.0, 1.0, 2.0, 0.6, 3.0, 0.7 };
        case AvdaMode::Singing:     return { 60.0, true,  1.5, 0.8, 0.6, 3.0, 6.0,  6.0, 0.20, 60.0, 3.0, 5.0, 0.8, 6.0, 0.4 };
        case AvdaMode::PowerVocal:  return { 10.0, true,  0.6, 0.0, 0.4, 3.0, 12.0, 3.0, 0.10, 40.0, 1.0, 3.0, 0.7, 4.0, 0.5 };
        case AvdaMode::Transparent: return { 25.0, false, 1.2, 0.0, 0.0, 0.0, 10.0, 4.0, 0.10, 40.0, 0.0, 4.0, 0.8, 6.0, 0.5 };
        case AvdaMode::Count:       break;
    }
    return strategyFor (AvdaMode::Studio);
}

// Distance response of the speech modes (v0.4): in speech the gain moves only during voice, about half of the
// time, so 1 s took about 4 s of programme to recover half of a drop. 0.5 s on the 20 PTDB-TUG talkers of M12:
// +10 points of a level drop recovered, +5 / +7 points of a cardioid / omni move, vocal-effort changes left
// alone as before (0 % and 5 % undone), confirmed on both halves of the talkers. Singing keeps 1 s.
static constexpr double kSpeechDistanceResponseS = 0.5;

AvdaParameters modeDefaults (AvdaMode mode) noexcept
{
    AvdaParameters p;
    p.mode = mode;
    switch (mode)
    {
        case AvdaMode::Natural:
            p.distanceResponseS = kSpeechDistanceResponseS;
            p.ratio = 2.0; p.kneeDb = 10.0; p.attackMs = 12.0; p.releaseMs = 180.0; p.peakCeilingDb = 18.0;
            p.articulation = 0.8; p.sibilance = 0.8; p.deEssDb = 0.0; p.plosive = 0.7; p.plosiveCutDb = 6.0;
            p.phraseMemory = 0.7; p.liftDb = 0.0; p.amount = 0.8;
            break;
        case AvdaMode::Studio:
            p.distanceResponseS = kSpeechDistanceResponseS;
            p.ratio = 3.0; p.kneeDb = 8.0; p.attackMs = 8.0; p.releaseMs = 120.0; p.peakCeilingDb = 14.0;
            p.articulation = 0.6; p.sibilance = 0.7; p.deEssDb = 2.0; p.plosive = 0.7; p.plosiveCutDb = 6.0;
            p.phraseMemory = 0.6; p.liftDb = 0.0;
            break;
        case AvdaMode::Intimate:
            p.distanceResponseS = kSpeechDistanceResponseS;
            p.ratio = 3.0; p.kneeDb = 10.0; p.attackMs = 10.0; p.releaseMs = 160.0; p.peakCeilingDb = 12.0;
            p.articulation = 0.6; p.sibilance = 0.8; p.deEssDb = 3.0; p.plosive = 1.0; p.plosiveCutDb = 9.0;
            p.phraseMemory = 0.8; p.liftDb = 4.0;
            p.syllable = 0.2; p.syllableMaxCutDb = 4.0;
            break;
        case AvdaMode::Broadcast:
            p.distanceResponseS = kSpeechDistanceResponseS;
            p.ratio = 4.0; p.kneeDb = 6.0; p.attackMs = 5.0; p.releaseMs = 100.0; p.peakCeilingDb = 8.0;
            p.articulation = 0.4; p.sibilance = 0.8; p.deEssDb = 4.0; p.plosive = 0.9; p.plosiveCutDb = 9.0;
            p.phraseMemory = 0.6; p.liftDb = 6.0;
            p.syllable = 0.3; p.distance = 0.4; p.proximityRestore = 0.3;
            break;
        case AvdaMode::Singing:
            p.ratio = 2.5; p.kneeDb = 10.0; p.attackMs = 15.0; p.releaseMs = 200.0; p.peakCeilingDb = 16.0;
            p.articulation = 0.7; p.sibilance = 0.7; p.deEssDb = 2.0; p.plosive = 0.6; p.plosiveCutDb = 6.0;
            p.phraseMemory = 0.8; p.liftDb = 0.0;
            p.syllable = 0.15; p.syllableSpeedMs = 20.0; p.syllableSensitivityDb = 6.0;
            break;
        case AvdaMode::PowerVocal:
            p.ratio = 5.0; p.kneeDb = 6.0; p.attackMs = 4.0; p.releaseMs = 80.0; p.peakCeilingDb = 10.0;
            p.articulation = 0.5; p.sibilance = 0.7; p.deEssDb = 3.0; p.plosive = 0.7; p.plosiveCutDb = 6.0;
            p.phraseMemory = 0.4; p.liftDb = 0.0;
            p.syllable = 0.25; p.syllableMaxCutDb = 8.0;
            break;
        case AvdaMode::Transparent:
            p.distanceResponseS = kSpeechDistanceResponseS;
            p.ratio = 3.0; p.kneeDb = 6.0; p.attackMs = 8.0; p.releaseMs = 120.0; p.peakCeilingDb = 14.0;
            p.articulation = 0.0; p.sibilance = 0.0; p.deEssDb = 0.0; p.plosive = 0.0; p.plosiveCutDb = 0.0;
            p.phraseMemory = 0.0; p.liftDb = 0.0;
            break;
        case AvdaMode::Count:
            break;
    }
    return p;
}

} // namespace zygote::dsp

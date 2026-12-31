"""ZYGOTE COMP factory preset library — authored table.

Every preset below was written by hand with a stated intent; this script only serialises the
table into versioned JSON files (Presets/Factory/<Category>/<slug>.json). Values not listed take
the suggested values of the preset's mode (mirror of dsp::modeDefaults in AvdaParameters.cpp)
and then the parameter defaults. The C++ regression test validates every generated file and
renders it on standard material (docs/MEASUREMENT_PROTOCOL.md section 6).

v0.2: every existing preset received an explicit decision for the syllable (H) and distance (I)
engines (table V02 below: on where the source benefits, off where they would work against the
intent, e.g. multi-voice buses, character presets, fixed-distance headsets); a new category,
"Syllable and Distance", showcases the two engines. Presets never set the lookahead.

v0.5: a new category, "Smart Loudness and Take", for LOUDNESS (0 % in every other preset, which stay as they were, file by
file) and for takes read with READ TAKE.

Run:  .venv\\Scripts\\python.exe Presets\\Authoring\\factory_presets.py
"""
from __future__ import annotations

import json
import re
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "Presets" / "Factory"

COMMON = {"threshold": -24.0, "sibilanceFreq": 6000.0, "plosiveFreq": 150.0, "sidechainHpf": 80.0,
          "autoGain": False, "inputGain": 0.0, "outputGain": 0.0, "mix": 1.0, "character": "Off", "drive": 0.0,
          # v0.2 engine defaults (mirror of dsp::AvdaParameters)
          "syllable": 0.0, "syllableTarget": 0.5, "syllableMaxBoost": 6.0, "syllableMaxCut": 6.0, "syllableSpeed": 10.0,
          "syllableSensitivity": 4.0, "syllableContext": 9, "syllableTolerance": 1.0,
          "distance": 0.0, "distanceMaxGain": 12.0, "distanceResponse": 1.0, "distanceGuard": 0.75, "proximityRestore": 0.0,
          # v0.3 stage defaults (the true-peak switch sets latency and is never stored in presets)
          "breath": 0.0, "room": 0.0, "loudnessTarget": "Off", "truePeakCeiling": -1.0}
MODES = {  # mirror of dsp::modeDefaults
    "Natural":     dict(amount=0.8, ratio=2.0, knee=10.0, attack=12.0, release=180.0, peakCeiling=18.0, articulation=0.8, sibilance=0.8, deEss=0.0, plosive=0.7, plosiveCut=6.0, phraseMemory=0.7, lift=0.0),
    "Studio":      dict(amount=1.0, ratio=3.0, knee=8.0, attack=8.0, release=120.0, peakCeiling=14.0, articulation=0.6, sibilance=0.7, deEss=2.0, plosive=0.7, plosiveCut=6.0, phraseMemory=0.6, lift=0.0),
    "Intimate":    dict(amount=1.0, ratio=3.0, knee=10.0, attack=10.0, release=160.0, peakCeiling=12.0, articulation=0.6, sibilance=0.8, deEss=3.0, plosive=1.0, plosiveCut=9.0, phraseMemory=0.8, lift=4.0,
                        syllable=0.2, syllableMaxCut=4.0),
    "Broadcast":   dict(amount=1.0, ratio=4.0, knee=6.0, attack=5.0, release=100.0, peakCeiling=8.0, articulation=0.4, sibilance=0.8, deEss=4.0, plosive=0.9, plosiveCut=9.0, phraseMemory=0.6, lift=6.0,
                        syllable=0.3, distance=0.4, proximityRestore=0.3),
    "Singing":     dict(amount=1.0, ratio=2.5, knee=10.0, attack=15.0, release=200.0, peakCeiling=16.0, articulation=0.7, sibilance=0.7, deEss=2.0, plosive=0.6, plosiveCut=6.0, phraseMemory=0.8, lift=0.0,
                        syllable=0.15, syllableSpeed=20.0, syllableSensitivity=6.0),
    "Power Vocal": dict(amount=1.0, ratio=5.0, knee=6.0, attack=4.0, release=80.0, peakCeiling=10.0, articulation=0.5, sibilance=0.7, deEss=3.0, plosive=0.7, plosiveCut=6.0, phraseMemory=0.4, lift=0.0,
                        syllable=0.25, syllableMaxCut=8.0),
    "Transparent": dict(amount=1.0, ratio=3.0, knee=6.0, attack=8.0, release=120.0, peakCeiling=14.0, articulation=0.0, sibilance=0.0, deEss=0.0, plosive=0.0, plosiveCut=0.0, phraseMemory=0.0, lift=0.0),
}

# (name, category, mode, overrides, description, intended source, intended result, limitations)
P = []


def add(name, category, mode, overrides, description, source, result, limitations):
    P.append((name, category, mode, overrides, description, source, result, limitations))


SV, SG, MIC, PROB, CRE, BRD, START, UTIL = ("Spoken Voice", "Singing", "Microphone and Recording", "Dynamic Problems",
                                           "Creative Processing", "Broadcast and Loudness", "Mode Starters", "Utility")

# ---------------------------------------------------------------- Spoken Voice -------------------
add("Natural Conversation", SV, "Natural", dict(threshold=-28.0, outputGain=2.0),
    "Light leveling that keeps the ups and downs of relaxed speech.", "Dialogue, interviews and vlogs recorded at a moderate distance.",
    "Steadier level without an audible compressor; breaths and pauses stay where they were.", "Will not rescue strongly uneven levels; use Inconsistent Spoken Level for that.")
add("Intimate Podcast", SV, "Intimate", dict(threshold=-30.0, outputGain=3.0),
    "Close, warm speech with protected pops and quiet pauses.", "A single host close to a cardioid microphone.",
    "Present, even voice; pops do not duck the following words; room tone does not rise in pauses.", "Lift raises quiet phrases; with noisy rooms lower Lift or raise the noise margin by recording cleaner.")
add("Professional Podcast", SV, "Studio", dict(threshold=-28.0, ratio=3.5, deEss=3.0, lift=3.0, outputGain=3.0),
    "Balanced podcast voice with controlled peaks and gentle upward leveling.", "Hosts and guests on dynamic or condenser microphones.",
    "Consistent level across sentences with natural consonants.", "Assumes one voice per track; for a mixed two-voice track use Two-Host Matching.")
add("Deep Narration", SV, "Intimate", dict(threshold=-30.0, ratio=2.5, release=220.0, plosiveFreq=120.0, sidechainHpf=60.0, sibilanceFreq=5500.0, outputGain=2.5),
    "Slow, weighty leveling for low voices that preserves chest resonance.", "Low male or female narrators recorded close.",
    "Full low end that does not trigger extra compression; pops on P and B are caught.", "Very boomy proximity effect needs EQ before this processor.")
add("Audiobook", SV, "Natural", dict(threshold=-30.0, ratio=2.5, lift=4.0, phraseMemory=0.8, deEss=2.0, outputGain=2.5),
    "Long-form reading with steady phrase level and untouched pauses.", "Book narration recorded in a treated booth.",
    "Even chapter-long level, intelligible phrase endings, low fatigue.", "Not a loudness normaliser; finish to the distributor's loudness target separately.")
add("Radio Voice", SV, "Broadcast", dict(threshold=-30.0, ratio=4.5, attack=4.0, peakCeiling=7.0, outputGain=4.0),
    "Dense, forward announcer sound with tight peak control.", "Presenters on broadcast dynamic microphones.",
    "Loud, consistent delivery that cuts through music beds.", "Can feel dense on soft, intimate content.")
add("Documentary Narration", SV, "Natural", dict(threshold=-28.0, ratio=2.5, release=200.0, articulation=0.8, deEss=2.0, outputGain=2.0),
    "Calm, authoritative narration with clear consonants.", "Voice-over for film and documentary.",
    "Smooth level under picture, crisp diction without hardness.", "Leaves room for the dub stage; it does not set a delivery loudness.")
add("Corporate Voiceover", SV, "Studio", dict(threshold=-28.0, ratio=3.0, deEss=3.0, lift=2.0, outputGain=3.0),
    "Clean, friendly and even voice-over.", "E-learning, explainer and corporate videos.",
    "Polished, consistent read with controlled sibilance.", "Generic starting point; adjust Threshold to the recording level.")
add("Streaming Voice", SV, "Broadcast", dict(threshold=-30.0, ratio=3.5, lift=4.0, phraseMemory=0.8, outputGain=3.0),
    "Keeps a live streamer's voice even from whispers to shouts.", "Game and talk streaming on USB or dynamic microphones.",
    "Stable level for viewers; background between sentences is not pumped up.", "Keyboard clicks and game audio picked up by the microphone are processed too.")
add("Telephone Voice", SV, "Broadcast", dict(threshold=-26.0, ratio=5.0, sidechainHpf=250.0, plosive=0.5, deEss=2.0, lift=4.0, outputGain=3.0),
    "Strong leveling tuned for narrow-band voice.", "Phone calls, VoIP recordings and remote interviews.",
    "Even level on band-limited speech; low rumble does not drive the compressor.", "Cannot restore missing bandwidth or remove codec artefacts.")
add("Soft Spoken", SV, "Intimate", dict(threshold=-36.0, ratio=2.5, lift=6.0, inputGain=4.0, outputGain=3.0),
    "Brings up quiet speakers without lifting the room.", "Soft, low-energy speakers and whispered passages.",
    "Audible, even delivery with quiet pauses.", "Lift is limited by the noise floor: noisy recordings get less lift by design.")
add("Loud Speaker", SV, "Studio", dict(threshold=-20.0, ratio=4.0, peakCeiling=9.0, attack=5.0, deEss=3.0, outputGain=1.0),
    "Tames energetic, loud talkers and shouted emphasis.", "Presenters, coaches and lively podcast guests.",
    "Controlled peaks and steady body without squashing.", "Very hot recordings may need the Input trim lowered first.")
add("Interview Guest", SV, "Studio", dict(threshold=-30.0, ratio=3.5, lift=5.0, phraseMemory=0.8, outputGain=3.0),
    "Evens out a guest whose distance to the microphone changes.", "Interview guests who lean in and away.",
    "Smaller level jumps between close and distant phrases.", "Tone changes caused by distance (proximity effect) remain.")
add("Lecture and Presentation", SV, "Broadcast", dict(threshold=-32.0, ratio=3.0, lift=6.0, phraseMemory=0.9, plosive=0.8, outputGain=3.0),
    "Keeps a moving lecturer intelligible.", "Lectures, webinars and conference recordings.",
    "More consistent level across the room; quiet asides become audible.", "Room reverberation is not reduced; lift stops near the noise floor.")
add("News Reading", SV, "Broadcast", dict(threshold=-28.0, ratio=4.0, articulation=0.6, deEss=3.0, outputGain=3.5),
    "Precise, steady news delivery with crisp consonants.", "News and information reads.",
    "Authoritative, even level with clear diction.", "Firm control; not intended for expressive storytelling.")
add("Commercial Voiceover", SV, "Power Vocal", dict(threshold=-28.0, ratio=6.0, attack=3.0, release=70.0, deEss=4.0, outputGain=4.0),
    "Punchy, dense voice for ads and promos.", "Commercial reads that must cut through music.",
    "Forward, loud and controlled delivery.", "Density reduces natural dynamics by design.")
add("Character Voice", SV, "Studio", dict(threshold=-24.0, ratio=3.0, peakCeiling=10.0, articulation=0.8, release=100.0, outputGain=2.0),
    "Controls wild dynamics of animated character performances.", "Animation, game and character voice acting.",
    "Shouts and whispers stay in a usable range while keeping expression.", "Extreme screams still need a dedicated limiter downstream.")
add("Meditation Gentle", SV, "Natural", dict(threshold=-34.0, ratio=1.8, release=300.0, lift=3.0, phraseMemory=0.9, deEss=2.0, outputGain=2.0),
    "Very gentle, slow leveling for calm guided speech.", "Meditation, relaxation and quiet guided content.",
    "Soft, even voice with untouched breaths and silences.", "Too gentle for uneven recordings.")
add("Sports Commentary", SV, "Broadcast", dict(threshold=-26.0, ratio=5.0, attack=3.0, peakCeiling=6.0, lift=4.0, outputGain=3.0),
    "Keeps excited commentary under control.", "Live commentary with sudden loud reactions.",
    "Shouts do not overload; normal talk stays present.", "Crowd noise in the microphone is compressed with the voice.")
add("Voice Memo Rescue", SV, "Broadcast", dict(threshold=-34.0, ratio=4.0, sidechainHpf=150.0, lift=8.0, inputGain=6.0, outputGain=2.0),
    "Strong leveling for casual phone or laptop memos.", "Voice memos and quick field recordings.",
    "More even and audible speech.", "Noise, reverberation and distortion in the source cannot be repaired.")
add("Fast Talker", SV, "Studio", dict(threshold=-28.0, ratio=3.0, attack=6.0, release=90.0, articulation=0.8, outputGain=2.5),
    "Faster release that follows rapid syllables without pumping.", "Quick, dense speech.",
    "Even level with consonants intact.", "Short release can emphasise breaths on noisy recordings.")
add("Slow Deliberate Speaker", SV, "Natural", dict(threshold=-28.0, ratio=2.5, release=260.0, phraseMemory=0.9, lift=3.0, outputGain=2.0),
    "Long release and phrase memory for slow, spaced delivery.", "Measured speakers with long pauses.",
    "No gain swells in pauses; phrase level stays constant.", "May react late to sudden loud words.")
add("Young Voice", SV, "Studio", dict(threshold=-28.0, sibilanceFreq=8000.0, deEss=3.0, articulation=0.7, outputGain=2.5),
    "Tuned for high-pitched children's or young adult voices.", "Voices with higher pitch and higher sibilance.",
    "Controlled sibilance at higher frequencies, natural brightness.", "Sibilance frequency may need fine tuning per voice.")

add("ASMR Close Whisper", SV, "Intimate", dict(threshold=-40.0, ratio=2.5, lift=6.0, plosive=1.0, plosiveCut=12.0, deEss=4.0, phraseMemory=1.0, inputGain=6.0, outputGain=2.0),
    "Whisper-level close work with strong pop and sibilance protection.", "Whispered and very close ASMR-style recordings.",
    "Even, intimate whispers; mouth pops and harsh S are contained; silence stays silent.", "Lift stops at the noise floor; mouth clicks are not removed.")
add("Spoken Word Poetry", SV, "Natural", dict(threshold=-28.0, ratio=2.5, articulation=0.9, peakCeiling=12.0, lift=3.0, outputGain=2.0),
    "Keeps the dramatic range of performed poetry while catching outbursts.", "Spoken word and performed readings.",
    "Expressive dynamics with intelligible soft lines and contained peaks.", "Intentionally wide dynamics remain.")

# ---------------------------------------------------------------- Singing ------------------------
add("Live Vocal Rough Mix", SG, "Power Vocal", dict(threshold=-26.0, ratio=4.0, peakCeiling=8.0, phraseMemory=0.6, sidechainHpf=120.0, plosive=0.9, outputGain=3.0),
    "Quick, robust control for live stage vocals.", "Live vocal recordings and rough mixes.",
    "Steady vocal over the band; stage rumble does not drive the compressor.", "Stage bleed in the vocal microphone is compressed too.")
add("Natural Lead Vocal", SG, "Singing", dict(threshold=-26.0, outputGain=2.0),
    "Musical leveling that follows the phrase and leaves sustained notes alone.", "Lead vocals in most genres.",
    "Stable vocal in the mix with natural expression.", "A starting point; set Threshold for 3-6 dB of reduction on loud phrases.")
add("Modern Pop Vocal", SG, "Power Vocal", dict(threshold=-28.0, ratio=4.0, attack=5.0, release=90.0, deEss=4.0, sibilanceFreq=6500.0, outputGain=3.5),
    "Tight, forward pop vocal with controlled sibilance.", "Pop lead vocals recorded close on condensers.",
    "Consistent, upfront vocal that sits on top of dense mixes.", "Heavier compression: soft passages become relatively louder.")
add("Intimate Pop", SG, "Intimate", dict(threshold=-30.0, ratio=3.0, release=180.0, lift=3.0, deEss=3.0, outputGain=3.0),
    "Close, breathy pop vocal with steady whisper-level passages.", "Soft pop and bedroom-pop vocals.",
    "Even, intimate vocal; breaths are not pumped up between lines.", "Breath noise between lines is kept as recorded, not removed.")
add("Acoustic Vocal", SG, "Singing", dict(threshold=-26.0, ratio=2.2, articulation=0.8, outputGain=2.0),
    "Gentle control for acoustic singer-songwriter vocals.", "Vocals with guitar or piano.",
    "Natural dynamics with steadier phrase level.", "Instrument bleed in the vocal microphone is compressed too.")
add("Female Lead Vocal", SG, "Singing", dict(threshold=-26.0, sibilanceFreq=7500.0, deEss=3.0, outputGain=2.0),
    "Lead vocal with sibilance band tuned higher.", "Higher-pitched lead vocals.",
    "Controlled sibilance without dulling air.", "The sibilance frequency is a guide: tune it to the singer.")
add("Male Lead Vocal", SG, "Singing", dict(threshold=-26.0, sibilanceFreq=5500.0, plosiveFreq=130.0, outputGain=2.0),
    "Lead vocal with sibilance band tuned lower.", "Lower-pitched lead vocals.",
    "Even vocal with natural chest tone.", "Very low voices may need Sidechain HPF lowered to 60 Hz.")
add("Soft Ballad", SG, "Singing", dict(threshold=-30.0, ratio=2.0, release=300.0, phraseMemory=0.9, articulation=0.8, outputGain=2.0),
    "Slow, transparent leveling for delicate ballads.", "Soft, sustained ballad vocals.",
    "Smooth sustained notes without pumping.", "Not enough control for big chorus dynamics.")
add("Powerful Chorus", SG, "Power Vocal", dict(threshold=-24.0, ratio=4.0, peakCeiling=8.0, attack=4.0, outputGain=3.0),
    "Holds big chorus belts together.", "Loud chorus and belted passages.",
    "Controlled peaks with energy intact.", "Use on loud sections; quiet verses may sound over-processed.")
add("Rock Vocal", SG, "Power Vocal", dict(threshold=-24.0, ratio=5.0, attack=3.0, release=70.0, peakCeiling=8.0, deEss=3.0, outputGain=3.5),
    "Aggressive, consistent rock vocal.", "Rock and alternative lead vocals.",
    "Dense vocal that stays on top of guitars.", "Reduces natural dynamics strongly.")
add("Indie Vocal", SG, "Natural", dict(threshold=-26.0, ratio=2.5, release=220.0, articulation=0.8, outputGain=2.0),
    "Relaxed, characterful vocal with gentle control.", "Indie and lo-key vocals.",
    "Natural performance with smoother phrase level.", "Light control; not for very uneven takes.")
add("R&B Vocal", SG, "Singing", dict(threshold=-28.0, ratio=3.0, attack=10.0, release=160.0, deEss=4.0, sibilanceFreq=6800.0, outputGain=3.0),
    "Smooth, controlled R&B vocal with protected runs.", "R&B lead vocals with melismas.",
    "Even runs and sustained notes, controlled sibilance.", "Fast runs with large jumps may still need automation.")
add("Soul Vocal", SG, "Singing", dict(threshold=-26.0, ratio=2.5, peakCeiling=12.0, release=220.0, outputGain=2.5),
    "Keeps soulful dynamics while catching the biggest peaks.", "Expressive soul and gospel-influenced vocals.",
    "Expression preserved, peaks contained.", "Wide dynamics remain by design.")
add("Rap Vocal", SG, "Power Vocal", dict(threshold=-26.0, ratio=5.0, attack=3.0, release=60.0, articulation=0.8, deEss=4.0, plosive=0.9, plosiveCut=9.0, outputGain=4.0),
    "Tight, punchy rap vocal with protected consonants.", "Rap and spoken-word vocals recorded close.",
    "Consistent, articulate delivery; pops do not duck words.", "Strong density; reduce Amount for laid-back flows.")
add("Melodic Rap", SG, "Power Vocal", dict(threshold=-27.0, ratio=4.0, attack=5.0, release=90.0, deEss=4.0, phraseMemory=0.6, outputGain=3.5),
    "Between rap punch and sung smoothness.", "Melodic rap and sung-rap hooks.",
    "Upfront vocal with smooth sustained notes.", "Pitch-corrected sources keep their artefacts.")
add("Backing Vocal", SG, "Studio", dict(threshold=-30.0, ratio=4.0, deEss=5.0, articulation=0.3, outputGain=2.0),
    "Controlled, smooth backing vocals that sit behind the lead.", "Harmonies, doubles and pads.",
    "Even level with softened sibilance and consonants.", "Less articulation by design; not for lead vocals.")
add("Jazz Vocal", SG, "Natural", dict(threshold=-28.0, ratio=2.0, release=250.0, articulation=0.8, outputGain=1.5),
    "Very natural control for dynamic jazz singing.", "Jazz and acoustic vocals with wide dynamics.",
    "Expression intact, occasional peaks contained.", "Minimal leveling; uneven takes need more Amount.")
add("Country Vocal", SG, "Singing", dict(threshold=-26.0, ratio=3.0, deEss=3.0, sibilanceFreq=6200.0, outputGain=2.5),
    "Clear, forward country vocal.", "Country and Americana lead vocals.",
    "Present vocal with controlled twang peaks.", "Starting point; adjust Release to the song tempo.")
add("Gospel Belting", SG, "Singing", dict(threshold=-22.0, ratio=3.0, peakCeiling=10.0, release=180.0, outputGain=2.0),
    "Contains powerful belts while keeping their size.", "Gospel and big-voice belting.",
    "Large notes stay large without overloading the mix.", "Very loud peaks are still limited by the safety stage.")
add("Metal Scream Control", SG, "Power Vocal", dict(threshold=-22.0, ratio=8.0, attack=2.0, release=60.0, peakCeiling=6.0, articulation=0.4, outputGain=3.0),
    "Firm control of screamed and harsh vocals.", "Metal screams and growls.",
    "Even, dense screams.", "Distortion in the source is compressed too, never removed.")
add("Choir Bus", SG, "Natural", dict(threshold=-26.0, ratio=2.0, release=300.0, articulation=0.4, sibilance=0.9, deEss=3.0, outputGain=1.5),
    "Gentle glue for choirs and vocal ensembles.", "Choir or ensemble buses.",
    "Smoother ensemble level with softened group sibilance.", "Multi-voice material confuses per-voice detectors; effects are averaged.")
add("Harmony Stack", SG, "Studio", dict(threshold=-30.0, ratio=4.0, release=150.0, deEss=6.0, articulation=0.2, outputGain=2.0),
    "Tames stacked harmonies so consonants and S do not pile up.", "Stacks of doubled harmonies on one bus.",
    "Blended stack with reduced sibilant build-up.", "Timing differences between doubles remain audible.")
add("Ad-libs", SG, "Power Vocal", dict(threshold=-28.0, ratio=6.0, attack=3.0, release=70.0, outputGain=3.0),
    "Dense control for ad-libs and shouts.", "Ad-lib and hype tracks.",
    "Consistent ad-libs that do not jump out.", "Heavy density by design.")
add("Musical Theatre", SG, "Singing", dict(threshold=-24.0, ratio=2.8, peakCeiling=12.0, lift=2.0, articulation=0.8, outputGain=2.0),
    "Handles dialogue-to-belt transitions.", "Musical theatre and cast recordings.",
    "Intelligible lyrics, contained belts, audible soft lines.", "Very wide dynamic range may still need automation.")
add("Classical Gentle", SG, "Natural", dict(threshold=-22.0, ratio=1.6, release=400.0, peakCeiling=20.0, articulation=0.9, phraseMemory=0.9, outputGain=1.0),
    "Barely-there control that respects classical dynamics.", "Classical and operatic voice.",
    "Only the most extreme peaks are touched.", "Not for leveling; classical dynamics are preserved on purpose.")
add("Folk Vocal", SG, "Natural", dict(threshold=-26.0, ratio=2.2, release=220.0, outputGain=2.0),
    "Warm, gentle control for folk singing.", "Folk and roots vocals.",
    "Natural, intimate dynamics with a steadier level.", "Light control only.")
add("Falsetto Delicate", SG, "Singing", dict(threshold=-32.0, ratio=2.5, lift=3.0, sibilanceFreq=7500.0, deEss=2.0, outputGain=3.0),
    "Supports soft falsetto without exaggerating breath.", "Falsetto and head-voice passages.",
    "Audible, smooth falsetto lines.", "Lift is limited by the noise floor.")
add("Whisper to Belt", SG, "Singing", dict(threshold=-28.0, ratio=3.0, lift=5.0, peakCeiling=10.0, phraseMemory=0.9, outputGain=2.5),
    "Wide-range performances from whisper to belt.", "Highly dynamic, expressive vocals.",
    "Narrower range while keeping the performance arc.", "Some range reduction is the point; reduce Amount to keep more.")
add("Lead Double", SG, "Studio", dict(threshold=-30.0, ratio=4.0, deEss=5.0, articulation=0.3, outputGain=2.0),
    "Keeps a lead double tucked under the main vocal.", "Doubled lead vocal tracks.",
    "Even double with softened S and T.", "Not suitable for the main lead.")

# ---------------------------------------------------------------- Microphone and Recording -------
add("Close Condenser", MIC, "Studio", dict(threshold=-28.0, plosive=0.9, plosiveCut=9.0, deEss=3.0, outputGain=2.5),
    "Accounts for pops and sibilance typical of close condenser work.", "Vocals 5-15 cm from a condenser.",
    "Controlled pops and S without a permanent low cut.", "Pop filters are still recommended; severe pops need repair.")
add("Dynamic Microphone", MIC, "Studio", dict(threshold=-28.0, ratio=3.5, deEss=1.5, sibilanceFreq=5500.0, lift=2.0, outputGain=3.0),
    "Tuned for the smoother top and lower output of dynamic microphones.", "Dynamic broadcast or stage microphones.",
    "Present, even voice.", "Dynamic microphones need more gain: watch the noise floor.")
add("Ribbon Microphone", MIC, "Natural", dict(threshold=-28.0, deEss=0.0, sibilance=0.5, plosive=1.0, plosiveCut=9.0, sidechainHpf=60.0, outputGain=2.0),
    "Gentle settings for the dark top end and pop sensitivity of ribbons.", "Ribbon microphones on voice.",
    "Natural, warm leveling with pop protection.", "Ribbons are fragile with plosives: use a pop filter.")
add("Distant Microphone", MIC, "Natural", dict(threshold=-34.0, ratio=2.5, lift=5.0, phraseMemory=0.9, plosive=0.4, outputGain=2.5),
    "More leveling and pause freeze for distant pickup.", "Voice 50 cm or more from the microphone.",
    "Closer, more even level without lifting the room in pauses.", "Room reverberation stays; leveling cannot make a distant recording close.")
add("Roomy Recording", MIC, "Natural", dict(threshold=-32.0, ratio=2.5, phraseMemory=1.0, release=200.0, lift=2.0, outputGain=2.0),
    "Maximum pause freeze so room tails are not pumped up.", "Recordings with audible room reflections.",
    "Steady room sound between phrases.", "Does not remove reverb; it only avoids exaggerating it.")
add("Low-Level Recording", MIC, "Studio", dict(threshold=-36.0, inputGain=10.0, lift=4.0, outputGain=0.0),
    "Input gain and leveling for recordings captured too quietly.", "Takes recorded with low preamp gain.",
    "Workable level and steady dynamics.", "Raising gain also raises noise: the noise floor sets the limit.")
add("High-Dynamic-Range Recording", MIC, "Singing", dict(threshold=-30.0, ratio=3.0, lift=4.0, peakCeiling=10.0, phraseMemory=0.9, outputGain=2.0),
    "Combines upward lift and peak control for wide-range takes.", "Recordings with very loud and very soft passages.",
    "Reduced range with natural phrase shapes.", "Extremely wide ranges may still need clip gain.")
add("Headset and Lavalier", MIC, "Broadcast", dict(threshold=-30.0, ratio=3.5, sidechainHpf=120.0, plosive=0.9, lift=4.0, outputGain=3.0),
    "Leveling for body-worn microphones that move and rub.", "Lavalier and headset microphones.",
    "Even speech level; low-frequency handling noise does not drive compression.", "Clothing rustle is processed, not removed.")
add("Phone or Laptop Microphone", MIC, "Broadcast", dict(threshold=-32.0, ratio=4.0, sidechainHpf=180.0, lift=6.0, deEss=2.0, outputGain=3.0),
    "Strong leveling for built-in microphones.", "Phone, tablet and laptop microphones.",
    "More consistent, intelligible speech.", "Built-in microphone colour and noise remain.")
add("Proximity Boom", MIC, "Studio", dict(threshold=-28.0, sidechainHpf=120.0, plosive=1.0, plosiveCut=12.0, plosiveFreq=180.0, outputGain=2.0),
    "Keeps proximity-effect bass from driving the compressor.", "Very close large-diaphragm recordings.",
    "Even level; bass build-up no longer pumps the voice.", "Static bass excess still needs EQ.")
add("Shotgun Microphone", MIC, "Broadcast", dict(threshold=-32.0, ratio=3.0, lift=5.0, phraseMemory=0.9, sidechainHpf=100.0, outputGain=2.5),
    "Leveling for boom and shotgun dialogue.", "On-set dialogue recorded with shotgun microphones.",
    "Steadier dialogue without lifting ambience in pauses.", "Off-axis tone changes are not corrected.")
add("Untreated Home Studio", MIC, "Natural", dict(threshold=-30.0, phraseMemory=1.0, lift=1.0, sidechainHpf=100.0, outputGain=2.0),
    "Conservative leveling that avoids exaggerating room problems.", "Vocals in untreated rooms.",
    "Even voice without pumping the room.", "Room problems are not removed.")
add("Noisy Location", MIC, "Broadcast", dict(threshold=-28.0, ratio=3.0, lift=0.0, phraseMemory=1.0, sidechainHpf=150.0, outputGain=2.0),
    "Leveling that does not lift background noise.", "Field recordings with steady noise.",
    "More even speech, background not pumped.", "Noise reduction is out of scope; use a denoiser first.")
add("USB Microphone", MIC, "Studio", dict(threshold=-30.0, ratio=3.0, lift=3.0, deEss=3.0, plosive=0.9, outputGain=3.0),
    "General settings for USB condenser microphones.", "USB microphones at desk distance.",
    "Present, steady voice with controlled pops.", "Desk thumps reach the microphone and are processed.")

# ---------------------------------------------------------------- Dynamic Problems ---------------
add("Excessive Peaks", PROB, "Studio", dict(threshold=-26.0, peakCeiling=6.0, ratio=3.0, outputGain=2.0),
    "Peak control engine set close to the leveling threshold.", "Takes with sudden loud syllables.",
    "Peaks reined in while normal phrases stay natural.", "Without lookahead the first milliseconds of a very fast peak can pass.")
add("Uneven Phrases", PROB, "Natural", dict(threshold=-30.0, ratio=3.0, lift=6.0, phraseMemory=0.9, release=200.0, outputGain=2.0),
    "Phrase-level leveling with upward lift.", "Performances where whole phrases vary in level.",
    "Closer phrase-to-phrase level without squashing inside phrases.", "Lift is limited by the noise floor.")
add("Aggressive Sibilance", PROB, "Studio", dict(threshold=-28.0, sibilance=1.0, deEss=8.0, outputGain=2.0),
    "Strong split-band reduction of excessive sibilance.", "Harsh S and SH sounds.",
    "Controlled sibilance; the rest of the voice is not ducked.", "Tune Sib Freq to the singer; extreme settings can lisp.")
add("Excessive Plosives", PROB, "Intimate", dict(threshold=-28.0, plosive=1.0, plosiveCut=15.0, plosiveFreq=180.0, outputGain=2.0),
    "Maximum pop protection and dynamic low cut.", "Takes with strong P and B pops.",
    "Pops reduced without a permanent low cut and without ducking words.", "Clipped or distorted pops cannot be repaired.")
add("Weak Vocal Presence", PROB, "Studio", dict(threshold=-30.0, ratio=4.0, lift=4.0, articulation=0.8, outputGain=4.0),
    "Denser leveling to bring a weak vocal forward.", "Vocals that get lost in the mix.",
    "More consistent and present vocal.", "Presence also depends on EQ and arrangement.")
add("Inconsistent Spoken Level", PROB, "Broadcast", dict(threshold=-32.0, ratio=3.5, lift=8.0, phraseMemory=0.9, outputGain=2.0),
    "Strong upward and downward leveling for erratic speech.", "Speakers who drift in level.",
    "Much more even speech.", "Large lift can make noisy rooms audible; the noise margin limits it.")
add("Shouts and Whispers", PROB, "Broadcast", dict(threshold=-30.0, ratio=4.0, lift=8.0, peakCeiling=6.0, outputGain=2.0),
    "Handles extreme alternation between shouting and whispering.", "Dramatic readings and games.",
    "Both extremes pulled toward the middle.", "Strong processing; expression is reduced on purpose.")
add("Breath Heavy", PROB, "Natural", dict(threshold=-28.0, phraseMemory=1.0, lift=0.0, release=200.0, outputGain=2.0),
    "Avoids pumping up breaths between phrases.", "Singers and speakers with loud breaths.",
    "Breaths stay at their recorded level relative to the voice.", "Breaths are not removed or attenuated.")
add("Fading Phrase Endings", PROB, "Studio", dict(threshold=-30.0, articulation=0.9, lift=4.0, phraseMemory=0.5, outputGain=2.0),
    "Keeps the ends of sentences intelligible.", "Speakers who trail off.",
    "Clearer last words.", "Endings that fall into the noise floor cannot be recovered.")
add("Loud Consonants", PROB, "Studio", dict(threshold=-28.0, articulation=0.3, peakCeiling=10.0, deEss=4.0, outputGain=2.0),
    "Less consonant emphasis for over-articulated reads.", "Over-crisp T, K and S consonants.",
    "Smoother diction.", "Reduced articulation protection by design.")
add("Pumping-Free Leveling", PROB, "Natural", dict(threshold=-28.0, ratio=2.5, release=260.0, phraseMemory=1.0, outputGain=2.0),
    "Slow, memory-driven release to avoid audible pumping.", "Material where compression pumping is a problem.",
    "Smooth gain movement.", "Reacts more slowly to sudden loud words.")
add("Singer Moves Off-Mic", PROB, "Singing", dict(threshold=-30.0, ratio=3.0, lift=5.0, phraseMemory=0.9, outputGain=2.0),
    "Compensates level dips when the singer turns away.", "Singers who move relative to the microphone.",
    "Smaller level dips.", "Tone changes off-axis remain.")
add("Sibilance and Pops Together", PROB, "Intimate", dict(threshold=-28.0, sibilance=1.0, deEss=6.0, plosive=1.0, plosiveCut=12.0, outputGain=2.0),
    "Combined handling of harsh sibilance and strong pops.", "Close recordings with both problems.",
    "Both kinds of event contained without ducking the voice.", "Tune Sib Freq to the voice; severe pops may need repair.")
add("Room Echo Pauses", PROB, "Natural", dict(threshold=-30.0, phraseMemory=1.0, lift=0.0, release=180.0, outputGain=2.0),
    "Holds gain in pauses so echoes are not raised.", "Recordings with noticeable room echo.",
    "Stable echo level between phrases.", "Echo is not reduced.")

# ---------------------------------------------------------------- Creative Processing ------------
add("Dense Vocal", CRE, "Power Vocal", dict(threshold=-30.0, ratio=8.0, attack=3.0, release=60.0, peakCeiling=6.0, outputGain=5.0),
    "Heavy, dense compression for a solid vocal wall.", "Pop, rock and EDM vocals.",
    "Very consistent, upfront vocal.", "Expression is strongly reduced.")
add("Smooth Vocal", CRE, "Singing", dict(threshold=-28.0, ratio=3.0, attack=20.0, release=300.0, phraseMemory=1.0, deEss=4.0, outputGain=2.5),
    "Slow, smooth leveling with soft sibilance.", "Ballads, jazz and smooth vocals.",
    "Velvety, even vocal.", "Slow attack lets the first part of loud notes through.")
add("Intimate Vocal", CRE, "Intimate", dict(threshold=-32.0, ratio=4.0, lift=5.0, deEss=4.0, outputGain=3.0),
    "Close, whispery up-front vocal.", "Breathy, close-miked vocals.",
    "Intimate, forward sound.", "Noisy recordings limit the lift.")
add("Forward Vocal", CRE, "Studio", dict(threshold=-30.0, ratio=4.0, articulation=0.9, attack=10.0, outputGain=3.5),
    "Forward vocal with emphasised articulation.", "Vocals that must cut through.",
    "Clear, forward vocal.", "Articulation emphasis can expose harsh consonants.")
add("Soft Compression", CRE, "Natural", dict(threshold=-26.0, ratio=1.8, knee=14.0, outputGain=1.5),
    "Very gentle overall control.", "Any vocal needing a light touch.",
    "Barely noticeable smoothing.", "Little control on uneven sources.")
add("Strong Compression", CRE, "Studio", dict(threshold=-32.0, ratio=8.0, knee=4.0, attack=4.0, outputGain=5.0),
    "Obvious, firm compression.", "Vocals where strong control is wanted.",
    "Flat, controlled dynamics.", "Audible compression by design.")
add("Opto-Inspired Leveling", CRE, "Natural", dict(threshold=-28.0, ratio=3.0, attack=12.0, release=80.0, phraseMemory=1.0, peakCeiling=20.0, outputGain=2.5),
    "Program-dependent two-stage release in the spirit of optical levelers.", "Vocals that suit slow, musical leveling.",
    "Fast partial release then slow recovery after sustained phrases.", "Dynamic behaviour only: no colouration and no emulation of any hardware unit.")
add("FET-Style Grab", CRE, "Power Vocal", dict(threshold=-28.0, ratio=8.0, attack=1.0, release=60.0, peakCeiling=8.0, outputGain=4.0, character="FET-Inspired", drive=0.3),
    "Fast, assertive grab with a touch of FET-inspired even-harmonic colour.", "Rock and rap vocals.",
    "Aggressive, energetic control with slight added harmonics on loud passages.", "Inspired by a physical tendency, not an emulation of any hardware unit.")
add("Transformer Warmth", CRE, "Natural", dict(threshold=-28.0, ratio=2.5, outputGain=2.0, character="Transformer-Inspired", drive=0.4),
    "Gentle leveling with low-frequency saturation for weight.", "Thin or bright vocals that need body.",
    "Slightly denser low end on loud passages; mids and highs untouched.", "Low-frequency saturation only; not an emulation of any transformer or unit.")
add("VCA-Style Clean", CRE, "Transparent", dict(threshold=-28.0, ratio=4.0, knee=4.0, attack=5.0, release=100.0, outputGain=3.0),
    "Clean, precise control in the spirit of VCA compressors.", "Any vocal needing predictable control.",
    "Accurate, uncoloured compression.", "No adaptive behaviour (Transparent strategy).")
add("Clean Modern", CRE, "Studio", dict(threshold=-28.0, ratio=3.5, deEss=3.0, articulation=0.7, outputGain=3.0),
    "Contemporary clean vocal sound.", "Modern productions.",
    "Polished and even, without colour.", "Generic; tune to the source.")
add("Parallel Glue", CRE, "Power Vocal", dict(threshold=-34.0, ratio=10.0, attack=3.0, release=80.0, mix=0.5, outputGain=2.0),
    "Heavy compression blended 50/50 with the dry voice.", "Vocals needing body without losing transients.",
    "Denser vocal that keeps natural attacks.", "Phase-coherent blend; heavy settings can thicken noise.")
add("Aggressive Parallel", CRE, "Power Vocal", dict(threshold=-38.0, ratio=20.0, attack=1.0, release=50.0, mix=0.35, outputGain=2.0),
    "Extreme compression tucked under the dry vocal.", "Rock, rap and energetic vocals.",
    "Excitement and density with transients intact.", "Brings up noise and breaths in the compressed layer.")
add("Airy Vocal", CRE, "Singing", dict(threshold=-28.0, sibilance=0.9, deEss=2.0, sibilanceFreq=9000.0, articulation=0.8, outputGain=2.5),
    "Protects air and brightness while leveling.", "Bright, airy pop vocals.",
    "Even vocal with preserved top end.", "Harsh sources stay harsh; this preset protects, it does not tame.")
add("Upfront Spoken", CRE, "Broadcast", dict(threshold=-30.0, ratio=5.0, attack=4.0, lift=4.0, articulation=0.7, outputGain=4.0),
    "Loud, forward spoken voice.", "Promos, trailers and short-form content.",
    "Punchy, intelligible voice.", "Dense; avoid on calm content.")
add("Lo-Fi Squash", CRE, "Power Vocal", dict(threshold=-34.0, ratio=20.0, attack=0.5, release=40.0, peakCeiling=4.0, outputGain=4.0, autoGain=True),
    "Deliberately over-compressed sound with automatic make-up.", "Creative effects and lo-fi productions.",
    "Squashed, pumping vocal at a usable level.", "Distorts dynamics on purpose; not a corrective preset. Auto Gain settles over about 10 s.")
add("Gentle Glue", CRE, "Natural", dict(threshold=-30.0, ratio=1.5, knee=16.0, release=300.0, mix=0.8, outputGain=1.0),
    "Subtle cohesion for finished vocals.", "Vocals already processed upstream.",
    "Slightly more cohesive, unchanged character.", "Very small effect by design.")

# ---------------------------------------------------------------- Broadcast and Loudness ---------
add("Broadcast Standard", BRD, "Broadcast", dict(threshold=-28.0, outputGain=3.0),
    "The Broadcast strategy with its recommended settings.", "Speech for radio, TV and online broadcast.",
    "Consistent speech with firm peak control.", "Final loudness compliance requires a loudness meter and limiter.")
add("Podcast Loudness Ready", BRD, "Broadcast", dict(threshold=-30.0, ratio=3.5, lift=5.0, autoGain=True),
    "Leveling with automatic loudness-based make-up for consistent episodes.", "Podcast voice tracks before mastering.",
    "Even voice at a stable average loudness.", "Auto Gain is slow (10 s); it is not a loudness normaliser.")
add("Live Radio Talk", BRD, "Broadcast", dict(threshold=-28.0, ratio=4.5, attack=4.0, peakCeiling=6.0, lift=6.0, outputGain=3.0),
    "Firm control for live talk radio.", "Live presenter microphones.",
    "Steady, loud talk with contained peaks.", "Dense; not for music.")
add("Conference and Webinar", BRD, "Broadcast", dict(threshold=-32.0, ratio=3.5, sidechainHpf=150.0, lift=8.0, phraseMemory=0.9, outputGain=3.0),
    "Keeps remote speakers intelligible.", "Online meetings and webinars.",
    "More even speakers.", "Network and codec artefacts remain.")
add("Online Video Voice", BRD, "Studio", dict(threshold=-28.0, ratio=3.5, deEss=3.0, lift=3.0, outputGain=4.0),
    "Clear, consistent voice for online video.", "Creator voice tracks.",
    "Polished, even voice.", "Set final loudness at the export stage.")
add("Dubbing and Translation", BRD, "Studio", dict(threshold=-28.0, ratio=3.0, articulation=0.8, deEss=3.0, outputGain=2.5),
    "Consistent dubbed dialogue with clear consonants.", "Dubbing and voice-replacement takes.",
    "Even dialogue that matches across takes.", "Matching to original production sound needs EQ and reverb.")
add("Announcer", BRD, "Broadcast", dict(threshold=-28.0, ratio=5.0, attack=3.0, peakCeiling=6.0, outputGain=4.0),
    "Big, controlled announcer sound.", "Event and stadium announcements.",
    "Commanding, consistent delivery.", "Heavy control by design.")
add("Two-Host Matching", BRD, "Broadcast", dict(threshold=-32.0, ratio=4.0, lift=8.0, phraseMemory=0.9, outputGain=2.0),
    "Pulls two voices on one track toward the same level.", "Two-person recordings on a single track.",
    "Closer level between hosts.", "Per-track processing works better when separate tracks exist.")
add("Public Address Clarity", BRD, "Broadcast", dict(threshold=-28.0, ratio=4.0, sidechainHpf=200.0, articulation=0.8, outputGain=3.0),
    "Intelligibility-first settings for public address.", "Speech for PA and installed sound.",
    "Clear, even speech.", "Room acoustics of the venue are not addressed.")

# ---------------------------------------------------------------- Mode Starters ------------------
for m in ("Natural", "Studio", "Intimate", "Broadcast", "Singing", "Power Vocal", "Transparent"):
    add(f"Start: {m}", START, m, {},
        f"The {m} strategy with its recommended settings.", "Any vocal; a neutral starting point.",
        f"The reference behaviour of the {m} mode.", "Set Threshold for the source level before judging the sound.")

# ---------------------------------------------------------------- Utility ------------------------
add("Transparent Leveler", UTIL, "Transparent", dict(threshold=-28.0, ratio=2.5, knee=10.0, outputGain=2.0),
    "Conventional soft-knee RMS leveling without adaptive behaviour.", "Any source needing predictable control.",
    "Plain, predictable compression.", "No vocal-event protection (Transparent strategy).")
add("Peak Catcher Only", UTIL, "Studio", dict(ratio=1.0, peakCeiling=6.0, threshold=-20.0),
    "Only the peak control engine is active (ratio 1:1 for leveling).", "Vocals that only need peak control.",
    "Occasional peaks reduced, everything else untouched.", "Without lookahead very fast transients can pass partially.")
add("Sibilance Guard Only", UTIL, "Studio", dict(ratio=1.0, peakCeiling=30.0, deEss=6.0, sibilance=1.0, plosiveCut=0.0, lift=0.0),
    "Only split-band de-essing is active.", "Vocals that are otherwise finished.",
    "Excessive sibilance reduced; no broadband compression.", "De-essing follows the phrase vowel level; very quiet passages are not de-essed.")
add("Plosive Guard Only", UTIL, "Studio", dict(ratio=1.0, peakCeiling=30.0, deEss=0.0, plosive=1.0, plosiveCut=15.0, lift=0.0),
    "Only the dynamic plosive cut is active.", "Vocals with pops but otherwise fine dynamics.",
    "Pops reduced without a permanent low cut.", "Pops whose energy sits mostly above 60 Hz are detected less reliably.")
add("Gentle Rider", UTIL, "Natural", dict(ratio=1.2, lift=6.0, phraseMemory=0.9, threshold=-26.0),
    "Mostly upward riding of quiet phrases.", "Speech or vocals with a few quiet phrases.",
    "Quiet phrases raised; loud phrases almost untouched.", "Lift stops near the noise floor.")
add("Safety Limiter", UTIL, "Broadcast", dict(ratio=1.0, peakCeiling=3.0, threshold=-12.0, lift=0.0, deEss=0.0, plosiveCut=0.0),
    "Only the peak stage near the top of the range.", "Final safety on a vocal bus.",
    "Overs reduced, everything else untouched.", "Not a true-peak limiter; no lookahead.")
add("Pre-Compression Stage", UTIL, "Natural", dict(threshold=-26.0, ratio=2.0, peakCeiling=10.0, outputGain=1.0),
    "Light first stage before other processors.", "Chains with further compression or saturation.",
    "Calmer peaks and phrase level feeding the chain.", "Light by design.")
add("Breath and Pause Friendly", UTIL, "Natural", dict(threshold=-28.0, phraseMemory=1.0, lift=0.0, outputGain=2.0),
    "Leveling that keeps pauses and breaths exactly as recorded.", "Material where natural pauses matter.",
    "No noise or breath swell between phrases.", "Slightly less level consistency (slower recovery).")

# ---------------------------------------------------------------- Syllable and Distance (v0.2) ---
SD = "Syllable and Distance"
add("Even Syllables", SD, "Studio", dict(threshold=-28.0, syllable=0.7, syllableTolerance=1.0, outputGain=2.0),
    "Brings strong and weak syllables towards one level, one gain per syllable. Best with LOOKAHEAD 20-40 ms.",
    "Speech or rap whose syllables jump in level.", "Every syllable audible at a similar level, consonants and syllable shapes intact.",
    "Natural stress contrast shrinks; raise Tolerance to keep more of it. Groups of fused syllables count as one.")
add("Strong Syllables Down", SD, "Studio", dict(threshold=-28.0, syllable=0.8, syllableTarget=0.0, syllableMaxBoost=0.0, syllableMaxCut=8.0, outputGain=2.0),
    "Only cuts: loud syllables are brought down to the level of the weaker ones.", "Voices with stabbing, over-stressed syllables.",
    "Calmer delivery with no syllable lifted (no noise added).", "Overall level drops; use Output or Auto Gain to compensate.")
add("Weak Syllables Up", SD, "Studio", dict(threshold=-28.0, syllable=0.8, syllableTarget=1.0, syllableMaxCut=0.0, syllableMaxBoost=8.0),
    "Only boosts: weak syllables are lifted to the level of the strong ones. Best with LOOKAHEAD 20-40 ms.", "Swallowed syllables and soft unstressed vowels.",
    "Soft syllables come forward; strong ones are untouched.", "Boosts stop 20 dB above the noise floor, so noisy recordings get less help.")
add("Stress-Preserving Leveler", SD, "Natural", dict(threshold=-28.0, syllable=0.6, syllableTolerance=3.0, outputGain=2.0),
    "Corrects only syllables that stick out by more than 3 dB; normal stress patterns pass.", "Expressive speech, narration, poetry.",
    "Outliers tamed, prosody kept.", "Small unevenness below the tolerance is left by design.")
add("Rap Syllable Tightener", SD, "Power Vocal", dict(threshold=-26.0, syllable=0.6, syllableSpeed=5.0, syllableSensitivity=3.0, syllableContext=7, syllableMaxCut=8.0),
    "Fast syllable-rate evening for dense rap verses. Best with LOOKAHEAD 20 ms.", "Rap and fast spoken flows.",
    "Every word in the bar lands at a similar level.", "Very fast fused syllables are grouped; the engine follows nuclei, not words.")
add("Sung Phrase Evenness", SD, "Singing", dict(threshold=-26.0, syllable=0.4, syllableSpeed=20.0, syllableSensitivity=6.0, syllableTolerance=2.0, syllableContext=13),
    "Gentle note-to-note evening that respects the natural rise of level with pitch.", "Lead vocals with uneven notes.",
    "Smoother lines without flattening crescendos.", "Sustained vibrato is one syllable; large deliberate swells are only partly kept (raise Tolerance).")
add("Dialogue Syllable Clarity", SD, "Broadcast", dict(threshold=-28.0, syllable=0.5, syllableTarget=0.6, syllableTolerance=1.5, outputGain=2.0),
    "Lifts weak syllables slightly more than it cuts strong ones, for intelligible dialogue.", "Dialogue under music or effects.",
    "Word endings and unstressed syllables stay audible.", "Not a substitute for dialogue EQ or noise reduction.")
add("Mumbled Endings Lift", SD, "Studio", dict(threshold=-28.0, syllable=0.6, syllableTarget=0.7, syllableMaxCut=3.0, syllableMaxBoost=9.0),
    "Targets the quiet last syllables of phrases and mumbled words.", "Speakers whose phrase endings fade.",
    "Phrase endings at the level of the phrase.", "Breaths are never lifted (they are not syllables); noisy rooms limit the boost.")
add("Distance Rescue", SD, "Natural", dict(threshold=-28.0, distance=0.9, distanceMaxGain=15.0, proximityRestore=0.4, outputGain=2.0),
    "Restores the level and low end of a voice that drifts away from a cardioid microphone.", "Talkers who lean back or turn away.",
    "Far passages return to the close level; softer, deliberate passages stay softer.", "Cannot remove the room sound a distant microphone picks up; use LEARN CLOSE for a fixed reference.")
add("Moving Presenter", SD, "Broadcast", dict(threshold=-28.0, distance=0.7, distanceResponse=0.7, distanceGuard=0.6, syllable=0.3),
    "Fast distance compensation for presenters who move around the microphone.", "Live presenters, lectures, streams.",
    "Steady level as the presenter moves.", "Very fast movements are smoothed over the response time.")
add("Lean-Back Podcast Guest", SD, "Studio", dict(threshold=-28.0, distance=0.8, distanceResponse=1.5, proximityRestore=0.5, syllable=0.3, outputGain=2.0),
    "Slow, unobtrusive correction for a guest who keeps leaning back from the microphone.", "Podcast guests on cardioid microphones.",
    "Guest level and warmth stay consistent through the conversation.", "One voice per track gives the best results.")
add("Off-Axis Singer", SD, "Singing", dict(threshold=-26.0, distance=0.6, distanceGuard=0.9, distanceResponse=1.2, proximityRestore=0.3),
    "Compensates a singer moving off the microphone while keeping sung dynamics.", "Singers who move while performing.",
    "Even level across positions; soft passages stay soft.", "Turning far off-axis changes the tone more than level; that colour is not corrected.")
add("Omni Lavalier Movement", SD, "Broadcast", dict(threshold=-28.0, distance=0.7, proximityRestore=0.0, syllable=0.3),
    "Distance compensation for omnidirectional lavaliers and boundary microphones (no proximity effect).", "Lavalier and boundary microphones.",
    "Level follows head turns and clothing movement.", "Rubbing and clothing noise are not removed.")
add("Conference Room Talker", SD, "Broadcast", dict(threshold=-30.0, distance=0.9, distanceMaxGain=18.0, distanceGuard=0.5, syllable=0.3),
    "Strong distance compensation for talkers at varying distances from a table microphone.", "Meetings and webinars recorded in rooms.",
    "Near and far talkers end up at similar levels.", "Far talkers carry more room sound; the noise margin limits gain in noisy rooms.")
add("Full Evenness", SD, "Broadcast", dict(threshold=-28.0, syllable=0.6, distance=0.7, proximityRestore=0.3),
    "Syllable leveling and distance compensation together, for maximum consistency.", "Untrained speakers, vox pops, field recordings.",
    "Highly consistent, intelligible voice.", "Leaves little dynamic expression by design.")
add("Expressive but Even", SD, "Natural", dict(threshold=-28.0, syllable=0.35, syllableTolerance=2.0, distance=0.5, distanceGuard=1.0),
    "Corrects distance and stray syllables but protects deliberate dynamics as much as possible.", "Actors, storytellers, singers.",
    "Consistency where it is accidental, dynamics where they are intended.", "Large accidental level changes are only partly corrected.")

# ---------------------------------------------------------------- v0.2 decisions for v0.1 presets --
# Explicit syllable (H) / distance (I) settings for every preset that existed in v0.1. Presets not
# listed take their mode's suggested values (only Intimate, Broadcast, Singing and Power Vocal
# suggest non-zero values).
OFF = dict(syllable=0.0, distance=0.0, proximityRestore=0.0)
V02 = {
    # Spoken Voice
    "Natural Conversation": dict(syllable=0.2, syllableTolerance=2.0),
    "Intimate Podcast": dict(distance=0.3, proximityRestore=0.3),
    "Professional Podcast": dict(syllable=0.3, distance=0.4, proximityRestore=0.3),
    "Deep Narration": dict(syllableTolerance=1.5),
    "Audiobook": dict(syllable=0.3, syllableTolerance=1.5, distance=0.2, distanceGuard=0.9),
    "Radio Voice": dict(syllable=0.35, distance=0.3, proximityRestore=0.2),
    "Documentary Narration": dict(syllable=0.25, syllableTolerance=2.0),
    "Corporate Voiceover": dict(syllable=0.3),
    "Streaming Voice": dict(syllable=0.3, distance=0.6, distanceResponse=0.8, proximityRestore=0.3),
    "Telephone Voice": dict(syllable=0.3, distance=0.0, proximityRestore=0.0),  # no HF band: the effort cue is blind
    "Soft Spoken": dict(syllable=0.3, syllableTarget=0.6),
    "Loud Speaker": dict(syllable=0.3, syllableTarget=0.4, syllableMaxBoost=3.0),
    "Interview Guest": dict(syllable=0.3, distance=0.5, proximityRestore=0.3),
    "Lecture and Presentation": dict(syllable=0.3, distance=0.6, proximityRestore=0.3),
    "News Reading": dict(syllable=0.3, distance=0.2),
    "Commercial Voiceover": dict(syllable=0.35),
    "Character Voice": dict(OFF),
    "Meditation Gentle": dict(syllable=0.15, syllableTolerance=2.0),
    "Sports Commentary": dict(syllable=0.25, distance=0.3),
    "Voice Memo Rescue": dict(syllable=0.4, distance=0.6, proximityRestore=0.0),
    "Fast Talker": dict(syllable=0.35, syllableSpeed=6.0, syllableSensitivity=3.0),
    "Slow Deliberate Speaker": dict(syllable=0.3, syllableSpeed=15.0),
    "Young Voice": dict(syllable=0.25),
    "ASMR Close Whisper": dict(OFF),
    "Spoken Word Poetry": dict(syllable=0.15, syllableTolerance=2.5),
    # Singing
    "Live Vocal Rough Mix": dict(distance=0.4, distanceGuard=0.9, proximityRestore=0.3),
    "Modern Pop Vocal": dict(syllable=0.3, syllableMaxCut=6.0),
    "Intimate Pop": dict(syllable=0.25),
    "Acoustic Vocal": dict(distance=0.3, distanceGuard=0.9),
    "Soft Ballad": dict(syllableTolerance=2.0),
    "Powerful Chorus": dict(syllable=0.2),
    "Indie Vocal": dict(syllable=0.15),
    "R&B Vocal": dict(syllable=0.2),
    "Soul Vocal": dict(syllableTolerance=2.0),
    "Rap Vocal": dict(syllable=0.45, syllableSpeed=6.0, syllableSensitivity=3.5),
    "Melodic Rap": dict(syllable=0.35, syllableSpeed=8.0),
    "Backing Vocal": dict(syllable=0.35),
    "Jazz Vocal": dict(OFF),
    "Gospel Belting": dict(syllable=0.1, syllableTolerance=3.0),
    "Choir Bus": dict(OFF),        # several voices: nuclei of one voice do not exist
    "Harmony Stack": dict(OFF),
    "Ad-libs": dict(syllable=0.3),
    "Musical Theatre": dict(distance=0.3, distanceGuard=0.9),
    "Classical Gentle": dict(OFF),
    "Folk Vocal": dict(syllable=0.15),
    "Whisper to Belt": dict(syllable=0.2, syllableTolerance=2.0),
    "Lead Double": dict(syllable=0.3),
    # Microphone and Recording
    "Close Condenser": dict(syllable=0.2),
    "Dynamic Microphone": dict(syllable=0.2, distance=0.4, proximityRestore=0.4),
    "Ribbon Microphone": dict(distance=0.3, proximityRestore=0.5),
    "Distant Microphone": dict(distance=0.5),
    "Roomy Recording": dict(syllable=0.2, distance=0.3),
    "Low-Level Recording": dict(syllable=0.2),
    "Headset and Lavalier": dict(syllable=0.3, distance=0.0, proximityRestore=0.0),  # fixed distance
    "Phone or Laptop Microphone": dict(syllable=0.3, distance=0.5, proximityRestore=0.0),
    "Proximity Boom": dict(distance=0.3, proximityRestore=0.6),
    "Shotgun Microphone": dict(distance=0.6, proximityRestore=0.2),
    "Untreated Home Studio": dict(syllable=0.2, distance=0.3),
    "Noisy Location": dict(syllable=0.2, distance=0.0, proximityRestore=0.0),     # noise margin
    "USB Microphone": dict(syllable=0.2, distance=0.4, proximityRestore=0.3),
    # Dynamic Problems
    "Excessive Peaks": dict(syllable=0.3, syllableTarget=0.3, syllableMaxBoost=2.0, syllableMaxCut=8.0),
    "Uneven Phrases": dict(syllable=0.3, distance=0.3),
    "Weak Vocal Presence": dict(syllable=0.3, syllableTarget=0.7),
    "Inconsistent Spoken Level": dict(syllable=0.5, distance=0.6, proximityRestore=0.3),
    "Shouts and Whispers": dict(syllable=0.5, distance=0.3, distanceGuard=0.5),
    "Fading Phrase Endings": dict(syllable=0.5, syllableTarget=0.6, syllableMaxCut=3.0, syllableMaxBoost=9.0),
    "Pumping-Free Leveling": dict(syllable=0.3, syllableTolerance=1.5),
    "Singer Moves Off-Mic": dict(distance=0.7, distanceGuard=0.9, proximityRestore=0.4),
    # Creative Processing (character presets keep the engines off)
    "Dense Vocal": dict(syllable=0.35),
    "Smooth Vocal": dict(syllable=0.25),
    "Forward Vocal": dict(syllable=0.25),
    "Clean Modern": dict(syllable=0.25),
    "Upfront Spoken": dict(syllable=0.35, distance=0.3),
    "FET-Style Grab": dict(OFF), "Parallel Glue": dict(OFF), "Aggressive Parallel": dict(OFF), "Lo-Fi Squash": dict(OFF),
    "Airy Vocal": dict(OFF),
    # Broadcast and Loudness
    "Podcast Loudness Ready": dict(distance=0.3),
    "Conference and Webinar": dict(distance=0.6),
    "Online Video Voice": dict(syllable=0.2, distance=0.3),
    "Dubbing and Translation": dict(syllable=0.2),
    "Announcer": dict(distance=0.2),
    "Two-Host Matching": dict(distance=0.5, distanceGuard=0.5),
    # Utility
    "Gentle Rider": dict(syllable=0.2, distance=0.3),
    "Safety Limiter": dict(OFF),
}


# v0.3: breath control, room reduction, delivery loudness. The true-peak switch sets latency and is
# never stored in presets: turn TRUE PEAK on yourself when you use a loudness target.
DR = "Delivery and Room"
add("Podcast Delivery -16 LUFS", DR, "Broadcast", dict(threshold=-28.0, breath=6.0, loudnessTarget="-16 LUFS", truePeakCeiling=-1.0),
    "Finished podcast voice: even level, quieter breaths and -16 LUFS integrated loudness. Turn TRUE PEAK on for a -1 dBTP ceiling.",
    "Podcast hosts and guests, stereo masters.", "Steady -16 LUFS output with breaths about 4-5 dB lower.",
    "The loudness target is reached within about 1 LU on steady speech; heavy limiting at the ceiling can leave it slightly short.")
add("Podcast Mono File -19 LUFS", DR, "Broadcast", dict(threshold=-28.0, breath=6.0, loudnessTarget="-19 LUFS", truePeakCeiling=-1.0),
    "Same as Podcast Delivery for a mono file: -19 LUFS mono plays like -16 LUFS stereo (AES TD1004).",
    "Mono podcast exports.", "Steady -19 LUFS mono output.", "Use only on a mono track or bus.")
add("Streaming Voice -14 LUFS", DR, "Broadcast", dict(threshold=-30.0, ratio=4.0, breath=5.0, loudnessTarget="-14 LUFS", truePeakCeiling=-1.0),
    "Voice-over at the -14 LUFS of the main streaming platforms. Turn TRUE PEAK on.",
    "Voice-over and narration for streaming video and music platforms.", "Dense, consistent -14 LUFS voice.",
    "Loud targets need firm peak control; dynamic voices are limited more at the ceiling.")
add("Broadcast R128 -23 LUFS", DR, "Broadcast", dict(threshold=-28.0, breath=4.0, loudnessTarget="-23 LUFS", truePeakCeiling=-1.0),
    "EBU R128 programme loudness (-23 LUFS, -1 dBTP with TRUE PEAK on).", "Radio and television dialogue.",
    "-23 LUFS integrated, natural dynamics.", "Check the full programme with a separate R128 meter before delivery.")
add("Breath Tamer", DR, "Studio", dict(breath=10.0),
    "Lowers audible breaths by up to 10 dB and leaves the rest of the voice alone.", "Close-miked speech and vocals with loud breaths.",
    "Breaths several dB quieter; phrasing and consonants untouched.",
    "Breaths made of narrow-band whistling noise read as voiced and are left alone; LOOKAHEAD 20-40 ms also catches their start.")
add("Audiobook Breath Control", DR, "Natural", dict(threshold=-28.0, breath=8.0, syllable=0.25, syllableTolerance=1.5, truePeakCeiling=-3.0),
    "Gentle leveling for long-form narration with quieter breaths and a -3 dBTP ceiling (turn TRUE PEAK on).",
    "Audiobook and documentary narration.", "Even narration, breaths softened, peaks under -3 dBTP.",
    "Does not measure or enforce any distributor's RMS specification.")
add("Singer Breath Softener", DR, "Singing", dict(breath=6.0),
    "Softens the breaths between sung phrases without touching the notes.", "Lead vocals with prominent breaths.",
    "Breaths about 4 dB quieter.", "Breathy singing itself has pitch and is not treated as a breath.")
add("Roomy Interview Rescue", DR, "Broadcast", dict(threshold=-28.0, distance=0.6, distanceGuard=0.75, room=0.5, breath=4.0),
    "A guest far from the microphone in a live room: level restored and the room tail reduced. Needs LOOKAHEAD 20 ms or more.",
    "Interviews and panels recorded with one microphone in an untreated room.", "Distant voices closer in level and less roomy.",
    "Room reduction only works with LOOKAHEAD 20 ms or more and cannot make a far voice fully dry; strong settings can sound processed.")
add("Lecture Hall Voice", DR, "Natural", dict(threshold=-30.0, distance=0.7, distanceMaxGain=15.0, room=0.6),
    "Lectures and talks recorded in reverberant halls. Needs LOOKAHEAD 20 ms or more.", "Lectures, sermons, conference talks.",
    "Clearer, less reverberant speech at a steadier level.", "Long reverberation times (over 1 s) are reduced, not removed.")
add("Home Office Call", DR, "Broadcast", dict(threshold=-28.0, room=0.3, breath=6.0, syllable=0.2),
    "Laptop or headset recordings in an untreated home office. Needs LOOKAHEAD 20 ms or more for the room part.",
    "Video calls, remote podcast guests.", "Less boxy room sound, quieter breaths, steadier level.",
    "Cannot repair codec artefacts or clipped recordings.")

# v0.5: smart loudness. Live it helps a little; with READ TAKE it knows every phrase in advance.
SL = "Smart Loudness and Take"
add("Read Take Lead Vocal", SL, "Singing", dict(threshold=-24.0, loudness=1.0, breath=4.0),
    "Every phrase of a sung take at one loudness, with a light compressor in front. Made for READ TAKE (page TAKE).",
    "A lead vocal recorded in one take or already comped.", "Soft and loud phrases sit at the same place in the mix from the first word; the shape of each phrase stays.",
    "Live, without READ TAKE, the gain can only follow what it has heard so far and does much less.")
add("Read Take Narration", SL, "Natural", dict(threshold=-28.0, loudness=0.9, breath=5.0, syllable=0.15),
    "Long-form reading levelled phrase by phrase instead of compressed. Made for READ TAKE.",
    "Audiobook, documentary and e-learning narration.", "An even read that still sounds uncompressed, with softer breaths.",
    "Whispered passages are brought up too: lower LOUDNESS if they should stay soft.")
add("Read Take Podcast -16 LUFS", SL, "Studio", dict(threshold=-28.0, loudness=1.0, breath=6.0, loudnessTarget="-16 LUFS"),
    "A finished podcast voice: one loudness for every phrase and -16 LUFS from the first second. Made for READ TAKE; turn TRUE PEAK on.",
    "Podcast hosts and guests, one voice per track.", "-16 LUFS integrated, within about 0.2 LU on a take that was read.",
    "On a mono file -16 LUFS plays 3 dB louder than on a stereo one: use -19 LUFS there.")
add("Read Take Streaming -14 LUFS", SL, "Broadcast", dict(threshold=-30.0, loudness=1.0, breath=5.0, loudnessTarget="-14 LUFS"),
    "Voice-over at -14 LUFS with every sentence at the same loudness. Made for READ TAKE; turn TRUE PEAK on.",
    "Voice-over for online video.", "Dense, steady -14 LUFS voice whose first word is already in place.",
    "At this loudness the limiter works on dynamic voices; lower the peaks with PEAK CEILING if it is heard.")
add("Read Take Loud and Soft Talkers", SL, "Studio", dict(threshold=-28.0, loudness=1.0, distance=0.6, distanceGuard=0.6, syllable=0.25),
    "An interview in which some answers are close and some far away, or some spoken up and some mumbled. Made for READ TAKE.",
    "Interviews and panels on one track.", "Distant and soft answers come up from their first syllable; the background is held back in the pauses.",
    "Two people talking at the same time are levelled as one voice.")
add("Phrase Rider", SL, "Natural", dict(threshold=0.0, ratio=1.0, peakCeiling=30.0, deEss=0.0, plosiveCut=0.0, loudness=1.0, amount=1.0),
    "No compression at all: only a gain that rides the phrases, as an engineer would with a fader. Best with READ TAKE.",
    "Voices that should keep all their dynamics inside the phrase.", "Phrases at one loudness, every syllable as it was sung.",
    "Peaks are not controlled: use TRUE PEAK or a compressor after it.")
add("Half the Differences", SL, "Studio", dict(threshold=-26.0, loudness=0.5),
    "Takes away half of the loudness differences between phrases and leaves the other half to the performer.",
    "Expressive singing and storytelling.", "The arc of the performance stays, its extremes come closer.",
    "Live the effect is small; READ TAKE shows it in full.")
add("Quiet Background Leveler", SL, "Intimate", dict(threshold=-30.0, lift=0.0, loudness=1.0, breath=8.0, noiseGuard=1.0),
    "Lifts soft phrases without lifting the room: the noise guard takes the added gain back where nobody speaks.",
    "Voices recorded with an audible fan, computer or street behind them.", "Even phrases over a background that does not breathe up and down.",
    "It does not remove noise: what is under the voice while it speaks stays there.")

def slug(text: str) -> str:
    return re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")


def main() -> None:
    names = [p[0] for p in P]
    assert len(names) == len(set(names)), "duplicate preset names"
    unknown = set(V02) - set(names)
    assert not unknown, f"V02 names without a preset: {unknown}"
    if OUT.exists():
        shutil.rmtree(OUT)
    for name, category, mode, overrides, desc, source, result, limits in P:
        params = dict(COMMON)
        params.update(MODES[mode])
        params.update(V02.get(name, {}))
        params.update(overrides)
        params["mode"] = mode
        # v0.4: the speech modes answer a change of distance in 0.5 s (dsp::modeDefaults); speech presets that
        # use distance compensation with the former 1 s default follow (singing presets keep 1 s).
        if (category != SG and mode in ("Natural", "Studio", "Intimate", "Broadcast", "Transparent")
                and params["distance"] > 0.0 and params["distanceResponse"] == 1.0):
            params["distanceResponse"] = 0.5
        uses = [label for key, label in (("syllable", "syllable leveling"), ("distance", "distance compensation"))
                if params[key] > 0.0]
        new_engine = category == SD or name in V02 or any(params[k] > 0.0 for k in ("syllable", "distance"))
        v03 = category == DR or params["breath"] > 0.0 or params["room"] > 0.0 or params["loudnessTarget"] != "Off"
        if category == SL:
            params.setdefault("noiseGuard", 1.0)
        if uses and category not in (SD, SL):
            desc = desc + " Also uses " + " and ".join(uses) + " (v0.2)."
        doc = {"schema": "zygote-comp-preset", "schemaVersion": 1, "name": name, "category": category,
               "description": desc, "intendedSource": source, "intendedResult": result, "limitations": limits,
               "author": "ZYGOTE COMP Factory", "version": "1.3.0" if category == SL else "1.2.0" if v03 else ("1.1.0" if new_engine else "1.0.0"),
               "parameters": dict(sorted(params.items()))}
        folder = OUT / slug(category)
        folder.mkdir(parents=True, exist_ok=True)
        (folder / f"{slug(category)}--{slug(name)}.json").write_text(json.dumps(doc, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    counts = {}
    for p in P:
        counts[p[1]] = counts.get(p[1], 0) + 1
    print(f"{len(P)} factory presets written to {OUT}")
    for c, n in counts.items():
        print(f"  {c}: {n}")


if __name__ == "__main__":
    main()

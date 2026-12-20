# Syllable-level loudness equalization of the voice: detection, natural variation, perceptual effects, loudness measures, prior art and validation

Scope: deterministic (no ML), real-time methods to bring strong and weak syllables of a voice to similar loudness, for ZYGOTE COMP (C++/JUCE/VST3, zero latency by default, optional lookahead of up to about 40 ms reported to the host). Research date: 2026-12-20.

Labels: [ESTABLISHED] textbook or physics fact; [PAPER: source] peer-reviewed or conference result; [VENDOR DOC] official product documentation; [HYPOTHESIS] my inference or design proposal, not tested; [LORE] practitioner claim without a primary source. Abstracts marked "(PubMed)" were retrieved through PubMed; their DOIs are linked. Figures marked "via search snippet" came from search-result text and were not checked against the full paper.

## 1. Syllable nucleus detection and segmentation: algorithms, parameters, accuracy, failure modes, real-time variants

### Takeaway
Every classic detector does the same thing: it takes a band-limited, smoothed energy envelope, finds peaks that are bounded by dips of about 2 to 4 dB, and optionally requires voicing at the peak. Envelope smoothing near 10 to 20 Hz gives the best trade-off between misses and false candidates. Checking for voicing (pitch) is the single most useful way to reject false peaks. All the published systems are offline or use centred windows, and I found no causal detector with a measured latency.

### Cited Findings
- [PAPER: Mermelstein 1975, JASA 58(4):880–883, [DOI](https://doi.org/10.1121/1.380738)] The convex-hull method rates how significant a loudness minimum is by its distance below the convex hull of the loudness function, and applies this recursively. On about 400 syllables of continuous text it missed 6.9% of syllables and added 2.6% extra syllables, compared with a nominal slow-speech syllable count (abstract figures via search snippet; PubMed has no abstract). See [search context](https://www.isca-archive.org/ecst_1987/mertens87_ecst.pdf).
- [PAPER: via search snippet, unverified] Implementations differ on the hull-depth threshold: one description uses 3 dB, and Mertens (1987, ECST) uses 2 dB — [Mertens 1987](https://www.isca-archive.org/ecst_1987/mertens87_ecst.pdf). I did not verify Mermelstein's own value.
- [PAPER: Villing, Ward & Timoney 2006, IEE ISSC, "Performance limits for envelope based automatic syllable segmentation"] Their re-implementation of Mermelstein's candidate stage works as follows:
  - first-order pre-emphasis of about +6 dB/octave;
  - a 4th-order Butterworth band-pass rolling off 12 dB/octave below 500 Hz and above 4000 Hz;
  - full-wave rectification;
  - envelope low-pass at 40 Hz using bidirectional 2nd-order Butterworth filtering (zero phase, so not causal);
  - downsampling to 500 Hz, with envelope minima taken as boundary candidates.

  Source: [PDF](https://mural.maynoothuniversity.ie/id/eprint/1447/1/TWvilling2006_syllable_d.pdf).
- [PAPER: Villing et al. 2006] Test set: TIMIT, all 6,300 utterances (630 speakers), with 80,897 "rate-2" reference syllables produced by tsylb2 syllabification. A candidate counts as a match if it is within ±50 ms of a reference onset. Results for "Envelope Minima" with no pre-filter, by envelope smoothing cut-off:

  | Envelope cut-off | Match | Mean timing error | Insertions per syllable | Total error rate |
  |---|---|---|---|---|
  | 10 Hz | 81.7% | 25 ms | 0.5 | 0.71 |
  | 20 Hz | 92.1% | 20 ms | 1.4 | 1.48 |
  | 40 Hz | 98.6% | 12 ms | 5.6 | 5.62 |

  Other results:
  - Mermelstein minima at 40 Hz: 99.4% match but 6.1 insertions per syllable.
  - Multi-channel minima (bands 0–1 kHz, 0–3 kHz and full band, with pre-emphasis) at 40 Hz: 99.7% match but 13.3 insertions.
  - The authors conclude that envelope features alone cannot reach a low total error rate. At the lowest smoothing the error rate is near its best, but the match rate is only 82%.

  Source: [PDF](https://mural.maynoothuniversity.ie/id/eprint/1447/1/TWvilling2006_syllable_d.pdf).
- [PAPER: Villing et al. 2006] Failure modes: liquids and glides (the /w el/, /l aw/ and /r eh r/ syllables in "he will allow a rare lie") either place the envelope minimum inside the phoneme rather than at its boundary, or show no minimum at all. Some onsets are marked by a minimum hardly deeper than the one before it, so a selection stage that uses only the envelope (such as Mermelstein's hull) struggles to tell good candidates from bad — [PDF](https://mural.maynoothuniversity.ie/id/eprint/1447/1/TWvilling2006_syllable_d.pdf).
- [PAPER: Villing et al. 2006, on Wu, Shire, Greenberg & Morgan 1997] An onset-oriented "Wu Maxima" variant works as follows:
  - 25 ms Hann-window STFT every 10 ms at 8 kHz;
  - temporal filtering with a 61-point Gaussian derivative that emphasizes changes on a scale of about 150 ms;
  - half-wave rectification;
  - averaging into 9 critical bands, with maxima taken as onset candidates.

  It reached 84.3% match with 4.3 insertions per syllable, and its bands were highly correlated, so they added little information — [PDF](https://mural.maynoothuniversity.ie/id/eprint/1447/1/TWvilling2006_syllable_d.pdf).
- [PAPER: de Jong & Wempe 2009, Behav Res Methods 41(2):385–390, [DOI](https://doi.org/10.3758/BRM.41.2.385) (PubMed)] Intensity peaks with a dip before and after are candidate nuclei, and unvoiced peaks are discarded. On two Dutch corpora, speech rate from the automatic counts correlated highly with rate from human counts (the abstract gives no r values).
- [VENDOR DOC: de Jong et al., syllablenuclei_v3 Praat script page] Defaults in script v3:
  - intensity: minimum pitch 50 Hz, automatic time step, mean subtracted;
  - silence threshold: the 0.99 quantile of intensity minus 25 dB. The quantile is used instead of the maximum so that non-speech bursts are ignored;
  - minimum dip near a peak: 2 dB. Code comments suggest 2–4 dB, and 4 dB for clean, filtered audio;
  - minimum pause: 0.3 s;
  - pitch (autocorrelation): time step 0.02 s, floor 30 Hz, ceiling 450 Hz, voicing threshold 0.25;
  - optional pre-processing: a 300–3300 Hz band-pass or noise reduction;
  - parser: dip-peak-dip;
  - the code notes that unstressed syllables are sometimes overlooked.

  Source: [script page](https://sites.google.com/view/uhm-o-meter/scripts/syllablenuclei_v3).
- [VENDOR DOC, conflicting] The project's HOWTO reportedly calls 4 dB the default minimum dip and says that 2 dB detects more peaks, while the v3 code ships with 2 dB (via search snippet) — [HOWTO](https://sites.google.com/view/uhm-o-meter/howto); [script](https://sites.google.com/view/uhm-o-meter/scripts/syllablenuclei_v3).
- [PAPER: Origlia et al., Interspeech 2016, via search snippet] This paper uses the updated de Jong algorithm with a threshold of the 0.99 quantile minus 25 dB and a preceding dip of at least 2 dB — [PDF](https://www.isca-archive.org/interspeech_2016/origlia16_interspeech.pdf).
- [PAPER: Wang & Narayanan 2007, IEEE TASLP 15(8):2190–2201, DOI 10.1109/TASL.2007.905178; [PMC2860302](https://pmc.ncbi.nlm.nih.gov/articles/PMC2860302)] Method:
  - 19-channel Butterworth filterbank, with subband energies smoothed at 50 Hz and a 100 Hz frame rate;
  - keep the top 12 subbands by energy;
  - subband correlation (averaged pairwise products, after Morgan & Fosler-Lussier);
  - temporal correlation over K = 11 frames with a Gaussian weighting (variance 1.2);
  - Gaussian smoothing over 15 frames (variance 1.3);
  - peaks at least 13 frames (about 130 ms) apart, each compared only with the minimum before it ("left-compare-only" threshold);
  - hard pitch verification (RAPT-like).

  Parameters were tuned by 4,446 Monte Carlo runs on a 568-spurt development set.
- [PAPER: Wang & Narayanan 2007] Results on Switchboard (ICSI-transcribed subset, 5,682 spurts):

  | Estimator | Correlation with true rate | Mean error |
  |---|---|---|
  | Proposed | 0.745 | 0.339 |
  | mrate | 0.671 | 0.464 |
  | sub-mrate | 0.637 | — |
  | enrate | 0.415 | — |

  - Peak-to-syllable mapping: 80.6% correct, 3.8% insertions, 15.6% deletions.
  - Ablations on the development set: correlation fell to 0.606 without pitch verification (the largest drop), 0.613 without thresholding, 0.658 without Gaussian smoothing, and 0.654 without temporal correlation. Using all 19 bands gave 0.687.
  - The paper cites Pfitzinger's syllable detection at a 21.8% error rate.

  Source: [PMC2860302](https://pmc.ncbi.nlm.nih.gov/articles/PMC2860302).
- [PAPER: Wang & Narayanan 2007] Failure modes:
  - slow speech is overestimated, because formants moving between subbands create extra peaks;
  - in fast speech, neighbouring syllables smear into one peak, and close syllables with weak boundaries (for example "reenter") are missed;
  - noise and cross-talk create spurious peaks; pitch verification fails on voiced consonants, cross-channel voices and pitch errors;
  - unvoiced fricatives produce non-syllabic peaks;
  - deletions outnumber insertions;
  - noise and reverberation were not tested;
  - the windows are centred, which implies lookahead, and processing is offline.

  Source: [PMC2860302](https://pmc.ncbi.nlm.nih.gov/articles/PMC2860302).
- [PAPER: Zhang & Glass 2009, ICASSP, via search snippet] Envelope peaks serve as candidates. An instantaneous speech-rhythm estimate then predicts where the next nucleus should fall, and a slope-based peak search runs inside that predicted window. Evaluated on TIMIT; I did not retrieve accuracy figures — [PDF](https://sls.csail.mit.edu/archives/root/publications/2009/Zhang-ICASSP09.pdf).
- [PAPER: Hyafil & Cernak 2015, Interspeech, via search snippet] A theta-oscillator network of leaky neurons detects syllable onsets (boundaries rather than nuclei) incrementally — [PDF](https://publications.idiap.ch/attachments/papers/2015/Hyafil_INTERSPEECH_2015.pdf).
- [PAPER: Ding et al. 2017, Neurosci Biobehav Rev 81:181–187, [DOI](https://doi.org/10.1016/j.neubiorev.2017.02.011) (PubMed)] Across 9 languages (over 25 h of speech) the speech modulation spectrum peaks broadly around 5 Hz. Across over 39 h of Western music it peaks around 2 Hz.
- [PAPER: Drullman, Festen & Plomp 1994, JASA 95(2):1053–1064, [DOI](https://doi.org/10.1121/1.408467) (PubMed)] Low-pass filtering each band envelope at 0–2 Hz severely reduces sentence intelligibility (with narrow bands). Modulations above 16 Hz add only marginally once the lower ones are intact. Above a 4 Hz cut-off, the speech reception threshold no longer depends on bandwidth.

### Inferences
- [HYPOTHESIS] A causal detector can reuse the dip-peak-dip logic with a 2nd-order low-pass at 10–20 Hz. Its group delay at DC is √2/(2π·fc), which is about 22.5 ms at 10 Hz and 11.3 ms at 20 Hz (derived from the Butterworth transfer function). A 40 ms lookahead can therefore absorb the detector delay and still leave margin. In zero-latency mode, nucleus decisions arrive at least that late.
- [HYPOTHESIS] Wang & Narayanan's centred windows (11 + 15 frames at 10 ms) imply about 50 + 70 ms of lookahead, which is beyond the 40 ms budget. Keep their ideas (choosing high-energy subbands, voicing verification, a minimum peak distance) rather than their window lengths.
- [HYPOTHESIS] The roughly 5 Hz modulation peak in speech and the marginal role of modulations above 16 Hz agree with Villing's finding that 10–20 Hz envelope smoothing is the best compromise.
- [HYPOTHESIS] Voicing verification matters more than band choice (it was Wang's largest ablation drop). A cheap causal pitch or periodicity check (normalized autocorrelation over 20–40 ms) is worth its cost.
- [HYPOTHESIS] Zhang & Glass's rhythm prediction (expecting the next nucleus about one syllable period later) suits a causal design: the detector can arm itself before the next nucleus arrives.

### Gaps
- Exact r values from de Jong & Wempe (2009); the abstract says only "high correlations".
- Mermelstein's original threshold, minimum durations and loudness-function definition (the full text was not retrieved).
- Pfitzinger et al. (1996) parameters (band, smoothing) and the original Villing et al. 2004 parameters were not retrieved.
- No published causal or streaming syllable-nucleus detector with measured latency and accuracy was found.
- Performance under reverberation, music bleed and singing was not reported in any detection paper I retrieved.
- Unverified: Praat's intensity analysis window length (said to be tied to "minimum pitch").

## 2. Natural loudness differences between syllables: stress in speech (including Italian), the role of intensity versus F0 and duration, singing, and what sounds natural

### Takeaway
Overall intensity is a weak or inconsistent correlate of lexical stress. Duration is the strongest. Stress-related level differences sit mainly above about 0.5 kHz (spectral balance or "spectral emphasis") rather than in broadband level. When prominence is modelled as perceived loudness, though, loudness and duration (not F0) mark it. In Italian, stressed vowels are about 1.8 times longer and have about 1.2 dB more spectral emphasis than unstressed ones. In singing, vocal level rises naturally with pitch (about 6 dB per octave), so flattening note-to-note level fights the physics of the voice.

### Cited Findings
- [PAPER: Kochanski, Grabe, Coleman & Rosner 2005, JASA 118(2):1038–1054, [DOI](https://doi.org/10.1121/1.1923349) (PubMed)] Material: seven dialects of British and Irish English in three speaking styles. Classifiers ran on 452 ms windows centred on syllables. Speakers marked prominence mainly through loudness and duration patterns, while F0 played only a minor role. This held regardless of labelling practice and the labeller's dialect.
- [PAPER: Sluijter & van Heuven 1996, JASA 100(4):2471–2485, [DOI](https://doi.org/10.1121/1.417955) (PubMed)] Material: Dutch, ten speakers, with accent variation controlled. Stress-related intensity differences lie mainly above 0.5 kHz, a spectral-balance change caused by greater physiological effort. Duration was the most reliable correlate. Overall intensity and vowel quality were the poorest. Spectral balance was reliable, close to duration.
- [PAPER: Sluijter, van Heuven & Pacilly 1997, JASA 101(1):503–513, [DOI](https://doi.org/10.1121/1.417994) (PubMed)] Raising level only in the higher frequency bands (the realistic way) gives stronger stress cues than raising it uniformly (plain gain), and comes close to duration in strength.
- [PAPER: Eriksson, Bertinetto, Heldner, Nodari & Lenoci 2016, Interspeech 2016:1059–1063, DOI 10.21437/Interspeech.2016-348] Italian, 32 speakers (17 female, 15 male, mostly Tuscan), about 24,000 vowels, three styles (word list, phrase reading, spontaneous):
  - Mean vowel duration: 64 ms unstressed, 61 ms secondary stress, 116 ms primary stress.
  - Spectral emphasis (SPL of the full band minus SPL below 1.5×mean F0, low-passed at 18 dB/octave): 4.3, 5.1 and 5.5 dB respectively, so about +1.2 dB from unstressed to primary. The increase is 1.5 dB for male speakers and 1.0 dB for female speakers.
  - Variance explained: duration 45.8%, spectral emphasis 10.2%, F0 level 8.3%.
  - Primary-stressed vowels had about 5.5 Hz lower F0, which the authors attribute to the low F0 of the last sentence accent.
  - Style: word-list vowels 92 ms versus 59 ms (phrase) and 61 ms (spontaneous). Spectral emphasis rose from 4.1 to 4.9 dB across styles.
  - Overall intensity was not reported as a parameter.

  Source: [PDF](https://www.isca-archive.org/interspeech_2016/eriksson16_interspeech.pdf).
- [PAPER: cited in Eriksson et al. 2016] Earlier Italian studies rank the stress cues duration > intensity > frequency, in production and in perception (Bertinetto 1980, J. Phonetics 8:385–395). Studies agree that duration is the most reliable Italian stress cue — [PDF](https://www.isca-archive.org/interspeech_2016/eriksson16_interspeech.pdf).
- [PAPER: Titze 2013, "A short tutorial on sound level and loudness for voice", Journal of Singing 70(2):191–192] Rules of thumb:
  - sound level rises about 6 dB per octave of F0, all else equal;
  - it rises 6–9 dB per doubling of lung pressure;
  - in the free field it falls 6 dB per doubling of distance, with near-field effects at very close mouth-to-microphone distances;
  - tones around 100 Hz need 10–20 dB more level than tones at 500–3000 Hz to sound equally loud;
  - spectrally richer sounds are perceived as louder.

  Source: [PDF](https://www.vocology.utah.edu/_resources/documents/a_short_tutorial_on_sl_titze.pdf).
- [PAPER: Lehiste & Peterson 1959, JASA 31(4):428–435, DOI 10.1121/1.1907729] Classic source showing that vowels differ in intrinsic amplitude, independent of stress (metadata via search: [scilit](https://scilit.com/publications/1a4af22d8e29182bff62ef982f967512)). I did not retrieve their per-vowel dB values.

### Inferences
- [HYPOTHESIS] Plain broadband gain on a stressed syllable lowers its loudness but leaves its main stress cues (longer duration, more high-frequency emphasis) intact. Stress should therefore stay audible after partial leveling. Conversely, boosting a weak syllable with broadband gain adds loudness without the high-band "effort" signature, which may sound like a soft syllable played louder. An optional small high-shelf boost on lifted syllables (about 1 dB, in line with the 1.0–1.5 dB Italian spectral-emphasis contrast) should be tested for naturalness.
- [HYPOTHESIS] A detector that measures broadband level will partly confuse intrinsic vowel intensity (open versus close vowels) with "strong versus weak syllable". Correcting the full deviation would flatten phonetically normal differences, so leave a deadband or correct only part of it.
- [HYPOTHESIS] For singing, the reference level should follow phrase-level dynamics and pitch. Correct only note-to-note outliers, optionally discounting part of the natural rise of about 6 dB per octave so that high notes are not pushed down systematically.
- [HYPOTHESIS] With about 1.8 times longer stressed nuclei in Italian, a loudness measure that integrates over time (rather than peak or short RMS) will rate stressed syllables louder even at equal peak level. That is another reason to define the target on a short-term-loudness measure (section 4).

### Gaps
- I found no reliable overall-intensity dB difference between stressed and unstressed syllables for English or Italian. One lead (via search snippet, scanned and unverifiable here) reports 3–11 dB band-energy differences in the three highest of four bands and only a slight difference in the base band, language not verified — [Lund Working Papers PDF](https://journals.lub.lu.se/LWPL/article/download/17203/15580/43756).
- Per-vowel intrinsic intensity values (Lehiste & Peterson 1959; Rossi 1971 ICPhS) were not retrieved.
- No study measuring note-to-note level variation within sung phrases was found. A search snippet mentions a 10-singer study in which the SPL range shrank from about 27 dB (physiologic voice range profile) to about 17 dB in "performance mode", but I could not pin down which paper it is, so it is unverified.
- No perceptual threshold for when syllable-to-syllable level variation starts to sound uneven was found (a speech-specific level JND was not retrieved).

## 3. Effects of syllabic (fast) compression and envelope flattening on intelligibility, quality and naturalness; envelope metrics; time constants; gain changes only in valleys

### Takeaway
Gain that changes at syllable rate has three side effects. It reduces modulation depth and intensity contrast. It reduces envelope correlation across bands. Above all, when target and background are processed together, it imposes a common modulation on both (across-source modulation correlation, ASMC), which is the dominant cause of lost intelligibility. Slow or "dual front-end" control (slow gain that holds steady, plus a fast component only for transients) avoids most of this, and listeners usually prefer slow control for comfort, especially with music. The evidence on intelligibility is mixed and individual. No academic system holds gain constant within a syllable and changes it only between syllables; the closest precedents are note-based editing (Melodyne) and word-gap "idle" gain (Vocal Rider), both covered in section 5.

### Cited Findings
- [PAPER: Stone & Moore 2003, JASA 114(2):1023–1034, [DOI](https://doi.org/10.1121/1.1592160) (PubMed)] Setup: noise-vocoder simulation, target 5 dB above competing speech. The fast compressor varied gain over syllabic timescales and consistently reduced performance; the slow one varied gain only over sentence timescales and caused no significant loss. Proposed reasons: correlated amplitude fluctuations across bands, which fuse target and background perceptually, and reduced modulation depth and intensity contrast.
- [PAPER: Stone & Moore 2007, JASA 121(3):1654–1664, [DOI](https://doi.org/10.1121/1.2434754) (PubMed)] Three envelope measures:
  1. within-signal modulation correlation across frequency, which fast compression reduces;
  2. fidelity of envelope shape per channel;
  3. across-signal modulation correlation (ASMC), meaning the common modulation that target and background acquire when compressed together.

  ASMC was the dominant predictor of intelligibility.
- [PAPER: Boyle, Büchner, Stone, Lenarz & Moore 2009, Int J Audiol 48(4):211–221, [DOI](https://doi.org/10.1080/14992020802581982) (PubMed)] Six cochlear-implant users identified sentences in noise better with a dual-time-constant AGC than with a fast (syllabic) AGC. The authors attribute this to cross-modulation between speech and noise under fast AGC.
- [PAPER: Stone, Füllgrabe & Moore 2009, JASA 126(5):2155–2158, [DOI](https://doi.org/10.1121/1.3238159) (PubMed)] Intelligibility worsened as the number of compression channels and the compression speed increased. The effect was much smaller when pitch-rate envelope cues were kept in 16 channels.
- [PAPER: Moore, Füllgrabe & Stone 2010, JASA 128(1):360–371, [DOI](https://doi.org/10.1121/1.3436533) (PubMed)] With five-channel compression, hearing-impaired listeners scored slightly but significantly higher with slow than with fast compression in the spatially separated condition only. Individual differences were marked.
- [PAPER: Hopkins, King & Moore 2012, JASA 132(3):1592–1601, [DOI](https://doi.org/10.1121/1.4742719) (PubMed)] Contrary result: with simulated hearing loss and a competing talker, intelligibility was significantly better with fast than with slow multichannel compression.
- [PAPER: Salorio-Corbetto, Baer, Stone & Moore 2020, JASA 147(3):1344, [DOI](https://doi.org/10.1121/10.0000804) (PubMed)] Fast (attack 10 ms, release 100 ms) versus slow (attack 50 ms, release 3000 ms) compression, with 3 to 22 channels and 20 hearing-impaired adults in babble: neither speed nor channel count had a significant effect.
- [PAPER: Moore 2008, Trends Amplif 12(2):103–112, [DOI](https://doi.org/10.1177/1084713808317819) (PubMed)] Slow compression generally gives more listening comfort. Benefit from fast compression varies across individuals; those with high cognitive ability can use it to listen in background dips.
- [PAPER: Moore & Sęk 2016, Trends Hear 20, [DOI](https://doi.org/10.1177/2331216516640486) (PubMed)] On average slow compression was preferred over fast, more so for music. Individual preferences were strongly correlated between speech and music.
- [PAPER: Moore 2012 review, Trends Amplif 16(3):159–172, [DOI](https://doi.org/10.1177/1084713812465494) (PubMed)] At 80 dB SPL input, slow compression was preferred over fast for music. A system that reduces compression overshoot gave small but significant quality benefits for xylophone.
- [PAPER: Jenstad & Souza 2005, JSLHR 48(3):651–667, [DOI](https://doi.org/10.1044/1092-4388(2005/045)) (PubMed)] Single-channel 3:1 compression with release times of 12, 100 and 800 ms was applied to VC nonsense syllables. They measured the envelope difference index (EDI) and the consonant-vowel ratio (CVR) per syllable. Release time did not directly predict overall intelligibility in quiet, but the acoustic measures did predict phoneme recognition: more envelope distortion meant poorer recognition of some phonemes.
- [PAPER: Fortune, Woodruff & Preves 1994, Ear Hear 15(1):93–99, [DOI](https://doi.org/10.1097/00003446-199402000-00011) (PubMed)] The EDI quantifies the difference between two temporal envelopes by envelope subtraction, for any stimulus duration.
- [PAPER: Drullman 1995, JASA 97(1):585–592, [DOI](https://doi.org/10.1121/1.413112) (PubMed)] Manipulations included fast compression of the envelopes of 24 quarter-octave bands. Reducing modulation by adding noise was more harmful than reducing it by direct envelope processing, by up to almost 7 dB in speech reception threshold. Envelope peaks matter more perceptually than troughs: the level that splits the envelope into two equally important parts lies 9–12 dB above the level that splits it into equal acoustic halves.
- [PAPER: Drullman, Festen & Plomp 1994, [DOI](https://doi.org/10.1121/1.408467) (PubMed)] Smearing the temporal envelope hurts consonants (especially stops) more than vowels.
- [PAPER: Moore, Glasberg & Stone 1991, Br J Audiol 25(3):171–182, [DOI](https://doi.org/10.3109/03005369109079851) (PubMed)] Dual front-end AGC: a slowly varying control signal normally sets the gain, and a fast one acts only on intense transients, then releases. The optimum recovery time of the fast component was about 80–150 ms, and the optimum attack time of the slow component about 150–325 ms. Performance stayed good over a 30 dB range of speech levels.
- [PAPER: Moore & Glasberg 1988, Br J Audiol 22(2):93–104, [DOI](https://doi.org/10.3109/03005368809077803) (PubMed)] Dual front-end AGC with a slow recovery of 5 s (holding average speech output constant) and a fast recovery of 150 ms for transients. The best system also used fast compression in the high band only, giving SRTs 4 dB better than linear amplification.
- [PAPER: Stone, Moore, Alcántara & Glasberg 1999, JASA 106(6):3603–3619, [DOI](https://doi.org/10.1121/1.428213) (PubMed)] Four wearable systems were compared, including fast four-channel compression designed to minimize overshoot and undershoot. The authors conclude it is not necessary to compress fast modulations of the input.
- [PAPER: Blamey 2005, Trends Amplif 9(2):77–98, [DOI](https://doi.org/10.1177/108471380500900203) (PubMed)] ADRO is a deterministic alternative to compression: statistical analysis of each channel's level distribution plus fuzzy-logic rules keep the most informative part of the dynamic range audible and comfortable.
- [PAPER: James et al. 2002, Ear Hear 23(1 Suppl):49S–58S, [DOI](https://doi.org/10.1097/00003446-200202001-00006) (PubMed)] With ADRO, cochlear-implant users' open-set sentence scores in quiet at 50 dB rose by 16%. ADRO was preferred in 59% of listening situations.

### Inferences
- [HYPOTHESIS] A syllable leveler on a dry vocal does not compress target and background together, so the main ASMC mechanism is largely absent. The background that does get co-modulated is whatever is baked into the vocal track: room reverberation, noise floor and headphone or monitor bleed. The leveler should therefore sit before time-based effects, and should limit boost when the nucleus is close to the noise floor.
- [HYPOTHESIS] Holding gain constant inside each syllable keeps the envelope shape within the syllable exactly as it was (EDI is zero after removing the constant gain), and changes only between-syllable contrast. That avoids the within-syllable envelope distortion the hearing-aid literature links to phoneme errors.
- [HYPOTHESIS] Drullman's result (peaks matter more than troughs) suggests correcting mainly by lifting weak nuclei rather than cutting strong peaks deeply. It also suggests never placing gain transitions on the nucleus peak.
- [HYPOTHESIS] Gain transitions placed in valleys change the CVR of the consonants that border a nucleus. Pay particular attention to onsets: give onset consonants the gain of the following nucleus, so that a syllable's CV relation is preserved.
- [HYPOTHESIS] Useful reference time constants: about 10 ms attack and 100 ms release define "fast" in recent studies; 50 ms attack and 3000 ms release define "slow". For a dual front-end design, the fast component's recovery is optimal at 80–150 ms and the slow component's attack at 150–325 ms.

### Gaps
- The full text of Souza (2002, Trends Amplif 6(4):131–165, [DOI](https://doi.org/10.1177/108471380200600402)) could not be fetched, so its formal attack/release definitions for "syllabic" compression and its tabulated CVR and EDI effects are missing.
- No study evaluates "gain constant within a syllable, transitions in valleys" for intelligibility or naturalness.
- No data on how listeners rate the naturalness of syllable leveling for produced music vocals (as opposed to hearing-aid speech) was found.
- Kates (2010) and HASQI/HASPI envelope-fidelity models were not retrieved.

## 4. Temporal integration of loudness for short sounds and the best level measure for a syllable

### Takeaway
Loudness integrates over roughly the first 200 ms. Between 5 ms and 200 ms, equal loudness needs about 10–27 dB of level compensation, with the largest amounts at moderate levels. Syllable nuclei (about 60–120 ms in Italian) therefore fall inside the integration window, so their duration affects their loudness. The Moore–Glasberg time-varying loudness model smooths instantaneous loudness with asymmetric time constants (about 22 ms attack and 50 ms release, derived for short-term loudness), and predicts overall loudness from the maximum of the loudness trace rather than its mean, which is slightly more accurate for speech. Listeners weight the onset portion of a sound more than the rest (primacy). I found no study that directly compares peak, nucleus RMS and short-term loudness as predictors of syllable loudness.

### Cited Findings
- [PAPER: Florentine, Buus & Poulsen 1996, JASA 99(3):1633–1644, [DOI](https://doi.org/10.1121/1.415236) (PubMed)] "Temporal integration" here means the level difference between equally loud 5 ms and 200 ms stimuli. It is about 10–12 dB near threshold, peaks at 18–19 dB at moderate levels (5 ms tone at about 56 dB SPL, 5 ms noise at about 76 dB SPL), and falls to 10 dB for tones and 13 dB for noise near 100 dB SPL.
- [PAPER: Florentine, Buus & Robinson 1998, JASA 104(2):999–1007, [DOI](https://doi.org/10.1121/1.423314) (PubMed)] For 5 versus 200 ms tones in quiet: about 15 dB near threshold, a peak of 27 dB (5 ms tone at about 58 dB SPL), and about 15 dB near 100 dB SPL.
- [PAPER: Buus, Florentine & Poulsen 1997, JASA 101(2):669–680, [DOI](https://doi.org/10.1121/1.417959) (PubMed)] With 2, 10, 50 and 250 ms tones at 5 kHz, integration is largest at moderate levels and grows as the short stimulus gets shorter. Loudness-level JNDs are also largest at moderate levels and do not depend on duration.
- [PAPER: Moore et al. 2016, Trends in Hearing, binaural time-varying loudness model, [PMC5318944](https://pmc.ncbi.nlm.nih.gov/articles/PMC5318944)] Short-term specific loudness is smoothed in 1 ms frames with αa = 0.045 (attack) and αr = 0.02 (release), where α = 1 − exp(−Ti/T) and Ti = 1 ms. Long-term loudness uses αal = 0.01 and αrl = 0.0005. Overall loudness is predicted from the maximum of long-term loudness rather than its mean, which the paper says is slightly more accurate for transients and speech (no numbers given).
- [HYPOTHESIS, derived arithmetic] Inverting α = 1 − exp(−1 ms/T) gives short-term-loudness constants of Ta ≈ 21.7 ms and Tr ≈ 49.5 ms. If the same formula applies to long-term loudness (which the paper does not state), Ta ≈ 99.5 ms and Tr ≈ 2000 ms. This is consistent with the values widely attributed to Glasberg & Moore (2002, JAES 50(5)), which I did not verify against that paper.
- [PAPER: Kochanski et al. 2005, [DOI](https://doi.org/10.1121/1.1923349) (PubMed)] A loudness measure (with duration) predicted syllable prominence much better than F0 in 452 ms syllable-centred windows.
- [PAPER: Oberfeld, Heeren, Rennies & Verhey 2012, PLoS One 7(11):e50184, [DOI](https://doi.org/10.1371/journal.pone.0050184) (PubMed)] In 1,020 ms sounds whose level changed every 100 ms, the first 300 ms weighed more in overall loudness (primacy). The lowest of three noise bands also contributed more. Temporal and spectral weights were independent.
- [PAPER: Oberfeld & Plank 2011, Atten Percept Psychophys 73(1):189–208, [DOI](https://doi.org/10.3758/s13414-010-0011-8) (PubMed)] With a fade-in, the highest weight moves to the first unattenuated segment. Allowing non-uniform temporal weights significantly improves loudness prediction.
- [PAPER: Dittrich & Oberfeld 2009, JASA 126(6):3168–3178, [DOI](https://doi.org/10.1121/1.3238233) (PubMed)] For 900 ms noises built from 100 ms segments, loudness showed primacy but no significant recency. Noises with the same Leq but different modulation depth were judged different in annoyance but not in loudness.
- [PAPER: Ponsot, Susini & Oberfeld 2016, JASA 139(1):406–417, [DOI](https://doi.org/10.1121/1.4939959) (PubMed)] 3 s noises made of 250 ms segments gave U-shaped weights (primacy and recency) in level discrimination, and the weighting differed under magnitude estimation.
- [VENDOR DOC] iZotope RX Leveler detects level as K-weighted RMS — [docs](https://s3.amazonaws.com/izotopedownloads/docs/rx9/en/leveler/index.html). Auphonic's broadcast targets use EBU momentary loudness (0.4 s window) and short-term loudness (3 s window) — [Auphonic blog](https://auphonic.com/blog/2020/12/04/advanced-leveler-broadcast-parameters/).

### Inferences
- [HYPOTHESIS] A nucleus level estimator that tracks perceived loudness should integrate over the nucleus rather than read the sample peak. A practical, cheap choice is the maximum of a short-term-loudness-like trace (asymmetric one-pole smoothing with about 22 ms attack and 50 ms release on K-weighted or ERB-weighted power), taken within the nucleus. This follows the model's use of the maximum for speech.
- [HYPOTHESIS] The EBU 400 ms momentary window is too long for syllables, because it spans about 2 to 3 syllables at a 5 Hz syllable rate. A syllable leveler needs its own roughly 20–50 ms integrators.
- [HYPOTHESIS] Because of primacy, the first 20–40 ms of a nucleus are perceptually important. That is exactly the span a 40 ms lookahead can measure before the nucleus reaches the output, which makes a lookahead mode that is "measured before played" well matched to perception.

### Gaps
- I found no direct experiment that compares peak, nucleus RMS, short-term loudness and the maximum of short-term loudness as predictors of perceived syllable loudness in running speech.
- The ISO 532-3 time constants and the exact Glasberg & Moore (2002) values were not verified against the primary texts.
- Loudness integration for complex, formant-rich vowels (as opposed to tones and noise) was not retrieved.

## 5. Prior art: products that ride vocal level at word or syllable rate

### Takeaway
Commercial "riders" work at word and phrase level with a vocal-activity gate, not at syllable level:
- Waves Vocal Rider is real-time and zero latency, with an idle gain between words.
- iZotope RX Leveler is an offline clip-gain envelope driven by K-weighted RMS, with breath and ess protection.
- Auphonic is an ML-classified, mid-term leveler bound to EBU loudness measures.
- Melodyne's Leveling Macro is offline: it moves each note's gain towards the selection's mean amplitude without letting any note cross it.

None documents nucleus detection, valley-placed transitions or lookahead-based syllable correction.

### Cited Findings
- [VENDOR DOC: Waves Vocal Rider user guide] Vocal Rider rides vocal level towards a target relative to the mix, in real time, with zero latency and no pre-scan. Waves says it adds no colouring, unlike compression. Controls:
  - Target: 0 to −42 dBFS, default −21.
  - Vocal Sensitivity: ±12 dB. It separates vocal from noise floor, spill and ambience, and identifies where words begin and end.
  - Attack: Fast or Slow, default Slow. It affects both detection timing and riding speed.
  - Music Sensitivity: ±12 dB, using a side-chain from the instrumental bus.
  - Range: Min −12 to +11 dB (default −6), Max −11 to +12 dB (default +6). Effective range 1–24 dB (default 12). Rider Fader ±12 dB.
  - Idle Arrow (default 0): the fader value when no vocal is detected, normally mid-range so that gain does not jump drastically between words.
  - Spill (Live versions only): −12 to −48 dBFS, default −48.
  - Automation write and read.
  - No release control, detector measure or algorithm is documented.

  Source: [PDF](https://assets.wavescdn.com/pdf/plugins/vocal-rider.pdf).
- [VENDOR DOC: iZotope RX 9 Leveler] RX Leveler aims at an average RMS target (not always reached exactly), measured as K-weighted RMS, and iZotope says it is not loudness-compliant. Controls and behaviour:
  - Responsiveness sets the RMS integration time, like attack and release. Lower values level more aggressively; higher values smooth phrases rather than syllables. Raise it if coughs get boosted.
  - "Preserve Dynamics" is described as the maximum gain applied.
  - Ess Reduction (inspired by the dbx 902) avoids boosting sibilance.
  - Breath Control detects breaths from their harmonic profile rather than a level threshold, cuts loud breaths and leaves quiet ones.
  - "Optimize for Dialogue/Music" changes noise-floor handling to prevent pumping in pauses.
  - A built-in limiter is always on.
  - The output is an editable clip-gain envelope.

  Source: [docs](https://s3.amazonaws.com/izotopedownloads/docs/rx9/en/leveler/index.html).
- [VENDOR DOC: Auphonic] The Adaptive Leveler evens out level differences between speakers, and between music and speech, within one file. It classifies segments as speech, music or background and does not amplify noise, wind, breaths or silence. It was trained on more than five years of audio, so it uses machine learning and is not deterministic — [singletrack algorithms](https://auphonic.com/help/algorithms/singletrack.html). Parameters:
  - Leveler Strength (0–100%) acts on mid-term differences.
  - Compressor presets act on micro-dynamics such as plosives and laughter.
  - Broadcast Mode targets MaxLRA (in LU), MaxS (3 s window, relative to target) and MaxM (0.4 s window). Examples given: news about 3 LU LRA, talks about 5 LU, Netflix dialogue 7 LU or less, and CBC momentary loudness at most +10 LU above target.

  Source: [Auphonic blog](https://auphonic.com/blog/2020/12/04/advanced-leveler-broadcast-parameters/).
- [VENDOR DOC: Celemony Melodyne 5 studio manual, "The Leveling Macro" and "The Mean Amplitude", pp. 141–143] The macro reduces or removes volume differences between notes; at the extreme no dynamic variation remains. It works as follows:
  - It acts on the selected notes, or on all notes if none are selected.
  - Two converging sliders control it: one raises quiet notes, the other lowers loud notes.
  - Both move notes towards a Mean Amplitude computed from the selection, which cannot be set manually.
  - A note never crosses the mean, so a quiet note can never end up louder than a loud one.
  - Very quiet, very short blobs are deliberately left alone as presumed noise.
  - Manually edited amplitudes are taken as the new starting values.
  - The separate Amplitude Tool edits note volume and the amplitude transitions between notes.

  The process is offline and note-based. Source: [manual PDF](https://helpcenter.celemony.com/M5/pdf/melodyneStudio5/en?env=live); [Amplitude Tool page](https://helpcenter.celemony.com/M5/doc/melodyneStudio5/en/M5tour_ToolAmplitude).

### Inferences
- [HYPOTHESIS] An ORIGINAL syllable leveler can combine documented ideas that no single product combines:
  - nucleus-level, piecewise-constant gain (like Melodyne's per-note gain, but causal or with lookahead);
  - an idle or hold gain in pauses (like Vocal Rider);
  - harmonicity-based breath and sibilance exclusion (like RX);
  - a percentage strength (like Auphonic's Leveler Strength);
  - two-sided, non-crossing convergence towards a running mean (like Melodyne).
- [HYPOTHESIS] Vocal Rider's documented "zero latency" sets a market expectation, so the zero-latency mode must stay usable. Lookahead should be an optional quality mode.

### Gaps
- The Adobe Audition Speech Volume Leveler documentation returned HTTP 403 and was not retrieved.
- iZotope Nectar's "Auto-Level" vocal riding was not researched.
- None of the vendors publish time constants, detector design or tests of how their products perform on syllables (only word or phrase behaviour is implied).

## 6. Objective metrics to validate a syllable leveler, and how to build test material

### Takeaway
Validation should measure four things separately:
1. how much syllable-to-syllable spread is removed (SD of nucleus levels);
2. how much prominence and spectral-emphasis contrast is kept;
3. how faithful the envelope stays within syllables (EDI, CVR, envelope correlation);
4. side effects on modulation and co-modulation (modulation spectrum near 5 Hz, ASMC with bleed or reverb).

Detector accuracy can be scored against TIMIT-style references with match within ±50 ms, insertions, deletions and total error rate.

### Cited Findings
- [PAPER: Fortune, Woodruff & Preves 1994, [DOI](https://doi.org/10.1097/00003446-199402000-00011) (PubMed)] EDI: envelope subtraction quantifies the difference between two envelopes, for example input and processed.
- [PAPER: Jenstad & Souza 2005, [DOI](https://doi.org/10.1044/1092-4388(2005/045)) (PubMed)] EDI and CVR measured per syllable predicted phoneme recognition after compression.
- [PAPER: Stone & Moore 2007, [DOI](https://doi.org/10.1121/1.2434754) (PubMed)] Within-signal modulation correlation, fidelity of envelope shape, and ASMC are defined and computed on dB envelopes.
- [PAPER: Villing et al. 2006] Detection metrics: match rate (candidate within ±50 ms of a reference onset), insertion rate, deletion rate, total error rate, and mean timing error. Their test corpus was TIMIT syllabified with tsylb2 (rates 2 and 3) — [PDF](https://mural.maynoothuniversity.ie/id/eprint/1447/1/TWvilling2006_syllable_d.pdf).
- [PAPER: Wang & Narayanan 2007] Metrics: correlation between estimated and true speech rate, mean and SD of error, and peak-to-syllable mapping (correct, insertion, deletion) on the Switchboard ICSI subset — [PMC2860302](https://pmc.ncbi.nlm.nih.gov/articles/PMC2860302).
- [PAPER: Eriksson et al. 2016] A stress-controlled test design: the same target words recorded as word list, phrase reading and spontaneous speech, with stress level annotated from a pronunciation dictionary. Spectral emphasis is defined as SPL of the full band minus SPL below 1.5×F0 — [PDF](https://www.isca-archive.org/interspeech_2016/eriksson16_interspeech.pdf).
- [PAPER: Holube, Fredelake, Vlaming & Kollmeier 2010, Int J Audiol 49(12):891–903, [DOI](https://doi.org/10.3109/14992027.2010.506889) (PubMed)] The International Speech Test Signal (ISTS) is built from natural multi-language recordings and is mostly unintelligible. It keeps the average speech spectrum, modulation spectrum, F0 variation and comodulation across bands. Device gain is described at percentiles of the speech level distribution (IEC 60118-15).
- [PAPER: Ding et al. 2017, [DOI](https://doi.org/10.1016/j.neubiorev.2017.02.011) (PubMed)] The speech modulation spectrum, peaking near 5 Hz, can serve as a reference for syllable-rate modulation depth.
- [PAPER: Kochanski et al. 2005, [DOI](https://doi.org/10.1121/1.1923349) (PubMed)] Human prominence labels allow a test of whether processing removes prominence information.

### Inferences
- [HYPOTHESIS] Proposed metric set:
  - σ_syl: SD of nucleus levels (maximum of short-term-loudness-like trace, in dB) before and after, with leveling ratio LR = σ_out/σ_in.
  - Prominence retention PR = (mean level of stressed nuclei − mean level of unstressed nuclei)_out divided by the same difference _in.
  - Change in spectral-emphasis contrast between stressed and unstressed nuclei (expected about 0 dB, since a broadband leveler does not alter tilt).
  - Within-nucleus EDI after removing each nucleus's mean gain (expected about 0 in lookahead mode).
  - ΔCVR distribution at onsets.
  - Modulation-spectrum depth at 2–8 Hz.
  - ASMC between the vocal and its own reverb tail or noise floor.
  - "Gain activity inside nuclei": the share of gain variance that occurs inside detected nuclei, which should be low.
- [HYPOTHESIS] Test material:
  1. Synthetic ground truth: natural syllables or CV tokens re-gained by known random offsets (for example uniform ±6 dB per syllable), at 3–8 syllables per second, clean, with noise floors (SNR 20–50 dB) and with reverberation. Score how closely the known offsets are recovered.
  2. Natural speech with phonetic alignments (TIMIT, Switchboard subsets) for detector accuracy.
  3. Italian recordings built on the Eriksson et al. design for stress preservation.
  4. A cappella sung stems for note-level behaviour.
  5. ISTS for level-distribution sanity checks.

### Gaps
- HASQI/HASPI, STOI and PESQ-style quality or intelligibility predictors were not researched.
- No published benchmark or listening-test protocol for "syllable evenness" exists in what I retrieved.
- Licensing for TIMIT and Switchboard (LDC) is not covered here.

## 7. Implications for a deterministic real-time syllable leveler

### Takeaway
Build the leveler as **nucleus-anchored, piecewise-constant gain with valley-scheduled transitions**. It has four parts:
- a causal, band-limited dip-peak-dip detector with voicing verification;
- a short-term-loudness-style nucleus level;
- a partial, two-sided, non-crossing correction towards a slowly tracked reference, applied in the inter-syllable valleys;
- safeguards for noise, breaths, sibilants, fast speech and singing.

In lookahead mode (40 ms or less) the first part of each nucleus is measured before it is played. In zero-latency mode, corrections are necessarily late and must be slew-limited.

### Cited Findings
- Dip-peak-dip nuclei, a 2–4 dB dip, a −25 dB threshold relative to the 0.99 quantile, and voicing required — [de Jong v3 script](https://sites.google.com/view/uhm-o-meter/scripts/syllablenuclei_v3).
- A 500–4000 Hz band with pre-emphasis (Mermelstein) and 10–20 Hz envelope smoothing as the best total-error-rate trade-off — [Villing et al. 2006](https://mural.maynoothuniversity.ie/id/eprint/1447/1/TWvilling2006_syllable_d.pdf).
- Pitch verification is the most valuable component; peaks at least about 130 ms apart; deletions dominate in fast speech — [Wang & Narayanan 2007](https://pmc.ncbi.nlm.nih.gov/articles/PMC2860302).
- Stress lives in duration and high-band emphasis more than in broadband level; Italian unstressed versus primary vowels are 64 versus 116 ms, with about +1.2 dB spectral emphasis — [Sluijter & van Heuven 1996](https://doi.org/10.1121/1.417955); [Eriksson et al. 2016](https://www.isca-archive.org/interspeech_2016/eriksson16_interspeech.pdf).
- Syllabic-rate gain harms intelligibility mainly through co-modulation, while slow and dual front-end AGC preserve it — [Stone & Moore 2003](https://doi.org/10.1121/1.1592160), [2007](https://doi.org/10.1121/1.2434754); [Moore et al. 1991](https://doi.org/10.3109/03005369109079851).
- Short-term-loudness smoothing of about 22 ms attack and 50 ms release (derived), with the maximum used for speech — [Moore et al. 2016](https://pmc.ncbi.nlm.nih.gov/articles/PMC5318944). Primacy in loudness weighting — [Oberfeld et al. 2012](https://doi.org/10.1371/journal.pone.0050184).
- Product precedents: idle gain between words and a ±6 dB default range ([Vocal Rider](https://assets.wavescdn.com/pdf/plugins/vocal-rider.pdf)); non-crossing convergence to the mean and noise blobs left alone ([Melodyne](https://helpcenter.celemony.com/M5/pdf/melodyneStudio5/en?env=live)); harmonicity-based breath detection and sibilance protection ([iZotope RX](https://s3.amazonaws.com/izotopedownloads/docs/rx9/en/leveler/index.html)); a percentage strength ([Auphonic](https://auphonic.com/blog/2020/12/04/advanced-leveler-broadcast-parameters/)).
- Singing: about +6 dB per octave of F0 and +6–9 dB per doubling of lung pressure — [Titze 2013](https://www.vocology.utah.edu/_resources/documents/a_short_tutorial_on_sl_titze.pdf).

### Inferences
All items below are [HYPOTHESIS]: design proposals with suggested starting values to tune and test.

**A. Detection features (causal; delay can be absorbed by lookahead)**
1. **Detection band:** first-order pre-emphasis, then a 500–4000 Hz band-pass, squared, then a 2nd-order low-pass at f_env = 12–16 Hz, giving E_dB[n]. Group delay is about 14–19 ms; in lookahead mode, delay the audio path to compensate.
2. **Loudness path for nucleus level:** a K-weighting pre-filter (or 2–4 ERB-spaced bands), power, then asymmetric one-pole smoothing (τ_a ≈ 22 ms, τ_r ≈ 50 ms), giving L_STL[n] in dB. The nucleus level is P_k = max of L_STL over the nucleus. In lookahead mode, use the maximum over the first min(L, nucleus length) ms to reflect primacy.
3. **Voicing:** normalized autocorrelation (or YIN) over 25–40 ms windows every 2–5 ms, giving periodicity v[n] in [0, 1]. A peak counts as a nucleus only if v exceeds θ_v (start near 0.25–0.45, by analogy with Praat's 0.25 voicing threshold, which uses a different scale).
4. **Relative gate:** keep a running 99th percentile Q99 of frame levels over the last 10–30 s (histogram with decay). Ignore peaks below Q99 − 25 dB and treat that region as pause.
5. **Peak logic:** onset is armed when E_dB rises at least D_dip above the running valley minimum (default 3 dB, range 2–4). The nucleus is confirmed when E_dB falls D_dip below its running maximum, or when it reaches a maximum length (for example 250 ms speech, unlimited "note mode" for singing). Enforce a minimum spacing T_min (default 100 ms, about 10 syllables per second; Wang used about 130 ms). Optionally predict the next nucleus from the recent inter-nucleus interval (rhythm prior, after Zhang & Glass) so that weaker onsets are accepted inside the expected window.
6. **Spectral-emphasis tracker:** E_hi − E_full over the nucleus, where E_hi is the level above about 1.5×F0 or above 500 Hz. Use it to keep stress information and to let a "tilt-aware" option add a small high-shelf boost on lifted syllables.

**B. Gain law (per nucleus k)**
1. **Reference:** R = a running median (or trimmed mean) of the last N voiced nucleus levels (N = 8–16, or a 2–5 s horizon). This makes the stage relative. Slower changes, such as microphone distance or phrase dynamics, belong to the slower leveler stage that runs before this one. Compute syllable deviations on that stage's output to avoid double correction.
2. **Deviation and deadband:** Δ_k = P_k − R. Apply a natural-spread deadband S (default 1.5 dB, range 0–6) to keep prominence and intrinsic vowel differences.
3. **Two-sided strength:**
   - when Δ_k < −S (weak syllable): g_k = α_up·(|Δ_k| − S);
   - when Δ_k > +S (strong syllable): g_k = −α_down·(Δ_k − S).

   α_up and α_down range over 0–100% (Melodyne-style converging controls; Auphonic-style strength). Apply a **non-crossing** clamp |g_k| ≤ |Δ_k|.
4. **Range clamp:** g_k is held within [G_min, G_max], defaulting to [−6, +6] dB and settable to ±12 dB (Vocal Rider defaults and range).
5. **Confidence weighting:** g_k ← c_k·g_k, where c_k ∈ [0, 1] combines dip depth, voicing, SNR above the noise floor and duration plausibility.
6. **Gain trajectory:** hold g_k constant over the nucleus and over its onset consonants (onset principle). Place transitions g_{k−1} → g_k in the valley between nuclei, starting at the valley minimum. Use a raised-cosine ramp of length min(valley length, L, T_ramp,max ≈ 30 ms), with a minimum of about 3–5 ms to avoid clicks or modulation sidebands.
7. **Zero-latency mode:** P_k is unknown at onset. Estimate it from the first 5–15 ms plus the onset-rise slope and a prior from recent nuclei. Apply a provisional gain at onset, then refine with a slew limit (for example 1 dB per 10 ms) and freeze the gain once the peak is confirmed. Accept, and expose in the GUI, the trade-off that this causes some gain movement inside nuclei.
8. **Pauses and unvoiced stretches:** hold the last gain, or glide towards an "idle" gain (default 0 dB, Vocal Rider-style) with τ ≈ 300–1000 ms. Never apply positive gain to segments classified as unvoiced or breath.

**C. Safeguards**
- **SNR guard:** g_k ≤ (P_k − N̂) − M_snr, where N̂ is a running 5th–10th percentile frame level and M_snr ≈ 15–20 dB. This avoids lifting noise and room tone into syllables. It follows Melodyne and Auphonic, which leave short quiet events and noise unamplified.
- **Breath and sibilance:** a frame is breath-like if it is unvoiced, has a high spectral centroid or zero-crossing rate, and lacks harmonic structure. Its boost is set to 0 and an optional cut is allowed (as in RX Breath Control). Cap the sibilance gain so no "S" is boosted (as in RX Ess Reduction).
- **Fast speech:** if nuclei come faster than T_min, or c_k is low over a window, crossfade to a slower RMS rider whose responsiveness is set to phrase rate (iZotope's documented use of higher responsiveness for phrases).
- **Reverberant input:** use rise-from-valley gating (reverb tails do not show a fresh rise) and place the processor before reverb and delay. Document that gain steps modulate any reverb already in the recording.
- **Peak safety:** follow with a fast peak limiter, or a dual front-end style fast transient component with 80–150 ms recovery.
- **Singing mode:** allow long nuclei (notes); make R follow phrase dynamics (longer N); add an optional pitch-coupling discount κ·6 dB/octave relative to the phrase's median F0 (κ from 0 to 1) so high notes are not systematically pulled down; keep the deadband larger by default.
- **Prominence keep:** a user control that maps to S and to α_down specifically, so that stressed syllables keep part of their excess. Duration and spectral cues are untouched anyway.
- **Latency reporting:** in lookahead mode report exactly L samples via the JUCE latency API; 0 in zero-latency mode. Lookahead covers detector delay plus nucleus pre-measurement.

**D. Validation metrics and acceptance tests**
- **Leveling:** σ_syl reduction ratio LR = σ_out/σ_in on synthetic per-syllable offsets. Expected LR ≈ 1 − α outside the deadband. Also report recovery error of the known offsets in dB.
- **Prominence:** PR (stressed-minus-unstressed nucleus-level contrast, out/in) on Italian stress-annotated material. Spectral-emphasis contrast should change by about 0 dB.
- **Envelope fidelity:** within-nucleus EDI after removing each nucleus's mean gain (about 0 in lookahead mode; report it for zero-latency mode). ΔCVR distribution at onsets. Modulation depth at 2–8 Hz.
- **Side effects:** ASMC between the processed vocal and its noise floor or reverb tail (Stone & Moore). Gain activity inside nuclei. Count of boosts applied to unvoiced frames (target 0).
- **Detector:** match within ±50 ms, insertions, deletions, total error rate and mean timing error against aligned corpora. Speech-rate correlation against references.
- **Robustness grid:** syllable rate 3–8 per second; SNR 20–50 dB; reverberation; speech versus singing; Italian versus English.

### Gaps
- None of the parameter defaults above (deadband, strength, ramp lengths, voicing threshold, reference horizon) has been validated in the literature for this purpose. All need listening tests and the objective grid.
- Natural syllable-to-syllable spread in broadband level (as opposed to spectral emphasis or duration) and the perceptual "unevenness" threshold remain unmeasured in my sources. The deadband S is a guess to be tuned.
- How a broadband syllable gain interacts perceptually with stress cues (sounding louder but "soft") is untested. The tilt-aware option is a hypothesis.
- How causal detector performance degrades under reverberation and music bleed is unknown and must be measured on project test material.

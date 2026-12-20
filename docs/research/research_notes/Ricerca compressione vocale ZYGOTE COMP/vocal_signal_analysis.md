# Vocal Signal Analysis for Dynamics Processing: Acoustic Signatures of Voice Events and Deterministic Real-Time Detection

Research notes for ZYGOTE COMP (original real-time vocal dynamics processor). Compiled 2026-12-20.

Claim labels: **[ESTABLISHED]** textbook-level or consensus knowledge; **[PAPER: x]** peer-reviewed or conference source; **[VENDOR DOC]** manufacturer documentation or public patent text; **[HYPOTHESIS]** design inference of these notes, untested; **[LORE]** practitioner rule of thumb with no measurement behind it. "Unverified" marks a figure that could not be confirmed against a primary or reliable secondary source in this pass.

Source access: these primary texts were read in full: Bello et al. 2005, Dixon 2006, Shiota et al. 2015, Trouvain et al. 2020, Werner et al. 2023, Moattar & Homayounpour 2009, plus Koenig et al. 2013, Souza 2002 (partial), Coupé et al. 2019, and the vendor pages cited. Others were seen only as abstracts, search snippets or secondary citations, and the bullet says so.

---

## 1. Sibilant fricatives: spectral and temporal signatures, speaker-group differences, level, and de-essing approaches

### Takeaway
Sibilants (/s z ʃ ʒ/) differ from non-sibilants (/f v θ ð/) by a well-defined, peaked high-frequency spectrum and higher amplitude. In adults, /s/ has its lowest major peak around 3.5–5 kHz and most of its energy above 4 kHz. /ʃ/ sits lower and is less peaked. Peak location moves by more than 1 kHz between speaker groups (sex, age) and with lip rounding, so a fixed detection band is always a compromise. Choosing wide-band or split-band de-essing trades naturalness on solo vocals against selectivity on dense material. For that choice I found vendor guidance only, no independent measurements.

### Cited Findings
**Spectral signatures**
- [PAPER: Jongman, Wayland & Wong 2000, JASA 108(3):1252–1263] The study measured static cues for the eight English fricatives: spectral peak location, four spectral moments, noise duration, normalized amplitude and F2 onset. Spectral peak location, spectral moments, and both normalized and relative amplitude distinguished all four places of articulation (labiodental, interdental, alveolar, palato-alveolar). Seen at abstract level only; the full text was paywalled (HTTP 403). — [DOI 10.1121/1.1288413](https://doi.org/10.1121/1.1288413)
- [PAPER: Jesus & Shadle 2002, J. Phonetics, citing Jongman et al. 2000] The Jongman corpus had 20 American English speakers in six vowel contexts. Spectral skewness differed significantly by place for all four places. Seen via search snippet. — [Jesus & Shadle 2002](https://eprints.soton.ac.uk/257745/1/JPhon02.pdf)
- [PAPER, secondary: Adam, *Linguistik Online*, summarizing Jongman et al. 2000] Jongman et al.'s fricative spectral peaks "fell between 3820 Hz and 7733 Hz". The secondary source files this range under /s/. It is more plausibly the span across all four places, but **which peak belongs to which place is unverified**. — [Adam, Linguistik Online](https://bop.unibe.ch/linguistik-online/article/download/286/405?inline=1)
- [PAPER: Koenig, Shadle, Preston & Mooshammer 2013, JSLHR 56(4):1175–1189] Literature summary: adult /s/ has its lowest-frequency spectral peaks between 3.5 and 5 kHz, with most energy above 4 kHz. — [PMC4457315](https://pmc.ncbi.nlm.nih.gov/articles/PMC4457315)
- [PAPER: Koenig et al. 2013, summarizing Jongman et al. 2000 qualitatively] Kurtosis was high (peaked spectrum) for /s z/ and /f v/ and lower (flatter) for /ʃ ʒ/ and /θ ð/. Across many studies, /s/ has a higher first spectral moment (M1, the centroid) than /ʃ/. — [PMC4457315](https://pmc.ncbi.nlm.nih.gov/articles/PMC4457315)
- [PAPER: Koenig et al. 2013] Spectral contrast inside the fricative (mid-frequency peak amplitude minus low-frequency minimum, "AmpDM–LMin") at mid-/s/ is 27–30 dB in adolescents and 28–45 dB in adults (citing Shadle 2012). Adult sibilants span 20–45 dB (citing Shadle 1985). — [PMC4457315](https://pmc.ncbi.nlm.nih.gov/articles/PMC4457315)
- [PAPER: Jongman, Wayland & Wong 1998 working paper, Zenodo record description] Spectral peak location, noise duration and noise amplitude each separated sibilants from non-sibilants, and a noise-amplitude measure distinguished all four places. — [Zenodo 3733338](https://zenodo.org/records/3733338)
- [PAPER, secondary: Adam] /f/ and /θ/ are described as having flat spectra (citing Hughes & Halle 1956; Stevens 1960; Johnson 1997). The same text also attributes a 3500–5000 Hz range and a 2500–3500 Hz range "to /s/". This probably conflates /s/ with /ʃ/ (Behrens & Blumstein 1988 is commonly cited for these ranges); **unverified**. — [Adam, Linguistik Online](https://bop.unibe.ch/linguistik-online/article/download/286/405?inline=1)

**Speaker-group differences**
- [PAPER: Koenig et al. 2013, adolescents aged 10–15, n = 12] Mid-frequency spectral peak (FreqM) of /s/ at the fricative midpoint, mean (SD):

  | Group | Non-labial context | Labial context |
  |---|---|---|
  | Girls | 6320 Hz (633) | 5742 Hz (888) |
  | Boys | 4843 Hz (771) | 4401 Hz (718) |

  Spectral mean M1, same layout: girls 7643 Hz (890) and 7306 Hz (867); boys 5985 Hz (781) and 5605 Hz (857). — [PMC4457315](https://pmc.ncbi.nlm.nih.gov/articles/PMC4457315)
- [VENDOR DOC: Universal Audio] Female "ess" and "shh" sounds vary more in frequency than male ones. — [UAD Precision De-Esser manual](https://help.uaudio.com/hc/en-us/articles/33536699791892-Precision-De-Esser-Manual)

**Practitioner frequency ranges for sibilance**
- [VENDOR DOC: Apple Logic Pro support] Sibilance in female voices occurs at 5–8 kHz and in male voices at 3–6 kHz. — [Apple support 102006](https://support.apple.com/en-vn/102006)
- [LORE: Wikipedia "De-esser"] Male sibilance 3–6 kHz, female 6–8 kHz. — [Wikipedia](https://en.wikipedia.org/wiki/De-esser)
- [VENDOR DOC: Softube] Sibilance is "often found between 4 kHz and 10 kHz"; adjust per voice. — [Softube De-esser manual](https://www.softube.com/user-manuals/deesser)
- [LORE: Sound On Sound] Most sibilant energy lies in the 3–6 kHz region; female esses tend to sit higher than male ones. — [SOS, Managing sibilance](https://www.soundonsound.com/techniques/managing-sibilance)

**Level relative to vowels**
- No source with a dB value for sibilant level relative to vowels could be retrieved; see Gaps. For a related voiceless noise, aspiration of voiceless stops measured 7–13 dB below the surrounding speech (Trouvain et al. 2020; see §4).

**De-essing approaches and documented trade-offs**
- [VENDOR DOC: FabFilter Pro-DS] **Wide Band** mode lowers overall gain when sibilance is detected. **Split Band** attenuates only the high frequencies, with the split frequency set automatically by the detection high-pass sidechain filter. Detection high-pass and low-pass filters are adjustable. There is a "Single Vocal" detection algorithm, and an "Allround" mode with a custom sidechain filter path for full mixes and HF limiting. FabFilter's advice: Wide Band often works on single vocals, Split Band is often best for full mixes or complex audio. Latency is zero with look-ahead off, Wide Band and no oversampling; Split Band adds a small latency on top of look-ahead. — [Pro-DS advanced controls](https://www.fabfilter.com/help/pro-ds/using/advancedcontrols); [Pro-DS help](https://www.fabfilter.com/help/pro-ds)
- [VENDOR DOC: patent US 5583969] A speech processor emphasizes consonants by enhancing the contrast in the ratio of short-term average amplitude of higher- to lower-frequency components. This is a relative band-level detector, the same idea as "relative-level" sibilance detection. — [US 5583969](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/5583969)
- [VENDOR DOC: Neumann] Reflections between a pop screen and the capsule can cause comb filtering "especially on sibilants", so the screen should be angled slightly. This matters because a de-esser cannot remove a comb-filter coloration. — [Neumann, protecting against pops](https://www.neumann.com/en-be/knowledge-base/neumann-im-homestudio/homestudio-academy/how-to-protect-your-microphone-against-pops)

### Inferences
- [HYPOTHESIS] From Koenig's table, adolescent girls' /s/ sits about 1.3–1.5 kHz above boys' on FreqM and about 1.7 kHz above on M1. Lip-rounded contexts lower it by about 0.4–0.6 kHz. Within-group SDs are 0.6–0.9 kHz. So any fixed sibilance band will be mis-centred for a large share of voices. The detector's centre frequency should adapt to each voice, for example by tracking the HF peak during frames already classified as sibilant.
- [HYPOTHESIS] The practitioner ranges (male 3–6 kHz, female 5–8 kHz) broadly agree with the speech-science data but are not measurement-backed. Use them as default starting points, not as detection rules.
- [HYPOTHESIS] Non-sibilants /f θ/ have flat, weak spectra and should not trigger sibilance reduction. Spectral peakedness (peak-to-trough contrast of 20–45 dB in adult sibilants) is the discriminating cue, not HF energy alone.
- [HYPOTHESIS] /ʃ/ is lower and less peaked than /s/, so a detector tuned for /s/ will under-detect /ʃ/. Whether /ʃ/ is a target has to be decided explicitly.
- [HYPOTHESIS] Wide-band reduction ducks the whole voice, including the tail of the adjacent vowel. Split-band reduction leaves the vocal body intact. This is the mechanism behind the vendor advice; it has not been measured perceptually.

### Gaps
- Jongman et al. (2000) per-fricative means (peak Hz, durations, amplitudes): the JASA full text and the CORE/KU copies returned 403, and the Zenodo working paper is a scanned image with no text layer (no OCR tool was available).
- Sibilant level relative to vowels in dB: Behrens & Blumstein (1988) and Fletcher's relative phonetic powers could not be retrieved.
- Fricative noise durations: not retrieved.
- No independent, non-vendor measurement comparing wide-band, split-band and dynamic-EQ de-essing.
- "Relative" vs "absolute" threshold modes in commercial de-essers: no vendor documentation retrieved.

---

## 2. Microphone plosive pops: mechanism, signature, dependence on placement, separation from legitimate low-frequency voice content, published methods

### Takeaway
A pop happens when the airflow burst of a plosive (/p b/) or a strong breath strikes the diaphragm. It shows up as a sudden, irregular, high-energy event at very low frequency. The one published single-channel detector uses energy below 40 Hz and reports events lasting 20–100 ms. Pops are worst with close, on-axis, pressure-gradient microphones used without a pop screen. Legitimate low-frequency voice energy is harmonic (speaking F0 averages start around 78 Hz for low male voices). Proximity effect can boost it by tens of dB, but it keeps the periodic structure of the voice, and that periodicity is the main cue for telling it apart from a pop. Detection performance depends strongly on the microphone.

### Cited Findings
**Mechanism**
- [VENDOR DOC: Neumann] Pops happen when plosives such as P and B "release a small blast of air" that hits the membrane at close distance. A low cut can make mild pops less audible, but heavy pops distort the whole signal and are often "impossible to fix in the mix". — [Neumann](https://www.neumann.com/en-be/knowledge-base/neumann-im-homestudio/homestudio-academy/how-to-protect-your-microphone-against-pops)
- [PAPER: Shiota et al. 2015, Interspeech] Pop noise is the distortion that occurs when human breath reaches a microphone, and loudspeakers reproduce it poorly. — [Shiota et al. 2015](https://www.isca-archive.org/interspeech_2015/shiota15_interspeech.pdf)
- [VENDOR DOC: iZotope RX 9 De-plosive] The burst of air pressure strikes the diaphragm and causes a sudden rise in amplitude. Plosives "typically manifest between 20Hz to 300Hz" and occasionally reach 500 Hz. The module "attempts to detect plosives between 20 to 80 Hz" and should run before any high-pass filter, because detection may fail on high-passed material. It aims to preserve F0 and harmonics. — [iZotope RX 9 De-plosive](https://s3.amazonaws.com/izotopedownloads/docs/rx9/en/de-plosive/index.html)
- [VENDOR DOC: patent US 7979487, Meyer, Elko & Backer, assigned to Sennheiser] Pop noise is an unwanted artifact and can also distort the microphone's directional pattern. — [US 7979487](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/7979487)

**Spectral and temporal signature, detection**
- [PAPER: Shiota et al. 2015] In single-channel signals, pops appear as "sudden irregular modulations of strong energy" with durations "typically ranging between 20 and 100 msec". Compared with a pop-filtered recording, they show high energy at very low frequency. The detector computes LFnrg, the mean of the Fourier bins in [0, LFmax], with LFmax = 40 Hz and about 10 Hz frequency resolution. LFmax is set below the expected pitch so that harmonic content is excluded. Hop size is N/8. Events are maxima larger than 3× the standard deviation, at least 1.5 N apart. A second, two-channel method subtracts the spectrum of a pop-screened microphone from an unscreened one. Recording: 48 kHz, 16-bit, three microphone types. — [Shiota et al. 2015](https://www.isca-archive.org/interspeech_2015/shiota15_interspeech.pdf)
- [PAPER: Shiota et al. 2015, Table 1; column mapping inferred from the paper's text] Equal error rates for telling live from synthetic speech by pop detection:

  | Method | Voice-recorder mic | Camcorder mic | Headset |
  |---|---|---|---|
  | Single-channel | 4.73% | 36.06% | 3.95% |
  | Two-channel | 29.11% | 45.52% | 5.88% |

  — [Shiota et al. 2015](https://www.isca-archive.org/interspeech_2015/shiota15_interspeech.pdf)
- [PAPER: Mochizuki, Shiota & Kiya 2018, Odyssey] Earlier pop-noise detectors depend on the microphone type and on the phrase spoken. Seen via abstract and search snippet. — [DOI 10.21437/Odyssey.2018-33](https://doi.org/10.21437/Odyssey.2018-33)

**Distance, angle, pop filter, polar pattern**
- [VENDOR DOC: Neumann] Mount a pop screen at least 10 cm (4 in) from the mic. Fabric or metal pop screens are far more effective than foam windscreens, which also reduce treble. Without a screen, place the mic top-down at about eye level, angled toward the mouth. — [Neumann](https://www.neumann.com/en-be/knowledge-base/neumann-im-homestudio/homestudio-academy/how-to-protect-your-microphone-against-pops)
- [VENDOR DOC: DPA] Omnidirectional mics are less sensitive to pops than directional ones. A close-up test at 3 cm exposes a directional mic's pop sensitivity even with a pop screen. — [DPA mic-testing white paper](https://www.fast-and-wide.com/images/stories/White_papers/testing%20_mics.pdf)
- [VENDOR DOC: DPA FAQ] Like any pressure-gradient mic, the DPA 4080 suffers from handling, pop and breath noise. — [DPA FAQ](https://www.dpamicrophones.com/mic-university/microphone-technology-faq)
- [LORE: The Broadcast Bridge] Use a pop filter and place the mic off-axis; 100 Hz is a starting point for a low-cut to remove a pop. — [Broadcast Bridge](https://thebroadcastbridge.com/content/entry/10570/getting-rid-of-plosives-in-your-audio)

**Proximity effect (legitimate low-frequency boost)**
- [VENDOR DOC: DPA Mic University] Proximity effect exists only in gradient (directional) microphones, not in pressure (omni) microphones. A gradient mic shows it within about 1 m of a point source. The front-to-rear inlet spacing is about 1–2 cm. For a cardioid the proximity-neutral angle is 90°. — [DPA, source-dependent proximity effect](https://www.dpamicrophones.com/mic-university/source-dependent-proximity-effect-in-microphones)
- [ESTABLISHED, Sound On Sound explainer] In theory a figure-8 mic at 5 cm from an ideal point source is boosted "by more than 20dB at 100Hz". A cardioid's proximity effect is about half that of a figure-8. Singing across the mic rather than into it reduces it. — [SOS, Proximity effect](https://www.soundonsound.com/techniques/proximity-effect)

**Fundamental frequency of speech (the legitimate harmonic low end)**
- [PAPER: Leung et al. 2022, via the Sydney Voice Lab reference sheet] Average speaking F0 norms are 115 Hz (SD 21) for men and 199 Hz (SD 28) for women. — [Sydney Voice Lab norms](https://www.sydney.edu.au/content/dam/corporate/documents/faculty-of-medicine-and-health/research/research-centres/sydney-voice-lab/acoustic-analysis-normative-data-reference-sheet-20250416_v4.0-sydney-voice-lab.pdf.coredownload.pdf)
- [PAPER: population study, ages 40–79, n = 2,472] Conversational F0 means were 111.9 Hz for men and 168.5 Hz for women. The female values were 6–7 semitones lower than earlier reports. — [PubMed 27370073](https://pubmed.ncbi.nlm.nih.gov/27370073)
- [PAPER: PMC8478519, 154 adults] Individual average F0 spanned about 78–182 Hz for men and 126–307 Hz for women. — [PMC8478519](https://pmc.ncbi.nlm.nih.gov/articles/PMC8478519)

**Published detection and suppression methods**
- [VENDOR DOC: patent US 7979487; WASPAA 2007 demo "Electronic Pop Protection for Microphones", Backer, Elko & Meyer] A two-microphone design: a DSP compares a control microphone with the main microphone and suppresses pop noise when the measured ratio exceeds a maximum threshold. The demo showed the algorithm running in real time. — [US 7979487](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/7979487); [WASPAA 2007 demo program](https://waspaa.com/waspaa07/DemoSessionProgram.pdf)
- [VENDOR DOC: patent US 10117020] When a plosive event is detected in a MEMS microphone front end, the pole frequency of a high-pass filter is raised temporarily and then returned in steps. — [US 10117020](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/10117020)
- [VENDOR DOC: patent US 6240381] Detects plosive bursts and the onset of voicing, which the patent notes are hard to separate with typical detectors. — [US 6240381](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/6240381)
- [VENDOR DOC: patent US 4589136] A circuit that suppresses amplitude peaks caused by stop consonants in an electroacoustic transmission system. — [US 4589136](https://patents.justia.com/patent/4589136)

### Inferences
- [HYPOTHESIS] **Detection band and suppression band should differ.** Shiota's 40 Hz limit sits below even low individual male speaking averages (about 78 Hz). iZotope's 20–300 Hz "manifestation" band overlaps the F0 of essentially every voice. So: detect on energy below roughly 40–60 Hz (or below a tracked F0), and during the event suppress up to a higher, user-limited frequency.
- [HYPOTHESIS] Proximity effect can add tens of dB of low end to voiced speech (more than 20 dB at 100 Hz at 5 cm for a figure-8, about half for a cardioid). Absolute LF-level thresholds will therefore false-trigger on close-miked low voices. Ratios of sub-F0 to harmonic energy, aperiodicity, and a sudden onset are more robust cues.
- [HYPOTHESIS] Pops should not drive a full-band compressor's detector. If they do, they leave gain-reduction "holes" on the vowel that follows. Handle them in a dedicated LF path (a transient high-pass or LF dynamic band, like the HPF-pole shift in US 10117020) and mask them out of the main detector.
- [HYPOTHESIS] Reported detection reliability varies with the microphone (single-channel EER 3.95–36%). The UI should expose sensitivity, show detections visually, and never present pop detection as universal.

### Gaps
- No measurements were retrieved of pop SPL or airflow velocity against distance and angle, nor attenuation curves for pop screens.
- The WASPAA 2007 paper itself was not retrieved, and there is no peer-reviewed description of commercial de-plosive algorithms beyond vendor documentation.
- Singing F0 ranges (lowest sung notes) were not sourced in this pass.
- On material that was already high-passed, the LF cue is gone (iZotope). No published alternative detector was found.

---

## 3. Articulation and onset detection: features, performance, false positives, safeguards

### Takeaway
Half-wave-rectified spectral flux is the simplest onset detector. On a large piano set its performance is statistically indistinguishable from complex-domain methods (F about 0.96), and it has the best timing accuracy. High-frequency content (HFC) favours noisy, percussive onsets, which resemble consonant bursts. It misses soft, low-pitched onsets and can be masked by continuous HF content such as cymbals. Every amplitude-based detector degrades with vibrato or tremolo, so adaptive (median-based) peak-picking is essential. All of these numbers are music-onset benchmarks; no speech-specific benchmark was found.

### Cited Findings
- [PAPER: Bello, Daudet, Abdallah, Duxbury, Davies & Sandler 2005, IEEE TSAP 13(5):1035–1047] The tutorial separates attack, transient and onset. It assumes the ear cannot distinguish two transients less than 10 ms apart. HFC (Masri) weights spectral energy in proportion to frequency. It "produces sharp peaks during attack transients" and works best on percussive onsets, whose transients are well modelled as bursts of white noise. Spectral difference (spectral flux) is a distance between successive magnitude spectra; Duxbury et al. use the half-wave-rectified difference. Phase deviation and the complex-domain method combine magnitude with phase prediction (complex domain: Bello et al. 2004, IEEE SPL 11(6):553–556). — [Bello et al. 2005](https://www.cs.bu.edu/fac/snyder/cs583/Literature%20and%20Resources/bello_onset_tutorial.pdf)
- [PAPER: Bello et al. 2005] Weaknesses by method:
  - Temporal (amplitude) methods work only for highly percussive events in simple sounds. Their robustness decreases with amplitude modulation (vibrato, tremolo) or overlapping sounds, even after band-splitting.
  - HFC is less robust for low-pitched and non-percussive onsets. Continuous HF content, such as open cymbals in a pop recording, can mask even broadband onsets.
  - Magnitude-only spectral difference misses events without a strong energy increase: low notes, transitions between harmonically related notes, bowed onsets.
  - Phase methods catch tonal changes regardless of intensity but suffer from noisy low-energy components and from the phase distortions of produced commercial recordings.

  — [Bello et al. 2005](https://www.cs.bu.edu/fac/snyder/cs583/Literature%20and%20Resources/bello_onset_tutorial.pdf)
- [PAPER: Bello et al. 2005] Peak-picking. Detection-function peaks are masked by noise and by "other aspects of the signal not specifically to do with onsets, such as vibrato". The paper's pipeline normalizes the function, low-pass filters it, subtracts an adaptive moving-median threshold, and counts local maxima above zero. — [Bello et al. 2005](https://www.cs.bu.edu/fac/snyder/cs583/Literature%20and%20Resources/bello_onset_tutorial.pdf)
- [PAPER: Bello et al. 2005] Results and guidelines:
  - Optimal points on the whole database (true positives / false positives): negative log-likelihood 90.6% / 4.7%; HFC 90% / 7%; spectral difference 83.0% / 4.1%; phase deviation 81.8% / 5.6%; wavelet regularity modulus 79.9% / 8.3%.
  - HFC reaches 95% true positives at 10% false positives, but detection drops when false positives are pushed below 5%.
  - Sharp-peaked functions localize well but can produce peaks where there is no onset. Functions that span several frames are smoother and produce fewer spurious peaks, at the cost of timing precision.
  - Phase deviation does poorly on complex mixtures, "affected by phase distortions and the artifacts introduced by speech utterances".
  - Guidelines: complex-domain spectral difference is a good general choice at a slight cost in complexity; pick the least complex method that meets the requirement; combining cues is the most promising direction.

  — [Bello et al. 2005](https://www.cs.bu.edu/fac/snyder/cs583/Literature%20and%20Resources/bello_onset_tutorial.pdf)
- [PAPER: Dixon 2006, DAFx, "Onset Detection Revisited"] STFT with a Hamming window of N = 2048 (46 ms at 44.1 kHz) and hop 441 (10 ms), giving a 100 Hz frame rate. Spectral flux sums only magnitude increases (half-wave rectified). Weighted phase deviation weights each bin by its magnitude, which fixes plain phase deviation's sensitivity to low-energy bins. The rectified complex domain keeps only increases, so onsets are separated from offsets. Peak-picking: a local-maximum window w = 3; the local mean is taken over a range m = 3 times longer before the peak; the peak must exceed that mean by a threshold δ; an extra adaptive threshold function g(n) helped only marginally. Detections count as correct within 50 ms. — [Dixon 2006](https://webspace.eecs.qmul.ac.uk/simond/pub/2006/dafx.pdf)
- [PAPER: Dixon 2006] Results on 106,054 piano onsets (column mapping inferred from the paper's text):

  | Function | F-measure | Mean absolute timing error |
  |---|---|---|
  | Spectral flux (SF) | 0.964 ± 0.017 | 8.8 ms |
  | Phase deviation (PD) | 0.677 ± 0.044 | 19.5 ms |
  | Weighted phase deviation (WPD) | 0.912 ± 0.028 | 9.6 ms |
  | Normalized WPD (NWPD) | 0.944 ± 0.021 | 10.3 ms |
  | Complex domain (CD) | 0.966 ± 0.015 | 12.8 ms |
  | Rectified complex domain (RCD) | 0.955 ± 0.018 | 9.3 ms |

  The differences among the best methods are not significant, so simplicity, speed and timing accuracy decide, and all three favour SF. Results proved unstable to small implementation details, and they are optimistic because parameters were tuned on the ground truth. — [Dixon 2006](https://webspace.eecs.qmul.ac.uk/simond/pub/2006/dafx.pdf)
- [PAPER: Vos & Rasch 1981, cited in Dixon 2006] The perceptual onset of a tone occurs when it reaches about 6–15 dB below its maximum. — [Dixon 2006](https://webspace.eecs.qmul.ac.uk/simond/pub/2006/dafx.pdf)
- [PAPER: Trouvain, Werner & Möbius 2020] Aspiration phases of voiceless stops have centres of gravity above 2 kHz. They are short: means of 44–81 ms across four corpora, and they "rarely exceed 60 ms" in the authors' preliminary read-speech observations (those two statements are in mild tension). Their intensity is 7–13 dB below the surrounding speech. — [Trouvain et al. 2020](https://www.coli.uni-saarland.de/~moebius/documents/trouvain_etal_sp2020.pdf)
- [PAPER: Lester-Smith, Derrick & Larson, J. Voice, citing Prame 1994; Ramig & Shipp 1987; Seidner 1995; Shipp et al. 1980; Sundberg 1995] In classically trained singers, F0 vibrato runs at 5–7 Hz with an extent of 6–8%, and **intensity modulation runs at about 5–10 Hz with an extent of 23–38%**. Their own pilot measured lower intensity extents (4.3–5.2%), which they attribute to a different extent formula, and intensity-modulation rates of 6.4 Hz (neck sensor) and 8.4 Hz (microphone). — [PMC8995401](https://pmc.ncbi.nlm.nih.gov/articles/PMC8995401)
- [VENDOR DOC: patent US 6240381] Typical detectors find plosive bursts and voicing onsets hard to tell apart. — [US 6240381](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/6240381)
- [PAPER: Moattar & Homayounpour 2009] Short-term energy and zero-crossing rate are widely used because they are simple, but environmental noise degrades them easily. — [Moattar & Homayounpour 2009](https://new.eurasip.org/Proceedings/Eusipco/Eusipco2009/contents/papers/1569192958.pdf)
- [ESTABLISHED] Definitions:
  - Zero-crossing rate: sign changes per unit time. It is high for aperiodic HF noise such as fricatives and low for voiced sounds.
  - Spectral centroid: magnitude-weighted mean frequency.
  - Spectral tilt: slope of the log spectrum.
  - Band-energy ratio: energy in one band divided by energy in another.

  G.729 Annex B uses ZCR as one of its four VAD features (§5). One patent family argues that the standard's ZCR computation ignores zero-valued samples and can misread tones. — [MathWorks G.729 VAD](https://www.mathworks.com/help/dsp/ug/g-729-voice-activity-detection.html); [US 7277537](https://patents.google.com/patent/US7277537)

### Inferences
- [HYPOTHESIS] The benchmark detectors use 46 ms STFT windows, which implies tens of ms of delay. An IIR filterbank with per-band log envelopes and half-wave-rectified differences reproduces spectral-flux logic causally, at zero added latency, with time resolution set by the envelope attack. That matches Bello's 10 ms perceptual granularity.
- [HYPOTHESIS] Vibrato's intensity modulation, up to tens of percent at 5–10 Hz, produces periodic energy and flux peaks. Three safeguards follow:
  - require a change in spectral shape (centroid or HF-ratio jump) for an articulation onset, not just a level change;
  - compute the adaptive median threshold over at least one vibrato cycle (at least about 200 ms);
  - reject quasi-periodic peak trains at 4–8 Hz.
- [HYPOTHESIS] Consonant onsets in the voice are mostly noise bursts and aspiration (centre of gravity above 2 kHz, tens of ms long), which suits HFC-type weighting. Vowel onsets are tonal and often soft, which suits log-band flux in the low and mid bands. Two complementary detectors are justified (Bello's "combination of cues").
- [HYPOTHESIS] Expected false positives: background-noise fluctuations, breaths (low level), cymbal and hi-hat bleed (continuous HF), reverberant smearing, and plosive pops (LF bursts). Gate the onset detectors with voice activity and with level relative to the current phrase.

### Gaps
- No speech- or singing-specific onset benchmark with numbers was retrieved; Bello and Dixon test music.
- No published accuracy figures were found for ZCR, centroid or tilt used as vocal event classifiers.

---

## 4. Breath sounds in speech and singing: properties and detection

### Takeaway
In speech, inbreath noises are quiet: about 16–29 dB below the surrounding speech in one 20-speaker study. Most last 200–600 ms. They sit in pauses, framed by short silent edges of about 50 ms. Their centres of gravity are below 2 kHz, the spectrum falls with frequency, and weak resonances below 3 kHz resemble a schwa-like vocal-tract shape. They recur roughly every 3–4 s in speech. One deterministic method, MFCC template matching plus waveform-based boundary refinement (Ruinskiy & Lavner 2007), reported 98% correct identification and 96% specificity in speech and song.

### Cited Findings
- [PAPER: Trouvain, Werner & Möbius 2020, Speech Prosody 2020, "An Acoustic Analysis of Inbreath Noises in Read and Spontaneous Speech"; 20 German speakers]
  - An inbreath noise is "sandwiched" between short silences averaging 50 ms. Corpus mean edge durations range from 23 to 96 ms. The noise itself lasts 200–500 ms in the preliminary observations and mostly 200–600 ms overall.
  - Mean inbreath duration per corpus, ms (SD): 291 (112) for professional newsreaders, 418 (89) for the second read corpus, 408 (114) and 441 (229) for the two spontaneous corpora.
  - Read-speech inhalations have relatively low intensity and centres of gravity below 2 kHz. Aspiration has centres of gravity above 2 kHz.
  - Mean intensity difference from the surrounding speech: inbreath 29 (5), 28 (2), 28 (4) and 16 (8) dB; aspiration 13 (6), 9 (4), 10 (5) and 7 (4) dB.
  - Mean pauses per minute per corpus: 16.4–22.4. Pauses containing breath noise: 9.0–16.8 per minute. Individual speakers ranged from 10 to 32 pauses per minute.
  - Most pauses usually called "silent" contain breath noise; phonetically silent pauses are a minority.

  — [Trouvain et al. 2020](https://www.coli.uni-saarland.de/~moebius/documents/trouvain_etal_sp2020.pdf)
- [PAPER: Werner, Fuchs, Trouvain, Kürbis, Möbius & Birkholz 2023, JSLHR, "Acoustics of Breath Noises in Human Speech"]
  - Breath noises from 34 female and 100 male participants: 1,892 male and 749 female inhalations.
  - The spectra slope downward, with several weak peaks below 3 kHz. These peaks overlap moderately (female) to strongly (male) with resonances of a central-vowel configuration.
  - Inhalations supply the air for speech and occur every 3–4 s in most speech situations (citing Kuhlmann & Iwarsson 2021; Rochet-Capellan & Fuchs 2013; Winkworth et al. 1994).
  - Inhalations during speech are shorter and have higher airflow velocity than at rest.
  - Breath noises typically have fricative-like acoustics (citing Székely et al. 2019).

  — [Werner et al. 2023](https://www.coli.uni-saarland.de/~moebius/documents/werner_etal_jslhr2023.pdf); [DOI 10.1044/2023_JSLHR-23-00112](https://doi.org/10.1044/2023_JSLHR-23-00112)
- [PAPER: Werner, Fuchs, Trouvain & Möbius 2021, Interspeech, pp. 3186–3190] Inhalations inside speech are louder than utterance-initial ones. They share spectral properties with the aspiration phase of /k/ and involve a more open vocal tract (higher F1). Seen via abstract. — [ISCA archive](https://www.isca-archive.org/interspeech_2021/werner21_interspeech.html)
- [PAPER: Ruinskiy & Lavner 2007, IEEE TASLP 15(3):838–850] Method: MFCC feature matrices of frames are compared with a template built from several breath examples, using an adaptive distance measure. An edge-detection stage driven by waveform parameters then refines the boundaries and removes false detections. Result: 98% correct identification and 96% specificity on a database of speech and songs containing several hundred breaths. Seen at abstract level; frame sizes and thresholds were not retrieved. — [dblp record](https://dblp.org/rec/journals/taslp/RuinskiyL07); [DOI 10.1109/TASL.2006.889750](https://doi.org/10.1109/TASL.2006.889750)
- [PAPER: Scott, Lea & Cain, Institute of Acoustics proceedings; clinical, recorded at the mouth] The frequency distribution of breath sounds at the mouth is essentially flat from about 100 Hz to 2,000 Hz. Seen via search snippet; the context is clinical, not vocal production. — [IOA paper](https://www.ioa.org.uk/system/files/publications/M%20SCOTT%20CJ%20LEA%20GD%20CAIN%20THE%20FREQUENCY%20ANALYSIS%20OF%20BREATH%20SOUNDS%20AT%20THE%20MOUTH.pdf)
- [PAPER: Cleveland 1998, *Journal of Singing* 55(1); single study] Classical singers' mean phrase duration was 5.2 s (4.9 s men, 5.4 s women). It was derived from the breath-group volume (about 36%, as reported) and a usage rate of 7–9% of volume per second. Seen via search snippet. — [NATS PDF](https://www.nats.org/_Library/Kennedy_JOS_Files_2013/JOS-055-1-1998-047.pdf)
- [PAPER: Trouvain et al. 2020, citing Kienast & Glitza 2003] Breath noises can be idiosyncratic and carry individuality. — [Trouvain et al. 2020](https://www.coli.uni-saarland.de/~moebius/documents/trouvain_etal_sp2020.pdf)

### Inferences
- [HYPOTHESIS] Cheap breath cues:
  - level well below the current phrase level (the study measured 16–29 dB below);
  - aperiodicity (no stable F0, low normalized autocorrelation peak);
  - centre of gravity below 2 kHz with a falling slope;
  - duration of about 200–600 ms;
  - near-silent edges on both sides;
  - position inside a pause after a phrase.

  Because the detector must be causal, the decision can only be made after roughly 50–100 ms of evidence.
- [HYPOTHESIS, arithmetic] A compressor that applies about 10 dB of gain reduction on phrases and then makes it up raises the breaths in the pauses by about 10 dB relative to the phrases, shrinking their natural 16–29 dB distance. Breath handling should freeze or hold gain during breaths, with optional user-set downward expansion, rather than letting makeup gain lift them.
- [HYPOTHESIS] Expected confusions: /h/; aspiration (shorter, about 7–13 dB louder relative to context, centre of gravity above 2 kHz); /f θ/ (flat spectra, but inside speech and next to vowels); whispered singing or speech (aperiodic like breath, but longer and articulated); stationary room noise or hiss (high flatness, but stationary over seconds).
- [HYPOTHESIS] Ruinskiy-style template matching needs example breaths. It is still deterministic (no training phase), but needs either a generic template or a per-session capture. For a zero-latency plugin, a causal rule-based classifier is simpler.

### Gaps
- Breath acoustics in singing (inhalation durations and levels) were not found; Cleveland reports phrase durations only.
- Breath level relative to close-miked studio vocals, as opposed to read or spontaneous corpora, was not found.
- Ruinskiy & Lavner's full parameters were not retrieved.

---

## 5. Real-time voice activity detection without machine learning, and its limits

### Takeaway
Classic deterministic VADs compare frame energy, zero-crossing rate, spectral shape (LSF distortion or spectral flatness) and dominant frequency against an adaptively tracked noise floor, then apply hangover and run-length rules. They are cheap (10 ms frames). They degrade at low SNR, in babble and in reverberation, and they handle breaths and other non-speech vocal sounds inconsistently.

### Cited Findings
- [VENDOR DOC: MathWorks, describing ITU-T G.729 Annex B]
  - Frames are 10 ms (80 samples at 8 kHz in the example).
  - Four features per frame: full-band energy, low-band energy, line spectral frequencies, zero-crossing rate.
  - Four difference measures against running averages of the background noise: spectral distortion, energy difference, low-band energy difference, ZCR difference. The initial decision uses multi-boundary regions in that 4-D space.
  - The decision is then smoothed using energy and the decisions of neighbouring past frames.
  - The background averages are updated only during noise, never during speech, and an adaptive threshold gates each update.
  - For the first 32 frames the averages are initialized, and the decision is forced to speech if the frame energy exceeds 21 dB.
  - The page gives no low-band cutoff, boundary values or hangover length (**unverified**).

  — [MathWorks G.729 VAD](https://www.mathworks.com/help/dsp/ug/g-729-voice-activity-detection.html)
- [VENDOR DOC: patent US 7277537] The recommendation's ZCR calculation does not count zero-valued samples, which can make tone signals look like noise. — [US 7277537](https://patents.google.com/patent/US7277537)
- [PAPER: Moattar & Homayounpour 2009, EUSIPCO, "A Simple but Efficient Real-Time Voice Activity Detection Algorithm"]
  - 10 ms frames, no window function, no overlap.
  - Three features: short-term energy; spectral flatness measure, SFM_dB = 10·log10(Gm/Am) (geometric over arithmetic mean of the spectrum); and the most dominant frequency component.
  - Primary thresholds: Energy 40, dominant frequency 185 Hz, SFM 5. The authors say these depend little on recording conditions.
  - The noise reference is the minimum of each feature over the first 30 frames. The energy minimum is updated during frames judged silent.
  - A frame is speech when more than one of the three features exceeds its threshold.
  - Silence runs shorter than 10 frames and speech runs shorter than 5 frames are ignored.
  - Average accuracy on their test set was 84.74%. Good babble-noise performance came mostly from SFM, white-noise performance mostly from energy and its updating.

  — [Moattar & Homayounpour 2009](https://new.eurasip.org/Proceedings/Eusipco/Eusipco2009/contents/papers/1569192958.pdf)
- [PAPER: Greenberg et al., ICSI / Eurospeech 2001] Reverberation lowers the speech modulation-spectrum peak to about 2 Hz or less, and heavy noise attenuates or flattens it. Seen via search snippet. — [ICSI paper](https://www1.icsi.berkeley.edu/ftp/pub/speech/papers/euro01-complex.pdf)
- [PAPER: Trouvain et al. 2020] Most pauses contain breath noise, and phonetically silent pauses are a minority. — [Trouvain et al. 2020](https://www.coli.uni-saarland.de/~moebius/documents/trouvain_etal_sp2020.pdf)

### Inferences
- [HYPOTHESIS] Moattar's rules ("ignore silence runs under 10 frames", "speech runs under 5 frames") correspond to hangovers of about 100 ms and 50 ms at 10 ms frames. Applied to a vocal plugin, they map to "do not end a phrase on gaps under about 100 ms" and "do not start a phrase on bursts under about 50 ms".
- [HYPOTHESIS] Updating the background only in non-speech frames (G.729B) is important for a compressor that adapts its threshold: it keeps the noise floor from being learned upward during sustained notes.
- [HYPOTHESIS] Limits in practice:
  - reverberant tails fill pauses, so energy VADs hang over;
  - breaths sit 16–29 dB below speech and land on either side of the threshold depending on the noise floor;
  - music bleed in a vocal track defeats SFM and dominant-frequency cues;
  - whispered vocals are aperiodic and may be classified as noise.

### Gaps
- The ITU-T G.729 Annex B text itself (boundary constants, hangover, low-band definition) was not retrieved.
- No quantitative VAD benchmark on reverberant or studio vocal material was found.

---

## 6. Temporal structure: syllable rate, modulation spectrum, phrases and pauses, vibrato, sustained notes, singer's formant

### Takeaway
Speech energy is modulated mainly at about 4–5 Hz, the syllable rate. Western music peaks near 2 Hz. Speaking rates average about 6.6 syllables/s, with individual speakers ranging 4.3–9.1. Pauses follow skewed, multimodal distributions (brief pauses under 200 ms, a medium peak near 500 ms, long pauses around 1.5 s in spontaneous speech), and breaths recur every 3–4 s. Classical vibrato modulates F0 at 5–7 Hz and intensity at about 5–10 Hz, so it shares a timescale with syllabic dynamics. Trained (mostly male) singers show a "singer's formant" energy cluster near 3 kHz.

### Cited Findings
**Modulation spectrum and STI**
- [PAPER: Houtgast & Steeneken line of work, as summarized in Greenberg and colleagues' Eurospeech 2001 papers; exact paper not pinned] Highly intelligible speech at high SNR shows a modulation-spectrum peak at about 4–5 Hz, which these authors link to syllable duration. Seen via search snippet. — [Greenberg et al. 2001, ISCA](https://www.isca-archive.org/eurospeech_2001/greenberg01b_eurospeech.pdf); [ICSI](https://www1.icsi.berkeley.edu/ftp/pub/speech/papers/euro01-complex.pdf)
- [PAPER: Ding et al. 2017, Neurosci. Biobehav. Rev. 81:181–187] Across more than 25 h of speech and more than 39 h of Western music, temporal modulations show broad but well-separated peaks around 5 Hz (speech) and 2 Hz (music). The preprint reports that temporal modulations alone discriminate speech from music with high accuracy. — [QxMD record](https://read.qxmd.com/read/28212857/temporal-modulations-in-speech-and-music); [bioRxiv preprint](https://www.biorxiv.org/content/10.1101/059683v1.full-text)
- [ESTABLISHED via Wikipedia, citing IEC 60268-16] STI runs from 0 (bad) to 1 (excellent): bad 0–0.3, poor 0.3–0.45, fair 0.45–0.6, good 0.6–0.75, excellent 0.75–1. The STIPA test signal uses 7 octave bands and 14 modulation frequencies. Listed degraders include non-linear distortion, background noise, echoes over 100 ms and reverberation. — [Wikipedia, Speech Transmission Index](https://en.wikipedia.org/wiki/Speech_transmission_index)
- [PAPER: van Wijngaarden & Houtgast 2004, TNO] STI can under-predict intelligibility of conversational speech; extending the modulation range to 12.5–31.5 Hz improves predictions. — [TNO PDF](https://publications.tno.nl/publication/34613609/4dkFDi/wijngaarden-2004-effect.pdf)

**Syllable rate**
- [PAPER: Coupé, Oh, Dediu & Pellegrino 2019, *Science Advances* 5(9):eaaw2594; 17 languages] Speech rate averages 6.63 syllables/s (SD 1.15). Speaker averages range from about 4.3 to 9.1 syllables/s. Information rate is about 39.15 bits/s (SD 5.10) across languages. — [PMC6984970](https://pmc.ncbi.nlm.nih.gov/articles/PMC6984970)
- [PAPER: Pellegrino, Coupé & Marsico 2011, *Language* 87(3):539–558] Languages with faster syllable rates carry less information per syllable. — [Cambridge](https://www.cambridge.org/core/journals/language/article/abs/crosslanguage-perspective-on-speech-information-rate/73064B3F77E7CE81C42CAB29B4393F80)

**Pauses, phrases, breath groups**
- [PAPER: Campione & Véronis 2002, Speech Prosody 2002, pp. 199–202] About 6,000 pauses from about 5.5 h of read and spontaneous speech in five languages. The distribution is trimodal: brief pauses, a medium peak near 500 ms, and an excess of long pauses around 1.5 s in spontaneous speech. It is strongly skewed and better fitted by a log-normal; medians and geometric means are more stable than arithmetic means. Seen at abstract and secondary level. — [Campione & Véronis 2002](https://mail.sprosig.org/sp2002/pdf/campione-veronis.pdf)
- [PAPER: Campione & Véronis 2002, French follow-up, JEP-TALN] Pauses under 200 ms made up 8.2% overall (17.9% in Italian). Seen via search snippet. — [ACL Anthology](https://aclweb.org/anthology/2002.jeptalnrecital-long.15.pdf)
- [PAPER: Werner et al. 2023, citing three studies] Inhalations occur every 3–4 s in most speech situations and structure the flow of speech. — [Werner et al. 2023](https://www.coli.uni-saarland.de/~moebius/documents/werner_etal_jslhr2023.pdf)
- [PAPER: Trouvain et al. 2020] 16.4–22.4 pauses per minute on average (individual range 10–32). — [Trouvain et al. 2020](https://www.coli.uni-saarland.de/~moebius/documents/trouvain_etal_sp2020.pdf)
- [PAPER: Cleveland 1998; single study] Classical singing: mean phrase duration 5.2 s. — [NATS PDF](https://www.nats.org/_Library/Kennedy_JOS_Files_2013/JOS-055-1-1998-047.pdf)

**Vibrato and sustained notes**
- [PAPER: Lester-Smith et al., citing Prame 1994 and others] Classical vibrato: F0 modulation at 5–7 Hz with 6–8% extent, and intensity modulation at about 5–10 Hz with 23–38% extent. Their own pilot found an F0 modulation rate of 4.8 Hz (SD 0.3), an extent of 2.8% (SD 0.8), and individual extents of 22.5–66.7 cents. — [PMC8995401](https://pmc.ncbi.nlm.nih.gov/articles/PMC8995401)

**Singer's formant**
- [PAPER: Sundberg 2001, J. Voice 15(2), "Level and center frequency of the singer's formant"] The singer's formant is a prominent spectrum-envelope peak near 3 kHz, produced mainly by a clustering of formants 3, 4 and 5. Its level relative to the F1 peak varies with vowel and vocal loudness. Its centre frequency rises slightly with the pitch range of the voice classification (from long-term spectra of commercial recordings). Seen via abstract. — [Record](https://acnpsearch.tweb-dev.unibo.it/singlejournalindex/82907475)
- [PAPER: Sundberg 1995, STL-QPSR 36(2–3):83–96] F5 and F3 are about 1000 Hz apart and appear as a cluster. There is no agreed level threshold that defines a singer's formant. — [KTH STL-QPSR](https://www.speech.kth.se/qpsr/1995/1995_36_2-3_083-096.pdf)
- [PAPER: Scientific Reports 2022] F3, F4 and F5 cluster in a wide band around 3 kHz and matter for timbre and carrying power. — [Sci. Rep. 2022](https://www.nature.com/articles/s41598-022-22821-w)
- [PAPER: Korean study of female classical singers] Sopranos and mezzo-sopranos showed significant energy concentrations in the 2.5–3.1 kHz region. — [KoreaMed Synapse](https://synapse.koreamed.org/articles/1158251)
- **Unverified in this pass:** that the averaged male singer's formant sits near 2.7 kHz (ICPhS 1995, paper not pinned), and that sopranos lack a singer's formant (secondary claim, no source located).

### Inferences
- [HYPOTHESIS, arithmetic] At 4.3–9.1 syllables/s, syllable periods are about 110–230 ms. Vibrato at 5–7 Hz has periods of about 140–200 ms. **Syllabic dynamics and vibrato share a timescale.** A gain computer fast enough to "control syllables" will also track and flatten vibrato intensity modulation (23–38% extent reported). Separating them needs a periodicity or vibrato detector (quasi-periodic F0 and amplitude modulation at 4–8 Hz during a stable vowel), not time constants alone.
- [HYPOTHESIS] Phrase memory can rest on cited timescales:
  - speech breath groups of about 3–4 s and classical singing phrases of about 5 s suggest phrase-level statistics over roughly 2–6 s windows;
  - pauses under about 200 ms should not reset phrase state;
  - pauses of about 0.5 s mark phrase boundaries;
  - pauses over about 1–1.5 s can decay the memory.
- [HYPOTHESIS] The singer's formant (about 2.5–3.5 kHz, harmonic) overlaps the low end of the practitioner sibilance ranges (3–6 kHz for males). A detector that relies on band energy alone could attack the singer's formant. Discriminate by periodicity: the singer's formant consists of harmonics during voiced frames, while sibilance is aperiodic noise.
- [HYPOTHESIS] Ding et al.'s speech-versus-music separation (5 Hz vs 2 Hz modulation peaks) suggests a slow, explainable "speech-like vs sung-like" envelope descriptor, usable for default time constants. Applying it within one voice (speech vs singing by the same singer) is not established.

### Gaps
- Original Houtgast & Steeneken papers, and the IEC 60268-16 text, were not retrieved.
- STI modulation frequencies: the 0.63–12.5 Hz range was seen only in a search snippet whose source page could not be pinned (**unverified**). That snippet's "1 octave intervals" cannot be right, because 14 values over 0.63–12.5 Hz (about 4.3 octaves) require 1/3-octave steps. Verify against IEC 60268-16.
- No phrase or pause statistics for popular-music singing were found; Cleveland 1998 covers classical singing in one small study.
- No data were found on note-level intensity envelopes in singing beyond vibrato modulation.

---

## 7. Intelligibility metrics (STI, SII / ANSI S3.5) and what they imply for consonant energy under compression

### Takeaway
SII weights each band's audibility by its importance. STI measures how well speech-envelope modulations survive the channel (14 modulation frequencies; the 0.63–12.5 Hz range is unverified, see §6). Compression, especially with high ratios and short time constants, changes the temporal envelope most for voiceless fricatives and affricates. It raises consonant level relative to vowels (which helps audibility) but reduces envelope contrast (which an STI-style metric scores as degradation). Hearing-aid literature points to attack times of a few ms and release times of about 60–200 ms. ZYGOTE COMP therefore needs to measure both consonant audibility and envelope fidelity.

### Cited Findings
- [VENDOR DOC / standards body: ANSI blog on ANSI/ASA S3.5-1997] SII is a 0–1 index of intelligibility under noise, filtering and reverberation. It is the sum over bands of band importance times the proportion of speech audible in that band. Band-importance functions differ by speech material. The 1997 revision replaced the Articulation Index. — [ANSI blog](https://blog.ansi.org/2016/06/speech-intelligibility-index/)
- [VENDOR DOC: MathWorks] SII can be computed with four band methods: critical band, one-third octave, equally contributing critical band, and octave. — [MathWorks SII](https://www.mathworks.com/help/audio/ref/speechintelligibilityindex.html)
- [ESTABLISHED via Wikipedia / IEC 60268-16] STI is degraded by non-linear distortion, noise, echoes and reverberation; scale as in §6. — [Wikipedia](https://en.wikipedia.org/wiki/Speech_transmission_index)
- [PAPER: Souza 2002, *Trends in Amplification* 6(4):131–165, review]
  - Wide dynamic range compression reduces the vowel level and raises the consonant level relative to the original token, reducing the contrast between high- and low-intensity speech sounds.
  - Shorter release times alter the envelope more, but there was "little difference between release times of 12 and 100 milliseconds for most consonants".
  - Envelope alteration is greatest for voiceless fricatives and affricates and minimal for nasals and glides.
  - High compression ratios with short time constants produce "the most dramatic alterations". The effect on consonant and sentence intelligibility is greater at higher ratios or shorter time constants (citing Souza & Kitch 2001a, temporal-cue-only signals).
  - Walker & Dillon (1982) recommended attack times of 2–5 ms and release times of 60–150 ms. Later studies found little effect of release time on sentence intelligibility up to 200 ms (mild-to-moderate loss).
  - A nominal 5:1 ratio is "closer to 3.5:1 for actual speech", depending on time constants.
  - Conversational speech varies over 30 dB or more.
  - Stop-consonant errors could occur if attack overshoot is mistaken for a burst (citing Franck et al. 1999).

  — [PMC4168964](https://pmc.ncbi.nlm.nih.gov/articles/PMC4168964/)
- [PAPER: Jenstad & Souza 2005, JSLHR] Compression decreased consonant intelligibility, especially at high compression ratios and fast time constants. Seen via search snippet. — [JSLHR](https://pubs.asha.org/doi/10.1044/1092-4388(2005/048))
- [PAPER: Vos & Rasch 1981, via Dixon 2006] The perceptual onset is reached about 6–15 dB below the peak. — [Dixon 2006](https://webspace.eecs.qmul.ac.uk/simond/pub/2006/dafx.pdf)

### Inferences
- [HYPOTHESIS] The two metric families can point in opposite directions. Fast compression that tracks the syllabic envelope (around 4–5 Hz) reduces modulation depth, which STI logic penalizes. Yet it can raise weak consonants into audibility, which SII-style audibility rewards; Souza reports modest benefits for low-level inputs. Regression testing should therefore log both a band-audibility measure (consonant-band level relative to vowel-band level) and an envelope-fidelity measure (modulation spectrum or an envelope-difference index), computed before and after processing.
- [HYPOTHESIS] Preserving consonant energy means two things in practice:
  - Gain reduction triggered by a loud vowel must not persist into the following weak consonant. That calls for release behaviour aware of articulation onsets.
  - Attack overshoot must not create pseudo-bursts (the Franck et al. concern). That calls for smooth attack shaping on onsets.
- [HYPOTHESIS] Hearing-aid time constants (attack 2–5 ms, release 60–200 ms) are evidence-based starting ranges for intelligibility. Production goals (tone, naturalness) differ, so treat them as anchors, not targets.

### Gaps
- The ANSI S3.5-1997 assumption of a 30 dB speech dynamic range per band with peaks 15 dB above the long-term level is **unverified** here (standard text not retrieved). Souza confirms only the general "30 dB or more" range.
- No study was found on compression effects on intelligibility or naturalness of vocals in music production; the evidence comes from hearing aids.
- Effects of compression on STI were not quantified in the retrieved sources.

---

## 8. Limits: what spectral and temporal measurements cannot reliably determine

### Takeaway
Simple acoustic features overlap heavily between groups. Individual average F0 runs about 78–182 Hz for men and 126–307 Hz for women, overlapping between about 126 and 182 Hz, and sex differences in /s/ come with large within-group spread. Such features cannot reliably infer gender. Emotion recognition from hand-crafted acoustic features generalizes poorly across corpora. Speaker identity and linguistic content need trained statistical models and are outside the scope of deterministic event detectors. Event detectors themselves are signal- and microphone-dependent. ZYGOTE COMP should adapt to measured per-voice statistics, not infer categories about the person.

### Cited Findings
- [PAPER: PMC8478519, 154 adults] Individual average F0: men about 78–182 Hz, women about 126–307 Hz. — [PMC8478519](https://pmc.ncbi.nlm.nih.gov/articles/PMC8478519)
- [PAPER: population study, n = 2,472] Female conversational F0 was 6–7 semitones lower than earlier reports, so the norms depend on population and method. — [PubMed 27370073](https://pubmed.ncbi.nlm.nih.gov/27370073)
- [PAPER: Koenig et al. 2013] Adolescent /s/ peaks differ by sex by more than 1 kHz on average, but the SDs are 633–888 Hz. — [PMC4457315](https://pmc.ncbi.nlm.nih.gov/articles/PMC4457315)
- [PAPER: Zhang et al. 2021, Frontiers in Neurorobotics 15:784514, review] Most speech-emotion-recognition work trains and tests on one corpus and one language, and performance drops across corpora and languages. Standard hand-crafted feature sets (INTERSPEECH, eGeMAPS) are low-level and not highly discriminative. — [Frontiers](https://www.frontiersin.org/journals/neurorobotics/articles/10.3389/fnbot.2021.784514/full)
- [PAPER: arXiv 2510.26823, small Urdu study] Validation on the same corpus overstated accuracy by up to 13% relative to cross-corpus evaluation. — [arXiv](https://arxiv.org/abs/2510.26823v1)
- [PAPER: Bello et al. 2005] Onset results are "strongly signal-dependent", and hand-labelling of onsets is sometimes ambiguous and subjective. No single method is expected to work for all signals. — [Bello et al. 2005](https://www.cs.bu.edu/fac/snyder/cs583/Literature%20and%20Resources/bello_onset_tutorial.pdf)
- [PAPER: Dixon 2006] Onset results were unstable to small implementation details and parameter settings. — [Dixon 2006](https://webspace.eecs.qmul.ac.uk/simond/pub/2006/dafx.pdf)
- [PAPER: Shiota et al. 2015; Mochizuki et al. 2018] Pop detection depends on microphone and phrase (EER from 3.95% to 45.52% across microphones and methods). — [Shiota et al. 2015](https://www.isca-archive.org/interspeech_2015/shiota15_interspeech.pdf); [Odyssey 2018](https://doi.org/10.21437/Odyssey.2018-33)
- [PAPER: Coupé et al. 2019] Syllable rate varies by language and speaker (speaker averages 4.3–9.1 syllables/s). — [PMC6984970](https://pmc.ncbi.nlm.nih.gov/articles/PMC6984970)
- [VENDOR DOC: Neumann] Heavy pops distort the whole signal and are often impossible to fix in the mix. This is an example of damage that processing cannot repair. — [Neumann](https://www.neumann.com/en-be/knowledge-base/neumann-im-homestudio/homestudio-academy/how-to-protect-your-microphone-against-pops)

### Inferences
- [HYPOTHESIS] Not reliably determinable by cheap deterministic features:
  - speaker sex or gender (overlapping F0 and sibilant ranges);
  - age, beyond weak tendencies;
  - speaker identity;
  - emotion;
  - language or the words spoken.

  Partially determinable with explicit uncertainty: speech-like versus music-like envelope statistics (Ding et al.), voiced versus unvoiced, and the presence of breath or pop events (microphone-dependent).
- [HYPOTHESIS] Product framing should avoid "gender presets" and "emotion detection". Instead use adaptive per-voice statistics (tracked sibilance centre, tracked F0 band, phrase-level loudness) with visible meters showing what each detector currently believes.
- [HYPOTHESIS] Cases to flag as "cannot repair" rather than "fix":
  - pops that overloaded the microphone or preamp (distortion spread across the spectrum);
  - comb filtering from screen reflections;
  - heavy reverberation (pauses filled, modulation peak shifted toward 2 Hz);
  - material already high-passed, which hides pop cues.

### Gaps
- No source was retrieved quantifying gender-classification accuracy from F0 or spectral features alone.
- Behrens & Blumstein (1988), who reportedly found that amplitude manipulation had little effect on fricative place perception, were seen only as a secondary snippet; attribution **unverified**.

---

## 9. Implications for deterministic real-time vocal event detectors

### Takeaway
Every target event has a cheap causal signature built from a few IIR band envelopes, a periodicity estimate and level-relative-to-context logic, with zero added latency or only optional short look-ahead. Each detector must:
- use ratios and context, not absolute levels;
- adapt its frequency bands to the voice (sex and age shifts above 1 kHz for sibilants; the F0 band for pops);
- treat vibrato-rate modulation (5–8 Hz) as non-events;
- expose confidence, never presenting detection as infallible.

The proposals below are **[HYPOTHESIS]** unless a source is given. They are starting points for measurement, not validated settings.

### Cited Findings (anchors reused from §§1–8)
- Adult /s/ lowest peak 3.5–5 kHz, energy above 4 kHz; group differences above 1 kHz; adult sibilant spectral contrast 20–45 dB. — [Koenig et al. 2013](https://pmc.ncbi.nlm.nih.gov/articles/PMC4457315)
- Pop: energy below 40 Hz (below pitch), 20–100 ms long, peaks more than 3 SD above mean; reliability depends on the microphone. — [Shiota et al. 2015](https://www.isca-archive.org/interspeech_2015/shiota15_interspeech.pdf). Plosive energy 20–300 Hz (up to 500 Hz); detection 20–80 Hz; run before any HPF. — [iZotope](https://s3.amazonaws.com/izotopedownloads/docs/rx9/en/de-plosive/index.html)
- Onsets: rectified spectral flux is simplest and most time-accurate (8.8 ms mean error on piano); adaptive median thresholds; vibrato and tremolo create spurious peaks; continuous HF bleed masks HFC. — [Dixon 2006](https://webspace.eecs.qmul.ac.uk/simond/pub/2006/dafx.pdf); [Bello et al. 2005](https://www.cs.bu.edu/fac/snyder/cs583/Literature%20and%20Resources/bello_onset_tutorial.pdf)
- Breath: 16–29 dB below speech, 200–600 ms, centre of gravity below 2 kHz, about 50 ms silent edges; aspiration 7–13 dB below, centre of gravity above 2 kHz, means of 44–81 ms. — [Trouvain et al. 2020](https://www.coli.uni-saarland.de/~moebius/documents/trouvain_etal_sp2020.pdf)
- VAD: 10 ms frames; energy + spectral flatness + dominant frequency; majority vote; run-length rules of 10 frames (silence) and 5 frames (speech); background updated only in non-speech. — [Moattar & Homayounpour 2009](https://new.eurasip.org/Proceedings/Eusipco/Eusipco2009/contents/papers/1569192958.pdf); [MathWorks G.729B](https://www.mathworks.com/help/dsp/ug/g-729-voice-activity-detection.html)
- Timescales: syllables 4.3–9.1 per second; breaths every 3–4 s; classical phrases about 5 s; pause modes under 200 ms, about 500 ms and about 1.5 s; vibrato F0 5–7 Hz, intensity 5–10 Hz. — [Coupé et al. 2019](https://pmc.ncbi.nlm.nih.gov/articles/PMC6984970); [Werner et al. 2023](https://www.coli.uni-saarland.de/~moebius/documents/werner_etal_jslhr2023.pdf); [Cleveland 1998](https://www.nats.org/_Library/Kennedy_JOS_Files_2013/JOS-055-1-1998-047.pdf); [Campione & Véronis 2002](https://mail.sprosig.org/sp2002/pdf/campione-veronis.pdf); [PMC8995401](https://pmc.ncbi.nlm.nih.gov/articles/PMC8995401)
- Compression: envelope alteration greatest for voiceless fricatives and affricates; high ratio plus short time constants most damaging; attack 2–5 ms and release 60–150 ms (up to 200 ms) as intelligibility-oriented ranges; attack overshoot can mimic bursts. — [Souza 2002](https://pmc.ncbi.nlm.nih.gov/articles/PMC4168964/)

### Inferences (detector proposals)

All per-sample envelopes below are one-pole attack/release followers on IIR band-pass outputs, and all levels are in dB. "Phrase level" means a slow tracker of the loudness of recent voiced frames, held across pauses. All numeric parameter values below are **[HYPOTHESIS]** starting points to be measured, except where they repeat a cited figure from the anchors above.

**Summary table**

| Event | Cheap causal features | Processing response | Expected confusions | Safeguards |
|---|---|---|---|---|
| **Sibilance** | R_sib = E(sibilance band) − E(300 Hz–3 kHz) in dB. Peakedness = max of 3–4 HF sub-bands (e.g. 3–5, 5–7, 7–10, 10–14 kHz) minus their mean. Aperiodicity: low normalized autocorrelation, high ZCR. | Split-band HF reduction by default; wide-band as a user option. Amount scaled by how far R_sib exceeds a per-voice reference, not by an absolute threshold. | /ʃ/ (lower, less peaked); /f θ/ (flat, weak); aspiration and /t/ bursts; breath (centre of gravity below 2 kHz); cymbal and hi-hat bleed; singer's formant near 3 kHz (harmonic); clipping (broadband HF). | Adapt the band centre per voice from a running median of the sub-band peak during sibilant frames (sex and age shifts above 1 kHz). Require aperiodicity, which excludes the singer's formant. Bound the event duration. Require voiced context within a short window, which rejects sustained bleed. Use level relative to the recent vowel level, so quiet sibilants are not over-processed. |
| **Plosive pop** | E_sub = energy below about 40–60 Hz (cf. 40 Hz in Shiota). Pop index = E_sub − E(F0 band), with the F0 band tracked or a default 80–300 Hz. Rise rate of E_sub. Event length 20–100 ms. Aperiodic low-frequency excursion. | Transient LF suppression (raise a high-pass corner or duck an LF dynamic band for the event, cf. US 10117020), released smoothly. Mask the event out of the main compressor's detector. | Proximity-boosted low voices (more than 20 dB at 100 Hz at 5 cm, figure-8); kick or bass bleed; stand and handling thumps; wind; material already high-passed (no cue). | Use the ratio to harmonic energy, not absolute LF level. Keep the detection band below the tracked F0. User sensitivity control, because reliability is microphone-dependent (EER 3.95–36%). Flag "possible overload" when the waveform clips; that damage cannot be repaired. |
| **Articulation / consonant onset** | Half-wave-rectified sum of log-band envelope increases over 8–16 IIR bands (causal spectral flux). HFC-style variant weighting the upper bands. Adaptive threshold = running median over about 0.3–1 s plus δ. | Protect onsets: briefly limit added gain reduction, or shape the attack so the consonant passes; do not let a preceding vowel's release duck the consonant. | Vibrato and tremolo amplitude modulation (5–10 Hz, up to 23–38%); noise fluctuations; breaths; HF bleed (cymbals); reverb; pops. | Require a spectral-shape change (centroid or HF-ratio jump) as well as level. Reject peak trains that are quasi-periodic at 4–8 Hz. Minimum inter-onset interval tied to syllable timescales (about 110 ms at 9 syllables/s). Gate with voice activity and phrase level. |
| **Breath** | Level 15 dB or more below phrase level (measured 16–29 dB); aperiodic; centre of gravity below 2 kHz; falling spectral slope; plausible duration 200–600 ms; near-silent edges; occurs after a phrase end. | Freeze or hold gain (no makeup lift). Optional user-set downward expansion or attenuation of breaths. Do not reset phrase memory. Do not trigger release. | /h/; aspiration (shorter, louder, centre of gravity above 2 kHz); /f θ/; whisper; room hiss (stationary). | Decide only after about 50–100 ms of evidence, with a provisional state before that. Classify stationary noise from the long-term floor (G.729B-style background tracking). Never fully remove breaths by default. |
| **Voice activity / pause** | Moattar-style per 10 ms frame: energy above the adaptive floor; spectral flatness; dominant frequency. Majority vote (2 of 3). Run-length rules: gaps under 100 ms do not end a phrase, bursts under 50 ms do not start one. | Drives phrase memory, release policy and noise-floor learning. | Reverb tails; music bleed; breaths; whisper; low SNR. | Update the background only in non-speech frames. Detect reverberant decay (slow, exponential energy fall) as a separate state where possible. |
| **Sustained vowel / note** | Periodicity (normalized autocorrelation peak on a decimated signal); low spectral flux; stable centroid; vibrato detector (F0 and amplitude modulation at 4–8 Hz). | Slower release and smoothing, so vibrato amplitude modulation and natural crescendi are not "corrected"; protect expressive swells. | Long fricatives (aperiodic, so excluded by periodicity); hum or drone bleed. | Hysteresis; require several periodic frames before entering the sustained state. |
| **Phrase memory** | Phrase-level loudness over about 2–6 s windows (breath groups of about 3–4 s, singing phrases of about 5 s); pause classes under 200 ms, about 0.5 s and over 1–1.5 s. | Restore context after pauses (for example, keep the gain state across short pauses, decay it across long ones), so phrase endings stay intelligible without lifting noise. | Long pauses filled with reverb or bleed. | Phrase memory decays smoothly; it never jumps. |

**Per-event notes**
- **Sibilance band choice.** Initialize the band near 4–9 kHz to cover the practitioner ranges (3–6 kHz male, 5–8 kHz female) and the adult /s/ data (peaks at 3.5–5 kHz, energy above 4 kHz). Then converge per voice. A /ʃ/ toggle can extend the analysis down toward 2.5 kHz, gated by the aperiodicity check so the singer's formant near 3 kHz is not affected.
- **Latency budget.** All proposed detectors are causal IIR or envelope designs with zero added latency. An optional short look-ahead of a few ms could improve onset and pop handling. It must be reported to the host, and its benefit should be measured before it is adopted ("measure before optimizing").
- **Explainability.** Each detector should expose a 0–1 confidence and the feature values behind it (R_sib, pop index, flux, periodicity, phrase level) to meters and logs. That makes behaviour inspectable and testable against labelled material.
- **Interaction rules.**
  - A pop event overrides the onset detector in the LF band only.
  - A breath state blocks the sibilance detector, since a breath's centre of gravity is below 2 kHz; a breath with an [s]-like tongue position is reported by Trouvain et al. 2020 and needs a test case.
  - The sustained state raises the onset threshold, against vibrato false positives.
  - Detectors must never force gain moves larger than the user's range settings.
- **Verification plan.**
  - Build a labelled test set covering male, female and child voices; close and distant miking; pressure and gradient microphones; with and without pop screens; reverberant rooms; bleed; whisper; singing with vibrato.
  - Report per-detector true-positive and false-positive rates and timing error (with tolerances of 10 ms, a perceptual guide, and 50 ms, the Dixon evaluation window).
  - Log before/after band-audibility and envelope-fidelity metrics (§7).

### Gaps
- None of the thresholds above has been validated on vocal material. They need measurement on labelled data before they become defaults.
- No public labelled dataset of studio vocal pops, breaths and sibilants with timing ground truth was identified in this pass. A test corpus will likely have to be built in-house.
- Detector behaviour on heavily processed inputs (pre-compressed, pre-de-essed, high-passed, pitch-corrected vocals) is undocumented in the retrieved literature.

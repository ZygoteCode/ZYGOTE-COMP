# Distance compensation for a vocal dynamics processor: talker-to-microphone distance acoustics, single-channel cues, and deterministic real-time compensation

Conventions used in these notes. Claim labels: **[ESTABLISHED]** textbook physics or a standard definition; **[PAPER: …]** peer-reviewed paper or technical report; **[VENDOR DOC]** manufacturer documentation or published source code; **[HYPOTHESIS]** our own inference, to be validated; **[LORE]** practitioner belief without a verified source. "Computed here" means arithmetic done by the researcher from a cited equation, with stated assumptions (speed of sound c = 343 m/s). Computed values are model predictions, not measurements. Abstracts retrieved through PubMed are cited with their DOI links. All sources were accessed on 2026-12-20.

---

## 1. Level versus distance: free field, rooms, critical distance and DRR between about 5 cm and 2 m

### Takeaway
In the free field the direct sound falls 6 dB per doubling of distance. In a room, the total level stops falling near the critical distance rc, where direct and diffuse energies are equal. Beyond that point the level cue saturates, and the direct-to-reverberant ratio becomes the informative quantity (in diffuse-field theory DRR = 20·log10(rc/r)). In small rooms rc is in the range of roughly 0.25–1.5 m. Moving from 5 cm to 2 m therefore lowers the direct sound by 32 dB but the total level by only about 16–25 dB, and DRR falls from about +16…+26 dB to about −6…−17 dB (computed here; see Table 1.1).

### Cited Findings
- **[ESTABLISHED]** For a spherical (point) source in the free field, p(r)/p(r0) = (r0/r)·e^(−jkr), so doubling the radius halves the pressure (−6 dB). This is eq. 1 of Etter (2013), citing Kinsler et al., *Fundamentals of Acoustics* — [Etter 2013, IEEE WASPAA, "Adaptive distance and near-field compensation applied to microphones"](https://zenodo.org/records/1282755). Sound On Sound gives the same 6 dB per doubling rule — [SOS, Inglis 2021](https://www.soundonsound.com/techniques/proximity-effect).
- **[VENDOR DOC]** Attenuation depends on the source type: 6 dB per doubling for a point source, 3 dB for a line source, 0 dB for a (theoretical infinite) plane source. Any real plane source behaves like a point source at a distance — [DPA Mic University](https://www.dpamicrophones.com/mic-university/source-dependent-proximity-effect-in-microphones).
- **[PAPER: Etter 2013]** Model for a mixed direct and diffuse field: p(r)/p(r0) = sqrt[(1/rc² + 1/r²)/(1/rc² + 1/r0²)] (eq. 5). With rc ≫ r0 this becomes p(r)/p(r0) ≈ (r0/r)·sqrt(1 + r²/rc²) (eq. 7). The compensation gain is G(r) ≈ (r/r0)/sqrt(1 + r²/rc²) (eq. 8), and G ≈ r/r0 when r ≪ rc. The paper states that the approximation error stays below 1 dB even in an extreme case (rc = 40 cm, r0 = 20 cm). The critical distance is rc = ¼·sqrt(S·ᾱ/(π(1−ᾱ))) (eqs. 4/17), with S the surface area and ᾱ the mean absorption. The π is not visible in the PDF text extraction; we restored it because the formula with π reproduces the paper's Table 1 values (our check) — [Etter 2013](https://zenodo.org/records/1282755).
- **[PAPER: Etter 2013]** Worked room examples (Table 1), treated / untreated:
  - Conference room, 8.3 × 7.4 × 2.8 m (172 m³, S = 211 m²): T = 300 / 430 ms, ᾱ = 0.36 / 0.26, rc = 1.52 / 1.22 m.
  - Office, 4.8 × 4.3 × 2.6 m (54 m³, S = 89 m²): T = 203 / 330 ms, ᾱ = 0.38 / 0.26, rc = 1.04 / 0.78 m.
  - T is converted to ᾱ with the Eyring–Norris formula T = 0.161·V/(−S·ln(1−ᾱ)) (eq. 15).
  - The "treated" rooms meet the ITU-R BS.1116-1 reverberation target T = ¼·(V/V0)^(1/3), V0 = 100 m³ (eq. 18).
  - When the room is unknown, Etter recommends a conservative rc = 0.8 m. If the maximum talker distance is 1 m, the diffuse term can be neglected in the conference room but only in the treated office — [Etter 2013](https://zenodo.org/records/1282755).
- **[ESTABLISHED]** Diffuse-field approximation: d_c ≈ 0.057·sqrt(γ·V/RT60), with γ the source directivity (1 for an omnidirectional source), V in m³ and RT60 in s. A reverberant room gives a short critical distance and a dead room a long one — [Wikipedia, "Critical distance"](https://en.wikipedia.org/wiki/Critical_distance) (citing White & Louie, *The Audio Dictionary*).
- **[PAPER: Archives of Acoustics]** The classical reverberation-radius formulas hold only in perfectly diffuse fields; a revised formula has been proposed for non-diffuse rooms. This comes from the abstract and search excerpt only — ["A Revised Sound Energy Theory Based on a New Formula for the Reverberation Radius in Rooms with Non-Diffuse Sound Field"](https://acoustics.ippt.pan.pl/index.php/aa/article/view/1461).
- **[ESTABLISHED, derived from Etter eq. 6]** In the approximation p²(r)/p²(r0) ≈ r0²/r² + r0²/rc², the first term is the direct field and the second is the constant diffuse field. Hence DRR(r) = 20·log10(rc/r) dB, and DRR = 0 dB at r = rc — [Etter 2013](https://zenodo.org/records/1282755).
- **[PAPER: Zahorik 2002]** Listeners need a 5–6 dB change in DRR to discriminate it (measured over DRRs of 0–20 dB). That corresponds to more than a 2-fold change in distance, so DRR on its own codes distance only coarsely (abstract via PubMed) — [DOI 10.1121/1.1506692](https://doi.org/10.1121/1.1506692).
- **[VENDOR DOC]** Near-field departure from the inverse-square law with an extended source (Genelec 8341A, pink noise, omni microphone). Halving the distance from 64→32 cm and from 32→16 cm raised all frequencies by 6 dB. From 8→4 cm and 4→2 cm, low frequencies stayed almost constant while high frequencies kept rising. From 2→1 cm, only content above 3 kHz rose — [DPA Mic University](https://www.dpamicrophones.com/mic-university/source-dependent-proximity-effect-in-microphones).
- **[PAPER: Millot et al., arXiv 2401.14410 / AES 122nd Conv. 2007]** On-axis level curves measured near a guitar combo amplifier show that the "1/x law seems poorly valid" — [Millot et al.](https://arxiv.org/abs/2401.14410).

**Table 1.1 — Level change relative to 5 cm, and DRR, versus distance (computed here from Etter eq. 5 and DRR = 20·log10(rc/r); point source, diffuse room; dB)**

| r | Direct only | Total, rc = 0.3 m | DRR, rc = 0.3 m | Total, rc = 0.5 m | DRR, rc = 0.5 m | Total, rc = 1.0 m | DRR, rc = 1.0 m |
|---|---|---|---|---|---|---|---|
| 5 cm | 0 | 0 | +15.6 | 0 | +20.0 | 0 | +26.0 |
| 10 cm | −6.0 | −5.7 | +9.5 | −5.9 | +14.0 | −6.0 | +20.0 |
| 20 cm | −12.0 | −10.6 | +3.5 | −11.4 | +8.0 | −11.9 | +14.0 |
| 30 cm | −15.6 | −12.7 | 0.0 | −14.3 | +4.4 | −15.2 | +10.5 |
| 50 cm | −20.0 | −14.3 | −4.4 | −17.0 | 0.0 | −19.0 | +6.0 |
| 1 m | −26.0 | −15.3 | −10.5 | −19.1 | −6.0 | −23.0 | 0.0 |
| 2 m | −32.0 | −15.6 | −16.5 | −19.8 | −12.0 | −25.1 | −6.0 |

**Table 1.2 — Example critical distances (computed here with d_c = 0.057·sqrt(V/T60), γ = 1; the T60 values are assumptions, not survey data)**

| Room (assumed) | V | T60 assumed | rc |
|---|---|---|---|
| Small vocal booth | 5 m³ | 0.10 s / 0.25 s | 0.40 m / 0.25 m |
| Home studio | 30 m³ | 0.20 s / 0.50 s | 0.70 m / 0.44 m |
| Office (Etter's room, Sabine form) | 54 m³ | 0.203 s / 0.33 s / 0.60 s | 0.93 m / 0.73 m / 0.54 m |

The ITU-R BS.1116 target quoted by Etter (T = 0.25·(V/100)^(1/3)) gives 0.09 s for 5 m³, 0.17 s for 30 m³ and 0.20 s for 54 m³ (computed here). For the same office, the Sabine-form constant (0.93 m) and Etter's Eyring-based value (1.04 m) differ by about 10%.

### Inferences
- **[HYPOTHESIS]** For close vocal work (about 5–30 cm) in a treated room with rc ≥ 0.5 m, the diffuse correction is small (at 30 cm: −14.3 dB total versus −15.6 dB direct-only for rc = 0.5 m). There G ≈ r/r_ref is adequate. The diffuse term matters from about rc/2 outward.
- **[HYPOTHESIS, derived]** Any level-based distance compensation must saturate. As r → ∞, Etter's G(r) tends to rc/r0, so the largest meaningful level correction is G_max = 20·log10(rc/r_ref). For r_ref = 5 cm that is 15.6 / 20 / 26 dB for rc = 0.3 / 0.5 / 1.0 m (matching the 2 m rows of Table 1.1). Boosting beyond this only raises reverberation and noise.
- **[HYPOTHESIS]** Ambient and preamp noise does not depend on where the talker stands. Inside rc, the speech-to-noise ratio therefore falls at the same rate as the direct sound (−6 dB per doubling), and any distance-compensation gain raises the noise floor by the full gain.
- **[HYPOTHESIS]** At very short distances (a few cm), the mouth is an extended, directional source, so the point-source law over-predicts level changes (compare the DPA loudspeaker data above). The model should be capped or corrected below roughly 3–5 cm. Etter refers to a "source size compensation" in his AES 2012 paper, but its form was not retrieved.

### Gaps
- No authoritative survey of measured T60 or rc for home studios and vocal booths was found. Table 1.2 relies on assumed T60s and on the BS.1116 target quoted by Etter.
- Talker directivity γ(f) and room T60(f) both vary with frequency, so rc(f) also does. No quantitative data on this were retrieved.
- Flanagan (1960), on mouth radiation (cited by Etter for the spherical-source assumption), and Etter's AES 2012 paper were not retrieved.

---

## 2. Proximity effect: equations, magnitude versus distance, frequency and polar pattern, and compensation

### Takeaway
For first-order directional microphones, the idealized point-source model gives an on-axis low-frequency shelf that rises 6 dB per octave below fc = c·b/(2π·r·(a+b)), with magnitude |H| = sqrt(1 + (b/kr)²) (a + b = 1). As a result, a cardioid at distance r behaves like a figure-8 at distance 2r. The model predicts about 15 dB of boost at 100 Hz at 5 cm for a cardioid (about 21 dB for a figure-8; Sound On Sound reports "more than 20 dB" for a figure-8 at 5 cm and 100 Hz), falling to about 2.6 dB at 30 cm. In theory an omnidirectional microphone has no proximity effect, but real extended sources deviate from the model at very short distances. Compensation is a distance-dependent first-order inverse filter, normalized to the microphone's design distance (Etter eqs. 12–14).

### Cited Findings
- **[PAPER: Etter 2013]** First-order polar pattern R(θ) = a + b·cosθ, with a + b = 1 (from Eargle's *Microphone Book*): omni [1, 0], cardioid [0.5, 0.5], supercardioid [0.37, 0.63], hypercardioid [0.25, 0.75], figure-8 [0, 1].
  - Near-field (proximity) response: H(kr) = a + b·cosθ − j·b·cosθ/(kr) (eq. 10, derived in Etter's AES 2012 paper).
  - Corner frequency: fc = (c/2πr)·b·cosθ/(a + b·cosθ) (eq. 11).
  - Near-field compensation filter: C(kr) = kr/(kr·(a + b·cosθ) − j·b·cosθ) (eq. 12). A shorter distance raises the corner of this high-pass.
  - Total compensation: G_tot(kr) = G(r)·C(kr) (eq. 13).
  - Normalized filter for microphones already built with proximity compensation at a nominal distance r_n: C̃(kr) = C(kr)/C(kr_n) (eq. 14; Fig. 3 uses r_n = 20 cm).
  - Experiment: an omni microphone with the talker distance tracked by a Polhemus Patriot motion tracker; informal listening "confirmed the superior sound quality" — [Etter 2013](https://zenodo.org/records/1282755).
- **[VENDOR DOC / trade press: SOS 2021, research by Eddy Brixen and DPA]**
  - For a figure-8 at 5 cm, the boost is "more than 20dB at 100Hz".
  - For pure pressure-gradient microphones, the effect becomes noticeable at about 1 m.
  - A cardioid's overall effect is half that of a figure-8.
  - The effect falls off at the sides of a cardioid, and angling the microphone reduces it.
  - An uncompensated gradient capsule's sensitivity rises 6 dB per octave; the front–rear path is typically about 1 cm.
  - Measured with real sources: loudspeaker and grand piano showed little low-end change at 16 cm or closer; the kick drum showed conventional proximity effect down to 8 cm; the guitar showed almost none; the loudspeaker's bass fell at 4 cm — [SOS](https://www.soundonsound.com/techniques/proximity-effect).
- **[VENDOR DOC: DPA]** Proximity effect occurs only in gradient microphones (wide cardioid through figure-8) and grows towards figure-8. It is strongest on-axis, neutral at 90° for a cardioid, and returns near 180°. Omni (pressure) microphones show none. It is practically absent beyond about 1 m — [DPA](https://www.dpamicrophones.com/mic-university/source-dependent-proximity-effect-in-microphones).
- **[VENDOR DOC: Schoeps]** The effect is least in wide cardioids and greatest in figure-8s. A bass cut compensates for it; Schoeps' P-series close-pickup capsules have that bass cut built in — [Schoeps](https://schoeps.de/en/knowledge/knowledge-base/technical-basics/proximity-effect.html).
- **[PAPER: Millot et al.]** Measurements near a guitar combo amplifier found a proximity effect even for omnidirectional microphones, with spectral balance depending on both the microphone and the stimulus. **Conflict:** this contradicts DPA and Schoeps ("omni: none"). The likely cause is source extent and near-field behaviour, but this is not resolved — [Millot et al.](https://arxiv.org/abs/2401.14410).

**Table 2.1 — On-axis proximity boost relative to the far-field response (dB), computed here from Etter eq. 10 (ideal point source, c = 343 m/s)**

Cardioid (b = 0.5):

| r | fc | 50 Hz | 100 Hz | 200 Hz | 500 Hz | 1 kHz |
|---|---|---|---|---|---|---|
| 2.5 cm | 1092 Hz | 26.8 | 20.8 | 14.9 | 7.6 | 3.4 |
| 5 cm | 546 Hz | 20.8 | 14.9 | 9.3 | 3.4 | 1.1 |
| 10 cm | 273 Hz | 14.9 | 9.3 | 4.6 | 1.1 | 0.3 |
| 30 cm | 91 Hz | 6.3 | 2.6 | 0.8 | 0.1 | 0.0 |
| 1 m | 27 Hz | 1.1 | 0.3 | 0.1 | 0.0 | 0.0 |

Figure-8 (b = 1):

| r | fc | 50 Hz | 100 Hz | 200 Hz | 500 Hz | 1 kHz |
|---|---|---|---|---|---|---|
| 2.5 cm | 2184 Hz | 32.8 | 26.8 | 20.8 | 13.0 | 7.6 |
| 5 cm | 1092 Hz | 26.8 | 20.8 | 14.9 | 7.6 | 3.4 |
| 10 cm | 546 Hz | 20.8 | 14.9 | 9.3 | 3.4 | 1.1 |
| 30 cm | 182 Hz | 11.5 | 6.3 | 2.6 | 0.5 | 0.1 |
| 1 m | 55 Hz | 3.4 | 1.1 | 0.3 | 0.1 | 0.0 |

Supercardioid at 5 cm: fc ≈ 688 Hz, 16.8 dB at 100 Hz. Hypercardioid at 5 cm: fc ≈ 819 Hz, 18.3 dB at 100 Hz. Omni: 0 dB in the model. The 20.8 dB figure-8 value at 5 cm and 100 Hz agrees with SOS's "more than 20 dB".

### Inferences
- **[ESTABLISHED, from the model]** "Half the proximity effect" for a cardioid means half the corner frequency (equivalently, double the distance), not half the dB. At 5 cm and 100 Hz, the figure-8 gets 20.8 dB and the cardioid 14.9 dB.
- **[HYPOTHESIS]** For a directional microphone, a distance change alters tonal balance mainly below fc. Example (computed): a cardioid moving from 5 to 10 cm loses 6 dB broadband, and its 100 Hz boost drops a further 5.6 dB (14.9 → 9.3 dB). The voice therefore gets quieter and thinner at the same time. Compensation = broadband gain + a first-order low shelf whose corner follows the estimated distance r̂. This can be implemented as a time-varying first-order IIR with zero latency.
- **[HYPOTHESIS]** The boost depends on distance and frequency only, not on level (consistent with SOS). The ratio of low to mid energy is therefore a level-independent distance cue for directional microphones in the near range, roughly up to 30 cm. This is probably the strongest single-channel near-field cue, but it is confounded by F0, F1 and vowel identity (see Section 4).
- **[HYPOTHESIS]** A plugin cannot know the polar pattern, the on-axis angle or the microphone's built-in bass cut. These must be user parameters (pattern, "reference distance") or estimated in a calibration phase, and the model must be capped at very short distances (mouth near field, DPA/SOS loudspeaker data).

### Gaps
- No measured proximity curves were retrieved for real vocal microphones with human talkers at 2.5–30 cm. The measured data found use loudspeakers and instruments.
- Corrections for off-axis angle and source size (mouth) were not quantified.

---

## 3. Single-channel cues to distance and their reliability in real time (DRR and T60 estimation, modulation depth, spectral tilt, low/mid ratio)

### Takeaway
Blind single-channel T60 estimation is mature and can be done deterministically (analytical maximum-likelihood decay modelling or decay-slope regression). Blind single-channel DRR estimation is poor. In the ACE Challenge, the best single-channel DRR estimators were machine-learning systems (NIRA: ρ ≈ 0.56, MSE ≈ 15 dB²), while the deterministic single-channel modulation-domain (SRMR family) and subband estimators had correlations with true DRR near zero. The MTF model shows that envelope modulation depth responds to DRR mainly between about −5 and +10 dB, and saturates near 1 at typical close-miking DRRs (≥ +10 dB). Absolute DRR is therefore not a usable primary control signal. Relative changes of decay or modulation features within a session may serve as slow secondary cues, mostly for the far zone (beyond about rc/3).

### Cited Findings
- **[PAPER: Eaton, Gaubitch, Moore & Naylor 2016]** "Estimation of room acoustic parameters: The ACE Challenge," IEEE/ACM TASLP 24(10):1681–1693, Oct 2016. The overall conclusion (paraphrased from the abstract): T60 estimation is mature and analytical methods lead, while DRR estimation is less mature and machine-learning methods did better — [ACE project page](https://www.imperial.ac.uk/a-z-research/speech-audio-processing/projects/ace-challenge/); [TU Delft record](https://repository.tudelft.nl/record/uuid:a8d39768-6b2e-43f3-9548-d1fdc32c1769) (abstract via search excerpt).
- **[PAPER: ACE technical report, arXiv 1606.03365]** Set-up of the challenge:
  - Algorithm classes: Analytical with or without Bias Compensation (ABC), Single Feature with Mapping (SFM), Machine Learning with Multiple Features (MLMF).
  - Conditions: ambient, babble and fan noise at 18, 12 and −1 dB SNR; office, meeting, lecture rooms and a lobby.
  - Source–microphone distances: about 0.85–4.1 m depending on array (Table 4).
  - Metrics: bias, MSE, Pearson ρ, real-time factor (RTF, mostly Matlab implementations) — [ACE TR](https://arxiv.org/abs/1606.03365).
- **[PAPER: ACE TR, Table 7]** Fullband T60, all noises and SNRs (bias s / MSE s² / ρ / RTF):
  - QA Reverb (SFM, single channel; Prego et al., WASPAA 2015): −0.068 / 0.0648 / 0.778 / 0.4.
  - Octave-subband maximum-likelihood RTE (ABC, single; Löllmann, Brendel, Vary & Kellermann, ACE 2015): −0.104 / 0.0731 / 0.738 / 0.939.
  - DCT-based fullband RTE (ABC, single): −0.104 / 0.0766 / 0.71 / 1.
  - SDDSA-G (spectral decay distributions, SFM; Eaton et al.): −0.0423 / 0.0803 / 0.60 / 0.0164.
  - Best MLP (MLMF): ρ 0.43–0.53.
  - Older "improved blind RTE" (Löllmann et al., IWAENC 2010): ρ 0.166, RTF 0.0259 — [ACE TR](https://arxiv.org/abs/1606.03365).
- **[PAPER: ACE TR, Table 8]** Fullband DRR, all noises and SNRs (bias dB / MSE dB² / ρ):
  - Best overall: PSD estimation in beamspace with bias compensation (ABC, 3-channel "Mobile"; Hioka & Niwa): 1.07 / 8.14 / 0.577.
  - Best single-channel: NIRAv2 (MLMF): −1.85 / 14.8 / 0.558. Other NIRA versions: ρ 0.507–0.515. Single-channel MLP (auditory features): ρ 0.405–0.507.
  - Deterministic or single-feature single-channel estimators: NOSRMR ρ −0.084; OSRMR ρ −0.082; per-acoustic-band SRMR ρ 0.002; QA Reverb DRR 2.51 / 23.6 / 0.058; "temporal dynamics" −11.4 / 147 / 0.082.
  - Two-channel coherent-to-diffuse baseline (Jeub et al.): −12.1 / 162 / 0.305 — [ACE TR](https://arxiv.org/abs/1606.03365).
- **[PAPER: Lebart, Boucher & Denbigh 2001, Acta Acustica 87:359–366]** Deterministic monaural late-reverberation suppression based on Polack's exponential-decay statistical model of the room impulse response.
  - The late-reverberation power spectrum is estimated from the delayed power spectrum of the signal, scaled by an exponential factor set by the reverberation time (their Fig. 2).
  - T60 is estimated online: detect zones where the smoothed energy envelope decreases, keep the longest ones (assumed to be speech pauses), and fit the log-energy slope by linear regression. Their example gives a mean estimate of 0.65 s against a true 0.55 s.
  - Tested on impulse responses with T60 from 0.34 to 1.7 s, using a 128-point Hamming STFT with 75% overlap — [Lebart et al.](https://www.ee.columbia.edu/~dpwe/papers/LebBD01-ssdereverv.pdf).
- **[ESTABLISHED]** Modulation transfer function in rooms: Houtgast & Steeneken (1985), "A review of the MTF concept in room acoustics and its use for estimating speech intelligibility in auditoria," JASA 77(3):1069–1077 — [CiNii record](https://cir.nii.ac.jp/crid/1363670320911909888). The MTF is standardized through the Speech Transmission Index (IEC 60268-16) — [Wikipedia STI](https://en.wikipedia.org/wiki/Speech_transmission_index).
  - The primary text was not retrieved, so the standard formulas are re-derived here. An exponential energy decay h²(t) ∝ e^(−13.8·t/T) (60 dB in T seconds) gives m_r(F) = [1 + (2π·F·T/13.8)²]^(−1/2). Adding stationary noise multiplies m by 1/(1 + 10^(−SNR/10)).
  - Schroeder's definition (the Fourier transform of the squared impulse response divided by its total energy), as described by Rife, extends this to a direct part plus a reverberant part: m(F) = |E_d + E_r/(1 + j2πF·T/13.8)| / (E_d + E_r) — [Rife, IOA](https://www.ioa.org.uk/system/files/publications/DD%20RIFE%20MODULATION%20TRANSFER%20FUNCTION%20MEASUREMENT%20WITH%20MAXIMUM-LENGTH%20SEQUENCES.pdf).
- **[PAPER: Falk, Zheng & Chan 2010]** SRMR (speech-to-reverberation modulation energy ratio) is a non-intrusive measure of reverberant speech (IEEE TASLP 18(7):1766–1774, cited as [19] in the ACE TR). As a DRR estimator in ACE, its single-channel variants were uncorrelated with true DRR (figures above) — [ACE TR](https://arxiv.org/abs/1606.03365).
- **[PAPER: Monson, Hunter & Story 2012]** Speech directivity is frequency- and phoneme-dependent. /s, ʃ/ are more directional than /f, θ/ in the 4, 8 and 16 kHz octave bands. Directivity differs only slightly between soft, normal and loud production, more so at high frequencies (abstract via PubMed) — [DOI 10.1121/1.4725963](https://doi.org/10.1121/1.4725963).

**Table 3.1 — Modulation depth m(F) versus DRR (computed here from the formulas above; T60 = 0.4 s, no noise)**

| F (modulation) | Reverb only (m_r) | DRR −10 dB | DRR 0 dB | DRR +10 dB | DRR +20 dB |
|---|---|---|---|---|---|
| 2 Hz | 0.940 | 0.940 | 0.955 | 0.990 | 0.999 |
| 4 Hz | 0.808 | 0.810 | 0.860 | 0.969 | 0.997 |
| 8 Hz | 0.566 | 0.571 | 0.700 | 0.939 | 0.993 |
| 16 Hz | 0.325 | 0.336 | 0.574 | 0.919 | 0.991 |

m depends only on the product F·T, so T60 = 0.2 s at 16 Hz gives the same values as T60 = 0.4 s at 8 Hz.

### Inferences
- **[HYPOTHESIS]** The DRR cue is informative only where DRR lies roughly between −5 and +10 dB. With Table 1.1, that means beyond about rc/3. Close vocal miking typically has DRR of +10 to +26 dB (Table 1.1), where modulation depth stays at about 0.92–1.0 and hardly changes. In the near zone, distance must therefore come from level, the proximity low-frequency index and effort cues, not from reverberation cues.
- **[HYPOTHESIS]** Real speech has its own modulation depth, which varies with style, rate and effort, so absolute m cannot be read as DRR. A self-normalizing feature is needed: for example, the ratio of envelope modulation energy at high rates (about 8–16 Hz) to low rates (about 2–4 Hz) per band, tracked relative to a calibrated close-miked reference of the same talker and room. This is what the Table 3.1 pattern suggests (high rates are attenuated first). The ACE results warn that such features fail across rooms and talkers; within a session they are untested.
- **[HYPOTHESIS, derived from the diffuse model]** A deterministic "offset step" DRR proxy: when phonation stops, the direct sound ends at once while the diffuse tail decays at the room rate. The immediate level drop is therefore about Δ_off ≈ 10·log10(1 + 10^(DRR/10)): 20.0 dB at DRR +20, 10.4 dB at +10, 3.0 dB at 0 and 1.0 dB at −6 dB (computed here). Its limits are the finite decay of speech offsets, the noise floor, and the fact that it is measured after the offset (useful only for the next phrase, or within the lookahead).
- **[HYPOTHESIS]** Blind T60 (Lebart-style decay regression or subband maximum likelihood) is a room property that changes slowly. It is useful for parameterizing rc and the reverberation safeguards, not for tracking distance from moment to moment. The cheaper ACE estimators had RTFs of 0.016–0.4 in Matlab, so a C++ sidechain implementation at control rate looks feasible.
- **[HYPOTHESIS]** Spectral tilt as a far-distance cue: the reverberant field is fed by the talker's total radiated power, while the on-axis direct sound carries the talker's frequency-dependent directivity (Monson 2012; the γ term in the rc formula). The reverberant field is therefore expected to have relatively less high-frequency energy than the direct sound, so beyond rc the pickup gets duller. This is not quantified, and it mimics the "softer effort" tilt cue (Section 4), which is a confound.
- **[HYPOTHESIS]** Proposed ranking of real-time reliability:
  1. Level (instantaneous, but confounded by effort and phoneme).
  2. The proximity low-frequency index (directional microphones, near zone, roughly 200 ms of averaging).
  3. F0 and high-frequency tilt (effort discriminators, Section 4).
  4. Decay and modulation features (slow, far zone only).
  5. Absolute blind DRR (unreliable per ACE).

### Gaps
- No deterministic single-channel DRR estimator with demonstrated good accuracy was found; the ACE analytical single-channel DRR entries performed at chance.
- ACE covers 0.85–4 m. No single-channel cue evaluation at close-miking distances (5–50 cm) was found.
- The primary text of Houtgast & Steeneken (1973/1985) was not retrieved; the formulas above are re-derived from the exponential-decay model and Schroeder's definition.
- Jetzt (1979), "Critical distance measurement of rooms from the sound energy spectral response" (JASA 65(5):1204–1211), is cited by Etter as a way to estimate rc from the microphone signal; it was not retrieved.

---

## 4. Distinguishing distance changes from vocal-effort changes

### Takeaway
A change in vocal effort affects several things at once. Besides level, it raises F0 (about 5 Hz/dB) and F1 (about 3.5 Hz/dB), increases high-frequency emphasis (A3 rises about 1.3 dB per dB of overall level; the alpha ratio rises roughly 0.4–0.7 dB per dB of Leq), and substantially affects vowel duration (direction not stated in the retrieved abstract; Lombard speech gets longer). A pure distance change (omni microphone, inside rc) changes only the level. Listeners use exactly this difference to separate effort from distance for phonated vowels, but they fail with whispered vowels. A deterministic engine can therefore attribute the part of a level change that comes with consistent F0 and tilt changes to effort, and the remainder to distance. The caveats: in singing F0 follows the melody, and proximity effect and room coloration also change spectral balance.

### Cited Findings
- **[PAPER: Liénard & Di Benedetto 1999, JASA 106(1):411–422]** Effort was elicited by placing the interlocutor at 0.4, 1.5 and 6 m (isolated French vowels, ten speakers, quiet furnished room).
  - F0 and F1 rose with effort at about 5 Hz/dB and 3.5 Hz/dB respectively; F2 and F3 did not change significantly.
  - For a 10 dB rise in overall amplitude, A1, A2 and A3 rose by 11, 12.4 and 13 dB, so high-frequency amplitudes grew more than low ones (a change of spectral tilt).
  - Abstract via PubMed — [DOI 10.1121/1.428140](https://doi.org/10.1121/1.428140).
- **[PAPER: Traunmüller & Eriksson 2000, JASA 107(6):3438–3451]** Speaker–addressee distance was varied from 0.3 to 187.5 m (men, women and 7-year-olds). Besides levels and spectral emphasis, vowel duration, F0 and F1 were substantially affected. "Vocal effort" was defined as the communication distance estimated by listeners, which predicted the effects better than the actual distance. Several effects of whispering resemble those of increased effort. Abstract via PubMed — [DOI 10.1121/1.429414](https://doi.org/10.1121/1.429414).
- **[PAPER: Eriksson & Traunmüller 2002, Perception & Psychophysics 64(1):131–139]** Higher effort brings higher-frequency emphasis and higher F0 and F1, which a shorter distance does not. Listeners use this to tell effort from distance on single phonated vowels, but cannot do so for whispered vowels. Abstract via PubMed — [DOI 10.3758/bf03194562](https://doi.org/10.3758/bf03194562).
- **[PAPER: Sundberg & Nordenberg 2006, JASA 120(1):453–457]** The long-term average spectrum (LTAS) slope flattens as loudness increases.
  - The alpha measure (spectrum intensity above vs below 1 kHz) changed over a mean range of 19.0 dB (female) and 11.7 dB (male) while Leq varied by about 28 dB.
  - The relationship is quadratic, or linear if the softest phonation is excluded. Predicted versus observed alpha differed by at most 2.4 dB, with mean absolute errors of 0.1–0.6 dB.
  - Abstract via PubMed — [DOI 10.1121/1.2208451](https://doi.org/10.1121/1.2208451).
  - Rough linear slopes (computed here): about 0.68 dB of alpha per dB of Leq (female) and 0.42 (male).
- **[PAPER: Summers et al. 1988, JASA 84(3):917–928]** Lombard speech, produced in 80, 90 and 100 dB SPL noise, showed higher amplitude, longer duration and higher pitch, plus reliable changes in formant frequencies and in the short-term spectra of vowels (abstract via PubMed) — [DOI 10.1121/1.396660](https://doi.org/10.1121/1.396660).
- **[PAPER: Lu & Cooke 2008, JASA 124(5):3261–3275]** Noise-induced changes in speech production grow with noise level and with the number of background talkers (abstract via PubMed) — [DOI 10.1121/1.2990705](https://doi.org/10.1121/1.2990705).
- **[PAPER: Etter 2013]** A signal-based AGC works against the talker's intention: when the talker deliberately raises the voice the AGC turns it down, and a whisper gets turned up. Distance-based compensation avoids this and keeps a constant gain while the distance is constant — [Etter 2013](https://zenodo.org/records/1282755).

### Inferences
- **[HYPOTHESIS, built from the cited slopes]** Predicted signature of a −6 dB level change (computed here):
  - Pure distance increase, omni, inside rc: ΔF0 ≈ 0, Δalpha ≈ 0, ΔA3−ΔA1 ≈ 0. DRR falls by about 6 dB, but at close range modulation features hardly move (Table 3.1).
  - Distance increase with a cardioid, 5 → 10 cm: as above, plus an extra low-frequency drop (−5.6 dB at 100 Hz, Table 2.1). The spectrum gets *brighter* while the level falls.
  - Effort decrease of 6 dB: ΔF0 ≈ −30 Hz on average (Liénard), Δalpha ≈ −2.5 to −4.1 dB (Sundberg & Nordenberg slopes), ΔA3−ΔA1 ≈ −1.2 dB (Liénard). The spectrum gets *darker* while the level falls.
  
  For directional microphones at close range, the sign of the spectral-balance change relative to the level change therefore discriminates distance from effort. For omni microphones, distance leaves tilt unchanged while effort changes it.
- **[HYPOTHESIS]** Two separate spectral indices reduce the confounds. Proximity acts mostly below about 300–1000 Hz (Table 2.1); effort raises high-frequency energy relative to the region below 1 kHz (Sundberg; Liénard). So we propose an "LF proximity index" (e.g., about 80–300 Hz versus 300–1000 Hz) and an "HF effort index" (alpha ratio, or about 1–5 kHz versus 0.3–1 kHz). Both should be computed on voiced frames only, because fricatives such as /s/ are strongly directional and would skew the HF index (Monson 2012).
- **[HYPOTHESIS]** F0 only works for voiced speech. For whispered or unvoiced material, which even listeners cannot separate (Eriksson & Traunmüller 2002), the engine should freeze the distance estimate rather than guess.
- **[HYPOTHESIS]** In singing, F0 follows the melody, so the F0 cue must be disabled in a "Singing" mode, and the decomposition must rely on the HF effort index (plus possibly other voice-quality cues not researched here).
- **[HYPOTHESIS]** The slopes vary by talker (the two Sundberg slopes differ by sex; Liénard's rates are averages). A short calibration, such as the same phrase sung or spoken softly, normally and loudly at a fixed distance, could estimate talker-specific slopes, so that effort is identified more reliably than with population averages.
- **[HYPOTHESIS]** In the far zone (beyond rc), room coloration may also darken the spectrum (Section 3), which mimics an effort decrease. There the F0 cue (speech) and the DRR-type cues should get more weight than tilt.

### Gaps
- The full text of Traunmüller & Eriksson (2000), with per-parameter slopes, was not retrieved.
- Lombard-effect slopes in dB of voice per dB of noise were not verified.
- ANSI S3.5 effort-dependent speech spectra (normal, raised, loud, shout) were not verified; the commonly quoted overall levels remain unverified.
- No data were found on effort-dependent spectral tilt in singing.

---

## 5. Automatic gain control designs that cope with level variation from distance or movement

### Takeaway
WebRTC AGC2 is a production design whose behaviour can be read directly from its source code:
- a speech level estimator weighted by speech probability (leak time constant about 4 s, confidence after 400 ms of speech, commit or rollback based on 120 ms speech runs);
- a minimum-tracking noise estimator (5 s windows, slow rise, instant fall);
- a gain rule that brings (speech level + saturation headroom) to −5 dBFS, with at most 50 dB of gain, rate-limited to 6 dB/s, and increased only after 12 consecutive confident speech frames;
- a hard noise constraint (amplified noise ≤ −50 dBFS).

Conferencing AGCs (Shure, Q-SYS) document target, maximum boost and cut, and threshold and hold controls, with the gain frozen below a noise threshold. All signal-based AGCs treat effort and distance the same way, which Etter (2013) identifies as their basic flaw. AGC2's voice activity detector is a recurrent neural network, so a strictly non-ML engine must replace it.

### Cited Findings
- **[VENDOR DOC: WebRTC source, agc2_common.h, © 2018]** Constants:
  - Frame duration 10 ms; VAD speech-probability threshold 0.95; VAD reset period 1500 ms.
  - 12 adjacent high-probability frames are needed for reliable speech detection.
  - The level estimator becomes confident after 400 ms of speech; leak factor 1 − 1/400 = 0.9975 per frame.
  - Initial saturation-protector headroom 20 dB; limiter threshold for reducing AGC gain −1 dBFS — [agc2_common.h](https://webrtc.googlesource.com/src/+/main/modules/audio_processing/agc2/agc2_common.h).
- **[VENDOR DOC: WebRTC api/audio/audio_processing.h]** AdaptiveDigital defaults: headroom_db = 5, max_gain_db = 50, initial_gain_db = 15, max_gain_change_db_per_second = 6, max_output_noise_level_dbfs = −50. The adaptive stage runs after echo cancellation and noise suppression. A FixedDigital gain followed by the limiter comes next, and with gain_db > 0 the limiter acts as a compressor — [audio_processing.h](https://webrtc.googlesource.com/src/+/main/api/audio/audio_processing.h).
- **[VENDOR DOC: speech_level_estimator_impl.cc]** Only frames with speech probability ≥ 0.95 update the estimate.
  - The estimate is a running ratio: num = num·leak + rms_dBFS·p and den = den·leak + p, so level = num/den. The leak applies only once the "time to confidence" has elapsed.
  - Preliminary and reliable states: a speech run of at least the adjacent-frame threshold commits the preliminary state; a shorter run rolls it back.
  - The estimate is clamped to [−90, +30] dBFS. Its initial value is −20 − initial_gain_db − headroom_db, i.e., −40 dBFS with the defaults, which yields exactly the 15 dB initial gain (our consistency check) — [speech_level_estimator_impl.cc](https://webrtc.googlesource.com/src/+/main/modules/audio_processing/agc2/speech_level_estimator_impl.cc).
- **[VENDOR DOC: noise_level_estimator.cc, © 2016]** Uses frame energy (the maximum over channels) and ignores near-silent frames.
  - It keeps a running minimum within 500-frame (5 s) windows and updates the estimate at the end of each window.
  - A rising estimate is smoothed with weight 0.5 per window; a falling estimate drops immediately.
  - The floor is a mean-square of 4, about −84 dBFS — [noise_level_estimator.cc](https://webrtc.googlesource.com/src/+/main/modules/audio_processing/agc2/noise_level_estimator.cc).
- **[VENDOR DOC: adaptive_digital_gain_controller.cc]** Gain rule:
  - input_level = speech_level + saturation-protector headroom.
  - Target gain = −headroom_db − input_level, bounded to [0, max_gain_db].
  - Noise cap: gain ≤ max(max_output_noise_level_dbfs − noise_rms_dbfs, 0).
  - When the level estimate is not yet confident, the gain is also limited so the limiter level stays ≤ −1 dBFS.
  - The per-10 ms change is capped at max_gain_change_db_per_second × 10/1000 (0.06 dB with defaults). Decreases are always allowed, though rate-limited. Increases are allowed only after `adjacent_speech_frames_threshold` consecutive frames with speech probability ≥ 0.95; on the first such frame the increase cap is multiplied by that threshold, giving a one-off faster ramp — [adaptive_digital_gain_controller.cc](https://webrtc.googlesource.com/src/+/main/modules/audio_processing/agc2/adaptive_digital_gain_controller.cc).
- **[VENDOR DOC: gain_controller2.cc]** Per-frame order: VAD → peak and RMS levels → noise estimate → speech level estimate → input-volume recommendation → saturation protector → adaptive digital gain → fixed gain → limiter. The speech level estimator and saturation protector reset when the input (analog) volume changes — [gain_controller2.cc](https://webrtc.googlesource.com/src/+/main/modules/audio_processing/gain_controller2.cc).
- **[VENDOR DOC: vad_wrapper.cc]** The AGC2 VAD is `rnn_vad::RnnVad` with a feature extractor. It runs on 10 ms frames resampled to 24 kHz and is reset periodically — [vad_wrapper.cc](https://webrtc.googlesource.com/src/+/main/modules/audio_processing/agc2/vad_wrapper.cc); [agc2 directory listing](https://webrtc.googlesource.com/src/+/main/modules/audio_processing/agc2/).
- **[VENDOR DOC: Shure MXA910 / MXA920 user guides, via manual mirrors and search excerpts]**
  - AGC evens out talker levels, raising quiet voices and lowering loud ones.
  - It runs post-gate, after the automixer, and does not change when the automixer gates on or off.
  - The target is an RMS level, with maximum-boost and maximum-cut limits.
  - The guides recommend enabling AGC on channels where talker–microphone distance may vary — [MXA910 manual](https://www.manualslib.com/manual/1616130/Shure-Mxa910.html?page=44); [MXA920 manual](https://www.manualslib.com/manual/3388688/Shure-Mxa920.html?page=28).
- **[VENDOR DOC: Q-SYS AGC component]**
  - Threshold (−60 to +20 dBFS) should be set so background noise does not activate the AGC; below the threshold, output = input.
  - Target (−60 to +20 dB) and Ratio (1–100): output = (input − target)/ratio + target. Maximum gain 0–20 dB.
  - Detector time 0.1–60 s; response time 0.1–10 s; hold time up to 10 s (the lower bound is given inconsistently on the page); recovery 0.1–10 s.
  - Without recovery, the gain stays at its last value after the input falls below threshold — [Q-SYS help](https://help.qsys.com/Content/Schematic_Library/leveler.htm).
- **[VENDOR DOC: Auphonic Adaptive Leveler]** Corrects loudness differences between segments of a single file (speakers, music versus speech). It classifies speech, music and background; noise, wind, breaths and silence are excluded from amplification. No numeric parameters are documented on the algorithm page — [Auphonic](https://auphonic.com/help/algorithms/singletrack.html).
- **[PAPER: Etter 2013]** Signal-based AGC time constants are always a compromise: short ones hurt quality, while long ones leave levels wrong for seconds. Distance-based compensation can adjust immediately without that compromise, but it needs a distance measurement (Etter used a motion tracker) — [Etter 2013](https://zenodo.org/records/1282755).

### Inferences
- **[HYPOTHESIS]** AGC2 mechanisms worth adopting, deterministically:
  1. Update the level estimate only on confident speech frames, weighted by confidence.
  2. Commit or roll back the estimate depending on the length of the speech run, so short bursts and noises do not move it.
  3. Allow gain increases only after sustained speech; allow decreases at any time.
  4. Cap gain by noise: G ≤ N_out,max − N_est. This is the single most important safeguard against lifting the noise of a distant talker.
  5. Reset the estimators when the user changes input gain or preset.
- **[HYPOTHESIS]** AGC2 limitations for our use case:
  - Its 6 dB/s default and 4 s leak are too slow to follow a singer moving within a phrase.
  - Its noise estimator rises slowly (5 s windows) but falls instantly, so when the noise floor rises the estimate lags, and the gain can briefly lift the new noise (noise pumping) until it catches up.
  - Its RNN VAD violates the no-ML constraint and must be replaced by a deterministic detector (for example energy above the noise floor plus periodicity).
  - Like every signal-based AGC, it flattens intentional effort changes (Etter).
- **[HYPOTHESIS]** The conferencing pattern "freeze gain below a threshold, then hold and recover" (Q-SYS; Shure's post-gate AGC) should be kept: distance gain must never ride up during pauses.

### Gaps
- No official AGC2 design document or whitepaper was found; everything above comes from source code.
- Default values for Shure AGC boost and cut were not retrieved.
- Broadcast voice riders (e.g., Waves Vocal Rider) were not checked in vendor documentation.
- No published measurements of AGC noise pumping were retrieved.

---

## 6. Tools that match close and distant dialogue: what they document, and what cannot be done deterministically in real time

### Takeaway
iZotope Dialogue Match is an offline Pro Tools AudioSuite process. It learns EQ, reverb and ambience profiles from a reference clip and a target clip, then **adds** reverb and ambience to the target; it does not remove reverb. iZotope's RX De-reverb learns a per-band wet/dry ratio and a decay time; a real-time plugin exists, but iZotope recommends offline processing for best quality. Deterministic real-time de-reverberation exists (Lebart-style spectral subtraction), but it needs a T60 estimate, adds STFT latency and produces musical noise. The robust deterministic direction is therefore to level-match the far voice, restore its proximity-dependent tone, and at most make the near voice slightly *wetter*; fully "drying" a distant voice deterministically and with zero latency is not realistic.

### Cited Findings
- **[VENDOR DOC: iZotope Dialogue Match]**
  - Learns the EQ spectrum, reverb and ambience of a Reference profile and an Apply To profile, then calculates DSP settings; the result is previewed and rendered in Pro Tools.
  - Works only with audio in the Pro Tools session.
  - A dry Apply To clip paired with a reverberant Reference works best, because the plugin only adds reverb.
  - Reference clips of at least 3 s work best; clips shorter than 1 s are not learned.
  - The documentation does not describe level or loudness matching — [Matching Dialogue](https://s3.amazonaws.com/izotopedownloads/docs/dialogue-match/en/matching-dialogue/index.html).
- **[VENDOR DOC: iZotope]** Pro Tools AudioSuite is the only supported host — [How to use Dialogue Match](https://www.izotope.com/en/learn/how-to-use-dialogue-match). The Reverb module analyzes the reference's reflections and builds a matching reverb based on Exponential Audio reverbs; the Ambience module builds a noise-floor profile using RX ambience matching (product page, via search excerpt) — [Dialogue Match features](https://www.izotope.com/en/products/dialogue-match/features).
- **[VENDOR DOC: iZotope RX 6.10 De-reverb, via search excerpt]**
  - Learn analyzes the wet/dry ratio per frequency and the overall decay rate, then sets the Reverb Profile and Tail Length controls (Tail Length approximates RT60).
  - Available as a real-time plugin, but iZotope advises processing in the RX editor for highest quality.
  - RX 8/9 Advanced add a Dialogue De-reverb that needs no learned profile — [RX 6.10 De-reverb](https://s3.amazonaws.com/izotopedownloads/docs/rx610/en/27-de-reverb/index.html); [RX 8 Dialogue De-reverb](https://s3.amazonaws.com/izotopedownloads/docs/rx8/en/dialogue-de-reverb/index.html).
- **[PAPER: Lebart et al. 2001]** Deterministic monaural de-reverberation by spectral subtraction with a statistical late-reverberation model. Its musical-noise artifacts required a spectral floor and gain smoothing. It reduced reverberation significantly with little distortion, for T60 from 0.34 to 1.7 s, and depends on an estimated T60 and STFT processing (128-point window, 75% overlap) — [Lebart et al.](https://www.ee.columbia.edu/~dpwe/papers/LebBD01-ssdereverv.pdf).
- **[PAPER: Zahorik 2002]** Listeners notice DRR differences only from about 5–6 dB, so close/far DRR mismatches smaller than that may go unnoticed (abstract via PubMed) — [DOI 10.1121/1.1506692](https://doi.org/10.1121/1.1506692).

### Inferences
- **[HYPOTHESIS]** What a deterministic, zero-latency plugin can do well:
  - broadband level matching (Sections 1 and 8);
  - first-order proximity tone compensation (Section 2);
  - small static or slowly varying EQ for the far-field tone (a mild high shelf);
  - safeguards that limit how much reverberation and noise are lifted.
- **[HYPOTHESIS]** What it cannot do reliably, deterministically and in real time:
  - accurate blind DRR estimation (ACE, Section 3);
  - artifact-free removal of late reverberation with zero latency (spectral subtraction needs an STFT and produces musical noise);
  - matching the early-reflection pattern between near and far takes.
  
  iZotope's own documented design choice (Dialogue Match only adds reverb) suggests that "matching by making the dry signal wetter" is the robust direction.
- **[HYPOTHESIS]** An optional lookahead mode (up to about 40 ms) could host a mild, strictly bounded late-reverberation attenuator for far-zone frames, applied only when the DRR proxy is low. Its latency and artifacts make it unsuitable as a default.

### Gaps
- iZotope does not document how Dialogue Match or De-reverb work internally (or whether they use machine learning) beyond the statements above, and we do not speculate.
- No vendor documentation was retrieved for other real-time dialogue-matching tools.

---

## 7. Objective validation: simulating distance in test material and what to report

### Takeaway
Distance can be simulated by combining four elements:
1. a direct-path gain r_ref/r;
2. a first-order proximity filter H(kr) for the chosen polar pattern;
3. a diffuse late tail from image-method or Polack-model impulse responses, scaled so that DRR(r) = 20·log10(rc/r) for the chosen rc and T60;
4. noise that does not depend on talker distance.

Measured impulse responses such as the ACE corpus should be added. Metrics to report: residual near/far level mismatch on active speech, tonal mismatch (1/3-octave LTAS, alpha, LF index), noise rise in pauses, "effort leakage" (how much genuine effort change the distance stage wrongly removes), reverberation rise, gain stability, and step response.

### Cited Findings
- **[PAPER: Allen & Berkley 1979]** "Image method for efficiently simulating small-room acoustics," JASA 65(4):943–950. Computes the impulse response between a source and a receiver in a rectangular room; convolving it with speech simulates reverberation; a FORTRAN implementation is included (via search excerpt) — [DOI 10.1121/1.382599](https://doi.org/10.1121/1.382599).
- **[PAPER: Lebart et al. 2001]** Polack's model: late reverberation as Gaussian noise with an exponential decay set by T60. It offers a simple deterministic way to synthesize tails with a controlled T60 — [Lebart et al.](https://www.ee.columbia.edu/~dpwe/papers/LebBD01-ssdereverv.pdf).
- **[PAPER: Etter 2013]** Direct-plus-diffuse level model (eqs. 5–8) and proximity model (eqs. 10–12). The same equations can generate distance-calibrated test signals — [Etter 2013](https://zenodo.org/records/1282755).
- **[PAPER: ACE corpus]** Measured RIRs in seven rooms, each with two microphone positions, plus ground-truth T60 and DRR. Freely available under CC BY-ND 4.0 (licence per the project page, via search excerpt) — [ACE project page](https://www.imperial.ac.uk/a-z-research/speech-audio-processing/projects/ace-challenge/); positions and distances in [ACE TR, Tables 1–4](https://arxiv.org/abs/1606.03365).
- **[ESTABLISHED]** Standard level meters: ITU-T P.56 (active speech level) — [ITU-T P.56](https://www.itu.int/rec/T-REC-P.56); ITU-R BS.1770 (loudness) — [ITU-R BS.1770](https://www.itu.int/rec/R-REC-BS.1770).
- **[PAPER: Sundberg & Nordenberg 2006]** The alpha ratio (intensity above vs below 1 kHz) is an established spectral-balance measure that tracks effort — [DOI 10.1121/1.2208451](https://doi.org/10.1121/1.2208451).
- **[VENDOR DOC: WebRTC]** AGC2's default ceiling for amplified noise is −50 dBFS, a concrete reference value for a noise-rise criterion — [audio_processing.h](https://webrtc.googlesource.com/src/+/main/api/audio/audio_processing.h).

### Inferences
- **[HYPOTHESIS]** Test matrix:
  - Talker distance r ∈ {2.5, 5, 10, 20, 30, 50, 100, 200 cm}.
  - Polar pattern ∈ {omni, cardioid, figure-8}.
  - Room rc ∈ {0.3, 0.5, 1.0 m} with T60 ∈ {0.2, 0.4, 0.8 s}.
  - Noise at a fixed absolute level (e.g., 40 and 55 dB below the close-voice level), which reproduces the drop in speech-to-noise ratio with distance.
  - Movement trajectories: static, step changes (e.g., 5 → 30 cm), slow ramps, and oscillation (a singer swaying).
  - Effort conditions at a fixed distance: soft, normal and loud recordings of the same talker, used to measure effort leakage.
- **[HYPOTHESIS]** Metrics, with candidate pass criteria to be tuned by listening:
  1. Residual level mismatch |L_out(far) − L_out(near)| on P.56 active speech level (or short-term BS.1770 loudness), per distance; for example ≤ 1.5 dB inside rc and ≤ 3 dB beyond.
  2. Tonal mismatch: RMS difference of 1/3-octave LTAS over 100 Hz–8 kHz, plus separate LF (80–300 Hz) and alpha differences; for example ≤ 2 dB.
  3. Noise rise in pauses: the 10th percentile of 10 ms frame levels in non-speech, output minus input. Report it in absolute dBFS against a ceiling (e.g., −50 dBFS as in AGC2) and as the rise above the static gain.
  4. Effort leakage: (ΔL_in − ΔL_out)/ΔL_in for genuine effort changes at a fixed distance; for example ≤ 20%.
  5. Reverberation rise: change in estimated DRR or C50 of the output versus a gain-only reference, against the 5–6 dB DRR JND as a perceptual yardstick (Zahorik 2002).
  6. Gain stability: standard deviation of the distance gain over a static-distance segment, and its correlation with syllable-rate envelope (a pumping index).
  7. Tracking: time for the gain to come within 1 dB after a step change, and any overshoot.
  8. Pass/fail on whispered and unvoiced segments: the distance gain must stay frozen.

### Gaps
- No published standard test protocol for "distance compensation" was found; the metrics and thresholds above are our proposals.
- Pyroomacoustics or other simulator documentation was not checked.

---

## 8. Implications for a deterministic real-time distance compensation engine

### Takeaway
A robust non-ML design splits distance from effort using physics-grounded cues:
- **near zone** (r < about rc/3): level, plus the proximity low-frequency index for directional microphones;
- **effort discriminators**: F0 and high-frequency spectral emphasis;
- **far zone** (r > about rc/2): decay, modulation and offset-step DRR proxies.

The engine estimates a slowly varying log-distance r̂, applies the exact inverse of Etter's direct-plus-diffuse level law together with a normalized first-order proximity inverse filter, and bounds everything with WebRTC-style safeguards: gain moves only on confident voiced speech, gain is capped by the noise floor, a saturation ceiling is set at 20·log10(rc/r_ref), and the estimate freezes during pauses and whispers. Effort changes are deliberately left to the syllable-leveller and compressor stages, so the distance stage never flattens intended dynamics.

### Cited Findings
The load-bearing facts from Sections 1–7:
- Direct plus diffuse level law, compensation gain G(r) and saturation as r → ∞; DRR(r) = 20·log10(rc/r) — [Etter 2013](https://zenodo.org/records/1282755).
- First-order proximity model H(kr), corner fc, inverse C(kr) and normalized C̃(kr) — [Etter 2013](https://zenodo.org/records/1282755); about 20 dB at 100 Hz at 5 cm for a figure-8 — [SOS](https://www.soundonsound.com/techniques/proximity-effect).
- Effort signature: F0 about +5 Hz/dB, F1 about +3.5 Hz/dB, A1/A2/A3 +11/+12.4/+13 dB per +10 dB — [DOI 10.1121/1.428140](https://doi.org/10.1121/1.428140); alpha ranges 19.0 dB (F) and 11.7 dB (M) over about 28 dB of Leq — [DOI 10.1121/1.2208451](https://doi.org/10.1121/1.2208451). Listeners separate effort from distance for phonated but not whispered vowels — [DOI 10.3758/bf03194562](https://doi.org/10.3758/bf03194562).
- Blind single-channel DRR is unreliable, while T60 is feasible — [ACE TR](https://arxiv.org/abs/1606.03365).
- WebRTC AGC2 mechanisms and defaults (0.95 speech-probability threshold, 12-frame gating, 400 ms to confidence, 6 dB/s, 50 dB maximum, −50 dBFS noise ceiling) — [WebRTC AGC2 source](https://webrtc.googlesource.com/src/+/main/modules/audio_processing/agc2/).
- DRR JND 5–6 dB — [DOI 10.1121/1.1506692](https://doi.org/10.1121/1.1506692).

### Inferences

All of the following are **[HYPOTHESIS]**: a proposed original design to be validated with the Section 7 plan.

**8.1 Architecture (zero latency by default)**
- The audio path is causal: one broadband gain plus one first-order low shelf (the proximity inverse), both with smoothed, time-varying coefficients. This adds no latency.
- A sidechain analyses at a 10 ms control rate (as in AGC2). Analysis latency delays only the control signal, which is acceptable because distance changes are slower than syllables.
- Optional lookahead (up to 40 ms) delays the audio so that a re-estimated gain can be applied at the *onset* of a phrase after a pause (the talker may have moved during the silence). This is the analogue of AGC2's one-off fast ramp on the first confident frame.

**8.2 Reference ("close") state**
- Learned automatically from the first few seconds of confident voiced material, or through a "Learn close" button. It stores:
  - L_ref: active speech level of voiced frames;
  - F0_ref: median, in semitones;
  - α_ref: alpha ratio on voiced frames;
  - LFI_ref: LF proximity index, about 80–300 Hz versus 300–1000 Hz on voiced frames;
  - M_ref: modulation-band ratio, about 8–16 Hz versus 2–4 Hz envelope energy per band;
  - Δoff_ref: median offset step;
  - N: noise floor, from a minimum tracker as in AGC2.
- User parameters: polar pattern (a, b); reference distance r_ref (e.g., 5–15 cm); room preset giving rc (booth about 0.3 m, treated room about 0.6 m, untreated room about 0.4 m, or Auto from blind T60 with a conservative default of 0.8 m as Etter suggests).

**8.3 Cues and gating**
- Update only on frames that are voiced (periodicity detector), well above the noise floor (e.g., SNR > 15 dB) and part of a confident run (≥ 12 consecutive frames, as in AGC2, with commit or rollback). Unvoiced, whispered, breath and pause frames freeze all estimates.
- Aggregate cues over a sliding window of about 300–1500 ms of voiced material, so that phoneme-level variation averages out. Syllable-level dynamics belong to the syllable-leveller module, not to this one.

**8.4 Decomposition rule (core of the engine)**
1. Level change: ΔL = L − L_ref.
2. Effort part, estimated from effort-only cues:
   - ΔL_eff = w_F0·(ΔF0_st / s_F0) + w_α·(Δα / s_α).
   - s_F0 converts Liénard's 5 Hz/dB into semitones at the talker's F0: s_F0 = 12·log2(1 + 5/F0_ref) st/dB, i.e., about 0.43 st/dB at 200 Hz and 0.71 st/dB at 120 Hz (computed here).
   - s_α ≈ 0.42–0.68 dB/dB (Sundberg & Nordenberg). Talker-specific values come from calibration when available.
   - Set w_F0 = 0 in Singing mode.
3. Distance part from level: ΔL_dist = ΔL − ΔL_eff, converted to r̂_L by inverting Etter's eq. 5 for the room's rc. Clamp at the saturation ceiling: beyond rc, level carries almost no distance information.
4. Distance from proximity (directional microphones only): invert the model change in LF index, ΔLFI(r̂) = model boost(r̂) − model boost(r_ref) averaged over the LF band, to get r̂_P. This estimate is independent of level and largely of effort.
5. Distance from reverberation (far zone only): r̂_D from ΔDRR (offset-step proxy and modulation ratio relative to the reference), using Δlog10(r) = −ΔDRR/20.
6. Fusion in log-distance with zone-dependent weights. Near zone (r̂ < rc/3): r̂_L and r̂_P dominate. Transition zone: all three. Far zone (r̂ > rc/2): r̂_D and the saturating r̂_L. Weights scale with the confidence of each cue (e.g., r̂_P only if the pattern is not omni).
7. Consistency check: if r̂_L and r̂_P disagree by more than a tolerance (e.g., 6 dB equivalent), attribute the discrepancy to effort, or to a microphone or angle change, and update slowly.

**8.5 Compensation laws**
- **Level (exact inverse of Etter eq. 5):** G_dB = k_dist · [20·log10(r̂/r_ref) − 10·log10((1 + r̂²/rc²)/(1 + r_ref²/rc²))], where k_dist ∈ [0, 1] is the user's "Distance amount". The result is clamped to [−G_cut, min(G_boost, G_noise, G_sat)], with:
  - G_noise = N_out,max − N_est (the AGC2-style noise ceiling; user default −50 dBFS);
  - G_sat = 20·log10(rc/r_ref) (no boost beyond what physics can explain).
- **Tone (proximity):** apply the normalized inverse filter C̃(k·r̂) = C(k·r̂)/C(k·r_ref) (Etter eq. 14 with r_n = r_ref). Closer than the reference gives a first-order low cut; farther gives a low boost that restores close-mic warmth. Limit the LF boost (e.g., ≤ 6–9 dB) and keep a fixed protective high-pass, so that rumble and noise are not raised. Disable for omni.
- **Tone (far field, optional):** a small high shelf proportional to the estimated DRR deficit (e.g., ≤ 2–3 dB) to offset reverberant dulling. Off by default until listening tests confirm the effect.
- **Effort:** not compensated here. An "Effort preservation" control can let a fraction of ΔL_eff through to the gain if the user wants the distance stage to level some effort too. By default effort is left to the compressor and syllable leveller, so that the two stages do not fight.

**8.6 Time behaviour**
- Smooth the distance gain in the dB domain with asymmetric slew limits; the rates are user "Speed" presets (e.g., Slow 6 dB/s as in AGC2, Medium 12 dB/s, Fast 24 dB/s).
- Allow faster decreases than increases, to protect against sudden close approaches (plosives near the capsule).
- Hold the gain through pauses, never recover towards 0 dB in silence, and allow a one-off re-estimation at a confident phrase onset (better with lookahead).

**8.7 Safeguards against lifting noise and reverberation**
1. Noise ceiling: G ≤ N_out,max − N_est. The noise tracker should be minimum-based with a faster rise than AGC2's 5 s windows, to avoid lagging behind sudden noise increases.
2. Freeze on non-voiced and low-SNR frames, as in the Q-SYS and Shure post-gate behaviour.
3. Saturation ceiling G_sat = 20·log10(rc/r_ref). Optionally reduce k_dist automatically when r̂ > rc, because extra gain there raises reverberation as much as voice (the output DRR equals the far DRR).
4. A plausibility bound on the rate of distance change, since a voice cannot move tens of dB per 100 ms. Faster level jumps are treated as effort or articulation and left to the downstream dynamics.
5. Proximity-model cap below about 3–5 cm (mouth near field; DPA and SOS data).
6. Reset on input-gain or preset changes (as in AGC2).
7. Use no learned components: periodicity-based voicing and minimum-statistics noise replace AGC2's RNN VAD.

**8.8 Presets suggested by this design**
- "Podium / Moving talker": cardioid, r_ref 10 cm, rc 0.6 m, Medium speed, k_dist 0.8, noise ceiling −55 dBFS.
- "Handheld singer": cardioid or supercardioid, r_ref 5 cm, Singing mode (no F0 cue), Fast speed, LF boost cap 6 dB.
- "Booth VO (close/far takes)": omni or cardioid, rc 0.3 m, Slow speed, k_dist 1.0, far-field shelf off.
- "Room / laptop mic": omni, rc 0.8 m, Slow speed, low G_boost, strict noise ceiling.

**8.9 Validation**
- Follow the Section 7 matrix and metrics. Headline numbers to report: residual near/far mismatch per distance, effort leakage, noise rise in pauses, LF and alpha tonal mismatch, pumping index, and step-response time. Compare against two baselines: gain-only signal AGC (AGC2-like) and no processing.

### Gaps
- Every threshold, window length, weight and preset value in 8.1–8.8 is a design hypothesis without published support; all need listening tests and the Section 7 metrics.
- Talker-specific effort slopes, and effort cues for singing, were not researched.
- Real-world accuracy of the LF proximity index with human talkers (vowel, F0 and F1 confounds) and of the offset-step DRR proxy is unknown; small pilot measurements are needed before committing to the fusion weights.
- The mouth-source near-field correction (Etter AES 2012, Flanagan 1960) and frequency-dependent rc are not yet quantified.

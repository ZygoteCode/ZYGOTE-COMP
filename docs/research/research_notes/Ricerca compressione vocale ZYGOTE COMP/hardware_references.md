# Reference Hardware Compressors (Teletronix LA-2A, UREI/UA 1176 and 1176LN, dbx 160 family, SSL 4000 G-series bus compressor): engineering notes for ZYGOTE COMP

Scope: these units are studied only to understand engineering principles. ZYGOTE COMP must not clone any of them. Research was done on 2026-12-20.

Claim labels used throughout:
- **[MFR-SPEC]**: a figure or technical description from a manufacturer, reissue manufacturer or manual.
- **[MEASURED: source]**: a published measurement or measurement-based model.
- **[ESTABLISHED]**: textbook engineering knowledge, physics, or arithmetic done by the researcher (the derivation is shown).
- **[HYPOTHESIS]**: the researcher's interpretation, not directly sourced.
- **[LORE/MARKETING]**: anecdote, legend, subjective or promotional claims.
- **(secondary)**: magazines (Sound On Sound, Mix, Bonedo), retailers and encyclopedias.
- **(search excerpt)**: a fact seen only in a search-engine excerpt, because the page returned HTTP 403 or 404 to direct retrieval on 2026-12-20. Treat these with lower confidence.

Product-status note (December 2026): Universal Audio still hosts manuals and product pages for the LA-2A and 1176LN reissues. SSL's 500-series G Bus Compressor guide was last revised in June 2020. Retailers still list the dbx 160A. Current availability of each product was **not** verified.

---

## Q1. Signal path and gain-control topology (feedforward or feedback, gain element, detector, sidechain filtering, stereo linking)

### Takeaway
Three of the four units are documented as **feedback** designs, where the detector sees the gain-reduced signal: the LA-2A, the 1176 and the SSL G bus compressor. The **dbx 160 family is feed-forward**, with a log-domain true-RMS detector and an exponential-law VCA. The LA-2A and 1176 put a variable *shunt* resistance (the bottom leg of a voltage divider) ahead of a gain stage. dbx and SSL use VCAs in the signal path. The detector laws differ fundamentally:
- LA-2A: optical (electroluminescent panel driving a CdS photocell).
- SSL: full-wave peak, with "dominant"-channel stereo linking.
- dbx: log-domain RMS.
- 1176: no detector circuit was documented in the accessible sources.

### Cited Findings

**Teletronix LA-2A (UA reissue documentation)**
- [MFR-SPEC] UA's block diagram runs: input transformer → T4 optical attenuator → 12AX7A voltage amplifier → 12BH7 cathode follower → output transformer, with negative feedback around the output amplifier. The sidechain runs: Peak Reduction control → 12AX7A voltage amplifier → pre-emphasis trim → 6AQ5 driver for the electroluminescent (EL) panel, plus a stereo interconnection. Source: [UA LA-2A User's Guide, part LA2A-M01, Rev 1.3, ©2000](https://www.adorama.com/col/productManuals/UALA2AD.pdf).
- [MFR-SPEC] The T4 photocell is the **bottom (shunt) leg of a voltage divider**. Lower cell resistance means a lower output voltage from the gain-reduction stage. The cell's resistance never reaches zero, so some signal always remains. [Same manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf).
- [MFR-SPEC] UA calls the LA-2A a **"feed-back style" compressor** because the signal that drives the sidechain is affected by the gain-reduced signal. **Internal inconsistency:** the same manual's block-diagram overview says the input-transformer output feeds both the sidechain and the gain-reduction circuit, which reads like feed-forward. The detailed side-chain section and the diagram's feedback labelling say feedback. [Same manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf).
- [MFR-SPEC] The T4 does **both level detection and gain control**. The EL panel glows brighter with more drive, and the CdS photocell's resistance falls with light. A **second photocell, hand-selected to match**, is lit by the same panel and drives the gain-reduction meter. [Same manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf).
- [MFR-SPEC] The threshold is fixed. **Peak Reduction sets the sidechain gain**, so it controls both the effective threshold and the amount of compression. UA contrasts this with the 1176LN's approach of a fixed threshold plus an input-level control. [Same manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf).
- [MFR-SPEC] **Sidechain EQ (R37, "Side-Chain Pre-Emphasis"):**
  - Origin: FM broadcast pre-emphasis produces a 17 dB boost at 15 kHz and risks transmitter over-modulation.
  - R37 is factory-set to a flat sidechain (fully clockwise). Turning it counter-clockwise makes compression increasingly sensitive to high frequencies.
  - The manual adds that sidechain EQ let operators make compression more or less sensitive to voice-frequency bands. It says musical use is usually flat.
  - [Same manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf).
- [MFR-SPEC] **Stereo linking:** two units are tied at terminal 6 (stereo link) and terminal 7 (ground) with a short shielded wire. Each unit's R3 trim is adjusted until both meters read equal gain reduction at about 5 dB. [Same manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf).
- [MFR-SPEC] EL panels were designed for 120 V / 60 Hz drive (night-lights). Driving them with wide-band audio shortens their life. [Same manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf).
- (secondary) The T4 combines an EL panel with a cadmium-sulfide photoresistor. It is said to derive from optical sensors Lawrence developed for the Titan missile programme at JPL. [Wikipedia: LA-2A Leveling Amplifier](https://en.wikipedia.org/wiki/LA-2A_Leveling_Amplifier).

**UREI / Universal Audio 1176 and 1176LN**
- [MFR-SPEC] UA's historical appendix covers the design:
  - Bill Putnam did the initial design in **1966**, rooted in his 1108 preamplifier.
  - The FET is used as a **voltage-variable resistor**: gate voltage controls the drain-source resistance.
  - The main challenge was keeping the FET in its linear region to minimise distortion.
  - Putnam settled on the **FET as the bottom leg of a voltage divider placed ahead of a preamp stage**.
  - The output stage is a class A line amplifier for 600 Ω loads. Its output transformer has extra windings that provide feedback.
  - Source: [UA LA-2A manual, appendix "Creative Classics"](https://www.adorama.com/col/productManuals/UALA2AD.pdf).
- (secondary) Barry Rudolph's revision history in Mix covers topology and revisions:
  - The 1176 is **feedback-style**: level is sensed after gain reduction and used as a stable reference.
  - As compression rises, the FET diverts more signal to ground. This contrasts with the variable-mu 175/176, which change the amplifier's actual gain.
  - **Rev B:** a tap from the first preamp transistor's emitter feeds back to the FET gain-reduction stage.
  - **Rev C (9 Jan 1970):** Brad Plunkett's "LN" circuit lowers the FET's drain-source voltage to keep it linear.
  - Source: [Mix, "1176 Revision History", 1 June 2000](https://www.mixonline.com/technology/1176-revision-history-372048).
- (secondary) Sound On Sound lists the UREI 1176 as a feedback compressor. [Paul White, "Compressor topology", Sound On Sound, Feb 2023](https://www.soundonsound.com/sound-advice/compressor-topology).
- (secondary) Wikipedia (citing UA's 2009 1176LN manual and UA history pages):
  - Fixed threshold; the input control sets the amount of compression.
  - **The threshold is higher at higher ratios.**
  - Two units can be linked for stereo.
  - Source: [Wikipedia: 1176 Peak Limiter](https://en.wikipedia.org/wiki/1176_Peak_Limiter).
- [LORE/MARKETING] The only evidence found for a "peak" detector law is the product name ("Peak Limiter"). No accessible source describes the rectifier circuit. [Wikipedia: 1176 Peak Limiter](https://en.wikipedia.org/wiki/1176_Peak_Limiter).

**dbx 160 family**
- (secondary) Ian Anderson's history in Mix (posted 20 Nov 2020) covers the parts and topology:
  - **160 VU (1976):** used the first commercial Blackmer gain cell (the **200 VCA**) with its **207/208 RMS detector**. Both were discrete boards potted in metal.
  - The control voltage is derived from the input and **fed forward** to the VCA.
  - **162 (1978):** a dual RMS detector that sums both channels into one sidechain.
  - **165 (1978):** used the 202 VCA.
  - **160X:** used the 146732 VCA and 146742 RMS detector (8-pin SIP ICs), and added a TRS stereo link and external sidechain access.
  - The 160 VU had a balanced differential input (TL082, −6 dB gain), an unbalanced ground-cancelling output (+10 dB gain) and **no stereo link**.
  - Source: [Mix, "Birth of a Classic: The dbx 160 Compressor"](https://www.mixonline.com/technology/birth-of-a-classic-the-dbx-160-compressor).
- [MFR-SPEC] (search excerpt) The original 160/161 manual describes true-RMS level detection and feed-forward gain reduction. The PDF returned 404 when fetched. [technicalaudio.com dbx 160 PDF](https://www.technicalaudio.com/pdf/dbx/dbx_160.pdf).
- [MFR-SPEC] The 160A uses "True RMS Level Detection™". dbx claims it senses programme power in a way that approximates the ear's response, better than peak or average detection; the "ear" part is [LORE/MARKETING]. A front-panel SLAVE button couples two 160A units. A 160A cannot be coupled to a 160XT, 160X, 160, 161 or 162. [dbx 160A manual p.6 (manualslib)](https://www.manualslib.com/manual/452245/Dbx-160a.html?page=6).
- [MFR-SPEC] 160A stereo coupling is **"true power summing"** over a TRS jack. A separate detector (sidechain) input is provided: 400 kΩ balanced, +28 dBu maximum. [dbx 160A manual p.18](https://www.manualslib.com/manual/452245/Dbx-160a.html?page=18).
- (secondary) Sound On Sound lists the dbx 160 and its descendants as feed-forward. [SOS, Feb 2023](https://www.soundonsound.com/sound-advice/compressor-topology).
- The VCA principle, a log/antilog gain cell in series with the signal with a constant-dB-per-volt control law, is documented in Blackmer's patent US 3,714,462 (see Q4). [Google Patents US3714462](https://patents.google.com/patent/US3714462).

**SSL 4000 G-series bus compressor**
- [MFR-SPEC] SSL's 500-series module guide (V2.0, June 2020) says:
  - The design is based on the bus compressor in the **SL 4000 G Series console**.
  - The main VCA is permanently in circuit; the IN switch enables the sidechain.
  - **Stereo linking is a "dominant" sidechain.** Left and right are rectified independently by a **true-peak full-wave detector**, and the louder channel controls gain reduction for both.
  - **The knee point moves with the ratio on purpose:** a lower ratio lowers the effective threshold, to keep perceived loudness.
  - The module **"now"** has a stepped sidechain HPF.
  - Source: [SSL 500 Series G Bus Compressor Module User Guide](https://www.solidstatelogic.com/assets/uploads/downloads/SSL_500_Series_G_Comp_Module_User_Guide.pdf).
- (secondary) Sound On Sound lists the SSL G-series bus compressor as **feedback**. [SOS, Feb 2023](https://www.soundonsound.com/sound-advice/compressor-topology).
- (secondary) Hannes Bieger's Bonedo review (12 Nov 2013) of SSL's 500-series G Comp says:
  - It is a **feedback, peak-detecting** compressor.
  - The detector is fed from the output of an **auxiliary VCA**, separate from the main audio VCA. This is an inner VCA copy that closes the feedback loop.
  - It uses **THAT 2181** VCA ICs.
  - The knee is soft at low ratios and harder at high ratios (the reviewer's observation).
  - That 2013 version had **no sidechain filter**.
  - Source: [Bonedo, "SSL G Comp Bus Compressor Test"](https://www.bonedo.de/artikel/ssl-g-comp-bus-compressor-test).
- [LORE/MARKETING] (search excerpt) SSL "Bus Comp Classic" retail copy says the design puts a VCA in its feedback loop. [Sweetwater listing](https://www.sweetwater.com/store/detail/sslbuscompcl).
- (secondary, search excerpt) A 2009 UA "Ask the Doctors" webzine article says the UAD 4K bus compressor model uses a VCA with peak detection. It uses first-order filters for the fixed attack and release times and one second-order filter for the "auto" (programme-dependent) release. The page returned 404 when fetched. [UA webzine, April 2009](https://www.uaudio.com/webzine/2009/april/doctors.html).

**Cross-cutting topology principles**
- [ESTABLISHED] (secondary) Sound On Sound summarises the trade-offs:
  - Feed-forward taps the detector before the gain element; feedback taps it after.
  - Feedback corrects errors automatically, including non-linearity in the gain element.
  - Feed-forward needs precise electronics so that the control signal maps linearly to gain reduction. This is why VCA-based units suit it.
  - Feed-forward allows a look-ahead sidechain.
  - Long feedback release times can let brief peaks through.
  - Source: [SOS, Feb 2023](https://www.soundonsound.com/sound-advice/compressor-topology).
- [ESTABLISHED] Derivation for an idealised feedback compressor in the dB domain:
  - Let gain reduction GR = k·(L_out − T) when L_out > T, with L_out = L_in − GR.
  - Then dL_out/dL_in = 1/(1+k), so the **ratio = 1 + k**.
  - An ∞:1 ratio would need infinite loop gain, and look-ahead is impossible because the detector needs the output.
  - A feed-forward gain computer can produce any static curve directly, including ∞:1 and negative ratios such as dbx's −1:1.
- Reference text for digital equivalents of these topologies: D. Giannoulis, M. Massberg, J. D. Reiss, "Digital Dynamic Range Compressor Design—A Tutorial and Analysis," *J. Audio Eng. Soc.*, vol. 60, no. 6, pp. 399–408, June 2012 ([academia.edu copy](https://www.academia.edu/31481096/Digital_Dynamic_Range_Compressor_Design_A_Tutorial_and_Analysis)).

### Inferences
- [HYPOTHESIS, strongly supported] **Each unit's topology follows how accurate its gain element is.**
  - The LA-2A photocell and the 1176 JFET have non-linear, poorly controlled control laws that vary from unit to unit. UA hand-selects matched meter cells and needs an R3 stereo trim. The 1176 needed the LN circuit to keep the FET linear.
  - Feedback makes the static curve depend mostly on the loop, not on the exact law of the element.
  - The Blackmer VCA has a precise exponential (constant dB/V) law. That enables accurate feed-forward ratios, including ∞:1 and −1:1.
  - SSL had accurate VCAs yet chose feedback through an auxiliary VCA. That makes feedback a *voicing* choice for SSL, not a necessity.
- [HYPOTHESIS] **Threshold and ratio are coupled in the same direction in two units.** The 1176's threshold rises with ratio, and the SSL lowers its threshold as ratio falls. Both keep the compressed-region output level roughly comparable across ratio settings, which SSL states explicitly as its aim (keeping perceived loudness).
- [HYPOTHESIS] SSL's "true peak" wording in an analog guide means full-wave peak rectification. It is not the ITU-R BS.1770 inter-sample "true-peak" measurement.
- [ESTABLISHED] None of these topological constraints bind a digital plugin. A feed-forward gain computer can implement any static curve exactly, and "feedback-like" softness can be designed into the knee instead of emerging from loop behaviour.

### Gaps
- **LA-2A Limit/Compress switch:** the circuit mechanism is not described in the UA manual.
- **1176 detector circuit:** the rectifier type, where the attack and release RCs sit, and how the ratio buttons are implemented in the sidechain were not found. The 2009 UA 1176LN manual likely covers this but returned 403.
- **Original SSL console VCA:** the VCA type in the console is unverified. It is often said to be a dbx-era part, but that was not confirmed. The THAT 2181 refers only to the 2013 500-series module.
- **Sidechain HPF on the original console:** SSL's 2020 guide says the module "now" has one, and the 2013 review found none. This implies the original had no sidechain filter, but it was not checked against console documentation.
- **160 VU stereo linking:** Mix says it had none. The 160A manual lists the 160 among units it cannot couple with, which neither confirms nor refutes this.

---

## Q2. Documented specifications (attack/release, programme dependence, ratio, knee, threshold, THD, noise)

### Takeaway
Manufacturer figures exist for the LA-2A and 1176LN reissues, the dbx 160A and the SSL control sets. Several timing figures are nominal or contested.
- **LA-2A release:** quoted as 0.5–5 s by the UA manual, 1–15 s by other UA material, and "minutes" by UA's own engineers.
- **dbx timing:** specified as a programme-dependent, level-scaled *rate*. Release is a constant 125 dB/s on the 160A and 160XT.
- **SSL Auto release:** described only qualitatively as two-stage, programme-dependent.

### Cited Findings

**LA-2A (UA reissue manual Rev 1.3, ©2000)** ([PDF](https://www.adorama.com/col/productManuals/UALA2AD.pdf))
- [MFR-SPEC] Specification list:
  - Gain reduction up to 40 dB.
  - THD below 0.35% at +10 dBm output and below 0.75% at +16 dBm output.
  - Frequency response ±0.1 dB, 30 Hz–15 kHz.
  - Noise 75 dB below +10 dBm output.
  - Gain 40 ±1 dB.
  - Output +10 dBm nominal, +16 dBm peaks; input +16 dBm maximum; 600 Ω balanced in and out.
  - Attack specified only qualitatively ("very fast").
  - **Release about 0.06 s for 50% release and 0.5–5 s for complete release, depending on the amount of previous reduction.**
  - Tubes: 2×12AX7A, 12BH7A, 6AQ5.
- [MFR-SPEC] The same manual's appendix gives noise as "better than 70 dB below +10 dBm". This is **inconsistent** with the 75 dB on the specification page.
- [MFR-SPEC] **Ratio:** the Compress position gives a gentler curve with a low ratio, and Limit gives a higher ratio. **No numbers are given.** The manual also notes that practical knees are gentler than the idealised diagram.
- [MFR-SPEC] **CdS "two-stage decay":**
  - After the light is removed, the cell recovers quickly (40–80 ms) to about half its dark ("off") resistance. The rest of the recovery can take several seconds.
  - **"Memory":** recovery time depends on how long and how brightly the cell was lit, so release is slower after long or heavy compression.
  - UA calls this signal-dependent release critical to the unit's sound.
- (secondary/MFR, search excerpt) Will Shanks's June 2003 UA WebZine article, "Compression Obsession: The Amazing Release Character of the LA-2A", gives an **average attack of 10 ms**. It says the T4 appears to have a time constant of **several minutes**, contrary to the original manual. The page returned 404 when fetched. [UA WebZine 2003](https://www.uaudio.com/webzine/2003/june/text/content4.html).
- (MFR, search excerpt) UA's help centre says the T4 has a multi-stage release and can take a few minutes to fully recover. [UA help article](https://help.uaudio.com/hc/en-us/articles/4419496124180).
- (secondary) Wikipedia, citing UA history, gives about 60 ms to 50% release and **1–15 s** for full release. [Wikipedia LA-2A](https://en.wikipedia.org/wiki/LA-2A_Leveling_Amplifier).
- (secondary) A 2024 academic paper repeats the 10 ms average attack and the 0.06 s and 0.5–5 s release stages. [Simionato & Fasciani, arXiv:2408.12549](https://arxiv.org/html/2408.12549v1).

**1176LN (UA reissue) and history**
- [MFR-SPEC] (search excerpts of the UA manual and UA help page):
  - **Attack adjustable 20–800 µs.**
  - **Release adjustable 50 ms–1.1 s.**
  - **THD below 0.5%, 50 Hz–15 kHz with limiting, measured at the 1.1 s release setting and +22.5 dBu output.**
  - Gain 45 dB.
  - Sources: [UA 1176LN manual PDF (zzounds mirror)](https://c3.zzounds.com/media/1176LN_manual-1a90c9dff91ec30316551923e877c4d0.pdf); [UA help: 1176LN](https://help.uaudio.com/hc/en-us/articles/206007816-1176LN-Classic-Limiting-Amplifier).
  - **Conflict:** a retailer lists the gain as 50 dB. [Musician's Friend](https://www.musiciansfriend.com/pro-audio/universal-audio-1176ln-solid-state-limiting-amplifier/182110000000000).
- (secondary) Wikipedia covers ratios, knee, programme dependence, all-buttons mode and later revisions. Source: [Wikipedia 1176](https://en.wikipedia.org/wiki/1176_Peak_Limiter).
  - **Ratios** 4:1, 8:1, 12:1 and 20:1.
  - **Soft knee** with a fixed threshold.
  - **Programme-dependent release:** faster after transients, slower after sustained heavy compression (citing UA's 1176 history).
  - **All-buttons mode:** distortion rises substantially. UA's Will Shanks puts the effective ratio roughly between 12:1 and 20:1 and says attack and release also change.
  - **Rev C (LN):** Plunkett's circuitry cut noise by **6 dB** and improved linearity.
  - **Rev F:** push-pull class AB output.
  - **UA reissue:** 4 Jan 2000.
  - **Rev AE (2008):** adds a 2:1 ratio and reinstates Rev A-style programme dependency.
- (secondary) Revision chronology from [Mix, 2000](https://www.mixonline.com/technology/1176-revision-history-372048):

  | Revision | Date | Serials | Change |
  |---|---|---|---|
  | A | 20 June 1967 | 101–125 | Original design; class A output on a 2N3053 |
  | AB | 20 Nov 1967 | 125–216 | Preamp resistor values revised |
  | B | Nov 1967 – Jan 1970 | 217–1078 | All-bipolar preamp |
  | C | 9 Jan 1970 | 1079–1238 | First black face and first LN |
  | D | into 1973 | 1239–2331 | LN circuit moved onto the main PCB |
  | E | to 15 Mar 1973 | 2332–2611 | 110/220 V switchable power transformer |
  | F | from 15 Mar 1973 | 2611–7052 | Push-pull output; op-amp metering |
  | G | n/d | 7053–7651 | Differential amplifier replaces the input transformer |
  | H | n/d | 7652 on | Silver panel |

  Mix lists serial 2611 under both E and F.
- [LORE/MARKETING] UA's appendix says that, according to legend, the D and E black-face revisions sound most "authentic". [UA manual appendix](https://www.adorama.com/col/productManuals/UALA2AD.pdf).

**dbx 160 family**
- (secondary) **160 VU (1976):** threshold scale labelled 10 mV–3 V. The knee was hard: Mix says compression began abruptly at threshold. [Mix 2020](https://www.mixonline.com/technology/birth-of-a-classic-the-dbx-160-compressor).
- **Original 160 timing:** a figure of "120 dB/s release" circulates, but it is **unverified**, because the original manual was not retrievable.
- [MFR-SPEC] **160A** ([manual p.18](https://www.manualslib.com/manual/452245/Dbx-160a.html?page=18)):
  - Threshold −40 to +20 dBu.
  - Ratio continuously variable from 1:1 through ∞:1 to **−1:1**; maximum compression above 60 dB.
  - OverEasy or hard knee, selectable.
  - **Attack (programme-dependent, typical): 15 ms for 10 dB, 5 ms for 20 dB, 3 ms for 30 dB.** The extracted wording relates each figure to the amount of gain reduction or level change.
  - **Release (programme-dependent, typical): 8 ms for 1 dB, 80 ms for 10 dB, 400 ms for 50 dB, a rate of 125 dB/s.**
  - THD+N below 0.2% (typical) at 1 kHz with any amount of compression up to 40 dB.
  - Noise below −90 dBu, unweighted, 20 Hz–20 kHz, at unity gain.
  - Frequency response +0/−0.5 dB, 20 Hz–20 kHz; −3 dB points at 0.5 Hz and 90 kHz.
  - Dynamic range above 113 dB; gain −20 to +20 dB.
  - Maximum input +24 dBu; output up to +24 dBm balanced with THD below 0.3%.
  - Gain-reduction display (from p.6) reads up to 40 dB.
- [MFR-SPEC] (search excerpt) The 160XT release is also programme-dependent at 125 dB/s. [dbx 160XT manual (manualslib)](https://www.manualslib.com/manual/1392726/Dbx-160xt.html?page=18).
- **OverEasy origin: sources conflict.**
  - Mix says OverEasy first appeared on the **165 (1978)**, that the 160X adopted it later, and that the 160 VU was hard-knee. [Mix 2020](https://www.mixonline.com/technology/birth-of-a-classic-the-dbx-160-compressor).
  - The dbx company article credits the **160 (1976)** with introducing OverEasy (search excerpt). [Wikipedia: dbx (company)](https://en.wikipedia.org/wiki/Dbx_(company)).
  - Mix is the more detailed source.

**SSL G-series bus compressor**
- [MFR-SPEC] Attack, ratio and release are multi-position switches; threshold and make-up are continuous. The nominal level of the 500 module is +4 dBu. [SSL 500 G guide, 2020](https://www.solidstatelogic.com/assets/uploads/downloads/SSL_500_Series_G_Comp_Module_User_Guide.pdf).
- (secondary) Hugh Robjohns's review of the XLogic G-Series Compressor (Sound On Sound, Feb 2006) lists:
  - Threshold −15 to +15 dBu.
  - **Ratio 2:1, 4:1 or 10:1.**
  - **Attack 0.1, 0.3, 1, 3, 10 or 30 ms.**
  - **Release 0.1, 0.3, 0.6 or 1.2 s, or Auto.**
  - Make-up −5 to +15 dB; gain-reduction meter to 20 dB; maximum output +24 dBu.
  - The review says it derives from the mix-bus compressor in the G-series console centre section.
  - Source: [SOS XLogic G review](https://www.soundonsound.com/reviews/ssl-xlogic-g-series-compressor).
- (MFR, search excerpt) UA's plug-in manual describes Auto as programme-dependent and multi-stage. [UA SSL 4000 G Bus Compressor manual](https://help.uaudio.com/hc/en-us/articles/30847649785748-SSL-4000-G-Bus-Compressor-Manual).
- [LORE/MARKETING] (search excerpt) SSL's "Bus Comp Classic" copy describes two-stage release circuitry that releases louder elements faster while quieter material recovers more gradually. [Sweetwater listing](https://www.sweetwater.com/store/detail/sslbuscompcl).
- (secondary, search excerpt) SSL's later Bus+ adds an "Auto 2" setting, described as twice as fast as the standard Auto: **50 ms short and 6 s long**. [SOS review of The Bus+](https://www.soundonsound.com/reviews/ssl-the-bus-plus).
- **Conflict:** a Waves how-to page says larger peaks cause longer release times (search excerpt), while SSL's copy says louder elements release faster. [Waves](https://www.waves.com/how-to-use-ssl-bus-compressor-classic-mix-glue).
- **Discarded data:** control values extracted from the Bonedo review (ratios 1.5–10:1, release up to 1.6 s, threshold ±20 dB) contradict SSL and SOS. They are probably confused with that review's API 2500 comparison and are not used.
- **THD and noise specifications for the G bus compressor were not found.**

**Generic analog auto-release (context for the SSL and similar units)**
- (secondary) Hugh Robjohns ("Q. What does a compressor's auto-release control do?", Sound On Sound, Sept 2014) describes the mechanism:
  - Two, or sometimes three, RC time-constant networks, each with its own discharge resistor.
  - About the top two-thirds of the control voltage charges a fast-discharging capacitor, typically around 30 ms. The lower part charges a slow capacitor.
  - Result: fast initial recovery, with roughly the last 4 dB of gain reduction released over perhaps 700 ms.
  - The arrangement avoids audible pumping and is less suited to limiting.
  - Source: [SOS 2014](https://www.soundonsound.com/sound-advice/q-what-does-compressors-auto-release-control-do).

### Inferences
- [ESTABLISHED] (arithmetic) **The dbx 160A release is linear in dB.** 1 dB/8 ms, 10 dB/80 ms and 50 dB/400 ms all equal 125 dB/s. Recovery time is therefore proportional to the depth of gain reduction: 6 dB takes 48 ms and 20 dB takes 160 ms.
- [ESTABLISHED] (arithmetic) **The 160A attack speeds up with the size of the overshoot:** 10 dB/15 ms ≈ 667 dB/s, 20 dB/5 ms = 4,000 dB/s, 30 dB/3 ms = 10,000 dB/s. This matches the non-linear rise the Blackmer RMS patent describes (see Q4).
- [ESTABLISHED] (arithmetic) Timing in samples:
  - The 1176's fastest attack (20 µs) is about **0.96 sample at 48 kHz** (period 20.83 µs) and about 1.9 samples at 96 kHz.
  - The SSL's 0.1 ms attack is about 4.8 samples at 48 kHz.
- [ESTABLISHED] (arithmetic) The 160 VU threshold scale of 10 mV–3 V corresponds to about −37.8 dBu to +11.8 dBu (0 dBu = 0.775 V rms), assuming rms volts.
- [HYPOTHESIS] **The 1176 THD is specified only at the slowest release (1.1 s).** A likely reason is that faster release lets control-voltage ripple modulate the gain within each low-frequency cycle, which raises distortion. Release-dependent distortion is a design variable to measure in ZYGOTE COMP.
- [HYPOTHESIS] **The LA-2A's "50% release" is ambiguous.** The manual's spec says 0.06 s for 50% release, while its T4 description refers to the cell's resistance returning to half its dark value. Half the resistance does not equal half the gain reduction in dB. The figure should not be used as a dB-domain time constant.
- [HYPOTHESIS] **The LA-2A release has no single number:** sources give 0.5–5 s, 1–15 s and minutes. A designer should read it as a fast stage of tens of milliseconds plus a seconds-scale stage that depends on history.
- [HYPOTHESIS] **The Bus+ "twice as fast" Auto 2 (50 ms / 6 s)** would imply a standard Auto of roughly 100 ms / 12 s if read literally. This is unverified and should not be used as a specification.
- Synthesis of the cited findings (n/d = not documented in the sources reviewed):

  | | LA-2A | 1176LN | dbx 160 / 160A | SSL G bus |
  |---|---|---|---|---|
  | Gain element | CdS photocell, shunt leg of divider, ahead of a tube gain stage | JFET voltage-variable resistor, shunt leg of divider, ahead of preamp | Blackmer VCA, in series (log/antilog) | VCA (THAT 2181 in the 2013 500 module) plus auxiliary VCA for the detector |
  | Topology | Feedback (UA) | Feedback (Mix, SOS) | Feed-forward | Feedback (SOS, Bonedo) |
  | Detector | EL panel + CdS (optical integration) | n/d ("Peak" in name) | True RMS (log domain) | Full-wave peak per channel |
  | Attack | "Very fast"; ~10 ms average | 20–800 µs | 15/5/3 ms for 10/20/30 dB (160A) | 0.1–30 ms, six steps |
  | Release | 40–80 ms stage, then 0.5–5 s+ with memory | 50 ms–1.1 s, programme-dependent | 125 dB/s (160A/XT) | 0.1–1.2 s or Auto (two-stage) |
  | Ratio / knee | Compress (low) / Limit (high), no numbers; soft knee | 4/8/12/20:1, soft knee, threshold rises with ratio | 1:1 → ∞ → −1:1; hard or OverEasy | 2/4/10:1; threshold falls with ratio |
  | Stereo | Link terminal plus R3 trim | Two units linkable | Power summing (160A) | Dominant (max) channel |
  | Sidechain filter | R37 HF emphasis | n/d | External key (160X, 160A) | None originally (inferred); HPF on 2020 module |

### Gaps
- LA-2A Compress and Limit ratios in numbers, and the knee width.
- T4 variants (T4A, T4B and others) and how they differ. No source was found, so no claim is made.
- 1176LN noise specification.
- Original dbx 160 (1976) timing and THD specifications.
- SSL G bus THD and noise, Auto-release time constants and component values, the year the compressor was introduced (E versus G era) and its designer. All unverified.

---

## Q3. Published measurements (academic, AES/DAFx, reputable third parties)

### Takeaway
Published measurement work on these units is mostly **black-box or grey-box modelling from input/output recordings**, not open tables of static curves or THD versus level and frequency.
- **LA-2A:** best covered, with public recordings from SignalTrain (2019) and Simionato & Fasciani (2024).
- **1176LN:** one AES modelling paper (Gerat, Eichas & Zölzer, 2017), which is paywalled and was not reviewed.
- **dbx 160 and SSL G bus:** no peer-reviewed measurement study was found.

### Cited Findings
- [MEASURED: Hawley, Colburn & Mimilakis 2019] "SignalTrain: Profiling Audio Compressors with Deep Neural Networks", AES 147th Convention (2019), arXiv:1905.11928.
  - The analog unit was a **Universal Audio LA-2A (reissue)**, recorded across the Peak Reduction and Comp/Lim settings.
  - The authors conclude that the main characteristics were captured but audible noise remained.
  - The recordings are published on Zenodo: [record 3348083](https://zenodo.org/records/3348083) and [v1.1, 13 May 2020](https://zenodo.org/records/3824876).
  - Paper: [arXiv abstract](https://arxiv.org/abs/1905.11928).
- (search summary) Steinmetz & Reiss (2021/2022) used the SignalTrain LA-2A data for an efficient TCN model. Full bibliographic details were not verified in this pass. [arXiv:2408.12549 cites it](https://arxiv.org/html/2408.12549v1).
- [MEASURED: Simionato & Fasciani 2024] "Modeling Time-Variant Responses of Optical Compressors with Selective State Space Models", arXiv:2408.12549 (University of Oslo, preprint).
  - **Teletronix LA-2A hardware:** 20 setting combinations, 3,900 s at 48 kHz; Peak Reduction 0–100 in 10 values; Limit/Compress 0 or 1.
  - Also recorded: the UA LA-2A plug-in (200 combinations), TubeTech CL 1B hardware (81 combinations) and Softube CL 1B.
  - Datasets are stated to be public.
  - Settings with fast attack and slow release were the hardest to emulate.
  - **Caution:** the paper explains onset lag by a filament heating up. That contradicts UA's description of an electroluminescent panel that replaced earlier neon and incandescent sources. Treat that physical explanation as erroneous for the LA-2A.
  - Source: [arXiv HTML](https://arxiv.org/html/2408.12549v1).
- [MEASURED: Gerat, Eichas & Zölzer 2017] "Virtual Analog Modeling of a UREI 1176LN Dynamic Range Control System", AES Convention paper (2017), e-Library 19249.
  - Block-oriented model with parameters fitted by iterative minimisation.
  - Evaluated with objective scores and a listening test.
  - The full text is paywalled and was **not reviewed**, so no fitted values are reported here.
  - Source: [AES e-Library 19249](https://www.aes.org/e-lib/browse.cfm?elib=19249).
- Related work whose target devices were not verified:
  - Eichas, Gerat & Zölzer, "Virtual Analog Modeling of Dynamic Range Compression Systems", AES (2017). [e-Library 18628](https://www.aes.org/e-lib/browse.cfm?elib=18628).
  - Eichas & Zölzer, "Modeling of an optocoupler-based audio dynamic range control circuit", Proc. SPIE 9948, 99480W (2016). [PDF](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2017/10/Eichas-Modeling-of-an-optocoupler-based-audio-dynamic-range-control-circuit-99480W.pdf).
- (search excerpt) DAFx 2023 paper 50 presents a physically based, passive, port-Hamiltonian model of a photoresistor (vactrol) with programme-dependent dynamics. It treats the photoresistor as a two-port (electrical plus optical) and uses the LA-2A as its motivating example. The full text timed out, and the title was not verified. [DAFx23 paper 50](https://www.dafx.de/paper-archive/2023/DAFx23_paper_50.pdf).
- Wright et al. (Aalto), "Grey-box modelling of dynamic range compression": the paper exists, but the file was too large to retrieve, so its devices and results were not reviewed. [Aalto repository PDF](https://acris.aalto.fi/ws/portalfiles/portal/89253381/Wright_et_alii_GREY_BOX_MODELLING_OF_DYNAMIC_RANGE_COMPRESSION.pdf).
- UA has published its own engineers' measurement write-ups, but both are offline:
  - LA-2A release character (2003).
  - SSL hardware-versus-plug-in release comparison (2009).
  - URLs are in Q2 and Q1.

### Inferences
- [HYPOTHESIS] The public LA-2A recordings (SignalTrain; Simionato & Fasciani) can serve as a *qualitative behavioural reference* for testing whether a programme-dependent release model in ZYGOTE COMP behaves plausibly. They should not be used as a fitting target, since the product must not clone. ZYGOTE COMP's own measurement harness remains the primary verification tool.
- [HYPOTHESIS] Neural modelling papers consistently find "fast attack with slow, history-dependent release" the hardest regime to model. That points to the state-dependent part of the release, not the static curve, as the defining dynamic feature of optical compressors.

### Gaps
- No published THD-versus-level or THD-versus-frequency curves were found for any of the four units.
- No published static input/output curve tables were found, and no measured knee widths.
- No AES or DAFx measurement study of the dbx 160 or the SSL G bus compressor was found.
- The fitted parameters in Gerat et al. (2017) were not reviewed (paywall).

---

## Q4. Relevant patents (numbers, dates, what they claim)

### Takeaway
Only the dbx (David Blackmer) side has verifiable patents: the log-domain RMS detector (US 3,681,618, granted 1972) and the log/antilog VCA gain cell (US 3,714,462, granted 1973). **Both expired around 1989–1990.** UA states that Jim Lawrence originally patented the LA-2A, but **no patent number could be verified**. No patent was found for the 1176 FET circuit, the SSL bus compressor or dbx OverEasy.

### Cited Findings
- [MFR-SPEC/patent] **US 3,681,618, "RMS circuits with bipolar logarithmic converter"** ([Google Patents](https://patents.google.com/patent/US3681618)).
  - **Bibliographic data:**
    - Inventor: **David E. Blackmer**; filed **29 Mar 1971**; granted **1 Aug 1972**.
    - Filed as an individual. Later assignments: dbx Inc. (1981), BSR North America (1985), Carillon Technology (1988), Mills-Ralston (1990).
    - Expired; anticipated expiry 1 Aug 1989.
  - **Independent claim 1:** a bilateral log converter for either input polarity.
    - The log signal is amplified by a fixed gain, positive in one channel and negative in the other.
    - Each channel is half-wave rectified to give antilog currents proportional to the **square** of the input.
    - The currents are summed into a **constant-current source and a charge-storage element**. The stored voltage forces the long-term average of the summed current to equal the source current.
  - **Claim 13:** two 90°-phase-separated channels combined for an essentially ripple-free output.
  - **Description:**
    - The capacitor voltage is logarithmically related to the input's rms value, i.e. it is in dB.
    - The **rise response is non-linear**, while the **fall-back rate is set by the capacitor and the source current**.
- (secondary) The Blackmer RMS detector was invented in 1971 and works on the logarithm of the input. [Wikipedia: Blackmer RMS detector](https://en.wikipedia.org/wiki/Blackmer_RMS_detector).
- [MFR-SPEC/patent] **US 3,714,462, "Multiplier circuits"** ([Google Patents](https://patents.google.com/patent/US3714462); [uspto.report](https://uspto.report/patent/grant/3714462)).
  - **Bibliographic data:** inventor **David E. Blackmer**; filed **14 Jun 1971**; granted **30 Jan 1973**; expired.
  - **Independent claim 1:** a gain-control system made of:
    - a bipolar circuit that produces the logarithm of the input,
    - means to **add a gain-control signal** in the log domain,
    - a second bipolar circuit that produces the **antilog** of the sum.
  - **Dependent claims:**
    - Complementary (NPN/PNP) log devices in the feedback of a summing op-amp.
    - Matched, thermally coupled transistors.
    - An inverter driving the opposite-polarity path.
    - A bias network.
    - Neutralisation of collector-emitter capacitance.
  - **Description:**
    - Aims for a **constant decibels-per-volt** control law over at least ±50 dB.
    - About **29.8 mV/dB**, with a temperature coefficient of about **+0.33 %/°C**.
    - Quiescent bias of about 0.1–1 mA fills the crossover dead zone between polarities.
    - Response flat beyond 20 kHz.
    - Equivalent input noise about 3.4 µV rms at 40 dB gain over 20 kHz.
    - The patent does not itself discuss compressors.
- Later dbx-assigned patents citing US 3,681,618 (titles only; claims **not reviewed**):
  - US 4,101,849, "Adaptive filter".
  - US 4,234,804, "Signal correction for electrical gain control systems".
  - US 4,445,053, "Square law charger".
  - Source: [Google Patents US3681618, "cited by"](https://patents.google.com/patent/US3681618).
- (secondary) Mix says the Blackmer gain cell was patented in 1973 and that several key patents were later sold to THAT Corp. It does not name them. [Mix 2020](https://www.mixonline.com/technology/birth-of-a-classic-the-dbx-160-compressor).
- [MFR-SPEC] UA's reissue manual says the LA-2A was originally patented by Jim Lawrence. [UA LA-2A manual appendix](https://www.adorama.com/col/productManuals/UALA2AD.pdf).
- (search excerpt) UA history pages say Studio Electronics (later UREI) **licensed** the patent in 1967. Another source says it was **acquired** with Babcock's broadcast division. Accounts differ, and no number is given. [UA blog (404 on fetch)](https://www.uaudio.com/blog/la-2a-analog-obsession); [Vintage King](https://vintageking.com/pages/teletronix-la-2a-optical-compressor-limiter).

### Inferences
- [ESTABLISHED] **The '618 mechanism explains dbx's "dB per second" release spec.**
  - The capacitor voltage is proportional to the log of the mean-square level.
  - Discharging it with a constant current gives a **linear voltage ramp, which is linear in dB**. That is a constant dB/s release, exactly what the 160A/160XT specify (125 dB/s).
  - The charging current is the antilog of twice the log, i.e. proportional to the square of the signal. It therefore grows very fast for large overshoots, which matches the 160A's 15/5/3 ms attack figures at 10/20/30 dB.
- [ESTABLISHED] (physics) **The '462 tempco reflects BJT physics.** The +0.33 %/°C coefficient equals about 1/T at roughly 300 K, the thermal-voltage (kT/q) dependence of a bipolar log/antilog law. Digital implementations have no such drift.
- [ESTABLISHED] **The '462 principle is the analog form of computing gain in the dB domain.** Adding a control voltage to log(signal) before taking the antilog is equivalent to applying gain in dB. It is a standard digital practice, and the patents are long expired.
- [HYPOTHESIS] (not legal advice) **IP risk lies in trademarks, not these patents.**
  - The patents found are expired, so log-domain RMS detection and exponential gain laws are not encumbered by them.
  - UA states that LA-2A and 1176 are its trademarks ([UA manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf)).
  - SSL states that SSL and Solid State Logic are registered trademarks ([SSL guide](https://www.solidstatelogic.com/assets/uploads/downloads/SSL_500_Series_G_Comp_Module_User_Guide.pdf)).
  - dbx marks "True RMS Level Detection" with ™ ([160A manual](https://www.manualslib.com/manual/452245/Dbx-160a.html?page=6)). The trademark status of "OverEasy" was not verified.
  - ZYGOTE COMP's UI, presets and documentation should use neutral terms.

### Gaps
- The Teletronix/Lawrence T4 patent number, date and claims (a Google Patents search for the inventor was not completed).
- Any 1176 / UREI FET-limiter patent; none found.
- Any SSL bus-compressor patent; none found.
- Any OverEasy soft-knee patent; none found.
- The claims of the later dbx patents (US 4,101,849, US 4,234,804, US 4,445,053) were not reviewed.

---

## Q5. Which behaviours have a documented engineering rationale relevant to vocals, and which are lore?

### Takeaway
The documented, mechanism-level rationales are:
- the optical cell's fast-then-slow, history-dependent release, with its physical cause stated by UA;
- auto-release designed to avoid pumping (SOS);
- feedback for self-correction versus feed-forward for precision and look-ahead (SOS);
- RMS (power) detection (dbx patents and specifications);
- threshold that moves with ratio to preserve perceived loudness (SSL);
- sidechain frequency weighting (LA-2A R37, SSL HPF).

Claims of "transparency", "glue", "most authentic revisions", "British mode" and "RMS approximates the ear" are subjective or promotional.

### Cited Findings
- [MFR-SPEC] **LA-2A light source:** the EL panel was chosen because earlier neon and incandescent sources were slow to light up, and broadcast needed faster attack. [UA LA-2A manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf).
- [MFR-SPEC] **LA-2A release:** the CdS two-stage decay and "memory" make release slower after long or deep compression. UA calls it critical to the sound. [UA manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf). UA also calls the result more transparent than contemporary compressors, which is [LORE/MARKETING] because it is subjective.
- [MFR-SPEC] **LA-2A sidechain EQ:** it was designed to prevent FM over-modulation (17 dB pre-emphasis boost at 15 kHz). UA also says it made compression more or less sensitive to voice-frequency bands. [UA manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf).
- (secondary) **Two-stage auto release** recovers quickly after loud peaks and slowly over the last few dB, which avoids audible pumping. It is less suited to limiting. [SOS 2014](https://www.soundonsound.com/sound-advice/q-what-does-compressors-auto-release-control-do).
- (secondary, partly subjective) **Feedback versus feed-forward:**
  - Feedback is described as smoother and self-correcting, but unsuited to brickwall limiting.
  - Feed-forward is described as tighter, better for fast transients and hard limiting, and able to use look-ahead.
  - Source: [SOS 2023](https://www.soundonsound.com/sound-advice/compressor-topology).
- (secondary) **1176 LN circuit:** it was added to reduce noise (about 6 dB) and keep the FET linear. That is a documented distortion/noise rationale. [Mix 2000](https://www.mixonline.com/technology/1176-revision-history-372048); [Wikipedia 1176](https://en.wikipedia.org/wiki/1176_Peak_Limiter).
- [MFR-SPEC] **1176 attack range** is 20–800 µs, which allows control of fast transient peaks. THD is specified only at the slowest release. [UA 1176LN manual (search excerpt)](https://c3.zzounds.com/media/1176LN_manual-1a90c9dff91ec30316551923e877c4d0.pdf).
- [MFR-SPEC] **SSL threshold/ratio coupling** is intended to keep perceived loudness when the ratio changes. The **dominant-channel** sidechain makes both channels follow the louder one. [SSL guide](https://www.solidstatelogic.com/assets/uploads/downloads/SSL_500_Series_G_Comp_Module_User_Guide.pdf).
- [MFR-SPEC] + [LORE/MARKETING] **dbx 160A** says true-RMS detection senses programme *power*, which is physically grounded. It also says this approximates the ear's response, which is promotional. [160A manual](https://www.manualslib.com/manual/452245/Dbx-160a.html?page=6).
- [ESTABLISHED] **Loudness measurement standard:** ITU-R BS.1770 ("Algorithms to measure audio programme loudness and true-peak audio level") uses frequency-weighted (K-weighting) *mean-square* energy. That supports mean-square detection with frequency weighting as a better loudness proxy than peak detection. Unweighted RMS with a single time constant is not a loudness model.
- (secondary) Feed-forward is said to allow faster attack and more transparent heavy gain reduction than feedback. [Mix 2020 (Anderson)](https://www.mixonline.com/technology/birth-of-a-classic-the-dbx-160-compressor).
- **Lore and anecdote:**
  - [LORE/MARKETING] D and E black-face 1176s "sound most authentic", which UA itself calls legend ([UA manual appendix](https://www.adorama.com/col/productManuals/UALA2AD.pdf)).
  - [LORE/MARKETING] Engineer testimonials that the 1176 and LA-2A are especially good for vocals, e.g. Mike Shipley quoted in the same appendix.
  - [LORE/MARKETING] All-buttons "British mode" as a sought-after distortion effect ([Wikipedia 1176](https://en.wikipedia.org/wiki/1176_Peak_Limiter)).
  - [LORE/MARKETING] SSL as "mix glue" ([Waves](https://www.waves.com/how-to-use-ssl-bus-compressor-classic-mix-glue)).

### Inferences
- [HYPOTHESIS] **How these behaviours map to vocal events in the ZYGOTE COMP brief:**
  - **Sustained vowels versus short syllables:** history-dependent release, as in the T4 memory, the two-network auto release and the 1176's programme dependency, gives a *longer* release after sustained compression. That resists pumping and "breathing" on held notes, while short peaks recover quickly.
  - **Plosives:** these are energy bursts concentrated at low frequencies (textbook phonetics, not sourced here). A sidechain HPF, as on SSL's 2020 module, reduces low-frequency-triggered gain reduction. A fast peak stage, like the 1176's 20–800 µs attack, catches what remains.
  - **Sibilance:** HF-weighted full-band detection (LA-2A R37 turned counter-clockwise) *increases* full-band gain reduction on "s" sounds. That is exactly the behaviour the ZYGOTE brief wants to avoid, so the hardware shows what *not* to do with sibilance and argues for a separate band-limited path.
  - **Level tracking (vowels and phrases):** power-based (RMS) detection, ideally frequency-weighted, tracks loudness better than peak detection. Level-scaled attack (dbx: faster for larger overshoots) reacts gently to small changes and firmly to shouts.
  - **Breaths and quiet phrase endings:** none of the four units has a downward expander or noise-aware make-up gain. This behaviour must come from original design, not from these references.

### Gaps
- No controlled listening study was found that compares these specific release laws on vocal material. The vocal suitability of each behaviour is therefore engineering inference plus practitioner lore, not measured perception.

---

## Q6. Implications for an original vocal dynamics processor

### Takeaway
ZYGOTE COMP should take *principles* from these units, not circuits:
- **History-dependent two-stage release** (from the LA-2A and SSL Auto).
- **A fast, separate peak-control path** (from the 1176's 20–800 µs range).
- **Power/RMS-based level detection with log-domain smoothing, giving constant dB/s behaviour** (from dbx).
- **Sidechain frequency weighting** (from LA-2A R37 and the SSL HPF).
- **Loudness-preserving coupling of threshold and ratio** (from SSL and the 1176).
- **Explicit stereo-link modes** (max as on SSL, power-sum as on dbx).

Analog coloration, element non-linearity, minute-scale memory, stepped controls, negative ratios and feedback-for-stability are unnecessary for a precise, explainable, deterministic DSP design.

### Cited Findings
These are the anchors from Q1–Q5:
- **Release:** two-stage, history-dependent (LA-2A, [UA manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf)); a two-network auto release (SOS [2014](https://www.soundonsound.com/sound-advice/q-what-does-compressors-auto-release-control-do)); programme-dependent release in the 1176 ([Wikipedia](https://en.wikipedia.org/wiki/1176_Peak_Limiter)).
- **dbx 160A:** attack 15/5/3 ms for 10/20/30 dB and release 125 dB/s ([manual](https://www.manualslib.com/manual/452245/Dbx-160a.html?page=18)), explained by the log-domain RMS detector of US 3,681,618 ([Google Patents](https://patents.google.com/patent/US3681618)).
- **1176LN:** attack 20–800 µs, release 50 ms–1.1 s, THD specified at 1.1 s release ([UA manual, search excerpt](https://c3.zzounds.com/media/1176LN_manual-1a90c9dff91ec30316551923e877c4d0.pdf)).
- **SSL:** dominant peak linking, threshold coupled to ratio, sidechain HPF added in 2020 ([SSL guide](https://www.solidstatelogic.com/assets/uploads/downloads/SSL_500_Series_G_Comp_Module_User_Guide.pdf)).
- **Topology:** feed-forward allows look-ahead and precise curves; feedback self-corrects element non-linearity ([SOS 2023](https://www.soundonsound.com/sound-advice/compressor-topology)).
- **Analog limitations:**
  - Unit-to-unit variance needs hand-matched cells and stereo trims ([UA manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf)).
  - EL panels degrade under audio drive ([UA manual](https://www.adorama.com/col/productManuals/UALA2AD.pdf)).
  - All-buttons mode raises distortion ([Wikipedia](https://en.wikipedia.org/wiki/1176_Peak_Limiter)).

### Inferences

**A. Useful behaviours to adopt as principles (re-derived originally, not emulated)**
1. **History-dependent, two-stage release** [HYPOTHESIS: high value for vocals].
   - Use an explicit, deterministic state model: a fast release component, plus a slow component whose weight or charge grows with how *long* and how *deep* gain reduction has been applied.
   - *Reason:* this is the documented mechanism behind the LA-2A's signature (fast 40–80 ms stage, then seconds) and SSL Auto. It recovers quickly after short syllables and avoids pumping after sustained vowels.
   - *Original twist:* bound the memory, e.g. to at most a few seconds, so behaviour is predictable, and derive the state from interpretable quantities rather than CdS physics.
2. **A dedicated fast peak path separate from the leveling path** [HYPOTHESIS].
   - *Reason:* the 1176 shows that 20–800 µs attack controls transients. But 20 µs is about one sample at 48 kHz, and the 1176's own THD spec is given only at the slowest release.
   - Fast gain changes in the main leveler cause distortion. A short look-ahead peak stage, possibly oversampled, is cleaner. Look-ahead is a feed-forward-only capability (SOS 2023).
3. **Power-domain (mean-square / RMS) detection with log-domain smoothing for leveling** [ESTABLISHED + HYPOTHESIS].
   - *Reason:* the dbx detector tracks signal power. Smoothing in the log domain gives release linear in dB (constant dB/s) and an attack that speeds up with overshoot. Both are documented behaviours (160A specifications; US 3,681,618).
   - Add frequency weighting (BS.1770-style K-weighting is the established loudness precedent), so leveling follows perceived level rather than low-frequency energy.
4. **Level-dependent attack** [HYPOTHESIS].
   - Make attack faster for larger overshoots (dbx 160A: about 667 dB/s at 10 dB rising to 10,000 dB/s at 30 dB).
   - *Reason:* small expressive level changes are treated gently while sudden shouts or plosives are caught. This preserves expressiveness, a core ZYGOTE goal.
5. **Sidechain frequency weighting as a first-class control** [HYPOTHESIS].
   - Use a sidechain HPF to stop plosives and rumble driving gain reduction (the SSL added one in 2020).
   - *Lesson from LA-2A R37:* HF emphasis in a full-band detector causes broadband ducking on sibilance. ZYGOTE should send sibilance to a band-limited path rather than emphasise HF in the main detector.
6. **Loudness-preserving coupling of ratio and threshold, or automatic make-up gain** [HYPOTHESIS].
   - *Reason:* both the SSL (threshold falls with ratio) and the 1176 (threshold rises with ratio) were deliberately designed so that ratio changes do not swing output loudness. This is a UX principle that lets users judge the *shape* of compression rather than a loudness change.
7. **Explicit soft knee** [ESTABLISHED].
   - OverEasy, the 1176's soft knee and the knee softness of feedback designs show the value of a gradual onset.
   - Implement it as an analytic knee with a width parameter (see Giannoulis et al. 2012), not as a by-product of loop dynamics.
8. **Stereo-link modes** [HYPOTHESIS].
   - Offer *max/dominant* (SSL) and *power-sum* (dbx 160A, 162) linking for stereo vocal stacks and doubles. Default to linked for image stability.
   - Lead vocals are usually mono, so this matters mainly for buses and doubles.
9. **Feed-forward core with an exact gain computer and exact gain-reduction metering** [ESTABLISHED].
   - The LA-2A needed a hand-matched second photocell to meter gain reduction. In DSP the applied gain is known exactly. That is a usability and explainability advantage the hardware cannot match.

**B. Unnecessary behaviours (and why)**
1. **Analog coloration as part of core dynamics:** tube and transformer distortion (LA-2A THD 0.35% at +10 dBm, rising to 0.75% at +16 dBm), FET non-linearity, and all-buttons "British mode" distortion.
   - *Reason:* these are by-products or effects, not dynamics control. If coloration is ever wanted, it belongs in a separate, optional, clearly labelled stage.
2. **Minute-scale optical memory, EL panel ageing and unit-to-unit variance.**
   - *Reason:* reports range from 0.5–5 s to minutes. They are unpredictable and non-repeatable (UA needed trims and hand-matched cells). They work against deterministic, explainable DSP and reproducible sessions.
3. **Feedback topology for its own sake.**
   - *Reason:* in analog, feedback compensated for imprecise gain elements and gave stability (Mix: the 1176's sensed output as a stable reference). A digital gain stage is exact. Any audible "feedback character", such as ratio-dependent knee softness, can be designed into the static curve and ballistics explicitly. Feedback also prevents look-ahead and makes exact ratios impossible (ratio = 1 + loop gain).
4. **Fixed threshold with input drive, or sidechain-gain-only control (LA-2A, 1176).**
   - *Reason:* a hardware-era interface constraint. A direct threshold, or a level-aware target, is clearer. A "drive" macro can be offered as UX, not as an architectural requirement.
5. **Stepped attack, release and ratio values (SSL).**
   - *Reason:* a switch-hardware constraint. Continuous, smoothed parameters are better in software. Curated presets can still offer meaningful anchor values.
6. **Negative ratios (dbx 160A, −1:1) and more than 60 dB of compression range in the leveler.**
   - *Reason:* these are special effects. For vocal leveling, very high ratios belong only to a safety limiter.
7. **Broadcast-specific pre-emphasis compensation (17 dB at 15 kHz).**
   - *Reason:* specific to FM transmitters. Only the general idea of a sidechain EQ carries over.
8. **Extreme attack (≈20 µs) in the main leveling path.**
   - *Reason:* about one sample at 48 kHz. It is likely to add distortion and low-frequency gain modulation. Peak duty belongs to the dedicated look-ahead peak stage (A2).

**C. Measurement targets for ZYGOTE COMP suggested by how these units are specified** [HYPOTHESIS]
- **Release rate:** dB/s release and per-dB attack figures, as in the dbx 160A specification style, measured with tone bursts stepped 10, 20 and 30 dB above threshold.
- **Release memory:** release after short versus sustained gain reduction at equal depth, to verify the history-dependent release (A1) quantitatively.
- **Distortion versus release:** THD versus release setting at low frequencies (e.g. 50 Hz and 100 Hz), since the 1176 specifies THD only at its slowest release.
- **Stereo linking:** tests with asymmetric left/right material for both max and power-sum modes.
- **Ratio/threshold coupling:** confirm that changing the ratio keeps the integrated loudness of compressed passages within a defined tolerance.

### Gaps
- There is no perceptual evidence, such as listening tests on vocals, for the specific two-stage release constants. ZYGOTE COMP's defaults must come from its own measurements and listening tests, not from hardware lore.
- Exact SSL Auto-release time constants and exact LA-2A Compress/Limit curves remain unverified. They are not needed for an original design, but they would have been useful as sanity ranges.
- Whether the 1176 detector is a true peak detector, and how its ratio network works, is unverified. This does not affect the principles above.

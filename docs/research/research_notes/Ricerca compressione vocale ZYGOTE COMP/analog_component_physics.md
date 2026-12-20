# Analog gain-control and level-detection components in compressors: electrical behavior and virtual-analog modeling literature

Label legend (applies to every bullet): **[DATASHEET]** manufacturer datasheet, application note or official spec; **[MEASURED: source]** a measurement reported by that source; **[ESTABLISHED]** textbook physics or mathematics; **[MODEL: source]** a published digital or analytical model; **[HYPOTHESIS]** reasoning by this researcher, not tested; **[LORE]** anecdotal or industry lore. A **†** after a source means its content was seen only through a search-engine summary or snippet and was not read in full in this session; treat those items as lower confidence. "Own calculation" means arithmetic done by this researcher from the cited formula, not a figure printed in the source. Datasheet PDFs were converted with `pdftotext`; where the layout extraction scrambled table columns or lost the µ glyph, this is flagged inline.

## 1. JFET as a voltage-controlled resistor (ohmic-region equations, distortion, half-V_DS gate feedback, use in FET compressors)

### Takeaway
Below pinch-off, a JFET channel behaves as a resistor set by V_GS: r_DS ≈ r_DS(on)/(1 − V_GS/V_GS(off)). The square-law current has a −V_DS²/2 term that bends the I–V curve and produces mainly second-order (even) distortion. Feeding half of V_DS back to the gate cancels that term exactly within the square-law model. Siliconix measured the effect as distortion falling from more than 8% to under 0.5% at 2 V p-p. FET compressors (the 1176 family) use the FET as a fast gain element, but I could not verify the exact 1176 topology from a primary schematic in this session.

### Cited Findings
- [DATASHEET] Siliconix AN105 defines a voltage-controlled resistor (VCR) as a three-terminal device whose resistance between two terminals is set by the voltage on the third. In the unsaturated, pre-pinch-off region (its "Region I"), the drain–source conductance depends on V_GS and is nearly constant while V_DS stays small. r_DS is minimum (r_DS(on)) at V_GS = 0 and rises toward cutoff at V_GS = V_GS(off). — [Siliconix/Vishay AN105, "FETs as Voltage-Controlled Resistors", 10-Mar-1997](https://www.vishay.com/docs/70598/70598.pdf)
- [DATASHEET] The normalized design law (AN105 Fig. 3, plotted at V_DS ≈ 0.1 V) is r_DS ≈ r_DS(on)/(1 − V_GS/V_GS(off)). The plotted r_DS range exceeds 100:1, but the note says "for best control of rDS a range of 10:1 is normally used". — [AN105](https://www.vishay.com/docs/70598/70598.pdf)
- [DATASHEET] The Siliconix VCR family spans r_DS(on) from 20 Ω to 4,000 Ω: VCR2N 20–60 Ω, VCR4N 200–600 Ω, VCR7N 4–8 kΩ. — [AN105](https://www.vishay.com/docs/70598/70598.pdf)
- [ESTABLISHED] Square-law JFET model, linear (ohmic) region: I_D = (2·I_DSS/V_P²)·(V_GS − V_P − V_DS/2)·V_DS. Saturation region: I_D = I_DSS·(1 − V_GS/V_P)². — [Wikipedia, "JFET"](https://en.wikipedia.org/wiki/JFET)
- [DATASHEET] Distortion mechanism: the bias lines bend down as V_DS rises toward pinch-off, because the channel depletion layer grows. Pinch-off is reached when V_DS = V_GS − V_GS(off), and the bending changes r_DS during the signal swing. Distortion occurs in both the first and third quadrants. In the third quadrant the gate–channel junction starts to conduct once the drain signal exceeds the negative gate bias; in the measured VCR7N plot the forward-biased gate–drain junction shows up at about −0.6 V. — [AN105](https://www.vishay.com/docs/70598/70598.pdf)
- [DATASHEET] Linearization: a resistor divider (R2, R3) couples part of the drain signal to the gate. The resistors must be equal "so that symmetrical voltage-current characteristics are produced in both quadrants", and large enough to avoid loading: R2 = R3 ≥ 10·[R1 ∥ r_DS(max) ∥ R_L]. "Typically, 470-kΩ resistors will work well." The gate control voltage V_GG must then be about twice the V_GS needed without feedback for the same r_DS; alternatively a floating supply restores the original control range (AN105 Fig. 7). — [AN105](https://www.vishay.com/docs/70598/70598.pdf)
- [MEASURED: AN105] With a VCR7N at 2 V p-p, distortion exceeded 8% without feedback and fell below 0.5% with the feedback resistors. Table 1 (distortion vs temperature, 2 V p-p, VCR7N): without feedback, distortion ranged from 3.2% to more than 13% across −55 °C to +125 °C and the two settings r_DS = r_DS(on) and r_DS = 10·r_DS(on); with feedback it was below 0.5% in every case. The extracted table does not show which temperature belongs to which row. — [AN105](https://www.vishay.com/docs/70598/70598.pdf)
- [DATASHEET] Some nonlinearity remains in both quadrants as V_GS approaches cutoff. FETs with a higher V_GS(off) handle larger signals while staying linear. On-resistance varies with temperature inversely to drain current, and the feedback also reduces temperature-related distortion. — [AN105](https://www.vishay.com/docs/70598/70598.pdf)
- [DATASHEET†] UA 1176LN spec: attack adjustable from 20 to 800 µs, release adjustable from 50 ms to 1.1 s. — [Universal Audio help center, 1176LN](https://help.uaudio.com/hc/en-us/articles/206007816-1176LN-Classic-Limiting-Amplifier)†; the same ranges appear in [Wikipedia, "1176 Peak Limiter"](https://en.wikipedia.org/wiki/1176_Peak_Limiter)
- [LORE] Per Wikipedia, the 1176 uses a FET "in a feedback configuration" for gain reduction. Revision C's "FET feedback circuit was revised to minimize distortion". The four ratios are 4, 8, 12 and 20:1, the threshold rises with ratio, the knee is soft and release is program-dependent. Pressing all four ratio buttons ("British mode") "substantially increases harmonic distortion" and shifts bias points, attack and release; Will Shanks is quoted on this via archived Universal Audio pages. — [Wikipedia, "1176 Peak Limiter"](https://en.wikipedia.org/wiki/1176_Peak_Limiter)
- [MODEL: Gerat, Eichas & Zölzer 2017†] "Virtual Analog Modeling of a UREI 1176LN Dynamic Range Control System", AES 143rd Convention, Oct 2017, paper 9852. The authors built a parametric block-oriented grey-box model and tuned it with Levenberg–Marquardt, using only input/output measurements of a clone. It was evaluated with objective scores and a listening test, which the authors describe as "very convincing". — [AES E-Library elib 19249](https://www.aes.org/e-lib/browse.cfm?elib=19249)†
- [MODEL†] H. Antão, MSc thesis, Universidade de Aveiro, 2014 (written in Hamburg), models the 1176LN with the nodal DK method. — [ria.ua.pt thesis PDF](https://ria.ua.pt/bitstream/10773/12791/1/tese.pdf)†

### Inferences
- [HYPOTHESIS, own derivation from the cited square-law equation] Substituting V_GS = V_C + V_DS/2 cancels the quadratic term: I_D = (2·I_DSS/V_P²)·(V_C − V_P)·V_DS. This is an ideal linear resistor, r_DS = V_P²/[2·I_DSS·(V_C − V_P)], which equals r_DS(on)/(1 − V_C/V_P) with r_DS(on) = |V_P|/(2·I_DSS). That is AN105's normalized law. The half-V_DS trick is therefore exact only inside the square-law model. The residual distortion comes from departures from that model (near pinch-off, gate-junction conduction, resistor mismatch), which fits AN105's remark that nonlinearity returns as V_GS approaches cutoff.
- [HYPOTHESIS] Without feedback, the −V_DS²/2 term is an asymmetric (even-order) nonlinearity. It generates a second harmonic whose relative level is proportional to the signal swing across the FET. With partial feedback (gate fraction λ ≠ 1/2), a residual term proportional to (1 − 2λ)·V_DS² remains. In a model, λ becomes a physically meaningful "even-order amount" control.
- [HYPOTHESIS] In a series-R / shunt-FET divider, the attenuation r_DS/(R + r_DS) is not linear in dB versus V_C (r_DS ∝ 1/(1 − V_C/V_P)). A FET compressor's sidechain or feedback topology must shape the law, and part of its knee character may come from this, unlike the dB-linear law of a Blackmer VCA (Section 2).
- [HYPOTHESIS] Distortion depends jointly on the signal swing across the FET and on how close V_GS is to cutoff. In a shunt attenuator these interact: light gain reduction means high r_DS and the largest V_DS swing.

### Gaps
- I could not verify the exact 1176 FET circuit (shunt position, gate-feedback network values, FET part) from a primary schematic or the UA manual. The UA help pages returned HTTP 403, so the "FET-as-shunt attenuator with gate feedback" description remains [LORE] here.
- No measured THD-vs-gain-reduction curves for a real FET compressor were found; AN105 gives device-level data only.
- Effect of JFET parameter spread (I_DSS, V_P) on unit-to-unit compressor variation: not found.

## 2. VCAs: the Blackmer log/antilog cell, exponential (dB/V) control law, distortion, noise, control-voltage feedthrough

### Takeaway
A Blackmer VCA logs an input current with bipolar transistor junctions, adds the control voltage in the log domain, and antilogs the result. Gain is therefore exactly exponential in control voltage (dB-linear), with a constant of 6.1 mV/dB that follows kT/q at +0.33 %/°C. Modern parts are very clean: 0.0025–0.03% THD at 0 dB gain and about −98 dBV output noise. Their real-world defects are control-voltage feedthrough, signal-dependent noise modulation, and distortion when audio leaks into the control port.

### Cited Findings
- [DATASHEET] Principle: the 2180 "control[s] gain by converting an input current signal to a bipolar logged voltage, adding a dc control voltage, and reconverting the summed voltage back to a current through a bipolar antilog circuit". An internal OTA holds pin 1 at virtual ground. Q1/D1 and Q3/D3 log the input current; Q2/D2 and Q4/D4 take the antilog. An op-amp I–V converter turns the output current back into a voltage. With Ec+ = Ec− = 0 V the output current equals the input current (0 dB). — [THAT 2180 Series datasheet, Doc. 600029 Rev 02, 2008](https://thatcorp.com/datashts/THAT_2180-Series_Datasheet.pdf)
- [DATASHEET] Control law: +6.1 mV/dB at Ec+ and −6.1 mV/dB at Ec− (min 6.0, max 6.2), at T_A = 25 °C (T_CHIP ≈ 35 °C). Gain(dB) = (Ec+ − Ec−)/[0.0061·(1 + 0.0033·ΔT)], with ΔT measured from 25 °C. Temperature changes the scale factor by 0.33 %/°C, which pivots the curve about 0 dB. Gain-control linearity is 0.5% typ (2% max) over −60 to +40 dB. Gain range exceeds 130 dB. 1 kHz off-isolation is 115 dB typ (110 dB min). — [THAT 2180](https://thatcorp.com/datashts/THAT_2180-Series_Datasheet.pdf)
- [DATASHEET] 2180 THD at 1 kHz with no external trim (A / B / C grade, typ): 0 dBV in at 0 dB gain: 0.005 / 0.010 / 0.030% (max 0.010 / 0.020 / 0.050%). +10 dBV in at −15 dB gain: 0.020 / 0.030 / 0.040%. −5 dBV in at +15 dB gain: 0.020 / 0.030 / 0.040%. Slew rate 12 V/µs (R_IN = R_OUT = 20 kΩ). — [THAT 2180](https://thatcorp.com/datashts/THAT_2180-Series_Datasheet.pdf)
- [DATASHEET] The 2181 is selected on after-trim THD and control-voltage feedthrough; its external symmetry trim is set for minimum THD at 1 V, 1 kHz, 0 dB gain. THD at 1 kHz (A / B / C, typ): 0 dBV at 0 dB gain: 0.0025 / 0.004 / 0.005% (max 0.005 / 0.008 / 0.02%). +10 dBV at −15 dB: 0.018 / 0.025 / 0.035%. −5 dBV at +15 dB: 0.018 / 0.025 / 0.035%. +10 dBV at 0 dB: 0.004 / 0.006 / 0.015%. The minimum-THD trim setting "coincides closely with the setting which produces minimum control-voltage feedthrough, though the two settings are not always identical". — [THAT 2181 Series datasheet](https://thatcorp.com/datashts/THAT_2181-Series_Datasheet.pdf)
- [DATASHEET] Output noise (20 Hz–20 kHz, R_OUT = 20 kΩ) is −98 dBV typ at 0 dB gain and −88 dBV typ at +15 dB gain, for both the 2180 and the 2181. Changing the input and output resistors from 20 kΩ to 10 kΩ lowers the floor to −104 dBV typ at 0 dB gain (6 dB less) at the cost of more THD; the reverse trade is also possible. — [THAT 2180](https://thatcorp.com/datashts/THAT_2180-Series_Datasheet.pdf), [THAT 2181](https://thatcorp.com/datashts/THAT_2181-Series_Datasheet.pdf)
- [DATASHEET] Noise modulation: because of class-AB biasing, "the shot noise in the core transistors reaches a minimum with no signal, and increases with the square root of the instantaneous signal current". In an optimum circuit the floor rises only to −94 dBV with a 50 µA rms signal at unity gain, which is 4 dB of noise modulation. Driving the control port straight from a unity-gain 5534 raises it to −92 dBV (6 dB). — [THAT 2180](https://thatcorp.com/datashts/THAT_2180-Series_Datasheet.pdf)
- [DATASHEET] Control-voltage (DC) feedthrough: a small DC error term at the output changes with gain, and grows with gain. The A grade has the least feedthrough and the C grade the most. Output offset, typ (max): 2180A 0.5 (1) mV at 0 dB, 1 (3) mV at +15 dB, 3 (12) mV at +30 dB; 2180C 1.5 (3), 3 (10) and 9 (30) mV. — [THAT 2180](https://thatcorp.com/datashts/THAT_2180-Series_Datasheet.pdf)
- [DATASHEET] Control-port requirements and distortion sources:
  - The control ports drive the bases of the log and antilog transistors directly. Signal-related base currents flowing through a source impedance create signal-related control voltages and hence distortion, so the source impedance should be "well under 50 Ω".
  - An op-amp's output impedance turns inductive at high frequency and can make the VCA oscillate; a 100 Ω resistor in series with 1.5 nF to ground usually cures it.
  - "Because it is a multiplier, the 2180 produces second harmonic distortion if the audio signal itself is present at the control port… as little as 10 µV of signal can increase distortion to over 0.01%."
  - Noise on the control voltage modulates the signal, so THAT suggests processing control voltages at 10× the final constant (61 mV/dB) and attenuating just before the last driver.
  
  — [THAT 2180](https://thatcorp.com/datashts/THAT_2180-Series_Datasheet.pdf)
- [DATASHEET] Bias: a 5.1 kΩ resistor from V− with ±15 V supplies gives about 2.4 mA. Of this, 570 µA biases the IC and about 20 µA idles the core transistors; the rest is available for signal current. The parts become "ineffective at logging and antilogging at currents over 1 mA". — [THAT 2180](https://thatcorp.com/datashts/THAT_2180-Series_Datasheet.pdf)
- [DATASHEET] THAT 4301 "Analog Engine" combines a VCA, an RMS detector and three op-amps. VCA dynamic range exceeds 115 dB; THD is typically 0.003% at 0 dB gain (0 dBV, 1 kHz; max 0.007%). Gain constant is 6.5 mV/dB at T_CHIP ≈ 55 °C with a +0.33 %/°C tempco. The RMS detector covers 80 dB "for signals with crest factors up to 10". Detector-to-VCA scale-factor match is 0.985–1.015. Pairing an exponential VCA with a log detector gives a "decibel-linear" response that "simplifies the mathematics of designing the control paths of dynamics processors". — [THAT 4301 datasheet, Doc. 600069 Rev 10](https://thatcorp.com/datashts/THAT_4301_Datasheet.pdf)
- [DATASHEET] Provenance: THAT's VCAs carry the Blackmer® name, and the 2252 RMS detector is "Based on dbx technology". THAT cites G. K. Hebert, "An Improved Monolithic Voltage-Controlled Amplifier," AES 99th Convention, New York, preprint 4055, for the internal design. — [THAT 2180](https://thatcorp.com/datashts/THAT_2180-Series_Datasheet.pdf), [THAT 2252](https://thatcorp.com/datashts/THAT_2252_Datasheet.pdf)

### Inferences
- [HYPOTHESIS, own calculation] The constant 6.1 mV/dB equals 2·(kT/q)·ln(10)/20 at about 308 K: V_T ≈ 26.5 mV gives 3.06 mV/dB per junction, times 2 is 6.11 mV/dB. The 4301's 6.5 mV/dB at T_CHIP ≈ 55 °C (328 K) works out the same way (6.51 mV/dB). The 0.33 %/°C tempco is about 1/T at roughly 300 K. So the gain law is literally the junction exponential, and its temperature drift is the thermal voltage.
- [HYPOTHESIS] The Blackmer law is trivially exact in floating point (gain = 10^(dB/20)). Measured cell distortion (0.0025–0.04%) and noise (about −98 dBV at unity) sit below the noise floor of most vocal recordings. The VCA cell itself therefore adds almost no audible coloration, and the "character" of VCA compressors must come mostly from detector, sidechain and time-constant design (Section 4).
- [HYPOTHESIS] THD rises with |gain| (2180A: 0.005% at 0 dB, 0.02% at ±15 dB), so VCA distortion depends on gain reduction, but only at roughly −74 dB.
- [HYPOTHESIS] Control-voltage feedthrough (thumps on fast gain moves), noise modulation and control-port pickup are defects. They are not candidates for "coloration".

### Gaps
- Specs for the historical dbx 202 VCA were not found, and David Blackmer's original patent was not verified in this session.
- THAT 4320 was not retrieved. The harmonic composition (2nd vs 3rd dominance) shown in the 2180/2181 FFT plots could not be read from the extracted text.

## 3. CdS photoresistors, vactrols and electroluminescent panels (incl. T4/T4B): static law, asymmetric dynamics, light-history memory, temperature, published dynamic models

### Takeaway
A CdS cell's resistance falls as a power law of illumination, described by a "gamma" slope. Its response is strongly asymmetric: turn-on is about 10× faster than turn-off, both speed up at higher light levels and slow down in the cold, and the cell "remembers" recent illumination, with a resistance ratio of 1.1–1.55 depending on light level. These effects are well documented in PerkinElmer/Silonex datasheets. Published digital models are heuristic: a static power-law map plus a direction- and state-dependent first-order filter (Parker & D'Angelo 2013), or block-oriented grey-box fits (Eichas & Zölzer 2016). For the T4/T4B (LA-2A) only program-level specs are documented: 10 ms attack, 50% release in about 60 ms, full release over seconds. Its EL panel is undocumented.

### Cited Findings
- [DATASHEET] PerkinElmer photocell application notes:
  - **Gamma.** The resistance-vs-illumination slope is specified by γ, a straight line through two points on the resistance curve. PerkinElmer uses 10 lux and 100 lux (log-ratio form).
  - **Dark resistance.** Typically 500 kΩ to 20 MΩ.
  - **Temperature.** The temperature coefficient "is an inverse function of light level", so cells should run at the highest practical light level.
  - **Speed.** Rise time is the time to reach 1 − 1/e (about 63%) of final conductance. Decay is defined to 1/e; the note prints "about 73%", which is inconsistent with 1/e ≈ 37%. At 1 fc, response times are typically 5–100 ms. All materials respond faster at higher light levels and slower at lower ones. Dark storage slows response, and cells respond slower in the cold.
  - **Light history.** A cell "tends to remember its most recent storage condition (light or dark)". Typical R_LH/R_DH (resistance after long light storage over resistance after long dark storage) is 1.55 at 0.01 fc, 1.35 at 0.1 fc, 1.20 at 1 fc, 1.10 at 10 fc and 1.10 at 100 fc (column mapping read from the layout). 24 h in the dark reaches R_DH, and 24 h at about 30 fc reaches R_LH. The effect is reversible, and specs are characterized after 16 h light-adapt.
  - **Temperature range.** −40 to 75 °C.
  
  — [PerkinElmer, "Photocell Introduction" application notes (university-hosted copy)](https://wp.optics.arizona.edu/milster/wp-content/uploads/sites/48/2016/06/APP_PhotocellIntroduction.pdf)
- [DATASHEET] PerkinElmer VTL5C3/VTL5C4 catalog page (pp. 45–46). The text describes the VTL5C3 as having "a steep slope, good dynamic range, a very low temperature coefficient of resistance, and a small light history memory". The VTL5C4 has "a very low 'on' resistance, fast response time, with a smaller temperature coefficient of resistance than VTL5C1". Electro-optical table at 25 °C (row assignment inferred from the scrambled layout and cross-checked in Inferences):

  | Part | R_ON @1 mA | R_ON @10 mA | R_ON @40 mA | R_OFF @10 s (min) | Slope R@0.5 mA / R@5 mA | Dynamic range | Turn-on to 63% of final R_ON (typ) | Turn-off to 100 kΩ (max) |
  |---|---|---|---|---|---|---|---|---|
  | VTL5C3 | 30 kΩ | 5 kΩ | 1.5 kΩ | 10 MΩ | 20 | 75 dB | 2.5 ms | 35 ms |
  | VTL5C4 | 1.2 kΩ | 125 Ω | 75 Ω | printed "400 M" (see Inferences) | 18.7 | 72 dB | 6.0 ms | 1.5 s |

  R_ON values are dark-adapted typical. Other figures: LED V_F 1.65 V typ (2.0 V max) at 20 mA; cell capacitance 5 pF; isolation 2500 V rms; maximum cell voltage 250 V (VTL5C3) and 50 V (VTL5C4). Note 1: at 1 mA and below, units "may have substantially higher resistance than shown". Transfer curves are given for four light-adapt conditions (24 h at no input, 24 h at 40 mA, +50 °C, −20 °C), and response times are measured after 24 h at 40 mA. — [PerkinElmer Optoelectronics catalog page (hosted copy)](https://www.qsl.net/wa1ion/vactrol/vactrol.pdf)
- [DATASHEET] Silonex NSL-32SR2 (doc 104057 Rev 3), from the same PDF: R_ON 40 Ω at I_F = 20 mA and 140 Ω at I_F = 1 mA. R_OFF 15 MΩ, 10 s after I_F = 0 with 5 V dc on the cell. Rise time 5 ms (to 63% of final conductance at 20 mA); decay time 80 ms (to 100 kΩ after removing 20 mA). Cell temperature coefficient 0.7 %/°C for I_F > 5 mA. Maximum cell voltage 60 V; maximum LED current 25 mA. The extraction does not show which figures are min, typ or max. Caution: a search-engine summary attributed these NSL-32 figures to the VTL5C3, which is wrong. — [same PDF](https://www.qsl.net/wa1ion/vactrol/vactrol.pdf)
- [DATASHEET, via secondary source] Wikipedia's article, citing the PerkinElmer 2001 handbook, Silonex and Kriksunov:
  - Turn-off ranges from 2.5 to 1000 ms, and turn-on is about 10× faster.
  - The light-history R_max/R_min ratio is 1.5–1.6 at 0.1 lux and 1.05–1.10 at 1000 lux.
  - Resistance rises about 1% per °C at low illumination. Dark resistance drops about 10% per year of continuous operation. LED life is about 10,000 h. Cooling below −25 °C sharply lengthens response.
  - CdS reacts in about 140 ms at 25 °C. CdSe is 5–100× more sensitive with a time constant under 20 ms, but has poorer linearity and dynamic range.
  - Audio distortion is "within 0.01%" and mostly second harmonic below a threshold of 100–300 mV (depending on material). Above it, the third harmonic appears and grows with the square of voltage. About 0.1% is acceptable up to roughly 0.5 V, and DC bias changes the even/odd ratio.
  - A series divider spans about −80 dB and a shunt divider about −60 dB.
  
  — [Wikipedia, "Resistive opto-isolator"](https://en.wikipedia.org/wiki/Resistive_opto-isolator)
- [MEASURED: Eichas & Zölzer 2016] PerkinElmer VTL5C2 in a "flatline" guitar compressor:
  - R_LDR exceeds 1 MΩ for I_LED < 0.07 mA and drops below 300 Ω for I_LED > 30 mA. The LED conducts above about 1.6 V.
  - Step from 0 to 10 mA: R_LDR falls below 1 kΩ within 5 ms.
  - Step from 10 to 0 mA: R_LDR exceeds 1 MΩ only after 500 ms.
  - Whole circuit: attack settles in more than 100 ms because a capacitor (C3) across the LED smooths the drive; attack time is proportional to C3. Release is dominated by the optocoupler itself.
  
  — [Eichas & Zölzer, "Modeling of an optocoupler-based audio dynamic range control circuit," Proc. SPIE 9948, 99480W, 2016, doi:10.1117/12.2235686](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2017/10/Eichas-Modeling-of-an-optocoupler-based-audio-dynamic-range-control-circuit-99480W.pdf)
- [MODEL: Parker & D'Angelo 2013] Vactrol model in "A Digital Model of the Buchla Lowpass-Gate", Proc. DAFx-13, Maynooth, 2013. The original PDF was unreachable (dafx.de timed out), so it was read through a full-text repost.
  - **Static law**, fitted to PerkinElmer datasheet curves: R_f = A/I_f^1.4 + B, with A = 3.464 and B = 1136.212 Ω.
  - **LED**: Shockley law with I_S = 2.7551 nA, n = 3.9696, V_T = 26 mV. I_f is limited to 10 µA–40 mA.
  - **Dynamics**: a *heuristic* first-order lowpass. Its time constant switches with the sign of the input derivative: about 12 ms rising and about 250 ms falling, taken from the VTL5C3/2 datasheet. It is further modulated by the current output value, so the cell responds faster at high output values. The authors state that physical transient models are left for future work.
  - **Implementation**: the audio filter is 2× oversampled. Topology-preserving trapezoidal integrators are recommended for time-varying use.
  
  — [DAFx paper archive entry](https://dafx.de/paper-archive/details/uqLQLFI9j52bBmv10UKKMg); [full-text repost](https://archivetosho.blogspot.com/2024/09/a-digital-model-of-buchla-lowpass-gate_4.html); [McGill MUMT618 implementation report](https://www.music.mcgill.ca/~gary/courses/projects/618_2018/rohs/MUMT618_Buchla_LPG_Report.pdf)
- [DATASHEET†] Teletronix/UA LA-2A spec as listed by UA: attack 10 ms; release "0.06 seconds for 50% release; 0.5 to 5 seconds for complete release". — [Universal Audio help center, LA-2A](https://help.uaudio.com/hc/en-us/articles/206356233-Teletronix-LA-2A-Classic-Leveling-Amplifier)†. A "10 microseconds" attack figure also circulates; Wikipedia editors concluded it is a typo for 10 ms. — [Wikipedia talk page](https://en.wikipedia.org/wiki/Talk:LA-2A_Leveling_Amplifier)†
- [LORE / secondary] The T4 cell combines an electroluminescent panel that "reacts to the level of incoming audio" with a CdS photoresistor. Average attack is 10 ms. Release is about 60 ms to 50% and "1 to 15 seconds" to full, depending on previous program material (citing UA's 2025 history article and Mixdown 2024). **Conflict:** this full-release range (1–15 s) differs from UA's spec (0.5–5 s). — [Wikipedia, "LA-2A Leveling Amplifier"](https://en.wikipedia.org/wiki/LA-2A_Leveling_Amplifier)
- [MEASURED: patents, inventor-reported†] Modern powder EL lamps:
  - Higher drive frequency and amplitude raise initial brightness but shorten the half-brightness lifetime.
  - Example figures: at 120 V, 400 Hz, about 65 cd/m² and about 3,000 h half-life; at 500 Hz, about 80 cd/m² and about 2,500 h; at 700 Hz, about 100 cd/m² and about 1,500 h. — [US 8,136,278](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/8136278)†
  - Half-brightness is typically reached in 2,000–3,000 operating hours. — [US 7,915,839](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/7915839)†
  - Brightness decay depends on voltage, frequency and waveform, and is exponential in time at constant drive. — [US 7,733,017](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/7733017)†
  - Lowering drive frequency extends life. — [US 6,555,967](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/6555967)†

### Inferences
- [HYPOTHESIS, own calculation] With I_f in amperes, Parker & D'Angelo's static law gives about 56 kΩ at 1 mA, 3.3 kΩ at 10 mA and 1.45 kΩ at 40 mA. That is the same order as the VTL5C3 row (30 kΩ / 5 kΩ / 1.5 kΩ). This supports the inferred row assignment of the PerkinElmer table, and implies A has units of Ω·A^1.4. One automated summary read the units as µA, which would give absurd resistances. For the VTL5C4, the 72 dB dynamic range with R(20 mA) of about 100 Ω implies R_dark ≈ 0.4 MΩ. The printed "400 M" is therefore probably an extraction or typesetting artifact for 400 kΩ; verify against an original sheet.
- [HYPOTHESIS] Across sources the turn-off/turn-on ratio is about 10× (PerkinElmer via Wikipedia), 14× (VTL5C3: 35/2.5 ms), 16× (NSL-32: 80/5 ms) and about 100× (Eichas' VTL5C2 by their thresholds). "Release ≫ attack" is robust; the exact ratio depends on endpoint definitions (63% of conductance vs. "to 100 kΩ"), drive current and light history. The figures are not directly comparable.
- [HYPOTHESIS] Two documented facts can produce program-dependent, two-stage release without any extra circuitry. Speed rises with light level, so a brightly lit (heavily compressing) cell recovers quickly at first, then slows as it darkens. Light history also shifts resistance after long exposure (1.1–1.55×). This matches the shape of the LA-2A spec (50% in about 60 ms, full release over seconds), but no published T4 measurement in this session confirms the mechanism.
- [HYPOTHESIS] LDR waveform distortion is negligible at the small cell voltages of a shunt attenuator (under 0.01%, mostly 2nd harmonic, below 100–300 mV). The "opto sound" is therefore mainly *dynamic* (time-constant) behavior, not waveform distortion.
- [HYPOTHESIS] Temperature coefficients (0.7–1 %/°C), dark-resistance aging (−10%/yr) and EL aging (half-life of thousands of hours in modern lamps) mean physical optical compressors drift. A "T4 sound" describes a population of units, not a single reference.
- [HYPOTHESIS] If the T4's EL panel is driven by an audio-derived AC signal (consistent with "reacts to the level of incoming audio"), the EL panel's frequency dependence would weight the detector toward higher frequencies. This is unverified for the T4.

### Gaps
- No T4/T4B datasheet was found (EL drive levels, number and roles of photocells, transfer curves, time constants), and no measured luminance-vs-voltage exponent for EL panels.
- Advanced Photonix CdS datasheets and the current Excelitas VTL5C datasheet were not retrieved; only the PerkinElmer-era page was. NSL-32 min/typ/max columns are ambiguous.
- No published *physical* transient model of CdS photoconductors for audio was found; Parker & D'Angelo explicitly leave it as future work.

## 4. Rectifiers and envelope detectors: half/full-wave and precision rectifiers, RC peak detectors, log-domain true-RMS (THAT 2252 / dbx), average detectors; ripple vs response time and its distortion

### Takeaway
Analog level detection rectifies the signal (passive diode, precision op-amp, or current-mode with log conversion) and then smooths it. Smoothing creates an unavoidable trade-off between ripple (at 2f for full-wave rectification) and response time. In the THAT 2252 log-domain RMS detector, attack and release are locked to one time constant, τ = C_T·V_T/I_T, and release is a straight line in dB. Its rms ripple is V_R ≈ V_T/(4√2·π·f·τ). Ripple that reaches the gain element modulates the signal and produces low-frequency distortion: odd-order for full-wave ripple, even-order for half-wave.

### Cited Findings
- [ESTABLISHED] pn-junction (Shockley) model: I_d = I_s·(e^{V/V_t} − 1). — [Yeh, Abel & Smith, DAFx-07](https://ccrma.stanford.edu/~dtyeh/papers/yeh07_dafx_clipode.pdf). Parker & D'Angelo fit the same form to a vactrol LED with ideality factor n ≈ 3.97 ([repost](https://archivetosho.blogspot.com/2024/09/a-digital-model-of-buchla-lowpass-gate_4.html)).
- [MEASURED: Elliott, ESP AN-001, designer bench and simulation notes] Precision rectifiers:
  - The basic half-wave precision rectifier works well only below about 10 kHz and is linear only above about 10 mV.
  - At each polarity change the op-amp runs open-loop and must slew back and forward-bias the diode, so recovery "is determined by the opamp's slew rate". A clamp diode shortens it.
  - TL072-based circuits are limited to about 150 kHz. An LM1458 build of one topology still worked to 35 kHz.
  - More than about 50 dB of range with good linearity (roughly 10 mV to 3.2 V) is "unrealistic".
  - Some topologies need matched diodes, where a 10 mV mismatch is "unacceptable".
  
  — [ESP AN-001, "Precision Rectifiers"](https://sound-au.com/appnotes/an001.htm)
- [DATASHEET] THAT 2252 architecture:
  - The input current is rectified (OA1 and Q1–Q3; a mirror reverses the positive half).
  - It is logged by two diode-connected transistors in OA2's feedback, so V_log = 2V_T·ln(I_C4) − 2V_T·ln(I_S) + V2 = V_T·ln(I_C4²) + const, i.e. the log of the square.
  - A log-domain one-pole filter formed by Q6 and C_T averages it: τ = C_T·V_T/I_T = C_T·0.0259/I_T at 300 K (spec table: 0.026·C_T/I_T). The averaging is "convolution with the time weighting of a simple RC circuit".
  - Pin 6 is proportional to the log of the mean square at about 3 mV/dB, i.e. the rms value at about 6 mV/dB, so the square root "is not computed explicitly". Output scale factor is 6.1 mV/dB (6.0–6.2).
  
  — [THAT 2252 datasheet, Doc. 600032 Rev 03](https://thatcorp.com/datashts/THAT_2252_Datasheet.pdf)
- [DATASHEET] 2252 dynamics:
  - Attack and release "are locked in relationship to each other… Separate attack and release adjustments are not possible within the constraint of rms response."
  - Release is a straight line in the log domain, because an exponential decay maps to a line. Attack follows the (1 − e^{−t/τ}) curve, which the log mapping makes look steeper.
  - Ripple appears at 2f_in. For f_in ≫ 1/(4πτ), the rms ripple voltage is V_R ≈ V_T/(4√2·π·f_in·τ). (Formula reconstructed from the PDF text extraction.) Larger τ "reduce[s] ripple at the expense of longer attack and release times".
  
  — [THAT 2252](https://thatcorp.com/datashts/THAT_2252_Datasheet.pdf)
- [DATASHEET] 2252 accuracy and limits (µ glyphs recovered from the extraction):
  - Crest factor 8 at 1 dB error (feature list).
  - Maximum frequency for 1 dB additional error: 80 kHz at I_in ≥ 100 µA, 74 kHz at 10 µA, 30 kHz at 1 µA, 4 kHz at 100 nA.
  - Timing current: 1–50 µA (7.5 µA typ); "best performance normally results when 5 µA < I_T < 50 µA".
  - "A sudden 30 dB increase in input causes a 60 dB increase in charging current." The device cannot supply such peaks at high I_T, so dynamic timing becomes inaccurate, although steady state stays accurate.
  - The rectified bias current of OA1 sets a DC floor that limits low-level resolution.
  
  — [THAT 2252](https://thatcorp.com/datashts/THAT_2252_Datasheet.pdf)
- [DATASHEET] Worked example in the 4301 compressor circuit: C_T = 10 µF and I_T = 7.5 µA give a log-filter time constant of about 0.026·C_T/I_T ≈ 35 ms. — [THAT 4301](https://thatcorp.com/datashts/THAT_4301_Datasheet.pdf)
- [MEASURED: Eichas & Zölzer 2016] Analog opto-compressor detector: an inverting op-amp stage (gain −4.7) drives R7, two D9b germanium diodes and the LED in series, so the static drive is V_out = (R7·I_LED + 2·V_D + V_LED)/(1 + 4.7). A capacitor across the LED sets the attack. Their digital model uses full-wave |x| with first-order smoothing and level-dependent attack/release coefficients, plus sign-dependent coefficients "to emulate odd harmonics". — [Eichas & Zölzer 2016](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2017/10/Eichas-Modeling-of-an-optocoupler-based-audio-dynamic-range-control-circuit-99480W.pdf)
- [ESTABLISHED, bibliographic] D. Giannoulis, M. Massberg, J. D. Reiss, "Digital dynamic range compressor design—a tutorial and analysis," *J. Audio Eng. Soc.* 60(6):399–408, 2012. This is the standard reference for digital peak/RMS detector topologies, the digital counterparts of the analog circuits above; the citation is confirmed in [Eichas & Zölzer's reference list](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2017/10/Eichas-Modeling-of-an-optocoupler-based-audio-dynamic-range-control-circuit-99480W.pdf). Not re-read in this session.

### Inferences
- [HYPOTHESIS, own calculation] Release slope of a log-domain RMS detector: the mean square decays as e^{−t/τ}, so the level falls at 10·log10(e)/τ = 4.343/τ dB/s. That is about 124 dB/s for τ = 35 ms.
- [HYPOTHESIS, own calculation] Ripple in dB is about V_R/(6 mV/dB) ≈ 4.343/(4√2·π·f·τ) dB rms:
  - τ = 35 ms: about 0.07 dB rms (≈0.1 dB peak) at 100 Hz, and about 0.007 dB at 1 kHz.
  - τ = 1 ms at 100 Hz: about 2.4 dB rms, and the condition f ≫ 1/(4πτ) ≈ 80 Hz barely holds.
- [HYPOTHESIS, own calculation] Multiplying a sine by a gain rippling at 2f with peak fractional depth m gives sin ωt·(1 + m·cos 2ωt) = (1 − m/2)·sin ωt + (m/2)·sin 3ωt, i.e. a 3rd harmonic of relative amplitude m/2. For a feed-forward compressor above threshold, gain ripple in dB is (1 − 1/R) times detector ripple. Detector ripple of 0.1 dB peak (τ = 35 ms, 100 Hz) at R = 4 therefore gives roughly 0.4% 3rd harmonic. This is not negligible for vocal fundamentals in the low hundreds of Hz and should be measured in any implementation.
- [HYPOTHESIS] Half-wave rectification leaves ripple at f, which produces a 2nd harmonic. This is the same multiplier mechanism THAT documents for audio leaking into a VCA control port. The rectifier type thus sets the order of ripple-induced distortion.
- [ESTABLISHED / HYPOTHESIS] Classic diode–RC peak detector:
  - Attack τ_a ≈ (R_source + r_diode)·C; release τ_r = R_discharge·C.
  - The diode's exponential I–V makes the effective attack level-dependent, with a dead zone of a few V_t at low levels unless a precision rectifier is used.
  - Slew-limited precision rectifiers under-read at high frequency and low level (ESP). That is a *defect*, not a feature.
- [ESTABLISHED / HYPOTHESIS] For a sine, an average-responding detector reads 2/π of peak, an RMS detector 1/√2, and a peak detector 1. The detectors diverge for high-crest-factor material, so consonants and plosives receive different gain reduction under average, RMS and peak detection.

### Gaps
- No primary measurement of THD versus time constant in an analog compressor was retrieved. The ripple-distortion numbers above are calculations and need verification.
- Historical (pre-THAT) dbx RMS detector specs were not found.

## 5. Op-amp and capacitor non-idealities that measurably matter in dynamics circuits

### Takeaway
The documented non-idealities that matter all sit in the *control path*: op-amp slew and bandwidth in precision rectifiers, rail clipping in sidechain amplifiers, op-amp output impedance and noise at VCA control ports, and leakage in timing capacitors. I found no source showing an audible effect of dielectric absorption in compressor detectors.

### Cited Findings
- [MEASURED: Elliott, ESP AN-001] Precision-rectifier recovery after each polarity change is set by op-amp slew rate; few op-amps suit operation much above 15 kHz in meter-amplifier topologies. — [ESP AN-001](https://sound-au.com/appnotes/an001.htm)
- [DATASHEET] VCA control ports need a driver impedance well under 50 Ω, and an op-amp's inductive high-frequency output impedance can make the VCA oscillate. Noise in the control path becomes noise modulation of the audio; as little as 10 µV of audio on the control port raises THD above 0.01%. — [THAT 2180](https://thatcorp.com/datashts/THAT_2180-Series_Datasheet.pdf)
- [DATASHEET] Timing capacitors:
  - C_T is "commonly 1 µF or larger" and therefore "often a polarized electrolytic or tantalum".
  - "Leakage in CT will add to IT, so low-leakage electrolytics or tantalums are preferred." Premium low-leakage electrolytics have "largely superseded" tantalum, and a rating of at least 15 V is recommended.
  - The OA3 input bias (about 100 nA typ) adds to I_T, so I_T should stay above about 1 µA.
  
  — [THAT 2252](https://thatcorp.com/datashts/THAT_2252_Datasheet.pdf)
- [MEASURED: Eichas & Zölzer 2016] In the opto compressor, the measured static curve departed from the ideal-op-amp prediction between −15 and −5 dB input, because the op-amps were clipping. At a higher supply voltage (V_cc ≈ 20 V) the error decreased. — [Eichas & Zölzer 2016](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2017/10/Eichas-Modeling-of-an-optocoupler-based-audio-dynamic-range-control-circuit-99480W.pdf)

### Inferences
- [HYPOTHESIS] In an analog compressor these effects alter *where and how fast gain reduction happens* rather than the audio waveform directly:
  - Rectifier slew under-reads high frequencies.
  - Sidechain clipping bends the static curve at high levels and caps the drive.
  - Capacitor leakage shifts time constants.
- [HYPOTHESIS] In a digital design these are defects to avoid. The only one with a plausible musical role is a soft ceiling on the gain-reduction drive, which emulates sidechain clipping and limits the maximum gain-reduction depth or rate.

### Gaps
- Dielectric absorption and capacitor-distortion work (Bateman's capacitor studies; D. Self, *Small Signal Audio Design*) was not retrieved. Its relevance to detector timing, for example slow "creep" after release, is unestablished; this is **[HYPOTHESIS]** only.

## 6. Audio transformers: core saturation (flux ∝ V/f), hysteresis (Jiles–Atherton), frequency response, harmonic signatures, digital models

### Takeaway
Core flux density is proportional to V/f (B_peak = E_rms/(4.44·f·N·A)). Transformer distortion is therefore dominated by low-frequency, high-level saturation: equal distortion needs about half the voltage per octave lower. On top of that sits low-level hysteresis distortion at all frequencies. Both are symmetric, so odd harmonics (mostly 3rd) dominate unless there is DC. The bandwidth is set by primary inductance at the low end and leakage inductance at the high end. A Jiles–Atherton model integrates into nonlinear state-space circuit solvers with Newton iteration (Holters & Zölzer 2016), but no CPU cost figures were found.

### Cited Findings
- [ESTABLISHED] Universal EMF equation: E_rms = 2π·f·N·A·B_peak/√2 ≈ 4.44·f·N·A·B_peak, so at a given voltage peak flux density scales as 1/f. Lower frequency raises magnetizing current (the article's figure shows "overexcitation… caused by decreased frequency"), and higher frequency lets a given core handle more without saturating. — [Wikipedia, "Transformer"](https://en.wikipedia.org/wiki/Transformer)
- [MEASURED / LORE: Elliott, ESP] Audio transformer behavior:
  - Distortion "is mainly a low-frequency problem" from saturation at high levels; hysteresis adds low-level distortion at any frequency.
  - Worked example: if 5 V at 40 Hz gives 10% distortion, about 2.5 V at 20 Hz or 1.25 V at 10 Hz gives the same.
  - About 100 mV of DC usually causes gross distortion, and infrasonic energy can saturate the core, so a high-pass filter ahead of the transformer is advised.
  - One test transformer measured 2.9% THD at 30 Hz, "almost completely 3rd harmonic". IMD is much lower than the low-frequency THD would suggest.
  - Low-frequency response is limited by primary inductance and high-frequency response by leakage inductance. One unit showed a self-resonance near 500 kHz (+6.75 dB), tamed with a Zobel network.
  - At low frequency, maximum level, source impedance and distortion are interdependent; required inductance is proportional to impedance and inversely proportional to frequency.
  - Bill Whitlock (Jensen) is quoted: distortion is "highly frequency dependent, so is far less intrusive than an equal amount of distortion from an amplifier".
  
  — [ESP, "Audio Transformers"](https://sound-au.com/articles/audio-xfmrs.htm)
- [LORE, manufacturer statements†] Whitlock: high-level distortion comes from core saturation, very low-level distortion from magnetic hysteresis, and Jensen heat-treats core material to reduce hysteresis distortion. — [AudioTechnology interview](https://audiotechnology.com/?p=28448)†; [Tape Op interview](https://new.tapeop.com/interviews/104/bill-whitlock-bonus)†
- [MODEL: Holters & Zölzer 2016] "Circuit Simulation with Inductors and Transformers Based on the Jiles-Atherton Model of Magnetization," Proc. DAFx-16, Brno.
  - **Equations**: Langevin function L(x) = coth(x) − 1/x and anhysteretic magnetization M_an = M_s·L((H + αM)/a). An irreversible component governed by k (loop width) and α (inter-domain coupling) is set to zero when M − M_an and dH have opposite signs; reversible fraction c. All of this is recast as a time-differential element for the authors' generalized nonlinear state-space framework (ACME.jl; Holters & Zölzer, EUSIPCO 2015) and solved by Newton iteration with an analytic Jacobian.
  - **Parameter sets**: from Jiles & Atherton 1986, M_s = 1.6·10⁶ A/m, a = 1.1·10³ A/m, α = 1.6·10⁻³, k = 4.0·10², c = 0.17 (converted). From Deane 1994, M_s = 2.75·10⁵ A/m, a = 14.1 A/m, α = 5.0·10⁻⁵, k = 17.8, c = 0.55, A = 4.54·10⁻⁵ m².
  - **Transformer test**: 230:23 turns at f_s = 44.1 kHz with a 5 V sine. At 1 kHz the circuit almost perfectly achieves the 1/10 scaling; at 100 Hz "the saturation of the core yields a very non-linear behavior".
  - **Numerics**: the Langevin function and its derivatives need series forms near zero (|x| < 10⁻⁴), and the residual is scaled (10⁻⁴/M_s).
  - **Limitations**: only simple topologies in which the field of all windings is combined; no gyrator-capacitor mapping; no CPU figures reported.
  
  — [Holters & Zölzer, DAFx-16 PDF](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2017/10/Holters_jamodel_DAFx16.pdf)
- [MODEL†] R. C. de Paiva, J. Pakarinen, V. Välimäki, M. Tikander, "Real-time audio transformer emulation for virtual tube amplifiers," *EURASIP J. Adv. Signal Process.* 2011:347645. Per the abstract-level summary, the practical designs tested introduced distortion only at low frequencies, and frequency-dependent losses are attributed to magnetizing inductance, eddy currents and hysteresis. — [Springer link](https://link.springer.com/article/10.1155/2011/347645)† (full text blocked by an authentication redirect)
- [MODEL†] Najnudel & Müller (DAFx-20) proposed a power-balanced dynamic model of ferromagnetic coils and list Jiles–Atherton, gyrator-capacitor and Preisach as the main nonlinearity options. — [DAFx-20 paper 33](https://dafx2020.mdw.ac.at/Proceedings/papers/DAFx2020_paper_33.pdf)†
- [MEASURED†] A Huddersfield master's thesis concluded that transformer distortion can be audible, depending on program material. — [L. Woods, thesis](https://eprints.hud.ac.uk/35000/1/FINAL%20THESIS%20-%20Louis%20Woods.pdf)†
- [MODEL†] Chowdhury's DAFx-19 analog-tape model solves Jiles–Atherton hysteresis in real time with user-selectable solvers. — [DAFx archive](https://dafx.de/paper-archive/details/Z5Ow_E5YHVxvndTAyeEuzA)†; [ChowTape manual](https://ccrma.stanford.edu/~jatin/chowdsp/Products/ChowTapeManual.pdf)†

### Inferences
- [HYPOTHESIS] Because flux is proportional to ∫v·dt, a "flux-domain" model reproduces the V/f law by construction: a leaky integrator, then a static saturating magnetization curve (tanh or Langevin), then the resulting magnetizing current loading a source-impedance divider. It would also reproduce the halve-the-level-per-octave contour in Elliott's example. A source-impedance parameter maps onto Whitlock's statement that low-frequency distortion depends on drive impedance.
- [ESTABLISHED / HYPOTHESIS] Symmetric saturation and hysteresis generate odd harmonics (3rd dominant, as in ESP's 30 Hz measurement). DC bias or asymmetry adds even harmonics.
- [HYPOTHESIS] On vocals, a transformer model would act mainly on low-frequency, high-level events such as plosives and proximity-effect bass, and stay nearly transparent at mid and high frequencies. Those are exactly the events ZYGOTE COMP aims to control. Coloration should therefore sit *after* plosive and low-frequency handling, with an infrasonic high-pass filter, or the stage will add distortion "bloom" precisely on the problem events.

### Gaps
- Whitlock's "Audio Transformers" chapter (Jensen) was not retrieved; both Jensen URLs returned 404. The de Paiva et al. full text was not retrieved.
- No datasheet THD-versus-frequency curves for a specific audio transformer were obtained. No CPU benchmark for Jiles–Atherton in real time was found.

## 7. VA modeling approaches applied to compressors and their components (wave digital filters, nodal DK / state-space, grey-box, black-box): accuracy, CPU cost, stability, aliasing and oversampling

### Takeaway
White-box circuit models (nodal DK / state-space, WDF) can be accurate, but they solve nonlinear equations every sample and need heavy oversampling. Eichas reports that a white-box state-space compressor model needed circuit-specific simplifications to run in real time. Grey-box block-oriented compressor models fitted to measurements reach "barely noticeable" differences (PEAQ ODG −0.33 to −0.74) at very low cost, and match black-box accuracy at under 10% of the operations. Aliasing is driven by the strength of the nonlinearity, not by the solver. For memoryless nonlinearities, antiderivative antialiasing reduces the oversampling needed.

### Cited Findings
- [MEASURED: Yeh, Abel & Smith 2007] Diode-clipper ODE benchmark (base rate 48 kHz):
  - Implicit methods (Backward Euler, Trapezoidal, BDF2) are A-stable, so low sampling rates stay bounded at a cost in accuracy and aliasing, but they need per-sample iteration. Explicit methods need very high rates for stability.
  - Oversampling required: Forward Euler 38× (38 function calls per sample); RK4 30× (120); Backward Euler 8× (19.2, at 1.2 Newton iterations); semi-implicit Backward Euler 8× (16).
  - Aliasing "is more a function of the nonlinearity than of the method" and sets the minimum oversampling.
  - The static-nonlinearity (waveshaper) approximation's error is "typically less than −40 dB".
  - The trapezoidal rule adds no artificial damping (it is the bilinear transform), while Backward Euler and BDF2 damp high-frequency poles.
  - Newton iterations per sample at 8× were 1.035–1.381 for the test signals.
  - Conclusion: "the simplest possible method that produces stable output should be used to save computational cost."
  
  — [Yeh, Abel & Smith, "Simulation of the diode limiter in guitar distortion circuits by numerical solution of ordinary differential equations," DAFx-07](https://ccrma.stanford.edu/~dtyeh/papers/yeh07_dafx_clipode.pdf)
- [MODEL: Kröning, Dempwolf & Zölzer 2011, as characterized by Eichas & Zölzer 2016] The MXR DynaComp was modeled as a nonlinear state-space system. It "delivers convincing results but is not very efficient… for every time sample, a set of nonlinear equations has to be solved by an iterative nonlinear solver. To achieve a practical real-time model, circuit specific simplifications had to be made." — [Kröning et al., DAFx-11, pp. 205–208](https://www.dafx.de/paper-archive/2011/Papers/22_e.pdf) (PDF unreachable in this session); [Eichas & Zölzer 2016](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2017/10/Eichas-Modeling-of-an-optocoupler-based-audio-dynamic-range-control-circuit-99480W.pdf)
- [MODEL: Eichas & Zölzer 2016] Grey-box compressor:
  - **Structure**: peak detector, measured static input-to-gain lookup table with pre- and post-gains, three combined one-pole attack/release smoothing filters, and a measured FIR filter (exponential sweep, 48 kHz) for the linear response.
  - **Fitting**: staged Levenberg–Marquardt fits on envelope error, then time-domain MSE.
  - **Results on independent signals**: ESR 0.0174 (guitar), 0.024 (bass, low) and 0.0326 (bass, high); PEAQ ODG −0.456, −0.332 and −0.742. The authors judge that "only an experienced listener will be able to hear the difference".
  - **Caveats**: ESR and correlation track perceived error poorly, and PEAQ ODG saturates, so it is unsuitable as a cost function.
  
  — [Eichas & Zölzer 2016](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2017/10/Eichas-Modeling-of-an-optocoupler-based-audio-dynamic-range-control-circuit-99480W.pdf)
- [MODEL†] Wright & Välimäki, "Grey-Box Modelling of Dynamic Range Compression," DAFx-22, Vienna, pp. 304–311 (CC BY). The grey-box model combines signal-processing blocks with machine learning and reaches "accuracy comparable to a black-box baseline while requiring less than 10% of the number of operations per sample". — [Aalto research portal](https://research.aalto.fi/en/publications/grey-box-modelling-of-dynamic-range-compression/)†; [PDF](https://acris.aalto.fi/ws/portalfiles/portal/89253381/Wright_et_alii_GREY_BOX_MODELLING_OF_DYNAMIC_RANGE_COMPRESSION.pdf)† (PDF exceeded the fetch size limit)
- [MODEL] Steinmetz & Reiss: a modified temporal convolutional network (TCN) with sparse, rapidly dilated kernels models the LA-2A, is "capable of real-time operation on CPU", and trains on about 10 minutes of data. No numeric real-time factor appears in the abstract. — [arXiv:2102.06200 (AES 152nd Conv. version)](https://arxiv.org/abs/2102.06200)
- [MODEL: Gerat et al. 2017†] 1176LN grey-box model; see Section 1. — [AES elib 19249](https://www.aes.org/e-lib/browse.cfm?elib=19249)†
- [MODEL: Parker & D'Angelo 2013] A heuristic vactrol model with a topology-preserving (trapezoidal) filter, recommended for time-varying operation, and 2× oversampling of the nonlinear audio filter; "computationally cheap enough" for a standard computer-music setup. — [DAFx archive](https://dafx.de/paper-archive/details/uqLQLFI9j52bBmv10UKKMg); [repost](https://archivetosho.blogspot.com/2024/09/a-digital-model-of-buchla-lowpass-gate_4.html)
- [MODEL: Holters & Zölzer 2016] The ACME.jl framework derives nonlinear state-space models automatically from schematics (EUSIPCO 2015), and Jiles–Atherton elements plug into it with Newton iteration. — [DAFx-16 PDF](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2017/10/Holters_jamodel_DAFx16.pdf)
- [ESTABLISHED] Antiderivative antialiasing (ADAA): Parker, Zavalishin & Le Bivic, "Reducing the Aliasing of Nonlinear Waveshaping Using Continuous-Time Convolution," DAFx-16, introduce first-order ADAA for memoryless nonlinearities as an alternative to oversampling. Bilbao, Esqueda, Parker & Välimäki, "Antiderivative Antialiasing for Memoryless Nonlinearities," *IEEE Signal Processing Letters*, 2017, extend it to second and third order "with considerable improvement". The method needs the antiderivative in closed form or as a lookup table. — [DAFx archive entry](https://dafx.de/paper-archive/details/vem_XXF5qBbfiWOH2RVVAA)†; [Chowdhury ADAA notebook](https://ccrma.stanford.edu/~jatin/Notebooks/adaa.html)†
- [ESTABLISHED, bibliographic; not re-read in this session] Foundational references:
  - A. Fettweis, "Wave digital filters: Theory and practice," *Proc. IEEE* 74(2), 1986.
  - K. J. Werner, *Virtual Analog Modeling of Audio Circuitry Using Wave Digital Filters*, PhD thesis, Stanford University (CCRMA), 2016.
  - D. T. Yeh, J. S. Abel, J. O. Smith, "Automated physical modeling of nonlinear audio circuits for real-time audio effects—Part I: Theoretical development," *IEEE Trans. Audio, Speech, Lang. Process.* 18(4), 2010 (the nodal DK method).
  - M. Holters, U. Zölzer, "Physical modelling of a wah-wah effect pedal as a case study for application of the nodal DK method to circuits with variable parts," DAFx-11, 2011.

### Inferences
- [HYPOTHESIS] In a compressor, the audio path is mostly linear time-varying (signal times slow gain). Only the gain element's waveform nonlinearity (the FET V_DS term, transformer saturation) needs oversampling or ADAA. The sidechain's nonlinearities (rectifiers, LED, opto map) produce a low-bandwidth control signal that can run at a decimated control rate once its input is band-limited.
- [HYPOTHESIS, own calculation] Harmonics of order N from in-band content up to f_max alias back into the band only if f_s,os − N·f_max < f_max, so alias-free operation needs f_s,os ≥ (N + 1)·f_max. For f_max = 20 kHz, 2× oversampling at 96 kHz covers N ≤ 3 (80 kHz needed), but not tanh-like nonlinearities of unbounded order, which need more oversampling or ADAA.
- [HYPOTHESIS] Very fast gain changes (1176-class attack down to 20 µs) widen the gain signal's bandwidth to several kHz. Signal × gain then creates wideband sidebands, so oversampling the gain multiplication may be warranted for very short attack settings.
- [HYPOTHESIS] For an original plugin, the documented grey-box blocks (detector, static curve, multi-pole asymmetric smoothing, LTI coloration filters) are both the best-documented cost/accuracy trade-off and natural design primitives. White-box solvers are justified only for a small, specific nonlinear element.

### Gaps
- None of the fetched sources gave CPU benchmarks (µs per sample, real-time factor) for WDF or DK compressor models, or a head-to-head WDF-vs-DK comparison on a compressor.
- The Wright & Välimäki device list and metrics, and the Kröning et al. gain-element details, were not verified in full text.

## 8. Implications for an optional circuit-inspired coloration stage

### Takeaway
For vocals the behaviors most worth modeling are *dynamic*, not waveform distortion: opto-style asymmetric, level- and history-dependent release; log-domain RMS detection; and, optionally, controlled detector-ripple and FET-style even-order color. VCA non-idealities, LDR waveform distortion, EL-panel effects, op-amp slew and capacitor effects are defects or undocumented, and should not be emulated. Transformer saturation is a low-priority, low-frequency-only option that must sit after plosive handling. Every model below can be built cheaply from documented equations. Each must be described as "circuit-inspired" or "datasheet-informed", never as a reproduction of a named unit, unless validated against a measured physical reference.

### Cited Findings
- [DATASHEET] Documented transfer laws available for direct use: the Blackmer gain law at 6.1 mV/dB ([THAT 2180](https://thatcorp.com/datashts/THAT_2180-Series_Datasheet.pdf)); the log-domain RMS law τ = C_T·V_T/I_T with locked attack and release and ripple V_R ≈ V_T/(4√2·π·f·τ) ([THAT 2252](https://thatcorp.com/datashts/THAT_2252_Datasheet.pdf)); and the JFET law r_DS ≈ r_DS(on)/(1 − V_GS/V_GS(off)) with half-V_DS feedback ([AN105](https://www.vishay.com/docs/70598/70598.pdf)).
- [DATASHEET / MEASURED] Documented opto dynamics usable as targets: VTL5C3 turn-on 2.5 ms and turn-off 35 ms; NSL-32 5 ms / 80 ms; turn-on about 10× faster than turn-off; light-history ratio 1.1–1.55; LA-2A attack 10 ms and 50% release 0.06 s, with a conflicting full-release range (0.5–5 s from UA vs 1–15 s on Wikipedia). — [PerkinElmer/Silonex PDF](https://www.qsl.net/wa1ion/vactrol/vactrol.pdf); [PerkinElmer app notes](https://wp.optics.arizona.edu/milster/wp-content/uploads/sites/48/2016/06/APP_PhotocellIntroduction.pdf); [Wikipedia, Resistive opto-isolator](https://en.wikipedia.org/wiki/Resistive_opto-isolator); [Wikipedia, LA-2A](https://en.wikipedia.org/wiki/LA-2A_Leveling_Amplifier)
- [MODEL] Existing cheap model templates: Parker & D'Angelo's static law plus direction- and state-dependent one-pole ([repost](https://archivetosho.blogspot.com/2024/09/a-digital-model-of-buchla-lowpass-gate_4.html)); the Eichas & Zölzer grey-box chain with its ESR/ODG validation protocol ([SPIE 2016](https://www.hsu-hh.de/ant/wp-content/uploads/sites/699/2017/10/Eichas-Modeling-of-an-optocoupler-based-audio-dynamic-range-control-circuit-99480W.pdf)); and oversampling and solver evidence from [Yeh et al. 2007](https://ccrma.stanford.edu/~dtyeh/papers/yeh07_dafx_clipode.pdf).

### Inferences
All entries below are **[HYPOTHESIS]**: design recommendations derived from the cited findings, untested. Cost notes are qualitative engineering estimates, not measurements.

| # | Behavior | Worth modeling for vocals? | Cheapest defensible model | Cost / aliasing | How to validate | Permitted claim |
|---|---|---|---|---|---|---|
| 1 | Log-domain RMS detection (2252-type) | **Yes**, as a detector mode, not as coloration | One-pole low-pass on x² in the linear domain, then 10·log10. Equivalent to the datasheet log-domain filter; attack and release locked by one τ. | One multiply-add per sample plus one log (can run at control rate). Control path only, so no audio aliasing. | Tone-burst test shaped like 2252 Fig. 5 (+10 dBV 100 ms burst, then −30 dBV). Release must be a straight line at 4.343/τ dB/s. Ripple versus f and τ must follow the datasheet formula. | "RMS detection per the published log-domain law" |
| 2 | Detector ripple turning into harmonics (analog-style low-frequency "grit") | **Optional; off in clean mode.** Calculation (Section 4) suggests about 0.4% 3rd harmonic at 100 Hz for τ = 35 ms, 4:1 | Expose the ripple deliberately: feed the gain computer from a minimally smoothed full-wave (odd harmonics) or half-wave (even harmonics) envelope with a "ripple amount" control. Clean mode uses a ripple-free envelope (analytic-signal magnitude or heavier smoothing with look-ahead). | Gain-signal bandwidth rises; may need 2× oversampling at the gain multiply. | THD versus frequency, time constant and ratio, measured on sines from 80 to 1000 Hz and compared with the m/2 calculation. Listening tests on sustained vowels. | "analog-style detector ripple (modeled)" |
| 3 | Opto (CdS/vactrol) dynamics: power-law static map, asymmetric and level-dependent speed, light history | **Yes**: the most vocal-relevant documented behavior (smooth, program-dependent release) | Drive d → conductance state G with a one-pole whose τ switches on direction (τ_on ≪ τ_off) and shrinks as G grows (Parker & D'Angelo heuristic). Static map R = A·I^−γ + B with γ ≈ 1.4 (Parker & D'Angelo). Optional slow "history" state (tens of seconds to minutes) scaling τ_off and R by 1.0–1.55 (PerkinElmer ratio range). Gain = divider or op-amp law, as in Eichas eq. 4. | A few multiplies and one pow/exp per update. Can run at control rate (every 8–32 samples) because dynamics are ≥ ms. No audio-path nonlinearity. | Simulate LED-current steps 0 → 20 mA → 0 and check 63% rise and decay-to-100 kΩ times fall inside documented ranges (2.5–6 ms on; 35 ms to 1.5 s off by part type). Check the turn-off/turn-on ratio is ≥ 10. Treat program-level behavior (50% release in about 60 ms; full release in seconds) only as a target range; the sources conflict. | "opto-inspired / photocell-informed dynamics", never "T4" or "LA-2A" |
| 4 | LDR waveform distortion | **No**: below 0.01%, mostly 2nd harmonic, under 100–300 mV | none | none | none | none |
| 5 | EL panel frequency dependence and aging (T4) | **No**: no T4 data | At most an explicit, honestly named sidechain high-frequency emphasis EQ | none | none | Do not claim |
| 6 | JFET-VCR even-order color (V_DS² term, incomplete half-V_DS cancellation) | **Optional**, subtle | Series-R / shunt-FET divider solved in **closed form** per sample. With V_GS = V_C + λ·V_DS, the square-law node equation (V_in − V)/R = K·[2(V_C − V_P)·V − (1 − 2λ)·V²] is quadratic in V, so no iteration is needed. λ = 0.5 gives a linear VCR; λ < 0.5 adds 2nd harmonic. Clamp near pinch-off and at about −0.6 V gate conduction (AN105). | One square root per sample. A quadratic doubles bandwidth: 2× oversampling suffices at 44.1/48 kHz (N = 2), or use first-order ADAA. | Spectrum must be 2nd-harmonic dominant, with level rising with signal amplitude at the FET node. Reproduce the AN105 trend qualitatively (λ = 0: several %; λ = 0.5: below 0.5% at equivalent swing). | "FET-style even-order color", never "1176" |
| 7 | VCA cell non-idealities (feedthrough, noise modulation, 0.003–0.04% THD) | **No**: below vocal noise floors; defects | Ideal dB-linear gain, 10^(dB/20) | none | none | none |
| 8 | Transformer low-frequency saturation (V/f) | **Optional, low priority**; acts on plosives and proximity-effect bass | Flux domain: leaky integrator (corner well below 20 Hz, prevents DC drift), then static magnetization curve (tanh or Langevin), then magnetizing current through a source-impedance parameter (divider). Place *after* plosive / low-frequency control, with an infrasonic high-pass in front. | A few ops plus one transcendental. Unbounded-order nonlinearity: 2–4× oversampling or ADAA. | At fixed THD, input level must halve per octave down (ESP: 5 V at 40 Hz ≈ 2.5 V at 20 Hz ≈ 1.25 V at 10 Hz). Spectrum 3rd-harmonic dominant with no DC (ESP: 2.9% at 30 Hz, almost all 3rd). Transparent at 1 kHz at nominal level. Raising source impedance must raise low-frequency distortion. | "transformer-inspired saturation" |
| 9 | Transformer hysteresis (Jiles–Atherton) | **No for v1** (possibly a later "HQ" option) | Holters & Zölzer element with Newton iteration and an analytic Jacobian; series-expanded Langevin near 0 | High: iterations, oversampling, numerical care. No published real-time CPU figure found. | Reproduce B–H loops with the published parameter sets (J&A 1986; Deane 1994) before any audio claims. | none |
| 10 | Op-amp slew, dielectric absorption, capacitor leakage | **No**: defects affecting the control path | none | none | none | none |
| 11 | Sidechain op-amp clipping (soft ceiling on gain-reduction drive) | **Optional** | Soft-limit the control signal before the gain computer | negligible | Static-curve bending at high input, as in Eichas' measured vs ideal curve | "drive-limited sidechain" |

- **Validation protocol for any coloration mode.**
  1. Static curve: 1 kHz sine from −60 to +6 dB input, as Eichas measured.
  2. Step and tone-burst responses plotted in dB versus time.
  3. THD and IMD versus level, frequency and gain reduction.
  4. Aliasing: high-level exponential sine sweep to 20 kHz at 44.1 and 48 kHz, with inharmonic products reported against the oversampled reference, following the Yeh et al. methodology.
  5. Where a physical reference exists: ESR plus PEAQ ODG (the Eichas protocol), knowing that ESR and correlation are perceptually weak and ODG saturates.
  6. Listening tests (for example MUSHRA) before any perceptual claim.
- **Claim discipline.** Unless items 1–5 are run against a *measured physical unit*, the documentation should say "inspired by the documented behavior of [component class]", citing the datasheet law used. It should never say "models/emulates [product]". Opto time constants from datasheets describe *components*, not *compressors*: in the Eichas circuit the measured attack was 10× slower than the bare optocoupler because of C3.
- **Placement for vocals.** Coloration that responds to low-frequency energy (items 2 and 8) should follow ZYGOTE COMP's plosive and low-frequency handling. Otherwise it would turn the very events the processor aims to control into distortion.

### Gaps
- No measured data for a real T4/T4B or EL panel. Opto targets therefore rest on component datasheets (VTL5C, NSL-32) and conflicting program-level specs (UA vs Wikipedia).
- The ripple-to-harmonic estimate (item 2) and the closed-form FET solve (item 6) are this researcher's derivations. Both must be verified numerically before inclusion.
- No published CPU figures for real-time Jiles–Atherton or WDF/DK compressor models were found to anchor cost estimates. They should be measured in the project per the "measure before optimizing" rule.
- Audibility thresholds for each coloration on vocal material (for example, the THD level at which ripple-induced 3rd harmonic becomes audible on a sustained vowel) were not researched here; they need listening tests.

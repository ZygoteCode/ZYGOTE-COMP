# ZYGOTE COMP — Registro di sviluppo

Formato: data · milestone · cosa è stato fatto · evidenza (comando/test/misura) · problemi aperti.

---

## 2026-12-20 · M1 · Ispezione ambiente
- Repository: cartella nuova `Desktop\Developing\ZYGOTE-COMP` (nessun file preesistente).
- Compilatore: Visual Studio Community 2026 (18.13), toolset MSVC 14.52.37025 (anche 14.44).
  `cl` non è nel PATH di sistema: gli script importano l'ambiente da `vcvars64.bat`.
- CMake: 4.1.2 di sistema (non conosce il generatore VS 2026); **CMake 4.3.1-msvc1 e Ninja 1.13.2
  inclusi in VS** → usati dagli script.
- Windows SDK 10.0.26100.0. Git presente, rete disponibile.
- JUCE: assente → clonato **9.0.7** (ultima release; licenza AGPLv3 / JUCE 9 commerciale).
  Cambi rilevanti rispetto a JUCE 8: `AudioProcessor` nel modulo `juce_audio_processors_headless`,
  `createEditor()` privato (usare `createEditorAndMakeActive()`), flag splash screen ignorato.
- VST3 SDK: versione 3.8.0 inclusa in JUCE, licenza **MIT** (verificata nei file `LICENSE.txt`).
- Catch2 **3.16.1** clonato.
- Python 3.11.9; creato `.venv` con uv: NumPy 2.4.6, SciPy 1.17.1, Matplotlib 3.11.2.
- Host VST3 installati utili per i test: REAPER, Cubase 14, Ableton Live 12 Suite, FL Studio 2026,
  Cakewalk Sonar, Audition. pluginval non presente.

## 2026-12-20 · M1 · Ricerca
- Cinque filoni di ricerca con fonti verificate, note in `docs/research/research_notes/…`:
  hardware di riferimento; fisica dei componenti; letteratura DSP; analisi del segnale vocale;
  prodotti commerciali e metodi di validazione. Ogni affermazione è etichettata (specifica del
  produttore, misura pubblicata, conoscenza stabilita, ipotesi, lore).
- Conseguenze sul progetto: banda di rivelazione plosive separata (60 Hz) dalla banda di taglio;
  default sibilanti 6 kHz a banda larga; stato "basso livello" per i respiri; inviluppo di attività
  da 30 ms come ITU-T P.56; tempi del leveler negli intervalli di Souza (2002); baseline C
  (Giannoulis 2013) ed E (doppio front-end con congelamento) aggiunte; congelamento nelle pause
  dichiarato come tecnica nota degli AGC broadcast, non come invenzione.

## 2026-12-20 · M1→M2 · Scheletro compilabile
- CMake: `zygote_dsp` (C++20 senza JUCE), `zygote_plugin_shared` (INTERFACE), plugin
  `ZygoteComp` (VST3 + Standalone), `zygote_render`, `zygote_tests`, `zygote_plugin_tests`.
- Evidenza: `scripts\build.ps1` → VST3 e Standalone compilati, 4/4 test d'integrazione verdi
  (layout mono/stereo, trasparenza e latenza zero di default, round-trip dello stato).
- Primitivi DSP (`OnePole`, `AttackRelease`, `Svf`, curve statiche, budget): 10 casi di test,
  241 542 asserzioni verdi (complementarità SVF a 1e-12, risposte analitiche, stabilità sotto
  modulazione, continuità C1 delle curve, costanti di tempo a 44,1/48/96/192 kHz).

## 2026-12-20 · M2 · Baseline, renderer, harness
- Baseline A (smooth decoupled, Giannoulis 2012), A′ (smooth branching), B (RMS), C (fattore di
  cresta, Giannoulis 2013), D (doppio release), E (doppio front-end di Moore con override a +8 dB
  e congelamento), opzione HPF del sidechain per confronti equi.
- `zygote_render` (WAV PCM/float, telemetria NPY + metadati JSON), harness Python
  (`Analysis/Python/zc`), report `Analysis/Reports/generated/m2_baselines/report.md`.
- Evidenza (unit test + harness): curve statiche entro 0,01 dB con DC per tutte le baseline;
  su sinusoide A/B/C/D/E entro 0,02 dB, A′ 0,84 dB sotto per il noto comportamento del rivelatore
  branching sui picchi periodici (documentato); τ63 entro 0,25 % a 44,1–192 kHz; GR applicata =
  telemetria entro 2·10⁻⁶ dB; uscita identica per qualunque partizione in blocchi; zero
  allocazioni durante `process()`.

## 2026-12-20 · M3 · Nucleo AVDA e prime misure
- Implementati Phrase Memory, rivelatori (articolazione, sibilanti, plosive), Leveler a due stati
  con congelamento e sollievo, Peak Engine con limitatore di sicurezza, coordinatore con budget,
  strategie dei modi, Amount, lift, Auto Gain basato su loudness, bypass con crossfade, telemetria.
- Integrazione plugin: 23 parametri con ID stabili, `ParameterReader` senza allocazioni, meter
  lock-free, stato versionato. Test d'integrazione: trasparenza bit-esatta ad Amount 0, bypass
  esatto, latenza 0, invarianza ai blocchi a livello di plugin, tutte le 6 frequenze.
- **Correzioni trovate dalle misure** (ognuna con causa radice verificata):
  1. *Inviluppi peak-riding nei rapporti fra bande*: ρ_p sottostimato di ~7 dB (fattore di cresta
     diverso fra bande). → Inviluppi a potenza media con τ comune 5 ms.
  2. *Congelamento troppo debole*: f = 0,8·0,6 interpolato sui coefficienti raddoppiava appena τ.
     → interpolazione geometrica di τ, piena forza da Phrase Memory ≥ 50 %.
  3. *Limitatore di sicurezza sul segnale prima del taglio pop* → riferito all'uscita reale.
  4. *Rivelatore del Peak Engine senza HPF* → HPF del sidechain anche sul percorso di picco.
  5. *Maschere e taglio pop costruiti come x − m·LP(x)*: amplificano sopra il taglio (+1,8 dB a
     m = 1), sui pop forti la maschera aumentava la GR. → complemento della banda opposta,
     (1−m)·x + m·HP(x), mai sopra guadagno 1 (test dedicato).
- Corpus sintetico etichettato (sintesi a formanti, sibilanti, occlusive, pop a impulso di
  pressione, respiri, pause, canto con vibrato) e varianti di stress; metriche vocali con verità
  nota; confronto a pari lavoro (GR vocali = 6 dB) con baseline A–E (+HPF) e ablazione per motore.
  Risultati e limiti: `Analysis/Reports/M3_REPORT.md`.

## 2026-12-20 · M6/M7 · Preset e interfaccia
- Preset JSON v1 (schema, nome, categoria, descrizione, sorgente, risultato, limiti, parametri),
  fabbrica incorporata nel binario, utente in `Documenti/ZYGOTE COMP/Presets/User`, preferiti,
  salva/rinomina/duplica/elimina (cestino). Libreria di fabbrica **122 preset** in 8 categorie,
  scritta a mano in `Presets/Authoring/factory_presets.py`.
- Test di regressione: ogni preset carica, produce uscita finita, GR entro budget, livello entro
  ±18 dB dell'ingresso su materiale standard, identica bit per bit fra due esecuzioni. Il test ha
  trovato un errore d'autore (Lo-Fi Squash 20,6 dB sotto l'ingresso), corretto.
- GUI: LookAndFeel grafite/metallo, meter con balistica e hold, vista dinamica con contributi
  separati (leveler, picco, sibilanti, plosive, lift), stato dei motori, manopole con tooltip e
  focus da tastiera, selettore modi (clic = strategia + valori consigliati; Ctrl+clic = solo
  strategia), barra preset, sezione avanzata, ridimensionabile 900×600…1920×1280.
  Strumento `zygote_ui_snapshot` per revisione visiva senza host.

## 2026-12-20 · M4/M5/M8 · Colorazione, AUTO, qualità
- M4: stadio di colorazione opzionale (FET-inspired: armonica pari crescente con la GR, senza DC;
  Transformer-inspired: saturazione solo sotto 200 Hz), identità esatta a drive 0, dissolvenza fra
  modelli. Parametri `character` e `drive`; preset "FET-Style Grab", "Transformer Warmth" (123 totali).
- M5: `VoiceAnalyzer` (statistiche solo su voce attiva, triplo buffer lock-free), raccomandazioni
  deterministiche, `AutoController` con isteresi, override manuale, Auto Amount, Apply Recommended;
  funziona anche a editor chiuso (timer del processore a 2 Hz).
- M8: misura CPU (`zygote_perf`, `Analysis/Reports/PERF_M8_baseline.md`): ~1,2 % di un core a
  44,1/48 kHz stereo con impostazioni pesanti, ~2,6–3 % a 96 kHz, ~5–6 % a 192 kHz. Test di hosting
  VST3 del bundle compilato (identità, latenza 0, ≥25 parametri, bypass, elaborazione a 4
  frequenze, stato). Totale: **58/58 test verdi**.
- Ancora da fare in M8: pluginval / validatore Steinberg (download da approvare), prove manuali in
  REAPER/Cubase/Ableton/FL, corpus vocale reale, test d'ascolto.

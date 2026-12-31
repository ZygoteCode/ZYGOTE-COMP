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

## 2026-12-20 · M10 (v0.2) · Sillabe forti/deboli e voce lontana/vicina
**Richiesta del proprietario**: portare sillabe forti e deboli allo stesso livello (e viceversa) e la
voce lontana dal microfono al livello di quella vicina, con controlli personalizzabili, preset nuovi
e aggiornamento di quelli esistenti; da ora ogni blocco di lavoro va committato e pubblicato, e a
fine giro esce una release (non pre-release) con README aggiornato.

**Ricerca** (2 agenti in parallelo, note con fonti etichettate in `docs/research/research_notes/
Livellamento sillabe e distanza voce/`, sintesi in RESEARCH §8): rivelazione dei nuclei sillabici,
accento e loudness, compressione sillabica e comodulazione, integrazione temporale della loudness,
prior art; legge di distanza con distanza critica (Etter 2013), effetto di prossimità, stima cieca
di DRR/T60 (ACE), sforzo vocale e inclinazione spettrale, AGC2 di WebRTC, dialogue matching.

**Progetto e implementazione** (DSP_MATHEMATICS §10–13): motore H (Syllable-Synchronous Gain), motore
I (Distance Compensation), lookahead opzionale 0–40 ms con latenza dichiarata, `DelayLine`,
`SlidingMax`, `HoldAverage`, shelf basso TPT; 14 parametri nuovi (39), GUI a pagine, latenza
pubblicata dal thread audio e riportata dal thread dei messaggi, riferimento di distanza appreso
salvato nella sessione, migrazione delle sessioni v0.1.

**Errori trovati e corretti durante il lavoro** (in ordine):
1. *Riferimento sillabico a mediana mobile*: con accento alternato la mediana salta fra i due livelli
   e le sillabe si scambierebbero; visto progettando il test, sostituito da una media ricorsiva
   robusta (Huber + MAD) prima di scrivere il test definitivo.
2. *Pavimento di rumore di v0.1* (bug preesistente): partiva dall'inviluppo scarico (−110 dB) e
   risaliva a 2 dB/s, quindi restava molto sotto il rumore reale per 10–20 s; la guardia di rumore
   della distanza lasciava passare 12 dB di guadagno su una voce a 15 dB dal rumore. Prima correzione
   (partire alto, niente aggiornamenti per 90 ms) → nel parlato denso senza pause il pavimento saliva
   verso i minimi fra le sillabe e bloccava i boost anche con 40 dB di SNR reale; soluzione finale:
   minimum statistics su 8 s.
3. *Guadagno sillabico che scivola nel nucleo* (0,6–0,9 dB): la stima con lo smoothing asimmetrico
   22/50 ms converge alla velocità del release; sostituita da un inviluppo simmetrico di 10 ms.
   Inoltre la stima precoce faceva fare overshoot ai boost: regola di maturità (prima solo tagli).
4. *Distanza: pop contati come voce* (segnale dimostrativo dello snapshot): sonorità a 3 bande e gate
   dei pop; criterio di sonorità più severo per gli indizi di distanza (fricative sopra le vocali).
5. *Distanza: riferimenti aggiornati solo nei momenti più forti*: l'inclinazione di riferimento
   diventava quella delle sillabe più sforzate → evidenza di "sforzo" sempre alta, compensazione
   soppressa; sostituiti da valori tipici abbinati con media simmetrica e avvio rapido.
6. *Distanza: inclinazione mediata in potenza*: il cambio di timbro arrivava ~2 s dopo il cambio di
   livello e il guadagno saliva su cambi di sforzo; media in dB (300 ms).
7. *JUCE e sessioni vecchie*: caricando una sessione priva dei parametri nuovi JUCE conserva il valore
   corrente dell'istanza; ora i parametri assenti tornano esplicitamente al default.
8. *Analisi lenta*: dissolvenze della simulazione con `np.convolve` diretto (10¹¹ operazioni) e
   bilanciamenti di banda rifiltrati a ogni chiamata; passati a FFT e a filtraggio unico.

**Seconda fase, guidata dal report M10** (ogni punto misurato prima di correggere):
9. *Canto*: variazione di guadagno di 1,2 dB dentro le note lunghe: il vibrato (modulazione
   d'intensità del 23–38 %, cioè 4–7 dB picco-picco) spezzava le note a Sensitivity 4 dB e la regola
   "solo tagli prima della maturità" faceva cadere il boost a ogni spezzatura. Correzioni: continuità
   del guadagno ai confini interni, stima congelata dopo 100 ms (un crescendo resta dell'interprete),
   Sensitivity 6 dB nel modo Singing (variazione interna 1,22 → 0,11 dB).
10. *Distanza, margine di rumore*: `L − floor − 20 dB` limitava a ~7 dB il recupero di una voce a
    40 cm con 27 dB di SNR. Nuova regola: voce ≥ 12 dB sopra il pavimento e pavimento rialzato ≥ 25 dB
    sotto la voce vicina (versione relativa del soffitto del rumore di AGC2).
11. *Modello di sforzo del corpus troppo debole*: lo shelf del primo ordine dava ~0,2–0,25 dB/dB di
    alpha ratio invece di 0,5. Ora lo shelf (secondo ordine) è trovato per bisezione sul segnale
    perché l'alpha ratio cambi esattamente della pendenza voluta. Con questo modello la nostra
    inclinazione cambia di 0,25–0,45 dB/dB per l'intervallo 0,4–0,7 della letteratura, e allontanarsi
    da un cardioide la sposta di −0,29…−0,38 dB/dB: $k_e$ = 0,3, soglie 0,3–0,8.
12. *Distanza, catena di difetti nella misura dello sforzo* (trovati con le colonne di telemetria
    `distance_deficit`, `distance_tilt_drop`, `distance_tilt` aggiunte per l'occasione): la banda alta
    della voce piana affonda nel rumore (sottrazione del pavimento per banda); il tilt per frame varia
    di ±4 dB fra vocali (media su 2 s, livello lento abbinato); attacchi e code a basso SNR schiarivano
    il tilt (misura solo nei nuclei vocalici); il deficit veloce scendeva sotto 3 dB sulle parole forti
    e i riferimenti assorbivano il cambio, il deficit lento da solo ritardava un calo fresco (peso di
    aggiornamento sul massimo dei due); con deficit lento piccolo mezzo dB di fluttuazione dava
    evidenza piena (pavimento 3 dB e fattore S(D_s;1,3)); **bug**: le medie in dB partivano da 0 dB e i
    riferimenti si inizializzavano prima di aver visto vocali (inizializzazione dal primo campione,
    riscaldamento di 0,25 s di nuclei). Risultato sul corpus di sforzo: perdita da ~50 % a ~27–36 %,
    evidenza nei tratti normali da 0,4–0,6 a ~0; distanza riconosciuta con evidenza ~0.
13. *Ipotesi verificate e scartate*: il gate respiri λ non era la causa del ritardo (nessun effetto
    misurabile; la regola "suono sonoro basso sostenuto > 0,6 s non è un respiro" resta perché è
    corretta); un tempo lento di 1 s invece di 2 s non migliora.

**Risultati M10** (Analysis/Reports/M10_REPORT.md, 75 s per corpus, materiale sintetico): a parità
di dispersione sillabica con compressori veloci, il motore sillabico lascia una differenza fra
sillabe adiacenti di 1,75 dB contro 2,55–2,90 (voce maschile; da 8,05), non alza le pause (−0,45 contro
+4,6…+5,5 dB) e cambia il CVR molto meno (+1,85 contro +3,6…+6,3 dB); a latenza zero la variazione di
guadagno dentro la sillaba è 0,53 dB (0,12 con 20 ms di lookahead). Canto con Sensitivity 6 dB:
dispersione 4,40 → 1,83 dB con 0,11 dB di variazione interna (compressori 0,66–1,09). Distanza: 40 cm
15,6 → 3,2 dB, 25 cm 13,1 → 2,3 dB, 80 cm 19,3 → 6,8 dB (margine di rumore); perdita di sforzo
21/27/36 % (−5/−8/−12 dB, guard 75 %) contro 67–70 % del compressore lento a pari correzione; nelle
pause dei tratti lontani il rumore sale di 11–12 dB (guadagno mantenuto). M3 rimisurato con il motore
0.2: invariato entro 0,01 dB. CPU caso peggiore (tutti i motori, lookahead 20 ms): ~2,3–3,3 % di un
core a 44,1/48 kHz (PERF_v0.2.md).

**Test**: 18 nuovi (76 in totale): equalizzazione di sillabe alternate, convergenza senza scambio,
direzione del Target, Tolerance, guardia SNR, guadagno applicato = telemetria, voce allontanata,
calo di sforzo con la pendenza di letteratura, tenuta nelle pause, margine di rumore, learn/pin,
latenza e ritardo esatto di tutti i percorsi, cambio di lookahead senza clic, invarianza a blocchi e
zero allocazioni con tutto attivo, migrazione sessioni v0.1, latenza all'host, bypass ritardato,
riferimento appreso salvato e ripristinato. Tutti i test di v0.1 passano senza modifiche con i
motori nuovi spenti.

## 2026-12-20 · v0.2.1 · Riconoscimento dello sforzo vocale (pitch)
**Richiesta del proprietario**: dopo la v0.2.0, migliorare il riconoscimento dello sforzo vocale del
motore di distanza (la v0.2.0 annullava il 21–36 % dei cali di sforzo deliberati, guardia 75 %).

**Diagnosi prima di cambiare** (telemetria sul corpus di sforzo M10): (1) perdita soprattutto
transitoria: l'evidenza di sforzo restava vicina a 0 per 2–3 s (fino a 10 s a −12 dB) mentre il
guadagno saliva a 5–7 dB; (2) il deficit che comandava il guadagno (potenza 150/600 ms su tutta la
voce) inseguiva le buche fra le parole: fino a 11,8 dB in un passaggio di −5 dB.

**Ricerca** (RESEARCH §8.3): F0 sale con lo sforzo (~5 Hz/dB, Liénard & Di Benedetto 1999;
Traunmüller & Eriksson 2000) e non cambia con la distanza; YIN (de Cheveigné & Kawahara 2002) come
stimatore deterministico.

**Implementazione** (DSP_MATHEMATICS §12): tracker YIN su copia decimata (§12.7, 3 test); indizio di
pitch combinato con l'inclinazione per OR probabilistico, spento nel modo Singing; livello del
guadagno sui soli nuclei a 0,6 s; congelamento dei riferimenti sul massimo dei deficit veloce, medio
e lento; zona morta $S(D_m; 3, 8)$; $k_e$ 0,3 → 0,2; velocità dei riferimenti × (1 + 2 guard·ε);
stato della sessione con `levelMedium` e `pitch` (migrazione delle sessioni v0.2.0 da `levelSlow`,
test); telemetria `f0`, `periodicity`, `distance_pitch_drop`; corpus di sforzo con F0 a contenuto
identico (`synthesize_f0_schedule`); dissolvenze della simulazione senza sfumatura ai bordi.

**Errori e tentativi scartati** (in ordine, tutti misurati):
1. *Livello del guadagno come media in dB su tutti i frame sonori*: attacchi e code lo tenevano ~10 dB
   sotto le vocali, rumoroso e lento; due test fallivano (residuo dopo un allontanamento 7,7 dB
   invece di < 3; guadagno con riferimento appreso 6,4 invece di > 8). Misurato solo sui nuclei:
   test verdi.
2. *Regola di maturità* (un deficit nuovo vale come sforzo finché l'evidenza non ha avuto 1 s di
   nuclei): nei primi 0,5–3 s il guadagno su uno sforzo scendeva appena (0,91 / 0,83 → 0,78 / 0,64
   dB), su un allontanamento si dimezzava (2,73 / 3,57 / 0,76 → 1,42 / 2,51 / 0,51 dB). Scartata.
3. *Zona morta*: $S(D;1,4)$ → $S(D;2,6)$ → $S(D;3,8)$, insieme a $k_e$ = 0,2: perdita a −5 dB
   34 % → 20 % → 16 % (solo inclinazione), residui di distanza leggermente migliori (sparisce il
   piccolo guadagno spurio nei tratti vicini).
4. *Il motore vedeva circa un terzo del calo di pitch* (per −2 / −3 / −1,25 semitoni il tracker
   misura −2,4 / −2,9 / −0,8, il motore +0,8 / +1,1 / +0,1): 2 s di nuclei sono 6–7 s di tempo reale
   (i nuclei occupano circa un terzo del parlato) e il riferimento insegue una media ancora in
   ritardo dal tratto precedente. Provate: medie lente a 1 s (risultati misti), riferimenti fissi a
   2 s (sforzo molto meglio, ma omni 8 → 25 cm residuo 2,7 → 4,0 dB e derive lente assorbite),
   velocità dei riferimenti aumentata solo con l'evidenza × (1 + guard·ε) e × (1 + 2 guard·ε).
   Scelta l'ultima (tabella in DSP_MATHEMATICS §12.4). Resta il limite del ritardo delle medie lente.

**Risultati M10** (guardia 75 %, materiale sintetico): perdita di sforzo 15 / 7 / 15 % (−5 / −8 / −12 dB, solo inclinazione; v0.2.0: 21 / 27 / 36 %), 23 / 4 / 7 % con il calo di pitch del parlato (guardia 100 %: 9 / 2 / 6 % e 16 / 2 / 3 %), contro 67–71 % di un compressore lento a pari correzione; distanza (cardioide) 40 cm 15,6 → 3,3 dB, 25 cm 13,1 → 1,7 dB, 80 cm 19,3 → 7,2 dB (v0.2.0: 3,2 / 2,3 / 6,8); omni 1,5 / 4,5 / 3,5 dB (v0.2.0: 2,0 / 4,4 / 2,8: il caso a 25 cm è il prezzo dell'accelerazione dei riferimenti); rumore nelle pause lontane 11,7 / 10,9 dB (12,2 / 11,2). Catena Broadcast: sillabe e distanza come in v0.2.0 entro 0,2 dB (la sezione C ora usa il corpus di sforzo con pitch). CPU invariata entro la dispersione delle misure (~2,2–2,7 % di un core a 44,1/48 kHz, PERF_v0.2.1.md).

**Test**: 5 nuovi (81 in totale): tracker di pitch (precisione 1 % a 70–800 Hz e 44,1 / 48 / 96 kHz,
rumore e silenzio, cambio 120 → 180 Hz), sforzo riconosciuto dal pitch nel parlato e non nel modo
Singing, migrazione del riferimento di distanza salvato dalla v0.2.0.

## 2026-12-20/21 · v0.3.0 · Respiri, stanza, consegna, sforzo più rapido
**Richiesta del proprietario**: lavorare su (1) controllo dei respiri e loudness di consegna (meter
LUFS, target −16 / −14 / −23 LUFS, ceiling true peak sovracampionato), (2) voce lontana con meno stanza
(riverbero tardivo, T60 stimato alla cieca, deterministico, opzionale, ~10–20 ms), (3) sforzo
riconosciuto in ~1 s invece di 6–7, con bersaglio i cali di −5 dB.

**Organizzazione**: i due componenti più autonomi (misuratore + limitatore true peak; FFT + stima T60 +
soppressore) scritti in parallelo da due agenti, ciascuno con il proprio albero di build e un eseguibile
di test separato, con brief, API e criteri di accettazione; il resto (respiri, integrazione, GUI, preset,
sforzo) in questa sessione. Il codice degli agenti è stato riletto prima dell'integrazione.

**Implementazione** (DSP_MATHEMATICS §12.8, §14–16): BreathControl; LateReverbSuppressor +
ReverbTimeEstimator + Fft, nel percorso audio dentro il lookahead; LoudnessMeter, LoudnessTarget,
TruePeakLimiter nello stadio di consegna; FormantTracker e normalizzazione per vocale dell'inclinazione;
5 parametri (44), stato versione 3, pagina DELIVERY, manopole Breath e Room; 10 preset (149).

**Errori trovati e corretti** (in ordine, tutti misurati):
1. *Breath, riferimento sbagliato*: il livello di frase legge ~5 dB sotto le vocali, così i respiri più
   forti (−16 dB) sembravano parlato e la metà dell'energia dei respiri restava (−0,9 dB a 12 dB di
   profondità). Riferimento: il livello dei nuclei, finestra S(·; 6, 12). Misurando poi l'energia dei
   respiri (non solo la media del guadagno: 7,5 dB sui frame ma −3,8 dB in energia) l'attacco sfumato
   restava fuori: conteggio della durata da ℓ > 0,3 e durata minima 20–50 ms → −5,9…−7,7 dB a 12 dB di
   profondità, consonanti entro 0,1 dB (M11).
2. *Breath, materiale di prova*: un respiro fatto di rumore a banda stretta legge periodico al tracker di
   pitch e non viene toccato (comportamento voluto, documentato); il test usa rumore a banda larga.
3. *T60 che crollava con il parlante vicino* (aiutante + misura sul corpus M10): con il diretto 20 dB sopra
   la coda la stima leggeva la caduta del diretto (0,15 s per 0,45 s) e a 80 cm la riduzione non faceva
   nulla. Percorso a due pendenze (la pendenza tardiva è della stanza) e soglie di regressione allentate:
   −3 / −2 % con DRR +12 / +20 dB.
4. *Target di loudness a 0,8–0,9 LU dalla misura BS.1770*: media della potenza sulla sola voce attiva →
   gating diverso. Sostituito con la loudness BS.1770 gated su finestra mobile; resta ~0,8 LU su materiale
   che deriva di 2 dB nel minuto (finestra di 20 s), 0,3 LU con il leveler.
5. *Bypass non esatto con il true peak attivo all'avvio*: lo stadio partiva con riscaldamento e
   dissolvenza; ora gli stadi accesi al prepare partono subito (come il lookahead).
6. *NaN nella telemetria* (loudness momentanea non definita): rompeva il confronto bit per bit dei test di
   invarianza ai blocchi; −120 al posto di NaN.
7. *Normalizzazione per vocale*: prima versione (inclinazione e livello) → sforzo 1–3 % ma omni 25 cm
   6,9 dB; isolate le cause (livello normalizzato; frame con la banda alta vicina al rumore, che leggono
   più scuri), scelta: solo l'inclinazione, frame con la banda alta ≥ 3 dB sopra il suo pavimento.
8. *Tracker di formanti*: "picco più forte" prendeva la F2 pre-enfatizzata di /u/ per la F1; il
   passa-basso di quarto ordine lasciava ripiegare le armoniche alte. Picco più basso entro 20 dB e
   ottavo ordine; bordi delle celle spostati (la F1 di /u/ a F0 180 Hz è stimata +23 %).

**Risultati** (M11_REPORT, M10_REPORT, materiale sintetico salvo VocalSet): breath con −12 dB: respiri −5,9…−7,7 dB a latenza zero, −7,0…−9,6 dB con 40 ms di lookahead (−20 dB: −7,9…−11,8 e −9,4…−14,7 dB), vocali e consonanti entro 0,1 dB; stanza al 100 %: coda dopo le frasi −9,5 / −5,6 / −3,2 dB a 8 / 40 / 80 cm, vocali −0,3…−0,6 dB, T60 stimato 0,37 s per 0,45 s; target −23 / −16 / −14 LUFS → −22,97…−22,98 / −16,10…−16,37 / −14,49…−15,06 LUFS (misura BS.1770 indipendente), true peak −1,00 dBTP in ogni caso; sforzo (M10) 3 / 10 / 3 % solo inclinazione e 5 / 4 / 3 % con il pitch (v0.2.1: 15 / 7 / 15 e 23 / 4 / 7 %), distanza invariata sul cardioide, omni 1,4 / 4,6 / 1,8 dB; 20 cantanti veri (modo Singing): sforzo vero annullato al 4 %, calo di solo livello recuperato al 37 % (la guardia sbaglia verso lo sforzo con le note lunghe su una sola vocale; in modo Studio 27 %, il pitch delle note confonde); CPU caso peggiore con tutti gli stadi ~5,3–7,7 % di un core a 44,1/48 kHz (PERF_v0.3.md). **Errore 9**: la prima versione della prova VocalSet cercava la finestra più forte con una convoluzione diretta da 96 000 campioni (minuti per file): somme cumulative, 4,5 minuti per 20 cantanti.

**Tempo di riconoscimento dello sforzo** (evidenza > 0,5, corpus M10, 4 semi, mediane): 1,5 s per
−12 dB, 1,6–1,7 s per −8 dB, 4,1 s per −5 dB, con e senza il pitch.

**Test**: 45 nuovi (126 in totale): breath (3), FFT, stima T60 e soppressore (14, più il parlante vicino), stanza nel processore (3), misuratore BS.1770 / EBU Tech 3341 / 3342, true peak e limitatore (19), consegna nel processore (4), tracker di formanti (2); i test esistenti passano, con il test dello sforzo che guarda il picco dell'evidenza.

## 2026-12-21 · v0.3.1 · Distanza su voci vere
**Richiesta del proprietario**: migliorare la compensazione della distanza sulle note cantate lunghe (un calo
di solo livello recuperato al 37 %, 27 % nel modo Studio).

**Metodo**: prima la causa, poi la correzione. Scomposizione della perdita dalla telemetria (20 cantanti);
banco di sviluppo che rigira il motore sugli ingressi registrati di 406 casi in circa un secondo; costanti
scelte su metà dei parlanti e verificate sull'altra metà; ogni causa principale trasformata in un test che
fallisce sulla v0.3.0; misura finale con il renderer vero (M12).

**Cause trovate** (tutte misurate, DSP_MATHEMATICS §12.9):
1. *Il riferimento scendeva a ogni falso indizio di sforzo* e non tornava più: deficit visto dal 98 % al 70 %
   del calo. Ora servono prove sostenute per 2 s.
2. *Le note basse di una melodia sembravano una voce lontana*: il livello del canto segue il pitch di circa
   0,75 dB per semitono. Livello atteso con pendenza imparata.
3. *Il passa-alto dell'inclinazione era troppo dolce*: il corpo delle vocali scure trapelava nella banda alta e
   nascondeva un terzo del cambiamento. Banda 3–8 kHz di quarto ordine contro il livello pesato K.
4. *Una vocale mai sentita vicino* assorbiva nel suo scarto lo scurimento del passaggio più piano.
5. *Il pavimento di rumore saliva sulla voce* nel canto legato senza pause e azzerava il guadagno.
6. *La guardia al 75 % lasciava passare un quarto del guadagno* anche con evidenza piena (nascosto da 1).
7. *L'indizio di pitch della v0.2.1* dava falsi indizi con la melodia e l'intonazione: tolto; il motore ora è
   uguale in tutti i modi.

**Errori miei durante il lavoro**: la prima versione della nuova banda (passa-alto di sesto ordine) perdeva
l'indizio nel rumore con la soglia di SNR a 3 dB (sforzo annullato dal 10 al 40 %): banda limitata a 8 kHz e
rumore stimato meglio; un test sintetico ha mostrato che una ripresa che comincia sulla voce leggeva 15 dB
troppo scuro; il minimo del rumore includeva la carica iniziale degli inviluppi (−107 dB) e per 22 s
azzerava la sottrazione.

**Risultati**: note lunghe 71 % (Singing) e 72 % (Studio), sforzo vero annullato 0 %; M12 migliore in tutti i 13
gruppi di livello e distanza e uguale o migliore nei 6 di sforzo; M10 migliore ovunque tranne il calo di
sforzo di 8 dB con sola inclinazione (10 → 25 %, un tratto della voce sintetica con la banda alta nel rumore).

**Test**: 8 nuovi e 1 sostituito (134 in totale). **Strumenti**: `zygote_render --telemetry-every`.
**Aperto**: nel parlato metà del calo si recupera in circa 4 s; manca un corpus di parlato piano/forte vero;
ascolti e prove in DAW.

## 2026-12-22 · v0.4.0 (in corso) · Confronto con prodotti veri, monitoraggio, consegna ad anello chiuso

**Banco di prova con plug-in commerciali (M13).** Nuovo `Tools/BenchHost` (host VST3 JUCE senza interfaccia):
rende un WAV attraverso qualsiasi VST3 installato, toglie la latenza dichiarata (e quella residua, misurata per
correlazione), riporta carico in tempo reale e i valori dei parametri a inizio e fine render. Opzioni `--preroll`
(alcuni plug-in riscrivono da soli le proprie impostazioni dopo i primi secondi: smart:comp 3 dopo circa 6 s
porta soglia da −45 a −30,7 dB, cambia ratio e attacco e accende la compressione spettrale; con 10 s di pre-roll e
reimpostazione il guadagno resta stabile) e `--realtime` (ritmo reale: stesso comportamento, quindi non è un
artefatto del render veloce). Taratura a parità di lavoro: griglia dal lato debole, poi bisezione sul primo
attraversamento (Pro-C 3 non è monotono: oltre −38 dB di soglia la dispersione dei livelli torna a crescere, la
bisezione semplice lo mancava). I plug-in Waves V16 non si istanziano senza interfaccia: non misurabili per ora.
I risultati con i nomi dei prodotti restano in `Analysis/Reports/private/` (fuori da git).

**Monitoraggio e flusso di lavoro (punti 17–20).** Annulla/ripeti (`EditHistory`: un passo per azione — gesto,
preset, modo, cambio A/B; automazione e AUTO non registrati), A/B con copia (slot salvati nella sessione), DELTA
(elaborato meno originale), MATCH (bypass alla loudness dell'elaborato: K-weighting, 3 s, solo durante la voce),
chiave esterna (side-chain per livellatore e picchi; gli altri motori seguono la voce). Spenti: identità esatta
(test). Stato versione 4.

**Loudness target ad anello chiuso (punto 14).** In v0.3 a −23 LUFS l'errore era 0,03 LU: tutto l'errore a −14 e
−16 veniva dal limiter true-peak. Ora la perdita del limiter è misurata (loudness scorrevole, τ 3 s, all'ingresso e
all'uscita del limiter) e restituita al guadagno. Primo tentativo con la finestra di 20 s: +0,6 LU sul canto, perché
la finestra ricordava la limitazione pesante dei primi secondi (guadagno ancora alto) e teneva su il guadagno.

| Materiale | Target | v0.3.1 | v0.4 |
|---|---|---|---|
| voce maschile, parlato | −14 | −15,06 | −14,05 |
| voce femminile, parlato | −14 | −14,49 | −13,94 |
| voce maschile, canto | −14 | −14,70 | −13,80 |
| voce maschile, parlato | −16 | −16,37 | −15,87 |
| voce femminile, parlato | −16 | −16,10 | −15,95 |
| voce maschile, canto | −16 | −16,17 | −15,85 |
| tutti | −23 | identico | identico |

Prezzo: il limiter lavora di più (riduzione massima 5,2 → 7,7 dB sul parlato maschile, 7,9 → 9,5 dB sul canto),
che è quanto serve per arrivare al target con −1 dBTP. Senza true peak o senza target: identico alla v0.3.1.

**Pop con energia sopra 60 Hz (punto 13): misurato, non adottato.** Provata una seconda banda (sotto 150 Hz) con
criteri più severi. Su pop realistici con low-cut (impulso di pressione dopo un passa-alto a 100 Hz del 2° ordine o a
80 Hz del 4°) il rivelatore attuale trova già l'87–95 % degli eventi. Sul caso limite sintetico (seni smorzati
60–150 Hz, +10…+18 dB) la seconda banda non alzava il richiamo (0,236 → 0,236) e su VocalSet male3 aggiungeva
0,62 falsi allarmi al minuto. Analisi delle caratteristiche (`pop_feat.py`, 5 parlanti PTDB-TUG e 7 cantanti VocalSet):
i pop sinusoidali hanno dominanza sulla banda del corpo 9,6 dB (mediana), eccesso sul riferimento di frase 14,3 dB,
purezza (sotto 150 Hz contro 160–420 Hz) 10,7 dB; gli attacchi delle voci gravi vere superano questi valori al 90°
percentile (VocalSet: dominanza 11,6–24,2 dB, purezza 16,6–35,4 dB). Senza pop veri etichettati non si separano: la
v0.3.1 resta com'è. Il generatore sintetico ha ora `pop_hp_hz` / `pop_hp_order` (default identico a prima).

**CPU e AVX2 (punto 16): misurato.** Profilo a conteggio di cicli (strumentazione temporanea, caso peggiore con ogni
stadio acceso, 48 kHz stereo): consegna (target, limiter true-peak, misuratori) 26,5 %; percorso audio e stanza
24,5 %; bande e tracker 18,0 %; rivelatori e motori 13,9 %; sidechain, leveler e lift 13,3 %; tick di controllo 1,8 %.
Lo stesso codice compilato con `/arch:AVX2` (build separata, misure alternate sulla stessa macchina): 1–3 % in meno.
Il codice è scalare per natura (filtri ricorsivi, inviluppi, decisioni per campione): l'auto-vettorizzazione non trova
lavoro, e una seconda build AVX2 con scelta a runtime rischierebbe violazioni ODR (funzioni inline compilate con due
set di istruzioni) per un guadagno minimo. Non adottato.

**Secondo indizio di sforzo (punto 9): misurato, non adottato.** Prima di costruirlo ho misurato il caso che doveva
risolvere. M12 ha ora due varianti: `M12_BAND=telephone` (chiamata a banda stretta: ricampionata a 8 kHz, passa-banda
300–3400 Hz del 4° ordine, niente sopra 4 kHz) e `M12_NOISE_DB` (stanza più rumorosa). Su 96 coppie VocalSet
forte/pianissimo l'inclinazione 1–3 kHz cambia di 0,22 dB per dB (mediana; 10° percentile −0,11, 90° 1,06; quasi
zero per molte voci femminili), contro 0,85 della banda 3–8 kHz. Implementato come indizio pesato da quanto la banda
alta è inaffidabile (1 − S(SNR; 6, 12)), poi misurato su M12 rapido:

| Variante | sforzo lasciato, v0.3.1 | con il secondo indizio |
|---|---|---|
| banda piena | 0–22 % sfatto | identico |
| chiamata a 8 kHz | 0–34 % sfatto | identico (la banda 3–4 kHz porta ancora l'indizio) |
| rumore a −48 dBFS | 0–7 % sfatto | ±1 punto (comanda il margine sul rumore) |

Nessun effetto misurabile: tolto (codice morto e CPU in più). La voce che canta piano **senza** scurirsi resta un
limite fisico: senza un cambio di timbro, in una stanza asciutta, l'allontanamento e lo sforzo minore danno lo stesso
segnale.

**Distanza più rapida nel parlato (punto 8).** Nel parlato il guadagno della distanza si muove solo durante la voce
(circa metà del tempo): con Response 1 s servivano circa 4 s di programma per recuperare metà di un calo. Provati
0,5 e 0,25 s su M12 (rapido), poi 0,5 s su tutti i 20 parlanti PTDB-TUG, metà A e metà B:

| Parlato (M12, 20 parlanti) | Response 1 s | 0,5 s |
|---|---|---|
| calo di livello −10 dB, recuperato | 74 % (A 81 / B 69) | **84 %** (89 / 79) |
| calo di livello −6 dB | 35 % (42 / 30) | **40 %** (47 / 36) |
| 8 → 40 cm, cardioide | 67 % (65 / 68) | **72 %** (71 / 73) |
| 8 → 40 cm, omni | 75 % (75 / 74) | **82 %** (82 / 82) |
| sforzo simulato 0,5 dB/dB, sfatto | 0 % | 0 % |
| sforzo simulato 0,3 dB/dB, sfatto | 4 % | 5 % |
| andamento del −10 dB a 1/2/3/5/8/12 s | 5/17/34/60/73/89 | 9/26/43/74/87/96 |

Oscillazione del guadagno a regime (deviazione standard sulle vocali da 5 s dopo il cambio, mediana): 1,23 → 1,35 dB
sui cali di livello, 0,82 → 0,58 dB sull'allontanamento. 0,25 s sarebbe ancora più rapido ma muove di più il guadagno.
Adottato 0,5 s come default dei modi parlati (Natural, Studio, Intimate, Broadcast, Transparent) e nei 45 preset parlati
che usano la distanza con il valore di serie 1 s; Singing e Power Vocal restano a 1 s; le sessioni salvate tengono il
loro valore.

**Breath: fricative lunghe e respiri fischiati (punto 12).** Il generatore sintetico ha ora `long_fricatives`
(/f/ e /h/ di 150–350 ms attaccate alla vocale, etichetta `fricative`) e `breath_whistle_db` (respiro con un fischio
1,8–3,6 kHz). A Breath 12 dB la v0.3.1 abbassava le fricative lunghe di 0,5–1,0 dB e le aspirazioni vicine di 0,5–0,7
dB. Correzione: un evento di rumore che comincia senza una pausa dalla vocale precedente (bande veloci del corpo e alta
entro 3 dB dal rumore di fondo) è una fricativa attaccata, non un respiro, finché dura. (Prima prova: 40 ms dalla fine
della vocale. La periodicità YIN e il livello a 30 ms durano oltre una pausa di 50 ms: ogni respiro risultava
"attaccato" e nessuno veniva abbassato; trovato con una telemetria temporanea e corretto.)

| Breath 12 dB | v0.3.1 | v0.4 |
|---|---|---|
| fricative lunghe (M / F, 0 ms) | −0,54 / −0,74 dB | 0,00 / +0,01 dB |
| respiri nello stesso materiale (M / F) | −6,49 / −8,38 dB | −6,59 / −8,50 dB |
| tabella M11 completa (3 corpora × 7 impostazioni) | — | identica (vocali di fine frase entro 0,02 dB) |
| parlato vero (5 parlanti PTDB-TUG): riduzione media sulla voce entro 20 dB dal massimo | 0,47–0,84 dB | 0,01–0,09 dB |
| parlato vero: fotogrammi di voce abbassati oltre 1 dB | 9,7–15,7 % | 0,2–1,6 % |

Sul parlato vero la v0.3.1 toccava parti della voce (consonanti sorde attaccate alle vocali); ora quasi mai. I respiri
fischiati restano un limite: un fischio forte quanto il rumore del respiro ne alza il livello e lo avvicina a quello
della voce, così a Breath 12 dB il respiro scende di 3,7 dB invece di 6,7 (con il fischio 6 dB più forte: 2,4 dB).
Breath a 0 (default) resta identico bit per bit.

**AUTO anche per Syllable e Distance (punto 15).** Il motore pubblica due statistiche nuove: la dispersione delle
sillabe (1,25 × MAD dei picchi, a ogni sillaba finita) e la quota di voce attiva che il motore della distanza legge
come distanza (deficit > 4 dB senza indizi di sforzo). Regole: Syllable = valore del modo + 0,15 per dB di dispersione
mediana sopra 3 dB (voce letta uniforme), al massimo 0,6, dopo almeno 30 sillabe; Distance ≥ 0,4 quando più del 5 %
della voce è "distanza", fino a 0,8 al 25 %. Transparent resta com'è. Le sessioni salvate prima della v0.4 con AUTO
acceso mantengono l'ambito di prima (AUTO non tocca Syllable e Distance) finché AUTO non viene riacceso: suonano come
prima. Audio identico (sono solo statistiche). Le regole sono scelte di progetto, non tarate su ascolti.

**Più voci sullo stesso microfono (punto 10): misurato, non adottato.** Nuova prova (`twovoices.py`): due parlanti
PTDB-TUG che si alternano frase per frase, dopo 24 s uno dei due si allontana (−10 dB, oppure 8 → 40 cm cardioide).
Con un solo riferimento il parlante fermo (A) riceve 0,5–3,5 dB di guadagno falso dopo il cambio e quello che si
allontana (B) ne riceve meno che da solo (1,1–2,8 dB su un calo di 10 dB): il guadagno passa da una frase all'altra.
Provato un riferimento per voce (fino a tre motori, voce decisa sull'altezza mediana dei primi 0,3 s di voce di ogni
frase, guadagno più basso finché la voce non è decisa): con M01+F01 migliora molto (A 0,5 dB invece di 1,7–3,5; B 4,1 /
6,8 dB invece di 2,8 / 6,3), ma con F03+M05 B scende a 0,5 dB (assegnazioni che cambiano da una frase all'altra
sporcano i riferimenti prima dello spostamento) e con due voci maschili o due femminili simili compaiono guadagni falsi
anche prima del cambio (fino a 1,3 dB). L'altezza da sola non riconosce i parlanti in modo affidabile: tolto. Il
lavoro resta da riprendere con un riconoscimento del timbro (non solo dell'altezza).

**Regressione finale 0.4.0 (motore definitivo).** M3: 3024 valori su 3024 identici alla 0.3.1. M10 (sintetico):
residui della distanza più bassi grazie alla risposta 0,5 s dei modi parlati (cardioide 40 / 80 / 25 cm: 3,1 / 6,5 /
1,3 → 2,6 / 5,7 / 0,8 dB; omni 1,5 / 4,0 / 2,1 → 1,3 / 3,5 / 1,5 dB), sforzo sfatto 25 → 26 % in un solo caso (−8 dB),
gli altri uguali. M11: respiri invariati (entro 0,05 dB), consegna come misurato sopra. M12 (740 render): canto
identico; parlato 74 → 84 % e 35 → 40 % dei cali, 67 → 72 % e 75 → 82 % degli spostamenti; sforzo simulato 0,3 dB/dB
4 → 5 %. CPU: uguale alla 0.3.1 entro il rumore di misure alternate (`PERF_v0.4.0.md`).

**Correzione di una misura del confronto.** La THD+N di M13 misurava 1,2–1,9 s di un tono di 2 s: un leveler o una
cella ottica ancora in assestamento contava come distorsione, e la stessa build di ZYGOTE leggeva −141 o −105 dB a
seconda di quando le impostazioni arrivavano al plug-in. Ora 6 s di tono, misurati negli ultimi 2 s: ZYGOTE −141 dB,
due prodotti −148 dB (più puliti), gli altri −50…−89 dB. README e changelog dicevano "la distorsione più bassa":
corretto prima della release.

## 2026-12-22 · dopo la 0.4.0 · CPU

`zygote_perf` misura ora anche i cicli di CPU del thread per campione stereo (QueryThreadCycleTime: non cambiano
con il carico degli altri programmi) e accetta `--defaults` (modo Studio come parte una nuova istanza). Profilo a
conteggio di cicli con le impostazioni di serie: nessun punto caldo singolo (bande e inviluppi 23 %, sidechain e
leveler 15 %, rivelatori 7 %, consegna 6,5 %, misuratore d'uscita 6 %, respiri 6,4 % anche con Breath a 0, …).
Tre risparmi che non possono cambiare alcun risultato:
- misuratore true peak: l'interpolazione è saltata quando nemmeno il valore più alto che la finestra può
  interpolare (norma L1 dei coefficienti × massimo della finestra, con margine 1e-9) supera il massimo già letto;
- Breath a 0 e rilasciato: il motore non gira (riparte da capo quando lo si alza);
- Loudness Target spento e a 0 dB: la sua misura non gira (la finestra riparte quando lo si accende).
Risultato: 3550 → 2980 cicli per campione stereo a 48 kHz (−16 %), uscita identica bit per bit alla 0.4.0 su 12
combinazioni (3 materiali × 4 impostazioni, comprese tutte le funzioni accese).

## 2026-12-26 · Studio: dove l'intelligenza artificiale ha senso

Solo carta, su richiesta del proprietario: [NEURAL_STUDY.md](NEURAL_STUDY.md). Nessuna riga del plug-in è cambiata, nessuna rete scritta o addestrata.
- **Esito**: un posto solo cambia il plug-in, separare ciò che ha fatto il microfono da ciò che ha fatto la voce, stimando il livello della voce dal timbro. Poi READ TAKE (la
  stessa matematica avanti e indietro), la rete di de-reverb che ZYGOTE REPAIR ha già, un assistente che prova le impostazioni sul motore vero. Compressione, threshold e ratio,
  limiter, loudness, latenza e CPU: nessun motivo per una rete.
- **Misura provvisoria** (cinque parlanti di AVID, motore di oggi, Distance 100 %, Effort Guard 75 %, modo Studio): chi legge piano per scelta (−7,8 dB) viene rialzato dell'84 % in mediana,
  52 % in media: tre persone su cinque quasi per intero, due per niente. Il parlato di M12 aveva solo sforzo simulato (0–5 %), troppo gentile. La misura sulle 50 persone è stata fermata
  (sul computer era in corso un training) ed è il primo passo del piano. Finché non c'è, i numeri dello sforzo *parlato* in README e M12 valgono solo per la simulazione.
## 2026-12-30 · v0.4.1 · CPU

Il risparmio di CPU del 22 dicembre (3550 → 2980 cicli per campione stereo con le impostazioni di serie, uscita identica) era nel
repository ma non in una release: ora esce come 0.4.1, senza altre modifiche al motore. `build.ps1 -Jobs N` limita i compilatori in
parallelo quando il computer è in uso. Nel README e nel changelog è esplicito anche il limite trovato con lo studio del 26 dicembre: il
parlato piano per scelta spesso viene rialzato (tre persone su cinque, misura provvisoria).

## 2026-12-31 · v0.5.0 · READ TAKE, loudness intelligente, assistente

Richiesta del proprietario: leggere la ripresa e avere il guadagno giusto dalla prima sillaba; un assistente che ascolta 15 s; loudness
intelligente senza disturbi, con una formulazione propria; nessuna rete neurale; nessuna regressione.

**Che cosa disturba oggi (0.4.1, 11 riprese, −14/−16 LUFS).** 5–28 s per arrivare a 1 dB dal guadagno finale; sfondo su di 9–15,6 dB, fino a 6 più
della voce; bande laterali del limitatore a −24…−38 dBc nelle vocali.

**Loudness (DSP_MATHEMATICS §18).** Formula propria a otto bande (energia per numero effettivo di bande): scarto da un modello di tipo Zwicker
0,41 dB contro 1,18 della pesatura K. Ogni movimento del guadagno ha un prezzo: quanto si sentirebbe in quell'istante. Sulla ripresa letta la
soluzione è il minimo esatto (verificato contro la forza bruta).

**Un errore preso prima della release.** La prima versione dal vivo usava la stessa legge con il solo passato. Le prove di allora la confrontavano con
la 0.4.1 *con il target acceso*, dove vinceva per la velocità. Scrivendo l'assistente è venuto fuori che, sopra un compressore, rendeva la voce meno
uniforme (finestre di 400 ms: 2,51 → 2,78 dB; una ripresa con le frasi più lontane di 2,7 dB). Causa: ogni frase partiva con la correzione di quella prima,
che con la nuova ha poco a che fare (correlazione 0,24). Sostituita da una credenza con filtro di Kalman e un corridoio largo quanto il movimento si
sentirebbe: metà del movimento, frasi più vicine in tutte e 12 le riprese di prova con il modo Studio. Provati e scartati: due memorie, stima
diretta della dispersione.
Anche la manopola: prima la percentuale era una tolleranza e al 50 % non succedeva quasi niente; ora è la parte di ogni differenza che viene tolta.

**READ TAKE (§19).** Righe ogni 10 ms sulla linea del tempo dell'host, coda senza lock, calcolo a parte, scambio di puntatore. Lo scambio ora dichiara quale
piano è in uso prima di usarlo (*hazard pointer*): prima c'era una finestra, teorica, in cui un piano poteva essere cancellato mentre veniva preso.
Distanza sulla ripresa letta: 72 / 78 % dei cali recuperati, 1 % di piano voluto disfatto (360 casi di M12).

**Assistente (§20).** La prima idea era una ricerca su otto controlli insieme con 56 prove. Misurata sul resto delle riprese, non batteva una regolazione uguale
per tutti: in 15 s sceglieva rumore. Dalle superfici di 480 prove su 12 voci: di voce in voce cambia, e si ripete, solo *quanto* comprimere. Quindi tre
ricette fisse e sei quantità per ognuna, con il risultato avvicinato del 40 % alla quantità comune.
Esame su sedici voci nuove, sul pezzo che non ha sentito: la loudness va su e giù di 3,7 dB senza niente, 2,6 / 2,1 / 1,8 con Natural / Even / Forward; meglio delle regole di
AUTO per Natural e Forward, pari per Even. Adattare la quantità alla voce guadagna poco in media: detto così anche nel README.

**Un blocco preso dalla suite.** Una prova nuova (plug-in chiuso a metà delle prove dell'assistente) restava appesa una volta ogni tanto. Causa: `juce::ThreadPool` uccide i
propri thread se non si fermano entro mezzo secondo dalla chiusura; i nostri erano a bassa priorità, e con il computer carico il mezzo secondo passava: il thread moriva con
un lucchetto in mano e chi chiudeva aspettava per sempre. In un DAW avrebbe bloccato la chiusura del progetto. Ora `BackgroundThread`: mai ucciso, sempre aspettato,
riportato a priorità normale quando qualcuno lo aspetta; anche il calcolo della ripresa lo usa, e una soluzione vecchia ancora in corso non può più passare per quella nuova.
Una prova con un thread in ritardo di 0,9 s, più lunga del mezzo secondo di JUCE, ne fissa il comportamento.

**Provati e scartati per il limitatore.** Altri rilasci e tenute (1–2 dB di ondulazione in meno), riduzione pianificata dalla mappa dei picchi (7–12 dB in meno ma manca il
target sul parlato maschile), rotatore di fase (−0,5 dB in media, fino a +1 dB peggio).

**Evidenza.** 179 test su 179. Con le funzioni nuove spente l'uscita è identica bit per bit alla 0.4.1 in 75 render su 75 del motore e in 4 su 4 del VST3 finito caricato nello stesso host (a parità di latenza letta dall'host). Numeri della loudness:
`Analysis/Reports/M14_REPORT.md`, rifacibili con `run_m14_loudness.py`.

**Aperti.** Prove d'ascolto; DAW veri; CPU non misurata (scelta del proprietario: niente benchmark finché non li chiede); pesi dei giudici dell'assistente scelti a
tavolino.

## 2026-12-31 · v0.5.1 · assistente a computer carico

Le prove dell'assistente giravano a priorità bassa. Su Windows quella priorità può restare senza tempo per decine di secondi quando altri programmi tengono occupati tutti
i core: nella suite, con altre compilazioni in corso, una prova da 5 s ne aveva presi 53, e in un DAW la barra sarebbe parsa bloccata. Ora priorità normale e al massimo tre
thread; quelli audio dell'host stanno molto più in alto. `BackgroundThread` si semplifica: niente priorità, sempre aspettato, mai ucciso. Suono identico alla 0.5.0.

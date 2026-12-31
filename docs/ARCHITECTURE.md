# ZYGOTE COMP — Architettura

> Stato: **v0.1 (Milestone 1 → 2)**. Questo documento descrive l'architettura software e
> l'architettura di segnale AVDA. La matematica è in `docs/DSP_MATHEMATICS.md`, le fonti in
> `docs/RESEARCH.md`, la validazione in `docs/MEASUREMENT_PROTOCOL.md`.

## 1. Principi

1. **Originalità.** Nessuna parte replica un'implementazione commerciale. LA-2A, 1176, dbx 160 e
   SSL sono studiati come fonti di *principi* (RESEARCH §2), non come schemi da copiare.
2. **DSP deterministico e spiegabile.** Nessuna rete neurale, nessun servizio remoto. Ogni
   decisione adattiva è un prodotto di mappe `smoothstep` su feature in dB con soglie dichiarate.
3. **Latenza zero di default.** Analisi con filtri IIR causali; nessun lookahead nel motore
   principale. Una futura modalità lookahead dichiarerà la latenza all'host.
4. **Trasparenza quando inattivo.** Ogni processore di banda è costruito sull'identità
   complementare del TPT SVF: con guadagno nullo l'uscita è bit-identica all'ingresso.
5. **DSP separato dalla GUI.** Tutto il DSP vive in `zygote_dsp`, libreria C++20 senza JUCE.
6. **Misura prima di affermare.** Ogni motore ha un confronto con una baseline e un'ablazione.

## 2. Flusso del segnale AVDA

```
 host in u[n] ─► Input Gain ─► x[n] ───────────────────────────────────────────────┬──────────► dry
                                 │                                                  │
                                 ▼                                                  ▼
                   ┌──── banda (TPT SVF per canale) ────┐                 percorso audio
                   │ x_lo (LP f_p)   x_b (BP 600 Hz)    │       y = G_bb · ( x − (1−g_s)·x_s − (1−g_lo)·x_lo )
                   │                                    │       (con Room: x ridotto dall'STFT nel lookahead, §15)
                   │ x_s (BP f_sib)  x_hi (HP 3 kHz)    │                         │
                   └──────────────┬─────────────────────┘                         ▼
                                  ▼                                  Breath (−dB sui respiri) · Character (opz.)
                     potenze collegate P_β, inviluppi                              │
                                  │                                                 ▼
        ┌──────────────┬──────────┼───────────────┬───────────────┐          Mix dry/wet
        ▼              ▼          ▼               ▼               ▼                 │
   Phrase Memory   Articulation  Sibilance     Plosive        (contesto)            ▼
   attività,        ĉ_a          ĉ_s, GR_s     ĉ_p, GR_lo                      Output Gain
   pavimento,          │            │              │                                │
   livello frase,      └────────────┴──── maschere ┘                                ▼
   densità                          │                                    Loudness Target → True Peak (opz.) → Bypass ─► host out, misuratore BS.1770
        │                           ▼
        │            sidechain composito s_lev, s_pk
        │                     │               │
        ▼                     ▼               ▼
   H Syllable-Synchronous Gain (nuclei, un guadagno per sillaba) ─┐  G_pre = g_syl + g_dist
   I Distance Compensation (livello/melodia, inclinazione per vocale, prof.) ┘  (in dB, prima del leveler)
        │                     │               │
        ▼                     ▼               ▼
   ┌─────────────── Vocal Leveler ──┐   Peak Control (dominio post-leveler)
   │ RMS → curva → AR + memoria     │   + limitatore di sicurezza sul segnale completo
   │ congelamento, sollievo, lift   │   (entrambi vedono il livello + G_pre)
   └──────────────┬─────────────────┘          │
                  └───────► Gain Coordinator ◄─┘   GR_bb = Φ_B(GR_lev + GR_pk)
                             G_bb = a(G_pre + U − H_D(GR_bb)) + M
```

**Lookahead opzionale (v0.2).** Con D > 0 il percorso audio (x, x_s, x_lo, il dry e l'ingresso del
bypass) legge copie ritardate di D campioni mentre l'analisi lavora sul segnale non ritardato; le
richieste di riduzione passano per H_D (massimo scorrevole + media mobile, DSP_MATHEMATICS §13). La
latenza è riportata all'host; D = 0 è il percorso a latenza zero, identico a v0.1.

**Loudness, READ TAKE e assistente (v0.5).** Un solo stadio alla fine della catena, davanti al limitatore true peak: con LOUDNESS a 0 % è il
guadagno di target della 0.3–0.4 (`LoudnessTarget`), sopra 0 % è `SmartLoudness` (frasi e target insieme) seguito dalla guardia del
rumore. Con una ripresa letta e il trasporto dell'host in moto, i guadagni di distanza e di consegna arrivano dal piano (`TakePlan`)
invece che dai motori dal vivo, con un passaggio di 30 ms; i motori dal vivo continuano ad ascoltare e riprendono da lì dove il piano
finisce. L'assistente non è nel percorso audio: copia l'ingresso mentre passa e lavora altrove su processori propri.

## 3. Moduli software

| Target CMake | Tipo | Contenuto | Dipende da |
|---|---|---|---|
| `zygote_dsp` | libreria statica | tutto il DSP: primitivi, rivelatori, motori AVDA, baseline, colorazione, telemetria | solo libreria standard C++20 |
| `zygote_plugin_shared` | INTERFACE | processore JUCE, editor, parametri, preset, UI | `zygote_dsp`, JUCE |
| `ZygoteComp` (+`_VST3`, `_Standalone`) | plugin | wrapper JUCE | `zygote_plugin_shared` |
| `zygote_render` | eseguibile | renderer offline WAV→WAV + telemetria per l'harness Python | `zygote_dsp` |
| `zygote_tests` | test Catch2 | unit/regression/performance del DSP | `zygote_dsp`, Catch2 |
| `zygote_plugin_tests` | test Catch2 | integrazione JUCE: layout, stato, automazione, bypass, latenza | `zygote_plugin_shared`, Catch2 |

L'harness di misura (`Analysis/Python`) genera i segnali, chiama `zygote_render` e analizza i
risultati con NumPy/SciPy: i numeri dei report provengono dallo **stesso codice** che gira nel
plugin.

## 4. Struttura del repository

```
ZYGOTE-COMP/
  CMakeLists.txt            cmake/        scripts/ (fetch_dependencies, build)
  External/                 JUCE 9.0.7, Catch2 3.16.1 (non versionati, versioni fissate)
  Source/
    DSP/                    libreria zygote_dsp
      Core/                 matematica, smoother, denormali, info versione
      Spectral/             TPT SVF, pitch YIN (v0.2.1), formanti LPC, FFT, riverbero tardivo e stima T60 (v0.3)
      Envelope/             rivelatori di energia e picco
      Dynamics/             curve statiche, compressori baseline, limitatore true peak (v0.3)
      Detectors/            pavimento di rumore, attività, sibilanti, plosive, articolazione
      AVDA/                 motori A–I, Breath (v0.3), strategie dei modi, processore AVDA
      Meters/               telemetria, misuratore BS.1770 / R128, target di loudness (v0.3)
      Loudness/             loudness dell'orecchio, legge d'attrito, credenza sulla frase, stadio dal vivo, guardia (v0.5)
      Take/                 READ TAKE: righe, coda, ripresa, calcolo dei guadagni, archivio (v0.5)
      Assistant/            cattura della voce e ricerca delle regolazioni sul motore vero (v0.5)
      CircuitModels/        colorazione opzionale (Milestone 4)
      Meters/               telemetria per l'interfaccia
    PluginProcessor/  PluginEditor/  Parameters/  Presets/  UI/  Utilities/
  Tools/RenderTool/         zygote_render
  Tests/  Unit/ Integration/ Regression/ Performance/
  Analysis/  Python/ Signals/ Reports/
  Presets/  Factory/ User/
  docs/  RESEARCH.md  DSP_MATHEMATICS.md  ARCHITECTURE.md  MEASUREMENT_PROTOCOL.md
         USER_MANUAL.md  DEVELOPMENT_ROADMAP.md  DEVELOPMENT_LOG.md  research/
```
Rispetto alla struttura proposta nella specifica: `Envelope/`, `Detectors/`, `Spectral/`,
`GainControl/` sono sottocartelle di `DSP/` (il coordinatore di guadagno vive in `AVDA/` perché
dipende dai motori); `Tools/` è aggiunto per il renderer offline.

## 5. Threading e sicurezza real-time

| Thread | Cosa fa | Cosa non fa mai |
|---|---|---|
| Audio (callback host) | legge parametri atomici, `AvdaProcessor::process`, scrive telemetria atomica e frame su FIFO SPSC | allocare, bloccare mutex, I/O su disco/rete, log, eccezioni |
| Message thread | parametri, stato, caricamento preset, analisi Auto (lettura statistiche lock-free) | toccare stati DSP direttamente |
| GUI (timer 30–60 Hz) | legge telemetria atomica, svuota la FIFO dei frame, disegna | chiamare il DSP |
| Calcolo della ripresa (v0.5, un thread, creato alla prima lettura) | `TakeStore::solve` su una copia | toccare il piano in uso |
| Prove dell'assistente (v0.5, da 1 a 4 thread a bassa priorità, creati al primo LISTEN) | `AvdaProcessor` propri su una copia dell'ingresso | toccare il processore che suona |

Passaggi fra thread della v0.5, tutti senza lock per l'audio: le righe della ripresa vanno dal thread audio al thread dei messaggi in una coda
SPSC; la registrazione dell'assistente è un buffer già allocato a cui il thread audio può solo aggiungere (chi legge si ferma a `written()`);
piano e registrazione si scambiano per puntatore, e il thread audio dichiara quale tiene **prima** di usarlo, rileggendo subito dopo se è ancora
quello giusto (*hazard pointer*): il thread dei messaggi non cancella mai ciò che è dichiarato.

Regole: tutta la memoria è allocata in `prepare()`; nessun dispatch virtuale per campione (i
motori sono classi concrete chiamate direttamente); FTZ/DAZ attivi nel callback; ogni blocco di
qualunque dimensione (1…N) produce lo stesso risultato della stessa sequenza elaborata a blocchi
diversi (test di invarianza alla partizione dei blocchi). Un test intercetta `operator new` durante
`process()` e fallisce se avviene un'allocazione.

## 6. Parametri e stato

- ID stringa stabili (`Parameters/ParameterLayout.h`), mai rinominati né riutilizzati; versione
  di parametro nel `juce::ParameterID`.
- I parametri dell'utente sono onorati in ogni modo; i modi cambiano **strategia** (DSP_MATHEMATICS §6).
- Stato: `AudioProcessorValueTreeState` serializzato in XML con attributo `stateVersion` (2 dalla
  v0.2); il caricamento migra versioni precedenti: i parametri assenti dalla sessione tornano
  esplicitamente al loro default (JUCE conserverebbe il valore corrente dell'istanza), così una
  sessione di v0.1 suona come è stata salvata. Il riferimento appreso della compensazione di
  distanza è un nodo `DistanceReference` dello stato (livello, inclinazione, profondità), applicato
  dal thread audio tramite un comando atomico.
- 39 parametri (v0.2): i 14 nuovi hanno version hint 2 nel `juce::ParameterID`. La latenza segue il
  parametro Lookahead: il thread audio pubblica il valore in uso, il thread dei messaggi chiama
  `setLatencySamples`.
- v0.5: 50 parametri. I tre nuovi (`loudness`, `noiseGuard`, `useTake`) hanno version hint 5; `useTake` non entra nei preset né in A/B.
  `stateVersion` 5 aggiunge il nodo `Take` (la ripresa letta, compressa) e il guadagno di riposo dell'ultima volta. Una sessione più vecchia si
  apre con LOUDNESS a 0 %: suono identico alla 0.4.1.
- Parametri continui lisciati nel DSP a frequenza di controllo (30–50 ms) per evitare zipper noise.

## 7. Preset

- File JSON versionati, leggibili, uno per preset, raggruppati per categoria in `Presets/Factory/`.
- Schema v1: `schema`, `name`, `category`, `description`, `intendedSource`, `intendedResult`,
  `limitations`, `author`, `version`, `parameters{id: valore}`.
- I preset di fabbrica sono anche incorporati nel binario (`juce_add_binary_data`) così il plugin
  non dipende dall'installazione dei file.
- Preset utente: `Documenti/ZYGOTE COMP/Presets` (cartella scrivibile dall'host); salvataggio,
  rinomina, duplicazione, preferiti (file `favorites.json`).
- Ogni preset di fabbrica è verificato da un test di regressione automatico (MEASUREMENT_PROTOCOL §6).

## 8. Telemetria e interfaccia

Il DSP espone per blocco una struttura `Telemetry` (livelli in/out, GR per contributo: leveler,
picco, sibilanti, plosive, lift; confidenze; attività; livello di frase; pavimento) e produce
frame decimati (~5 ms) in una FIFO SPSC preallocata, letta dalla GUI per il grafico dinamico.
Nessun lock condiviso fra audio e GUI.

## 9. Integrazione con l'host

- Formati: VST3 (primario) e Standalone (sviluppo). Layout: mono→mono, stereo→stereo.
- Latenza riportata: 0 campioni (verificata da test di allineamento all'impulso).
- Bypass: parametro di bypass dell'host (`getBypassParameter`) con crossfade di 20 ms.
- Frequenze supportate: 44,1 / 48 / 88,2 / 96 / 176,4 / 192 kHz; tutte le costanti di tempo sono
  ricalcolate da $\tau$ e $f_s$ in `prepare()`.
- Identità: produttore `ZygoteCode` (codice `Zygt`), plugin `ZYGOTE COMP` (codice `ZgCp`),
  categoria VST3 `Fx|Dynamics`.

## 10. Decisioni architetturali (ADR)

| ID | Decisione | Motivo | Alternativa scartata |
|---|---|---|---|
| ADR-001 | DSP in libreria C++20 senza JUCE | testabilità, renderer offline, separazione GUI/DSP richiesta | DSP dentro il processore JUCE |
| ADR-002 | Stati in `double`, audio in `float` | costanti di tempo lunghe ad alta $f_s$ (DSP_MATH §0) | tutto float |
| ADR-003 | Analisi con banco di filtri IIR, non FFT | latenza zero e ritardo di decisione minimo sui transitori; una FFT causale da 256 campioni introduce ~2,7 ms di ritardo di centro finestra a 48 kHz | FFT/STFT |
| ADR-004 | Protezioni come **maschere del sidechain** e offset di soglia | evita di moltiplicare riduzioni indipendenti; il sidechain non è udibile | moltiplicare GR di più compressori |
| ADR-005 | Composizione serie in dB (picco calcolato post-leveler) | somma corretta senza doppio conteggio, latenza zero | parallelo con massimo o prodotto |
| ADR-006 | Runtime MSVC statico | il VST3 non richiede redistributable | runtime DLL |
| ADR-007 | JUCE 9.0.7 + VST3 SDK 3.8.0 (MIT) incluso in JUCE | versione corrente; SDK VST3 con licenza permissiva | JUCE 8 |
| ADR-008 | Catch2 v3 | test parametrici (`GENERATE`), BSL-1.0 | GoogleTest (equivalente) |
| ADR-009 | Harness Python che pilota un renderer C++ | i numeri dei report vengono dal codice di produzione | reimplementare il DSP in Python |
| ADR-010 | Nessun ML nel motore | requisito; spiegabilità | classificatori appresi |
| ADR-011 | Gated leveling (congelamento nelle pause) | tecnica documentata negli AGC broadcast (RESEARCH §4): adottata come principio noto, non rivendicata come invenzione | rilascio libero nelle pause |
| ADR-012 | Un solo guadagno per frasi e target (v0.5) | due anelli di loudness in fila si inseguono, e il secondo misura ciò che ha fatto il primo | livellatore di frase più anello di loudness dopo |
| ADR-013 | Dal vivo una credenza (filtro di Kalman), sulla ripresa letta il minimo esatto (v0.5) | il futuro si conosce solo leggendo; dal vivo la legge della ripresa intera peggiorava le voci già compresse (DSP_MATH §18.6) | la stessa legge in entrambi i casi |
| ADR-014 | L'assistente prova sul motore vero e misura (v0.5) | una regola non sa che effetto farà su quella voce; una prova sì | regole (AUTO, che resta), rete neurale |

## 11. Licenze delle dipendenze

| Dipendenza | Versione | Licenza | Uso | Note |
|---|---|---|---|---|
| JUCE | 9.0.7 | AGPLv3 **oppure** licenza commerciale JUCE 9 | framework plugin | **Decisione del proprietario (20/12/2026): AGPLv3.** ZYGOTE COMP è rilasciato sotto **AGPL-3.0-only** (file `LICENSE`), repository pubblico con il codice corrispondente a ogni release. Una futura versione closed-source richiederebbe una licenza JUCE commerciale. Componenti di terze parti: `THIRD_PARTY_NOTICES.md`. |
| VST3 SDK (dentro JUCE) | 3.8.0 | MIT | interfacce VST3 | "VST" è un marchio Steinberg: l'uso del logo segue le linee guida Steinberg. |
| Catch2 | 3.16.1 | BSL-1.0 | solo test | non distribuito con il plugin. |
| NumPy / SciPy / Matplotlib | 2.4.6 / 1.17.1 / 3.11.2 | BSD-3 / BSD-3 / licenza Matplotlib (stile PSF/BSD) | solo analisi offline | non distribuiti con il plugin. |

## 12. Fattibilità tecnica

- **Toolchain verificata** (20/12/2026): Visual Studio 2026 (MSVC 14.52), CMake 4.3.1 e Ninja
  1.13.2 inclusi in VS, Windows SDK 10.0.26100, JUCE 9.0.7. Lo scheletro VST3 + Standalone compila
  e i primi test passano.
- **Costo di calcolo stimato** (da misurare, Milestone 8): per campione ~5 SVF per canale e ~13
  operazioni trascendenti sul percorso collegato. Ordine di grandezza atteso: ~1 % di un core a
  48 kHz stereo, ~5 % a 192 kHz prima di ottimizzazioni (decimazione delle feature lente,
  approssimazioni deterministiche di log/exp). Nessuna ottimizzazione SIMD prima del profiling.
- **Rischi principali**

| Rischio | Impatto | Mitigazione |
|---|---|---|
| Falsi positivi dei rivelatori (bleed, rumore, voci molto brillanti) | GR errata, artefatti | salvaguardie di durata e frequenza; misure di precisione/recall su corpus etichettato; ablazione |
| Overshoot senza lookahead | picchi sopra soglia | misurato e dichiarato; modalità lookahead futura con latenza riportata |
| Distorsione da modulazione con release brevi su basse frequenze | THD | release minimo del motore di picco, misure THD vs frequenza/release |
| Soglie tarate solo su segnali sintetici | comportamento diverso su voci reali | corpus vocale reale con licenza adeguata (MEASUREMENT_PROTOCOL §7) |
| Licenza JUCE | vincolo di distribuzione | decisione esplicita del proprietario prima del rilascio (§11) |

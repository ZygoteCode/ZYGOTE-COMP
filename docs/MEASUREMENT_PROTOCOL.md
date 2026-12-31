# ZYGOTE COMP — Protocollo di misura e validazione

> Stato: **v0.1**. Fonti degli standard e dei metodi: `docs/RESEARCH.md` §7 e
> `docs/research/research_notes/…/commercial_landscape_and_validation.md`.

## 1. Principi

1. **Nessun numero senza script.** Ogni valore in un report è prodotto da uno script versionato
   in `Analysis/Python/` che chiama il renderer `zygote_render` (stesso codice DSP del plugin).
2. **Tracciabilità.** Ogni report registra: versione del motore DSP (`DspInfo`), commit (se
   disponibile), parametri completi, frequenza di campionamento, seme casuale, data.
3. **Definizioni esplicite.** Non esiste una definizione AES/IEC dei tempi di attack/release per i
   compressori professionali (l'unica definizione standard trovata è in ANSI S3.22 per gli
   apparecchi acustici). Ogni tempo riportato dichiara la sua definizione.
4. **I fallimenti si riportano.** Un risultato peggiore della baseline compare nel report con la
   stessa evidenza di un miglioramento.
5. **Sviluppo e test separati.** Le soglie dei rivelatori si tarano sul set di sviluppo; i
   numeri finali si misurano su un set di test mai usato per la taratura.

## 2. Infrastruttura

| Componente | Ruolo |
|---|---|
| `zygote_render` | legge WAV, applica AVDA o una baseline con parametri da riga di comando/JSON, scrive WAV d'uscita e telemetria per campione (GR per contributo, confidenze, attività) in CSV/NPY |
| `Analysis/Python/signals.py` | generatore deterministico dei segnali di test (§3) |
| `Analysis/Python/measure_*.py` | misure (§4–6) |
| `Analysis/Reports/generated/` | report Markdown + grafici PNG + dati grezzi (rigenerabili, non versionati) |
| `Analysis/Reports/*.md` | report consolidati e firmati per milestone (versionati) |

Ambiente Python fissato: NumPy 2.4.6, SciPy 1.17.1, Matplotlib 3.11.2 (`.venv`).

**Convenzione di livello.** I rivelatori usano la potenza $10\log_{10}\overline{x^2}$: un'onda
quadra a fondo scala vale 0 dB, una sinusoide a fondo scala **−3,01 dB**. AES17 definisce invece
0 dBFS come il valore RMS di una sinusoide a fondo scala. Le soglie dell'interfaccia sono espresse
nella convenzione interna; i report indicano sempre quale convenzione usano.

## 3. Segnali di test

| Segnale | Parametri | Uso |
|---|---|---|
| Impulso unitario | 1 campione | latenza, risposta all'impulso a GR congelata |
| Gradino di tono (tone burst) | portante 1 kHz, salti di 10/20/30 dB attraverso la soglia | attack, release, overshoot |
| Sinusoide a gradini | 1 kHz, −90…0 dBFS a passi di 1 dB, assestamento 500 ms | curva statica |
| Sweep esponenziale (ESS) | 20 Hz–20 kHz, sincronizzato (Novak et al. 2015) | distorsione armonica per ordine, risposta in frequenza |
| Rumore bianco / rosa | seme fisso | stabilità, rumore, invarianza a blocchi |
| Multitono | 31 toni in terzi d'ottava, fasi casuali a seme fisso | risposta e IMD in regime dinamico |
| Due toni SMPTE | 60 Hz + 7 kHz, 4:1 | IMD |
| Due toni CCIF | 19 + 20 kHz (e 11 + 12 kHz) | IMD ad alta frequenza |
| Portante modulata | $(1 + m\cos 2\pi f_m t)\cos 2\pi f_c t$, $f_m$ 2–36 Hz | rapporto di compressione efficace |
| Voce sintetica etichettata | vocali a formanti con F0, jitter e vibrato; sibilanti (rumore filtrato 3,5–10 kHz); pop plosivi (impulsi LF 20–100 ms); consonanti occlusive (burst); respiri (rumore −16…−29 dB rispetto alla voce, 200–600 ms); pause con rumore di fondo | metriche vocali con ground truth, precisione/recall dei rivelatori |
| Segnali patologici | silenzio digitale, DC, onda quadra a fondo scala, Nyquist, NaN/Inf iniettati | robustezza |

Le statistiche della voce sintetica (durate dei respiri, livelli relativi, frequenze di sillaba,
vibrato 5–7 Hz) seguono i valori pubblicati raccolti in RESEARCH §5; il generatore li espone come
parametri, così la loro influenza sui risultati è esplicita. **Il corpus sintetico non sostituisce
il corpus reale** (§7): serve a misure ripetibili con verità nota.

## 4. Misure oggettive

### 4.1 Curva statica
Sinusoide a gradini; per ogni gradino si misura il guadagno a regime (media degli ultimi 200 ms).
Uscite: curva misurata vs analitica (DSP_MATHEMATICS §2.1), errore massimo di soglia/ginocchio/
rapporto. Criterio M2: errore ≤ 0,05 dB per le baseline; per AVDA si misura per modo.

### 4.2 Tempi di attack e release
Gradini di tono di 10/20/30 dB attraverso la soglia. Per ogni transizione si riportano **tre**
definizioni:
1. $\tau_{63}$: tempo al 63,2 % della variazione di GR (convenzione dei parametri esposti);
2. $t_{10\text{–}90}$ (convenzione MathWorks; per un one-pole vale $\tau\ln 9$);
3. tempo di assestamento entro 3 dB (attack) e 4 dB (release) dal regime, per analogia con ANSI S3.22.
Più: ampiezza del gradino, portante, GR di regime, $f_s$. Criterio: $\tau_{63}$ misurato entro ±5 %
del valore impostato a tutte le frequenze di campionamento supportate.

### 4.3 Accuratezza della GR
Differenza fra GR richiesta (telemetria) e GR effettivamente applicata (rapporto uscita/ingresso a
regime) su tono e rumore rosa; deve essere < 0,01 dB (verifica che la catena di applicazione del
guadagno non introduca errori).

### 4.4 Overshoot di picco
Senza lookahead un transitorio più rapido dell'attack supera il ceiling. Si misura il picco
d'uscita oltre il ceiling nei primi 5 ms di gradini da 6, 12, 20 dB con portanti di 100 Hz, 1 kHz,
5 kHz; si riporta anche per le baseline.

### 4.5 Distorsione armonica
- **Percorso statico**: modalità di test a GR congelata (il renderer impone una GR fissa, 0/6/12 dB),
  THD e THD+N vs livello e vs frequenza, banda limitata a 20 kHz (stile AES17), più ESS per gli
  spettri per ordine. Atteso: limite numerico, perché il percorso è lineare a GR costante.
- **Regime dinamico**: toni di 50, 100, 200 Hz con compressione attiva e release brevi; THD+N vs
  release; è la misura della distorsione da modulazione di guadagno (peggiore alle basse frequenze).

### 4.6 Intermodulazione
SMPTE (60 Hz + 7 kHz, 4:1) e CCIF (19 + 20 kHz) con GR attiva; la componente a 60 Hz che modula il
guadagno è il caso più severo per un compressore.

### 4.7 Risposta in frequenza
ESS a GR congelata con processori di banda inattivi: atteso **piatto esatto** (identità
complementare SVF). Con de-ess/taglio plosive forzati a profondità note: confronto con la risposta
analitica (DSP_MATHEMATICS §4.4–4.5).

### 4.8 Rumore
Rumore idle con ingresso silenzioso (atteso: silenzio esatto) e con ingresso a basso livello;
spettro del rumore; guadagno applicato al rumore nelle pause (metrica vocale C3-d).

### 4.9 Coerenza stereo
Il guadagno è unico per tutti i canali: L e R devono ricevere GR identica campione per campione;
un segnale mono duplicato su due canali deve dare uscite identiche fra loro e uguali al
processamento mono.

### 4.10 Stabilità e robustezza
Ore di rumore e segnali casuali, gradini estremi, segnali patologici (§3): nessun NaN/Inf in uscita,
GR entro il budget, nessun picco di CPU da denormali sul silenzio.

### 4.11 CPU e memoria
Tempo per blocco (mediana, 99° percentile) a 44,1…192 kHz con buffer 32…2048; conteggio delle
allocazioni durante `process()` (deve essere zero). Nessuna ottimizzazione senza questa misura
prima e dopo.

### 4.12 Latenza
Impulso: la posizione del picco d'uscita deve coincidere con quella d'ingresso (latenza 0
dichiarata e consegnata) in ogni modo.

### 4.13 Aliasing (stadio di colorazione, M4)
Sweep acuti con colorazione attiva: livello delle componenti non armoniche vs fattore di
sovracampionamento.

### 4.14 Rapporto di compressione efficace e fedeltà dell'inviluppo
Portante modulata (Giannoulis et al. 2012, da Stone & Moore): $R_{eff} = S_i/S_o$ vs frequenza di
modulazione 2–36 Hz. Fedeltà dell'inviluppo (FES): correlazione degli inviluppi in dB prima/dopo.

## 5. Confronti con le baseline

Baseline (DSP_MATHEMATICS §8): **A** picco smooth-decoupled a ginocchio duro, **A′** smooth
branching, **B** RMS, **B+W** RMS a ginocchio morbido, **C** attack/release automatici dal fattore
di cresta (Giannoulis et al. 2013), **D** release a doppia costante di tempo, **E** leveler a doppio
front-end con congelamento nelle pause (dalla letteratura sugli apparecchi acustici e dagli AGC
broadcast) — E è la baseline più vicina ad AVDA e la più severa.

Regole di equiparazione: stessa soglia, rapporto e ginocchio; tempi equivalenti; poi
**equiparazione della GR media** sulle porzioni vocaliche del materiale sintetico; per l'ascolto,
equiparazione di loudness integrata BS.1770-5.

**Metriche vocali** (sul corpus sintetico con verità nota, poi sul corpus reale annotato):
- (a) GR broadband durante le sibilanti rispetto alle vocali vicine;
- (b) GR durante i pop plosivi rispetto alla vocale seguente;
- (c) variazione di livello dei respiri;
- (d) guadagno sul rumore di fondo nelle pause;
- (e) livello delle code di frase rispetto alla mediana della frase;
- (f) macro-dinamica conservata (correlazione dell'inviluppo lungo) vs micro-dinamica ridotta;
- (g) variazione del bilanciamento spettrale a lungo termine;
- (h) varianza della loudness a breve termine durante l'attività;
- (i) variazione del rapporto consonante/vocale (CVR);
- (j) precisione e recall dei rivelatori (pop, sibilanti, onset, respiri, pause).

**Ablazione**: AVDA completo vs AVDA senza ciascun motore. Un motore resta solo se migliora almeno
una metrica senza peggiorarne altre in modo rilevante.

## 6. Regressione automatica

- Test Catch2 su ogni build: primitivi, invarianze (blocchi, frequenze, mono/stereo), zero
  allocazioni, trasparenza ad Amount = 0, stabilità su segnali patologici.
- **Preset**: per ogni preset di fabbrica si processano segnali standard e si verificano
  invarianti (nessun NaN, GR ≤ budget, nessun clipping inatteso, loudness d'uscita nei limiti
  dichiarati dal preset) e un'impronta numerica (hash dell'uscita) per la riproducibilità.
- **Metriche golden**: le metriche di §4–5 su segnali fissi sono confrontate con valori di
  riferimento versionati; una variazione richiede l'aggiornamento esplicito del riferimento con
  motivazione nel DEVELOPMENT_LOG.

## 7. Corpus vocale reale

Requisiti: registrazioni con licenza esplicita o permesso documentato; varietà di parlato e canto,
registri, microfoni (condensatore, dinamico, ribbon), distanze, stanze, qualità; materiale ricco di
sibilanti, plosive, respiri, ampia dinamica, interpretazioni espressive. Annotazioni a livello di
frame per sibilanti, plosive, respiri, pause, code di frase, vocali tenute. Divisione sviluppo/test.
**Stato**: da costituire — servono registrazioni del proprietario o l'approvazione di dataset
specifici (nome, licenza, fonte, dimensione) prima di qualsiasi download.

## 8. Livellamento sillabico e compensazione della distanza (M10, v0.2)

Script: `Analysis/Python/run_m10_syllable_distance.py` → `Analysis/Reports/M10_REPORT.md` e
`generated/m10/results.json`. Materiale sintetico ed etichettato (§3); i risultati non sostituiscono
le registrazioni reali (§7) né i test di ascolto (§9).

**Corpus sillabico.** Il generatore del corpus vocale (`zc/voice.py`) accetta `stress_db` (accento
alternato ±s sulle sillabe successive) e `syllable_jitter_db` (σ di un livello casuale per
sillaba); con i valori di default (0) il corpus e la sua sequenza casuale restano quelli di v0.1.
Corpora: parlato maschile e femminile (±4 dB, σ 2 dB), canto maschile (±3 dB, σ 2 dB).

**Metriche sillabiche** (`zc/syllable_metrics.py`), sui nuclei vocalici etichettati senza i primi
e ultimi 30 ms, uscita riallineata della latenza del processore:
- *dispersione*: deviazione standard dei livelli dei nuclei dentro ogni frase, media sulle frasi;
- *adiacente*: differenza media |ΔL| fra sillabe consecutive;
- *variazione interna*: deviazione standard del guadagno (uscita − ingresso, finestre di 10 ms)
  dentro ogni nucleo — quanto il processore deforma la sillaba stessa;
- *correlazione guadagno/livello*: fra guadagno medio per sillaba e scarto di livello della sillaba
  (−1 = correzione perfettamente proporzionale);
- ΔCVR e rumore delle pause alzato come in §5.

**Regola di confronto a parità di lavoro.** I compressori di confronto (RMS veloce 5/60 ms,
picco veloce 1/60 ms, leveler AVDA di v0.1) sono calibrati per bisezione sulla soglia fino a
ottenere **la stessa dispersione d'uscita** del motore sillabico con lookahead 20 ms; si confrontano
poi gli effetti collaterali (variazione interna, ΔCVR, rumore nelle pause).

**Distanza.** `zc/acoustics.py`: campo diretto 1/r con effetto di prossimità del primo ordine
(cardioide, $|H| = \sqrt{1+(f_c/f)^2}$, $f_c = c/4\pi r$, plateau a 20 Hz) + campo riverberante
costante (coda esponenziale sintetica, T60 0,45 s) uguale al diretto alla distanza critica
$r_c$ = 0,8 m (Etter 2013); percorso a tratti 8 cm → 40 cm → 8 cm → 80 cm → 8 cm → 25 cm con
dissolvenze di 0,6 s; versione con microfono omni (senza prossimità). Corpus di **sforzo**: sempre a
8 cm, tratti più piani di 8 / 12 / 5 dB con inclinazione spettrale di 0,5 dB per dB sopra 1 kHz
(alpha ratio, Sundberg & Nordenberg 2006). Dalla v0.2.1 in due versioni: **solo inclinazione**
(pitch invariato) e **inclinazione + F0**, con lo stesso contenuto
(stesso seme: frasi, sillabe, livelli ed etichette identici) e F0 abbassata di 0,25 semitoni per dB
di calo (`voice.synthesize_f0_schedule`, dissolvenze di 0,3 s; metà del limite basso dei ~5 Hz/dB di
Liénard & Di Benedetto 1999). Le dissolvenze di distanza e sforzo estendono i bordi del segnale
(fino alla v0.2.0 il primo e l'ultimo mezzo intervallo sfumavano verso 0,5: effetto solo ai bordi
del corpus). Rumore rosa a −66 dBFS aggiunto dopo la simulazione.
Metriche (da 2 s dopo ogni cambio): differenza vicino − lontano dei nuclei vocalici in ingresso e in
uscita; variazione del bilanciamento < 250 Hz / 250–2000 Hz fra vicino e lontano; rumore nelle
pause dei tratti lontani rispetto ai vicini; **perdita di sforzo** = frazione del calo di sforzo
annullata. Confronto a parità di correzione media vicino/lontano con un compressore RMS lento
(50/1000 ms, 4:1).

**Limiti del modello**: niente riflessioni precoci, direttività della sorgente o colorazione fuori
asse; la voce è sintetica (formanti fisse per vocale); i valori assoluti dipendono dal modello.

### 8.1 Respiri, stanza e consegna (M11, v0.3)

Script: `Analysis/Python/run_m11_v03.py` → `Analysis/Reports/M11_REPORT.md` e `generated/m11/results.json`.
- **Breath**: corpus del §3 (parlato maschile e femminile, canto maschile; respiri etichettati 16–29 dB
  sotto la frase), elaborazione neutra a parte Breath (0 / 6 / 12 / 20 dB, lookahead 0 / 20 / 40 ms).
  Metrica per etichetta: variazione del livello della categoria rispetto alle vocali, uscita contro
  ingresso (respiri, aspirazione, sibilanti, occlusive, fine frase, pause) e variazione assoluta delle
  vocali.
- **Room Reduction**: percorso 8 cm → 80 cm → 8 cm → 40 cm del §8 (cardioide, T60 0,45 s, distanza
  critica 0,8 m, rumore −66 dBFS), LOOKAHEAD 20 ms. Metrica: livello della coda da 30 a 150 ms dopo ogni
  fine frase relativo alle vocali dello stesso tratto, in ingresso e in uscita (include il rumore, che lo
  stadio lascia stare); variazione delle vocali; T60 stimato. Le prove su stanze sintetiche (T60 0,3 /
  0,6 / 1,0 s, DRR 0 / +12 / +20 dB) sono nei test unitari.
- **Loudness e true peak**: corpus di 90 s, modo Broadcast, target −23 / −16 / −14 LUFS con TRUE PEAK a
  −1 dBTP; loudness integrata dell'uscita dopo 20 s e true peak misurati con un'implementazione
  indipendente (`zc/loudness.py`: BS.1770, gating −70 / −10, true peak su ricampionamento 4× con filtro
  di Kaiser lungo).
- **Voci vere**: `run_vocalset_effort.py` (indizi di sforzo su 100 coppie *pp* / *forte*) e
  `run_vocalset_guard.py` (guardia di sforzo del motore: note *forte* di riferimento, poi le note *pp*
  contro le note *forte* abbassate dello stesso livello) su una copia locale di VocalSet, mai nel
  repository.

### 8.2 Distanza su voci vere (M12, v0.3.1)

Script: `Analysis/Python/run_m12_real_voices.py` → `Analysis/Reports/M12_REPORT.md` e
`generated/m12/results.json`. Materiale: copie locali di VocalSet (CC BY 4.0), vocadito (CC BY 4.0) e
PTDB-TUG (ODbL 1.0), lette da `--data`; nel repository entrano solo i numeri.
- **Casi.** Ogni caso è una parte vicina (15–30 s, livello attivo −20 dBFS, rumore bianco a −70 dBFS)
  seguita da **un solo** cambiamento: *livello* (la stessa esecuzione più piano, senza cambio di timbro),
  *distanza* (modello di §8, 8 → 40 cm, cardioide e omni, rumore a −66 dBFS), *sforzo* (canto: vere
  esecuzioni *pp* o *piano* dello stesso cantante; parlato: calo di 10 dB con 0,5 o 0,3 dB di alpha ratio
  per dB). Note lunghe, scale lente, arpeggi veloci, canzoni, frasi lette; semi fissi.
- **Misura.** Guadagno medio del motore I sui nuclei vocalici da 2 s dopo il cambio, diviso per il calo
  (nominale; misurato, per la distanza): da massimizzare per livello e distanza, da azzerare per lo
  sforzo. In più: andamento nel tempo e guadagno falso nella parte vicina. Mediane sui parlanti.
- **Taratura e verifica separate.** I parlanti di indice pari (metà A) hanno guidato la scelta delle
  costanti, quelli di indice dispari (metà B) servono solo a verificarla: il report dà entrambe le metà.
- **Confronto fra versioni.** `--baseline` accetta un renderer con un motore precedente, costruito con lo
  strumento `zygote_render` attuale (`--telemetry-every` scrive una riga di telemetria ogni N campioni).

### 8.3 Loudness, READ TAKE e assistente su voci vere (M14, v0.5)

Script: `Analysis/Python/run_m14_loudness.py` → `Analysis/Reports/M14_REPORT.md`. Materiale: copie locali di Dai, Mauch e Dixon 2015 (canzoni
senza accompagnamento), vocadito, VocalSet (CC BY 4.0), PTDB-TUG (ODbL 1.0) e AVID (CC BY 4.0); nel repository entrano solo i numeri.
- **Riprese.** Dodici, livello attivo a −23 dB con un guadagno solo, primi 45 s, dal primo campione: l'avvio conta.
- **Frasi.** Voce fra pause di almeno 150 ms, almeno 0,25 s, trovata sull'ingresso. Loudness di una frase: media in sone dei 10 ms entro 20 dB
  dal più forte, con la formula di DSP_MATHEMATICS §18.1 riscritta in Python. Dislivello: deviazione standard pesata con la durata.
- **Finestre.** 400 ms ogni 50 ms con almeno metà di voce: vede anche ciò che accade dentro le frasi. È la misura che ha smascherato la prima legge dal
  vivo, che le frasi intere non bastavano a smascherare. **Ogni novità che muove un guadagno si guarda con entrambe, con e senza target, sopra un
  compressore leggero e uno deciso.**
- **Consegna.** Loudness integrata BS.1770 dell'intero tratto, errore dal target; prima frase contro la mediana di tutte; strada percorsa dal guadagno
  nelle vocali e nel resto della voce; sfondo contro la voce da 0,2 s dopo le frasi.
- **Assistente.** Sedici voci mai usate per costruirlo. Ascolta 15 s come nel plug-in (stessa cattura), propone; `zygote_assistant_exam` misura le proposte
  sui 20 s seguenti contro voce intatta, valori del modo, regole di AUTO e la stessa ricetta con la quantità comune.
- **Identità.** Con le funzioni nuove spente l'uscita deve essere quella della versione precedente bit per bit (15 impostazioni × 5 materiali, mono e
  stereo, 44,1 / 48 / 96 kHz, blocchi casuali).

## 9. Test di ascolto

Scala fattibile per un piccolo gruppo:
1. **Udibilità**: ABX in cieco a pari loudness, ≥16 prove per ascoltatore (12/16 corrette ⇒
   p = 0,038), preferibilmente 32 (22/32 ⇒ p = 0,025) per limitare l'errore di II tipo
   (Leventhal 1986): un ascoltatore che sente davvero la differenza il 70 % delle volte supera
   12/16 solo nel 45 % circa dei casi.
2. **Artefatti**: struttura ITU-R BS.1534-3 (riferimento nascosto, ancore a 3,5 e 7 kHz, ≤12
   stimoli, ~10 s, training, post-screening) o BS.1116-3 per impostazioni quasi trasparenti.
3. **Beneficio**: valutazioni per attributo senza riferimento (consistenza di livello,
   naturalezza/espressività, intelligibilità, preferenza), dichiarate "MUSHRA-like" perché la
   registrazione grezza non è il tetto di qualità di un processore che vuole migliorarla.
4. Loudness: equiparazione BS.1770-5 poi verifica di esperti; SPL di ascolto fisso e dichiarato.
5. Statistica: ~20 ascoltatori selezionati se possibile; altrimenti disegni within-subject, test di
   permutazione o ANOVA a misure ripetute, medie con IC al 95 %, effect size; ipotesi dichiarate
   prima del test.

## 10. Validazione del plugin e degli host

- **Test di hosting automatico**: un eseguibile di test carica il `.vst3` compilato tramite il
  codice di hosting VST3 di JUCE, verifica parametri, stato, latenza, elaborazione a diverse
  frequenze e dimensioni di blocco.
- **pluginval** (strictness ≥ 5 per ogni build, 10 periodicamente; dalla 2.0.0 esegue anche il
  validatore Steinberg) e **validatore Steinberg** (`-e`): richiedono download e build di strumenti
  esterni → **in attesa di approvazione**.
- **Host reali** (installati sul sistema di sviluppo): REAPER, Cubase 14, Ableton Live 12,
  FL Studio 2026. Checklist manuale: scansione, inserimento mono/stereo, automazione di ogni
  parametro, salvataggio/riapertura progetto, bypass dell'host, cambio di frequenza di
  campionamento, preset, render offline vs realtime identici, compensazione della latenza.

## 11. Formato dei report
Ogni report generato contiene: intestazione di tracciabilità (§1.2), obiettivo, segnali, impostazioni
complete, tabella dei risultati, grafici, confronto con le baseline, **limiti e fallimenti**, comando
esatto per rigenerarlo.

# ZYGOTE COMP — Roadmap di sviluppo e piano prioritizzato

> Stato al 20/12/2026. Ogni milestone ha **criteri di uscita misurabili**: una milestone è chiusa
> solo quando i test e le misure corrispondenti passano e i risultati sono registrati in
> `docs/DEVELOPMENT_LOG.md`.

## Milestone e criteri di uscita

### Stato al 20/12/2026
| Milestone | Stato |
|---|---|
| M1 Ricerca e progetto | **completata** |
| M2 Fondamenta DSP | **completata** (criteri di uscita verificati, report M2) |
| M3 Nucleo AVDA | **completata su corpus sintetico** (M3_REPORT); taratura su voci reali da fare |
| M4 Colorazione | **prima versione** (FET/Transformer-inspired, misurata con test unitari); caratterizzazione THD/aliasing completa nell'harness da fare |
| M5 Adattamento | **prima versione** (AUTO, override, Auto Amount, Apply Recommended) |
| M6 Preset | **completata** (139 preset dalla v0.2, gestione completa, regressione) |
| M7 Interfaccia | **prima versione completa**; verifica d'uso in DAW da fare |
| M8 Qualità | **in corso**: RT, blocchi, frequenze, hosting VST3, CPU fatti; pluginval e DAW da fare |
| M9 Rilascio | **v0.1.0** (pre-release) e **v0.2.0** (release) pubblicate, AGPL-3.0, GitHub ZygoteCode/ZYGOTE-COMP; installer e firma del codice da fare |
| M10 Sillabe e distanza | **completata su materiale sintetico** (motori H e I, lookahead, controlli, GUI, preset, M10_REPORT); taratura su voci e stanze reali da fare |

### M1 — Ricerca e progetto · *completata*
- [x] Ispezione ambiente e toolchain (DEVELOPMENT_LOG, voce 1).
- [x] Ricerca con fonti verificate su hardware di riferimento, fisica dei componenti, letteratura
      DSP, analisi del segnale vocale, prodotti commerciali e metodi di validazione
      (`docs/research/research_notes/`).
- [x] Definizione AVDA e matematica (`DSP_MATHEMATICS.md`), architettura (`ARCHITECTURE.md`).
- [x] Rapporto di ricerca consolidato (`RESEARCH.md`) e protocollo di misura
      (`MEASUREMENT_PROTOCOL.md`).

### M2 — Fondamenta DSP
Deliverable: progetto JUCE/CMake VST3 (fatto: scheletro), pass-through trasparente, parametri,
primitivi (fatto), rivelatori base, compressori baseline A/A′/B/C/D/E, renderer offline, harness
Python di base, test automatici.
Criteri di uscita:
- curve statiche delle baseline entro **0,05 dB** dalla formula analitica (sweep −80…0 dB);
- costanti di tempo misurate entro **±5 %** a 44,1/48/88,2/96/176,4/192 kHz;
- **zero allocazioni** in `process()` (test con `operator new` intercettato);
- uscita **identica** per qualunque partizione in blocchi (1, 7, 64, 512, 4096, casuale);
- Amount = 0 ⇒ uscita bit-identica all'ingresso (a parte Input/Output Gain);
- latenza riportata = 0 e verificata con impulso.

### M3 — Nucleo AVDA
Deliverable: Phrase Memory, Vocal Leveler, Peak Control, Articulation, Sibilance, Plosive,
Gain Coordinator, strategie dei modi, integrazione nel plugin, corpus sintetico etichettato.
Criteri di uscita:
- invarianti di stabilità (DSP_MATHEMATICS §4.7) verificati con rumore, gradini, silenzio,
  segnali patologici (DC, Nyquist, NaN in ingresso);
- precisione/recall dei rivelatori misurati sul corpus sintetico etichettato e riportati;
- report di confronto AVDA vs baseline A–E e **ablazione** per motore, con tutte le metriche di
  MEASUREMENT_PROTOCOL; ogni motore che non migliora almeno una metrica senza peggiorarne altre
  in modo significativo viene semplificato o rimosso.

### M4 — Colorazione ispirata ai circuiti
Moduli separati, spenti di default, misurati singolarmente (THD vs livello/frequenza, IMD,
aliasing, risposta in frequenza). Nessuna dichiarazione di emulazione.

### M5 — Adattamento vocale
Analisi automatica (livello, range dinamico, densità di transitori, bilanciamento spettrale,
attività sibilante e plosiva, variazione di frase), suggerimenti con isteresi e transizioni
lisciate, AUTO/override/Amount/Reset ai valori consigliati. Criterio: stabilità dei suggerimenti
(nessuna oscillazione su materiale stazionario) e test su categorie di voce diverse.

### M6 — Preset
Schema JSON v1, gestione (carica/salva/rinomina/duplica/preferiti), libreria di fabbrica di
**120–150 preset** progettati e documentati. Criterio: ogni preset di fabbrica passa il test di
regressione (nessun NaN, GR entro budget, nessun clipping inatteso, loudness d'uscita entro i
limiti dichiarati) ed è riproducibile bit a bit.

### M7 — Interfaccia
Meter ingresso/uscita/GR, contributi separati (picco, leveler, sibilanti, plosive), grafico
dinamico, selettore di modo, browser preset, sezione avanzata, ridimensionamento. Criterio: nessun
lock fra GUI e audio; 60 fps senza impatto misurabile sul thread audio.

### M8 — Qualità
Sicurezza real-time, integrazione VST3 (validatore Steinberg / pluginval, previa approvazione del
download), automazione, tutte le frequenze di campionamento, host reali (REAPER, Cubase 14,
Ableton Live 12, FL Studio sono installati), profiling CPU, regressione.

### M9 — Rilascio
Build Release, pacchetto di installazione, documentazione utente, preset versionati, asset.
**Prerequisito**: decisione sulla licenza JUCE (ARCHITECTURE §11).

### M10 — Livellamento sillabico e compensazione della distanza (v0.2)
- [x] Ricerca agentica con fonti (nuclei sillabici, accento e loudness, compressione sillabica,
      prior art; legge di distanza e distanza critica, effetto di prossimità, stima cieca del DRR,
      sforzo vocale e inclinazione spettrale, AGC) — `docs/research/research_notes/Livellamento
      sillabe e distanza voce/`.
- [x] Matematica (DSP_MATHEMATICS §10–13) e implementazione dei motori H (Syllable-Synchronous
      Gain) e I (Distance Compensation) e del lookahead opzionale con latenza dichiarata.
- [x] Criteri: con i motori spenti il percorso è identico a v0.1 (suite v0.1 invariata); invarianza
      a blocchi e zero allocazioni con tutti i motori e il lookahead attivi; sillabe alternate di
      12 dB portate entro 2,5 dB; voce allontanata (−12 dB) ricondotta entro 3 dB; un calo di sforzo
      con l'inclinazione della letteratura conservato per più del 60 %; guardia di rumore; latenza
      riportata; bypass ritardato; riferimento appreso salvato nella sessione (test unitari e di
      integrazione).
- [x] Confronto a parità di lavoro con compressori convenzionali e ablazione (M10_REPORT).
- [x] Parametri (39), GUI a pagine, preset (16 nuovi + decisione esplicita su tutti i 123
      esistenti), migrazione delle sessioni v0.1.
- [x] v0.2.1 — riconoscimento dello sforzo: pitch (YIN) come secondo indizio nel parlato, livello
      del guadagno sui nuclei, riferimenti che accettano più in fretta un passaggio con evidenza di
      sforzo; perdita di sforzo 15 / 7 / 15 % (v0.2.0: 21 / 27 / 36 %), distanza invariata entro
      0,6 dB sul cardioide (M10_REPORT, DSP_MATHEMATICS §12).
- [x] Medie lente più rapide senza perdere precisione (v0.3.0: 0,8 s di nuclei con la normalizzazione
      per vocale; v0.3.1: 1 s).
- [x] v0.3.0 (M11) — Breath, Room Reduction (riverbero tardivo dentro il lookahead, T60 cieco), misuratore
      BS.1770 / R128, target di loudness, limitatore true peak, normalizzazione per vocale dello sforzo
      (perdita 3 / 10 / 3 %); 149 preset; M11_REPORT; verifica su 20 cantanti veri (VocalSet).
- [x] v0.3.1 (M12) — distanza su voci vere: livello atteso dalla melodia, inclinazione 3–8 kHz contro il
      livello pesato K, riferimenti mossi solo da prove sostenute, rumore dai tratti non periodici. Calo di
      solo livello sulle note lunghe recuperato al 71 % (37 % in v0.3.0), sforzo vero annullato allo 0 %;
      misura su 386 casi da VocalSet, vocadito e PTDB-TUG.
- [ ] Distanza: reazione più rapida (nel parlato metà del calo in circa 4 s) senza annullare più sforzo.
- [ ] Corpus reale di parlato piano / forte dello stesso parlante e registrazioni a più distanze in stanze
      reali; test di ascolto.

## Piano di implementazione prioritizzato

| Priorità | Lavoro | Perché prima |
|---|---|---|
| P0 | Baseline A/A′/B/C/D/E + renderer + harness minimo (curva statica, attack/release) | senza baseline e misure non si può dimostrare nessun beneficio AVDA |
| P0 | Test di invarianza a blocchi, zero allocazioni, trasparenza | requisiti non negoziabili; più facili da garantire dall'inizio |
| P1 | Phrase Memory (pavimento, attività P.56-like, livello di frase, stato basso livello) | fornisce il contesto a tutti gli altri motori |
| P1 | Vocal Leveler (memoria, congelamento, sollievo) + Peak Control + Coordinator | nucleo del guadagno broadband |
| P1 | Plosive e Sibilance (maschere + tagli di banda) | i casi in cui i compressori convenzionali sbagliano di più |
| P1 | Articulation | richiede gli altri rivelatori per le salvaguardie |
| P1 | Corpus sintetico etichettato + confronto + ablazione | valida o smentisce ogni motore |
| P2 | Integrazione parametri completa, strategie dei modi, telemetria | rende il DSP usabile nel plugin |
| P2 | GUI essenziale (meter + contributi) | permette ascolto e verifica in DAW |
| P2 | Preset (schema, gestione, libreria) | richiede motore stabile e calibrato |
| P2 | Analisi automatica | richiede le statistiche del Phrase Memory |
| P3 | Colorazione, modalità lookahead, ottimizzazioni dopo profiling, pacchetto di rilascio | non bloccano la qualità del motore principale |

## Decisioni che spettano al proprietario
1. ~~Licenza JUCE~~ — decisa: AGPL-3.0 (repository pubblico).
2. **Corpus vocale reale**: registrazioni proprie o dataset con licenza esplicita da scaricare
   (serve approvazione per ogni download: nome, fonte, dimensione).
3. **pluginval / validatore Steinberg**: download e build da approvare.
4. Test di ascolto in DAW: richiedono l'orecchio del proprietario (o di ascoltatori) — l'harness
   automatico non li sostituisce.
5. **Pubblicare i nomi dei prodotti nel confronto M13**: oggi i risultati con i nomi restano in
   `Analysis/Reports/private/` (fuori da git); README e note di rilascio li citano senza nomi.
6. **Intelligenza artificiale** ([NEURAL_STUDY.md](NEURAL_STUDY.md), §11): la direzione *Microfono e Voce*; la promessa pubblica
   «nessuna rete neurale»; la rete di de-reverb di ZYGOTE REPAIR dentro *Room* oppure no; cinque minuti della propria voce a
   distanze note. Ogni training parte solo su un ordine esplicito.

## v0.4.0 — confronto con i prodotti veri e punti 7–20 (2026-12-22)
| Punto | Stato |
|---|---|
| 1 Confronto misurato con i plug-in commerciali installati | fatto (M13, host `Tools/BenchHost`); Waves V16 non misurabili senza interfaccia |
| 7 Taratura dei rivelatori su voci vere | in parte: pop e respiri verificati su PTDB-TUG / VocalSet; sibilanti e articolazione ancora su corpus sintetico |
| 8 Distanza più rapida nel parlato | fatto (Response 0,5 s nei modi parlati) |
| 9 Secondo indizio di sforzo | misurato, non adottato (nessun effetto misurabile) |
| 10 Più voci sullo stesso microfono | misurato, non adottato (l'altezza da sola non basta): serve un riconoscimento del timbro |
| 11 Stanza: prime riflessioni, meno artefatti | aperto: dietro agli strumenti di de-reverb basati su IA (M13) |
| 12 Respiri fischiati e fricative lunghe | fricative fatte; respiri fischiati: limite misurato |
| 13 Pop sopra 60 Hz | misurato, non adottato (falsi allarmi sulle voci gravi vere) |
| 14 Target di loudness ad anello chiuso | fatto (errore massimo 0,20 LU) |
| 15 AUTO per Syllable e Distance | fatto |
| 16 CPU / AVX2 | AVX2 misurato (1–3 %), non adottato; −16 % con le impostazioni di serie (v0.4.1, uscita identica); CPU resta il punto più debole nel confronto |
| 17 Side-chain esterno | fatto |
| 18–20 Annulla/ripeti, A/B, delta e bypass pareggiato | fatti |

## Proposta per la prossima versione (studio del 2026-12-26, da decidere)
Dettagli, formule, rischi e soglie in [NEURAL_STUDY.md](NEURAL_STUDY.md). Nessun passo parte da solo.

| Passo | Lavoro | Stato |
|---|---|---|
| 0 | Studio sulla carta | fatto |
| 1 | Quattro misure senza reti: motore di oggi sulle 50 persone di AVID (sforzo vero nel parlato), quanto livello spiega il timbro, tetto del filtro esatto, rete di REPAIR nella prova della stanza | in attesa del proprietario |
| 2 | Filtro esatto (dal vivo e avanti-indietro, *READ TAKE*) e modello lineare in forma chiusa, contro il motore di oggi | – |
| 3 | Le sedici prove che precedono ogni training | – |
| 4 | Rete pilota e ascolto | – |
| 5 | Training ufficiale | solo su ordine |
| 6 | Motore C++, esame, preset, manuale, release | – |

Da fare comunque, senza reti: modello della coda valido anche vicino al microfono (Habets), indizio della coda a fine frase per la
distanza, CPU con analisi a passo più lento.

## v0.5.0 — READ TAKE, loudness intelligente, assistente (2026-12-31)
| Lavoro | Stato |
|---|---|
| READ TAKE: guadagni di loudness, target e distanza giusti dalla prima sillaba | fatto, senza reti (DSP_MATHEMATICS §19) |
| Loudness intelligente senza disturbi | fatto (§18): grande con la ripresa letta, piccolo dal vivo |
| Assistente che ascolta 15 s | fatto, prove sul motore vero (§20) |
| Prove d'ascolto dei tre | aperto |
| CPU della 0.5 | non misurata: niente benchmark finché il proprietario non li chiede |
| DAW veri: linea del tempo in loop, export più veloce del reale, cambio di frequenza di campionamento a progetto aperto | aperto; i test usano un host simulato e il VST3 vero caricato da JUCE |

Idee che restano, in ordine di utilità presunta: scegliere il passaggio da leggere direttamente sulla linea del tempo; READ TAKE anche per Syllable (sillabe conosciute
prima, senza lookahead); l'assistente che riascolta dopo READ TAKE; pesi dei giudici tarati su ascolti veri.

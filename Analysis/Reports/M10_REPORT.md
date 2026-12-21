# M10 — Livellamento sillabico (H) e compensazione della distanza (I)

Generato da `Analysis/Python/run_m10_syllable_distance.py` il 2026-12-21 01:09 (completo, 75 s per corpus). Materiale **sintetico ed etichettato** (nessuna registrazione reale): i numeri valgono per questo modello di voce e di stanza, non come garanzia su ogni sorgente. Protocollo: docs/MEASUREMENT_PROTOCOL.md sezione 8.

## A. Sillabe forti e deboli allo stesso livello

Corpus con accento alternato (±4 dB, canto ±3 dB) e variazione casuale per sillaba (σ 2 dB). *Dispersione* = deviazione standard dei livelli dei nuclei vocalici dentro ogni frase (media sulle frasi); *adiacente* = differenza media tra sillabe consecutive; *variazione interna* = deviazione standard del guadagno su finestre di 10 ms dentro ogni nucleo (quanto il processore deforma la sillaba stessa); *ΔCVR* = variazione del rapporto consonanti/vocali; *pause* = rumore nelle pause alzato rispetto alle vocali. I compressori sono calibrati (soglia) per ottenere **la stessa dispersione** di AVDA con lookahead 20 ms.

### voce maschile, parlato

| Processore | Dispersione in → out (dB) | Adiacente in → out (dB) | Variazione interna (dB) ↓ | Corr. guadagno/livello | ΔCVR (dB) | Pause alzate (dB) ↓ |
|---|---|---|---|---|---|---|
| AVDA sillabe, lookahead 0 ms | 5.09 → 2.05 | 8.05 → 1.66 | 0.53 | -0.84 | 1.72 | -0.22 |
| AVDA sillabe, lookahead 20 ms | 5.09 → 2.06 | 8.05 → 1.75 | 0.12 | -0.84 | 1.85 | -0.45 |
| AVDA sillabe, lookahead 40 ms | 5.09 → 2.03 | 8.05 → 1.71 | 0.07 | -0.85 | 1.77 | -0.59 |
| B RMS veloce (5/60 ms, 4:1) - stessa dispersione | 5.09 → 2.06 | 8.05 → 2.90 | 0.34 | -0.97 | 4.47 | 4.60 |
| A picco veloce (1/60 ms, 4:1) - stessa dispersione | 5.09 → 2.06 | 8.05 → 2.78 | 0.05 | -0.96 | 3.55 | 5.45 |
| AVDA leveler v0.1 (Studio, 4:1, sillabe off) - stessa dispersione | 5.09 → 2.06 | 8.05 → 2.55 | 0.46 | -0.92 | 6.30 | 4.60 |

### voce femminile, parlato

| Processore | Dispersione in → out (dB) | Adiacente in → out (dB) | Variazione interna (dB) ↓ | Corr. guadagno/livello | ΔCVR (dB) | Pause alzate (dB) ↓ |
|---|---|---|---|---|---|---|
| AVDA sillabe, lookahead 0 ms | 5.39 → 2.40 | 8.27 → 1.77 | 0.62 | -0.83 | 2.51 | -0.04 |
| AVDA sillabe, lookahead 20 ms | 5.39 → 2.43 | 8.27 → 1.92 | 0.13 | -0.83 | 2.72 | -0.16 |
| AVDA sillabe, lookahead 40 ms | 5.39 → 2.41 | 8.27 → 1.90 | 0.05 | -0.83 | 2.52 | -0.25 |
| B RMS veloce (5/60 ms, 4:1) - stessa dispersione | 5.39 → 2.43 | 8.27 → 3.11 | 0.28 | -0.96 | 4.35 | 3.85 |
| A picco veloce (1/60 ms, 4:1) - stessa dispersione | 5.39 → 2.43 | 8.27 → 2.92 | 0.06 | -0.94 | 2.45 | 4.21 |
| AVDA leveler v0.1 (Studio, 4:1, sillabe off) - stessa dispersione | 5.39 → 2.44 | 8.27 → 2.87 | 0.45 | -0.91 | 5.54 | 3.80 |

### voce maschile, canto

| Processore | Dispersione in → out (dB) | Adiacente in → out (dB) | Variazione interna (dB) ↓ | Corr. guadagno/livello | ΔCVR (dB) | Pause alzate (dB) ↓ |
|---|---|---|---|---|---|---|
| AVDA sillabe, lookahead 0 ms | 4.40 → 1.81 | 5.89 → 2.35 | 0.28 | -0.84 | 2.82 | 0.99 |
| AVDA sillabe, lookahead 20 ms | 4.40 → 1.83 | 5.89 → 2.35 | 0.11 | -0.84 | 2.96 | 0.89 |
| AVDA sillabe, lookahead 40 ms | 4.40 → 1.82 | 5.89 → 2.34 | 0.11 | -0.84 | 2.77 | 0.84 |
| AVDA sillabe, lookahead 20 ms, sensibilità 4 dB (impostazione da parlato) | 4.40 → 1.66 | 5.89 → 1.84 | 1.22 | -0.84 | 1.71 | -0.16 |
| B RMS veloce (5/60 ms, 4:1) - stessa dispersione | 4.40 → 1.83 | 5.89 → 2.30 | 0.66 | -0.97 | 4.20 | 3.91 |
| A picco veloce (1/60 ms, 4:1) - stessa dispersione | 4.40 → 1.83 | 5.89 → 2.55 | 1.09 | -0.96 | 3.24 | 6.42 |
| AVDA leveler v0.1 (Studio, 4:1, sillabe off) - stessa dispersione | 4.40 → 1.82 | 5.89 → 2.26 | 0.72 | -0.95 | 6.01 | 3.72 |

## B. Voce lontana allo stesso livello della voce vicina

Il parlante alterna 8 cm (riferimento) e 40 / 80 / 25 cm da un cardioide in una stanza con distanza critica 0,8 m e T60 0,45 s (modello: campo diretto 1/r con effetto di prossimità del primo ordine + campo riverberante costante, DRR = 20 log10(rc/r)). Differenze vicino − lontano sui nuclei vocalici, misurate da 2 s dopo ogni cambio. *LF* = variazione del bilanciamento (<250 Hz contro 250–2000 Hz) tra vicino e lontano. *Pause* = rumore di fondo nelle pause dei tratti lontani, rispetto ai tratti vicini (quanto il rumore viene alzato).

| Processore | 40 cm: in → out (dB) | 80 cm: in → out | 25 cm: in → out | LF 40 cm in → out | Pause 40/80 cm (dB) ↓ |
|---|---|---|---|---|---|
| AVDA distanza, guard 75 % | 15.62 → 3.31 | 19.29 → 7.21 | 13.07 → 1.85 | 2.50 → 2.15 | 11.74 / 10.82 |
| AVDA distanza, guard 0 % | 15.62 → 3.32 | 19.29 → 7.17 | 13.07 → 1.79 | 2.50 → 2.15 | 11.74 / 10.85 |
| AVDA distanza, guard 100 % | 15.62 → 3.31 | 19.29 → 7.22 | 13.07 → 1.87 | 2.50 → 2.15 | 11.74 / 10.81 |
| AVDA distanza, guard 75 %, prossimità 50 % | 15.62 → 0.29 | 19.29 → 4.15 | 13.07 → -0.99 | 2.50 → -0.76 | 14.30 / 13.76 |
| B RMS lento (50/1000 ms, 4:1) - stessa correzione | 15.62 → 4.67 | 19.29 → 5.37 | 13.07 → 4.14 | 2.50 → 2.69 | 9.75 / 12.76 |
| AVDA distanza, guard 75 % (microfono omni) | 10.65 → 1.41 | 14.66 → 4.62 | 8.57 → 1.83 | -2.58 → -2.93 | 9.03 / 9.57 |

### Cambi di sforzo vocale, solo inclinazione (non devono essere annullati)

Stesso parlante, sempre a 8 cm, che parla più piano di 8 / 12 / 5 dB con l'inclinazione spettrale dello sforzo ridotto (0,5 dB di alpha ratio per dB) ma **senza** cambiare il pitch: il caso del canto, dove l'indizio di pitch non si usa. *Perdita* = frazione del calo di sforzo annullata dal processore (0 % = dinamica espressiva intatta, 100 % = appiattita).

| Processore | −8 dB: in → out (perdita) | −12 dB: in → out (perdita) | −5 dB: in → out (perdita) |
|---|---|---|---|
| AVDA distanza, guard 75 % | 7.95 → 7.17 (10 %) | 13.93 → 13.53 (3 %) | 5.18 → 5.02 (3 %) |
| AVDA distanza, guard 0 % | 7.95 → 0.84 (89 %) | 13.93 → 2.79 (80 %) | 5.18 → 1.36 (74 %) |
| AVDA distanza, guard 100 % | 7.95 → 7.63 (4 %) | 13.93 → 13.89 (0 %) | 5.18 → 5.16 (0 %) |
| AVDA distanza, guard 75 %, prossimità 50 % | 7.95 → 6.84 (14 %) | 13.93 → 13.40 (4 %) | 5.18 → 4.96 (4 %) |
| B RMS lento (50/1000 ms, 4:1) - stessa correzione | 7.95 → 2.45 (69 %) | 13.93 → 4.15 (70 %) | 5.18 → 1.69 (67 %) |

### Cambi di sforzo vocale, inclinazione e pitch (parlato)

Stesso contenuto, con anche il pitch che scende di 0,25 semitoni per dB (metà del limite basso dei ~5 Hz/dB di Liénard & Di Benedetto 1999: ipotesi prudente).

| Processore | −8 dB: in → out (perdita) | −12 dB: in → out (perdita) | −5 dB: in → out (perdita) |
|---|---|---|---|
| AVDA distanza, guard 75 % | 7.65 → 7.35 (4 %) | 13.57 → 13.22 (3 %) | 5.10 → 4.82 (5 %) |
| AVDA distanza, guard 0 % | 7.65 → 0.60 (92 %) | 13.57 → 2.89 (79 %) | 5.10 → 0.80 (84 %) |
| AVDA distanza, guard 100 % | 7.65 → 7.54 (1 %) | 13.57 → 13.53 (0 %) | 5.10 → 5.02 (1 %) |
| AVDA distanza, guard 75 %, prossimità 50 % | 7.65 → 7.23 (5 %) | 13.57 → 13.09 (4 %) | 5.10 → 4.73 (7 %) |
| B RMS lento (50/1000 ms, 4:1) - stessa correzione | 7.65 → 2.22 (71 %) | 13.57 → 3.99 (71 %) | 5.10 → 1.57 (69 %) |

## C. Catena completa (modo Broadcast)

Sillabe: voce maschile parlata; distanza: percorso cardioide di B; sforzo: corpus con pitch (Broadcast è un modo da parlato; fino alla v0.2.0 qui si usava il corpus con la sola inclinazione). Nella catena completa il leveler riduce comunque i cambi di sforzo come ogni compressore: la guardia protegge solo dalla compensazione di distanza.

| Configurazione | Dispersione sillabe out (dB) | Var. interna (dB) | ΔCVR (dB) | Pause alzate (dB) | Vicino−lontano in → out (media, dB) | Sforzo in → out (media, dB) |
|---|---|---|---|---|---|---|
| Broadcast con H/I (default di modo) | 5.09 → 2.41 | 0.27 | 3.35 | 2.03 | 15.99 → 1.58 | 8.77 → 0.20 |
| Broadcast con H/I spenti | 5.09 → 3.23 | 0.17 | 3.23 | 2.34 | 15.99 → 4.36 | 8.77 → 0.15 |

## D. Ablazione dei controlli del motore sillabico (voce maschile, lookahead 20 ms)

| Variante | Dispersione in → out (dB) | Adiacente out (dB) | Var. interna (dB) | Guadagno medio vocali (dB) | ΔCVR (dB) |
|---|---|---|---|---|---|
| riferimento (tolleranza 0, speed 10 ms, target 50 %, contesto 9, sens. 4 dB) | 5.09 → 2.06 | 1.75 | 0.12 | 0.67 | 1.85 |
| tolleranza 1 dB | 5.09 → 1.98 | 2.00 | 0.11 | 0.64 | 1.90 |
| tolleranza 3 dB | 5.09 → 2.73 | 4.23 | 0.07 | 0.56 | 1.59 |
| speed 5 ms | 5.09 → 2.05 | 1.77 | 0.07 | 0.69 | 1.77 |
| speed 25 ms | 5.09 → 2.09 | 1.72 | 0.46 | 0.59 | 2.27 |
| target 0 % (solo tagli) | 5.09 → 2.05 | 2.16 | 0.14 | -4.78 | 6.79 |
| target 100 % (solo boost) | 5.09 → 3.21 | 3.17 | 0.11 | 5.53 | -3.41 |
| contesto 5 sillabe | 5.09 → 2.41 | 2.28 | 0.13 | 0.60 | 1.81 |
| contesto 17 sillabe | 5.09 → 1.79 | 1.45 | 0.12 | 0.83 | 1.66 |
| sensibilità 3 dB | 5.09 → 2.00 | 1.63 | 0.12 | 0.69 | 1.82 |
| sensibilità 6 dB | 5.09 → 2.08 | 1.82 | 0.13 | 0.69 | 1.85 |
| amount 50 % | 5.09 → 2.79 | 4.17 | 0.06 | 0.39 | 1.71 |


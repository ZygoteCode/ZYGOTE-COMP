# M12 — Compensazione della distanza su voci vere

Generato da `Analysis/Python/run_m12_real_voices.py` il 2026-12-22 12:29. Protocollo: docs/MEASUREMENT_PROTOCOL.md sezione 8.2. Materiale: VocalSet (20 cantanti, CC BY 4.0), vocadito (canzoni di dilettanti, CC BY 4.0), PTDB-TUG (20 parlanti, ODbL 1.0), copie locali non incluse nel repository. Distance 100 %, Effort Guard 75 %, zero latenza; canto in modo Singing, parlato in modo Studio.

Ogni caso: circa 20–30 s di voce vicina, poi **un solo cambiamento**. La misura è il guadagno medio del motore sulle vocali da 2 s dopo il cambio, diviso per il calo di livello; mediana sui parlanti. **A** = metà dei parlanti usata per scegliere le costanti del motore, **B** = metà usata solo per verificarle.

## Cali di solo livello (da recuperare: più alto è meglio)

La stessa esecuzione, più piano di quanto indicato e senza cambio di timbro.

| Materiale | 0.3.1: tutti (A / B), % | 0.4.0: tutti (A / B), % |
|---|---|---|
| canto, note lunghe (stesse vocali) | **70** (78 / 53) | **70** (78 / 53) |
| canto, note lunghe, vocali in altro ordine, −10 dB | **86** (85 / 87) | **86** (85 / 87) |
| canto, scale lente, −10 dB | **77** (75 / 81) | **77** (75 / 81) |
| canto, arpeggi, −10 dB | **75** (76 / 66) | **75** (76 / 66) |
| canzoni con testo, −10 dB | **84** (57 / 88) | **84** (57 / 88) |
| canzoni con testo, −6 dB | **56** (44 / 64) | **56** (44 / 64) |
| canzoni di dilettanti (vocadito), −10 dB | **56** (65 / 47) | **56** (65 / 47) |
| parlato (PTDB-TUG), −10 dB | **74** (81 / 69) | **84** (89 / 79) |
| parlato, −6 dB | **35** (42 / 30) | **40** (47 / 36) |

## Allontanamento simulato con stanza (da recuperare: più alto è meglio)

Modello acustico di M10 (campo diretto 1/r, prossimità del cardioide, campo riverberante, rumore a −66 dBFS).

| Materiale | 0.3.1: tutti (A / B), % | 0.4.0: tutti (A / B), % |
|---|---|---|
| canzoni, 8 → 40 cm, cardioide | **63** (61 / 66) | **63** (61 / 66) |
| canzoni, 8 → 40 cm, omni | **71** (51 / 78) | **71** (51 / 78) |
| parlato, 8 → 40 cm, cardioide | **67** (65 / 68) | **72** (71 / 73) |
| parlato, 8 → 40 cm, omni | **75** (76 / 74) | **82** (82 / 82) |

## Cambi di sforzo vocale (da lasciare: più basso è meglio)

Veri per il canto (forte → piano dello stesso cantante), simulati per il parlato (non esistono coppie forte/piano nel corpus parlato).

| Materiale | 0.3.1: tutti (A / B), % | 0.4.0: tutti (A / B), % |
|---|---|---|
| canto, note lunghe, forte → pianissimo | **0** (0 / 0) | **0** (0 / 0) |
| canto, note lunghe, forte → pp, vocali in altro ordine | **1** (0 / 2) | **1** (0 / 2) |
| canto, scale lente, forte → piano | **8** (22 / 4) | **8** (22 / 4) |
| canto, arpeggi, forte → piano | **1** (3 / 1) | **1** (3 / 1) |
| parlato, −10 dB con inclinazione 0,5 dB/dB (simulato) | **0** (0 / 1) | **0** (0 / 1) |
| parlato, −10 dB con inclinazione 0,3 dB/dB (simulato) | **4** (5 / 4) | **5** (6 / 4) |

## Andamento nel tempo

Guadagno mediano, in % del calo, negli intervalli di 0,5 s che iniziano 1, 2, 3, 5, 8 e 12 s dopo il cambio (pause comprese: nelle pause il guadagno resta fermo).

| Materiale | Versione | 1 s | 2 s | 3 s | 5 s | 8 s | 12 s |
|---|---|---|---|---|---|---|---|
| canzoni con testo, −10 dB | 0.3.1 | 1 | 28 | 64 | 86 | 91 | 92 |
| canzoni con testo, −10 dB | 0.4.0 | 1 | 28 | 64 | 86 | 91 | 92 |
| parlato (PTDB-TUG), −10 dB | 0.3.1 | 5 | 17 | 34 | 60 | 73 | 89 |
| parlato (PTDB-TUG), −10 dB | 0.4.0 | 9 | 26 | 43 | 74 | 87 | 96 |
| parlato, 8 → 40 cm, omni | 0.3.1 | 5 | 22 | 38 | 66 | 82 | 91 |
| parlato, 8 → 40 cm, omni | 0.4.0 | 9 | 32 | 53 | 79 | 88 | 94 |
| canto, note lunghe, forte → pianissimo | 0.3.1 | 0 | 0 | 0 | 0 | 0 | n/d |
| canto, note lunghe, forte → pianissimo | 0.4.0 | 0 | 0 | 0 | 0 | 0 | n/d |
| parlato, −10 dB con inclinazione 0,5 dB/dB (simulato) | 0.3.1 | 1 | 1 | 0 | 0 | 0 | 0 |
| parlato, −10 dB con inclinazione 0,5 dB/dB (simulato) | 0.4.0 | 1 | 1 | 0 | 0 | 0 | 0 |

## Guadagno falso prima del cambio

Guadagno medio (dB) sulle vocali della parte vicina, da 4 s in poi, dove non serve alcun guadagno.

| Materiale | 0.3.1 | 0.4.0 |
|---|---|---|
| canto, note lunghe (stesse vocali) | 0.03 | 0.03 |
| canto, scale lente | 0.19 | 0.19 |
| canto, arpeggi | 0.13 | 0.13 |
| canzoni con testo, vicino | 0.30 | 0.30 |
| canzoni di dilettanti (vocadito), vicino | 0.00 | 0.00 |
| parlato (PTDB-TUG), vicino | 0.01 | 0.01 |

## Limiti

- Il parlato non ha cambi di sforzo veri: quelli simulati spostano solo l'inclinazione spettrale.
- La distanza è un modello del primo ordine (vedi M10), non registrazioni a più distanze.
- Le mediane nascondono i singoli: alcuni cantanti non scuriscono il *piano*, e per loro il motore lo tratta come distanza.
- I numeri sono guadagni del motore, non un giudizio d'ascolto.


# M14 — Loudness intelligente e READ TAKE su voci vere

Generato da `Analysis/Python/run_m14_loudness.py` il 31/12/2026: 12 riprese, primi 45 s ciascuna, modo Studio. Definizioni nello script.

## Con target −16 LUFS e true peak

| | frasi: dislivello, dB (mediana / media) | prima frase fuori posto, dB | loudness, LUFS (mediana) | errore massimo, LU | guadagno, dB/min (vocali / resto) | sfondo contro la voce, dB |
|---|---|---|---|---|---|---|
| LOUDNESS 0 % (= 0.4.1) | 4.59 / 4.71 | 8.7 | -16.07 | 3.22 | 42 / 13 | +1.1 |
| LOUDNESS 100 %, dal vivo | 2.30 / 2.49 | 4.9 | -15.94 | 2.29 | 38 / 40 | -2.7 |
| READ TAKE, LOUDNESS 0 % | 2.49 / 2.66 | 1.9 | -15.99 | 0.17 | 0 / 0 | +0.8 |
| READ TAKE, LOUDNESS 50 % | 1.69 / 1.78 | 1.3 | -15.98 | 0.20 | 0 / 25 | -1.7 |
| READ TAKE, LOUDNESS 100 % | 0.90 / 0.93 | 0.5 | -15.99 | 0.17 | 0 / 50 | -1.5 |

## Senza target, dal vivo, da 5 s in poi

| | finestre di 400 ms, dB | frasi, dB | riprese con frasi più vicine / più lontane di oltre 0,05 dB |
|---|---|---|---|
| Studio, 0 % | 3.71 | 2.59 | – |
| Studio, 100 % dal vivo | 3.61 | 2.37 | 12 / 0 |
| Studio più deciso, 0 % | 2.62 | 1.58 | – |
| Studio più deciso, 100 % dal vivo | 2.62 | 1.45 | 8 / 0 |

## L'assistente su voci mai viste

Ha sentito 15 s di ognuna; le misure sono sui 20 s seguenti. I costi sono quelli dei suoi giudici (DSP_MATHEMATICS §20.3), in dB²: più bassi sono meglio. *Same amount for all*: le stesse ricette con la quantità comune.

16 voices

| on the rest of the take | made | uneven, dB | pumping, /s | background up, dB | crest, dB | reduction, dB |
|---|---|---|---|---|---|---|
| untouched | 16 of 16 | 3.70 | 0.00 | 0.0 | 14.8 | 0.0 |
| Studio defaults | 16 of 16 | 2.88 | 0.18 | 0.9 | 13.7 | 1.4 |
| AUTO | 16 of 16 | 2.31 | 0.51 | 2.3 | 13.2 | 3.8 |
| Natural | 12 of 16 | 2.64 | 0.32 | 1.9 | 12.8 | 3.1 |
| Even | 14 of 16 | 2.12 | 0.70 | 3.0 | 12.6 | 5.1 |
| Forward | 16 of 16 | 1.81 | 0.95 | 4.2 | 12.2 | 6.7 |

| judge | untouched | Studio defaults | AUTO | same amount for all | chosen | chosen beats: untouched, AUTO, same for all |
|---|---|---|---|---|---|---|
| Natural | 14.57 | 10.97 | 14.15 | 12.20 | **12.46** | 10, 10, 6 of 16 |
| Even | 14.57 | 9.60 | 8.98 | 9.06 | **8.96** | 13, 8, 9 of 16 |
| Forward | 26.45 | 20.17 | 18.26 | 17.86 | **17.46** | 16, 11, 9 of 16 |

**Limiti.** Il dislivello è misurato con la stessa formula di loudness che la legge pareggia: una parte del vantaggio sta nella misura. Riprese pulite, una voce alla volta. Nessuna prova d'ascolto.

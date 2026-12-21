# M11 — Respiri, riduzione della stanza e loudness di consegna (v0.3)

Generato da `Analysis/Python/run_m11_v03.py` il 2026-12-21 09:40. Materiale **sintetico ed etichettato** e misure BS.1770 indipendenti (`zc/loudness.py`): i numeri valgono per questi modelli di voce e di stanza. Protocollo: docs/MEASUREMENT_PROTOCOL.md sezione 8.1. Le verifiche su voci vere (VocalSet) sono in DSP_MATHEMATICS §12.8 e nel DEVELOPMENT_LOG.

## A. Breath

Variazione di livello di ogni categoria **rispetto alle vocali**, uscita contro ingresso (dB; negativo = abbassata rispetto alla voce). Elaborazione neutra a parte Breath; profondità e lookahead nelle righe.

### voce maschile, parlato

| Breath / lookahead | respiri | aspirazione | sibilanti | occlusive | fine frase | pause | vocali (assoluto) |
|---|---|---|---|---|---|---|---|
| 0 dB / 0 ms | **-0.0** | 0.0 | 0.0 | 0.0 | -0.0 | 0.0 | -0.00 |
| 6 dB / 0 ms | **-3.8** | -0.0 | -0.0 | -0.0 | -0.0 | -0.8 | -0.00 |
| 6 dB / 20 ms | **-4.1** | -0.0 | -0.0 | -0.0 | -0.0 | -0.9 | -0.00 |
| 6 dB / 40 ms | **-4.3** | -0.0 | -0.0 | -0.0 | -0.0 | -1.0 | -0.00 |
| 12 dB / 0 ms | **-6.7** | -0.0 | -0.0 | -0.1 | -0.0 | -1.1 | -0.00 |
| 12 dB / 20 ms | **-7.3** | -0.0 | -0.0 | -0.1 | -0.0 | -1.3 | -0.00 |
| 12 dB / 40 ms | **-7.9** | -0.0 | -0.0 | -0.1 | -0.0 | -1.5 | -0.00 |
| 20 dB / 0 ms | **-9.2** | -0.0 | -0.0 | -0.1 | -0.0 | -1.4 | -0.00 |
| 20 dB / 20 ms | **-10.2** | -0.1 | -0.0 | -0.1 | -0.1 | -1.6 | -0.01 |
| 20 dB / 40 ms | **-11.2** | -0.1 | -0.0 | -0.1 | -0.1 | -1.9 | -0.01 |

### voce femminile, parlato

| Breath / lookahead | respiri | aspirazione | sibilanti | occlusive | fine frase | pause | vocali (assoluto) |
|---|---|---|---|---|---|---|---|
| 0 dB / 0 ms | **-0.0** | -0.0 | 0.0 | 0.0 | -0.0 | 0.0 | -0.00 |
| 6 dB / 0 ms | **-4.5** | -0.0 | 0.0 | -0.0 | -0.0 | -0.8 | -0.01 |
| 6 dB / 20 ms | **-4.9** | -0.0 | 0.0 | -0.0 | -0.0 | -0.9 | -0.01 |
| 6 dB / 40 ms | **-5.2** | -0.0 | -0.0 | -0.0 | -0.0 | -1.1 | -0.01 |
| 12 dB / 0 ms | **-8.1** | -0.0 | 0.0 | -0.0 | -0.0 | -1.2 | -0.01 |
| 12 dB / 20 ms | **-9.1** | -0.0 | 0.0 | -0.0 | -0.0 | -1.4 | -0.01 |
| 12 dB / 40 ms | **-9.9** | -0.0 | 0.0 | -0.0 | -0.0 | -1.5 | -0.01 |
| 20 dB / 0 ms | **-11.2** | -0.0 | 0.0 | -0.0 | -0.0 | -1.5 | -0.01 |
| 20 dB / 20 ms | **-13.3** | -0.0 | 0.0 | -0.1 | -0.0 | -1.7 | -0.02 |
| 20 dB / 40 ms | **-15.4** | -0.0 | 0.0 | -0.1 | -0.0 | -1.9 | -0.02 |

### voce maschile, canto

| Breath / lookahead | respiri | aspirazione | sibilanti | occlusive | fine frase | pause | vocali (assoluto) |
|---|---|---|---|---|---|---|---|
| 0 dB / 0 ms | **0.0** | 0.0 | -0.0 | 0.0 | 0.0 | 0.0 | 0.00 |
| 6 dB / 0 ms | **-4.7** | 0.0 | 0.0 | 0.0 | -0.0 | -0.7 | -0.00 |
| 6 dB / 20 ms | **-5.0** | 0.0 | 0.0 | 0.0 | -0.0 | -0.8 | -0.00 |
| 6 dB / 40 ms | **-5.2** | 0.0 | 0.0 | 0.0 | 0.0 | -1.0 | -0.01 |
| 12 dB / 0 ms | **-9.0** | 0.0 | 0.0 | 0.0 | -0.0 | -1.1 | -0.00 |
| 12 dB / 20 ms | **-9.7** | 0.0 | 0.0 | 0.0 | -0.0 | -1.2 | -0.01 |
| 12 dB / 40 ms | **-10.2** | 0.0 | 0.0 | 0.0 | -0.0 | -1.4 | -0.01 |
| 20 dB / 0 ms | **-13.9** | 0.0 | 0.0 | -0.0 | -0.0 | -1.3 | -0.01 |
| 20 dB / 20 ms | **-15.5** | 0.0 | 0.0 | -0.0 | -0.0 | -1.5 | -0.01 |
| 20 dB / 40 ms | **-16.6** | 0.0 | 0.0 | 0.0 | -0.0 | -1.7 | -0.01 |

## B. Room Reduction

Percorso del parlante 8 cm → 80 cm → 8 cm → 40 cm da un cardioide (stanza del protocollo M10: T60 0,45 s, distanza critica 0,8 m), rumore −66 dBFS, LOOKAHEAD 20 ms, elaborazione neutra a parte Room. *Coda* = livello da 30 a 150 ms dopo la fine di ogni frase, relativo alle vocali dello stesso tratto (include il rumore della stanza, che la riduzione lascia stare).

| Room | 8 cm: coda in → out | 80 cm | 8 cm | 40 cm | vocali (variazione) | T60 stimato a fine file |
|---|---|---|---|---|---|---|
| 0 % | -39.6 → -39.6 | -23.8 → -23.8 | -37.8 → -37.8 | -23.7 → -23.7 | 0.00 / 0.00 / 0.00 / -0.00 | 0.37 s |
| 50 % | -39.6 → -46.1 | -23.8 → -26.8 | -37.8 → -44.4 | -23.7 → -28.3 | -0.58 / -0.32 / -0.48 / -0.40 | 0.37 s |
| 100 % | -39.6 → -49.1 | -23.8 → -27.0 | -37.8 → -47.3 | -23.7 → -29.3 | -0.60 / -0.32 / -0.48 / -0.40 | 0.37 s |

## C. Loudness Target e True Peak

Modo Broadcast, TRUE PEAK attivo con ceiling −1 dBTP; loudness integrata dell'uscita dopo i primi 20 s e true peak misurati con l'implementazione indipendente (BS.1770, gating −70 / −10; true peak su ricampionamento 4× a filtro lungo).

| Materiale | Target | Integrata misurata | True peak | Riduzione TP massima |
|---|---|---|---|---|
| voce maschile, parlato | -23 LUFS | **-22.97 LUFS** | -4.76 dBTP | 0.0 dB |
| voce maschile, parlato | -16 LUFS | **-16.37 LUFS** | -1.00 dBTP | 3.2 dB |
| voce maschile, parlato | -14 LUFS | **-15.06 LUFS** | -1.00 dBTP | 5.2 dB |
| voce femminile, parlato | -23 LUFS | **-22.98 LUFS** | -5.49 dBTP | 0.0 dB |
| voce femminile, parlato | -16 LUFS | **-16.10 LUFS** | -1.00 dBTP | 2.9 dB |
| voce femminile, parlato | -14 LUFS | **-14.49 LUFS** | -1.00 dBTP | 4.9 dB |
| voce maschile, canto | -23 LUFS | **-22.98 LUFS** | -5.10 dBTP | 0.0 dB |
| voce maschile, canto | -16 LUFS | **-16.17 LUFS** | -1.00 dBTP | 5.9 dB |
| voce maschile, canto | -14 LUFS | **-14.70 LUFS** | -1.00 dBTP | 7.9 dB |


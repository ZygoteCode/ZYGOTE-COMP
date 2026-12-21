# zygote_perf (DSP 0.3.1)

| fs (Hz) | block | median per block (us) | p99 per block (us) | real-time load (%) |
|---|---|---|---|---|
| 44100 | 64 | 93.0 | 193.2 | 7.20 |
| 44100 | 256 | 405.4 | 599.8 | 6.61 |
| 44100 | 1024 | 1460.0 | 1897.8 | 6.24 |
| 48000 | 64 | 89.4 | 155.3 | 6.93 |
| 48000 | 256 | 307.0 | 577.7 | 6.46 |
| 48000 | 1024 | 1443.4 | 1901.1 | 6.78 |
| 96000 | 64 | 84.3 | 165.5 | 12.52 |
| 96000 | 256 | 372.1 | 486.1 | 12.92 |
| 96000 | 1024 | 1087.9 | 1772.1 | 11.33 |
| 192000 | 64 | 59.6 | 196.9 | 23.05 |
| 192000 | 256 | 270.7 | 402.0 | 19.15 |
| 192000 | 1024 | 996.2 | 1061.6 | 18.68 |

Same worst case as PERF_v0.3.md (every stage on: v0.2 worst case plus Breath 12 dB, Room Reduction 50 %, Loudness Target -16 LUFS and the true-peak limiter, stereo, one core of the development machine): 6.2-7.2 % at 44.1/48 kHz, 11-13 % at 96 kHz, 19-23 % at 192 kHz. Compared with v0.3.0 in interleaved runs on the same machine (48 kHz, 64 / 1024 samples): 6.8 / 5.8 % against 7.8 / 7.0 %, about 15 % less, new 3-8 kHz filters included (the distance engine no longer recomputes its smoothing coefficients and the pitch logarithm on every sample). Desktop shared with other programs: treat as indicative.

# zygote_perf (DSP 0.2.0)

| fs (Hz) | block | median per block (us) | p99 per block (us) | real-time load (%) |
|---|---|---|---|---|
| 44100 | 64 | 29.7 | 52.3 | 2.30 |
| 44100 | 256 | 129.8 | 222.1 | 2.48 |
| 44100 | 1024 | 732.4 | 1484.1 | 3.27 |
| 48000 | 64 | 30.1 | 64.9 | 2.59 |
| 48000 | 256 | 129.4 | 261.0 | 2.78 |
| 48000 | 1024 | 488.7 | 739.0 | 2.47 |
| 96000 | 64 | 29.6 | 63.6 | 4.97 |
| 96000 | 256 | 122.4 | 202.4 | 5.12 |
| 96000 | 1024 | 513.9 | 908.4 | 5.41 |
| 192000 | 64 | 30.1 | 72.3 | 10.44 |
| 192000 | 256 | 118.8 | 201.6 | 9.44 |
| 192000 | 1024 | 487.3 | 653.1 | 9.32 |

Worst case of v0.2: Studio + de-ess 6 dB + plosive cut 9 dB + lift 4 dB + auto gain + Syllable 80 % + Distance 80 % + Proximity 50 % + 20 ms lookahead, stereo, one core of the development machine. The v0.1 worst case (without the v0.2 engines) measured about 1.2 % at 44.1/48 kHz, 2.6-3 % at 96 kHz and 5-6 % at 192 kHz (PERF_M8_baseline.md); the v0.2 engines and the lookahead roughly double the cost, to about 2.3-3.3 % at 44.1/48 kHz, 5-5.4 % at 96 kHz and 9-10 % at 192 kHz. Single runs on a desktop with other work in progress: treat as indicative.

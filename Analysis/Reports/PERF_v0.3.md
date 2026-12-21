# zygote_perf (DSP 0.3.0)

| fs (Hz) | block | median per block (us) | p99 per block (us) | real-time load (%) |
|---|---|---|---|---|
| 44100 | 64 | 73.5 | 160.5 | 5.54 |
| 44100 | 256 | 305.0 | 507.8 | 5.63 |
| 44100 | 1024 | 1198.1 | 1845.5 | 5.34 |
| 48000 | 64 | 74.2 | 169.7 | 6.19 |
| 48000 | 256 | 308.2 | 533.7 | 6.46 |
| 48000 | 1024 | 1577.8 | 3930.2 | 7.69 |
| 96000 | 64 | 88.6 | 167.6 | 13.24 |
| 96000 | 256 | 281.9 | 455.8 | 12.21 |
| 96000 | 1024 | 1220.5 | 1739.6 | 12.64 |
| 192000 | 64 | 81.9 | 204.7 | 25.24 |
| 192000 | 256 | 344.7 | 511.7 | 25.63 |
| 192000 | 1024 | 1224.8 | 1746.7 | 25.14 |

Worst case of v0.3: the v0.2 worst case (Studio + de-ess 6 dB + plosive cut 9 dB + lift 4 dB + auto gain + Syllable 80 % + Distance 80 % + Proximity 50 % + 20 ms lookahead) plus Breath 12 dB, Room Reduction 50 % (STFT inside the lookahead), Loudness Target -16 LUFS and the true-peak limiter, stereo, one core of the development machine. About 5.3-7.7 % at 44.1/48 kHz, 12-13 % at 96 kHz and 25 % at 192 kHz, roughly 2.5 times v0.2.1 (PERF_v0.2.1.md: 2.2-2.7 % at 44.1/48 kHz). The added cost is mostly the room-reduction STFT and the 4x true-peak limiter (each about 1.3 % of a core at 48 kHz stereo in their own benchmarks) plus the always-on output meter (about 0.3 %); both expensive stages run only while they are enabled. The 64-sample p99 stays below 210 us (1.45 ms available at 44.1 kHz). Single run on a desktop shared with several other builds: treat as indicative.

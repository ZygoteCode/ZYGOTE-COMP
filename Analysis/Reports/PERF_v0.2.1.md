# zygote_perf (DSP 0.2.1)

| fs (Hz) | block | median per block (us) | p99 per block (us) | real-time load (%) |
|---|---|---|---|---|
| 44100 | 64 | 29.2 | 78.6 | 2.34 |
| 44100 | 256 | 133.5 | 202.3 | 2.30 |
| 44100 | 1024 | 512.9 | 551.4 | 2.21 |
| 48000 | 64 | 29.1 | 53.4 | 2.44 |
| 48000 | 256 | 135.6 | 203.0 | 2.49 |
| 48000 | 1024 | 551.8 | 825.2 | 2.71 |
| 96000 | 64 | 28.7 | 56.7 | 4.73 |
| 96000 | 256 | 134.1 | 230.7 | 5.25 |
| 96000 | 1024 | 521.4 | 858.9 | 5.19 |
| 192000 | 64 | 28.8 | 68.6 | 9.72 |
| 192000 | 256 | 118.4 | 210.1 | 9.65 |
| 192000 | 1024 | 483.5 | 656.1 | 9.24 |

Same worst case as PERF_v0.2.md (Studio + de-ess 6 dB + plosive cut 9 dB + lift 4 dB + auto gain + Syllable 80 % + Distance 80 % + Proximity 50 % + 20 ms lookahead, stereo, one core of the development machine). v0.2.1 adds the YIN pitch tracker (about 3 million multiply-adds per second, computed once every 10 ms): the cost is unchanged within the run-to-run spread, about 2.2-2.7 % at 44.1/48 kHz, 4.7-5.3 % at 96 kHz and 9.2-9.7 % at 192 kHz; the 99th-percentile time of a 64-sample block stays below 80 us (1.45 ms available at 44.1 kHz). Single run on a desktop shared with other builds: treat as indicative.

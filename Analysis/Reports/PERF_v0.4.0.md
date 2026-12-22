# zygote_perf (DSP 0.4.0)

| fs (Hz) | block | median per block (us) | p99 per block (us) | real-time load (%) |
|---|---|---|---|---|
| 44100 | 64 | 114.8 | 254.1 | 8.54 |
| 44100 | 256 | 440.2 | 938.4 | 8.86 |
| 44100 | 1024 | 1787.0 | 12205.4 | 9.47 |
| 48000 | 64 | 113.6 | 240.9 | 10.73 |
| 48000 | 256 | 444.1 | 1276.1 | 10.16 |
| 48000 | 1024 | 1789.0 | 15238.3 | 10.84 |
| 96000 | 64 | 92.7 | 287.4 | 21.63 |
| 96000 | 256 | 437.3 | 957.2 | 18.77 |
| 96000 | 1024 | 1868.9 | 3462.0 | 18.44 |
| 192000 | 64 | 92.6 | 317.7 | 43.67 |
| 192000 | 256 | 456.0 | 1150.5 | 35.89 |
| 192000 | 1024 | 1737.3 | 8827.6 | 40.11 |

Same worst case as PERF_v0.3.1.md (every stage on, stereo, one core). The development machine was shared with other heavy processes during this run, so the absolute values are higher than in PERF_v0.3.1 (6.2–7.2 % at 44.1/48 kHz there). Interleaved with the 0.3.1 engine on the same machine (48 kHz, 64 / 1024 samples, three rounds each): 0.3.1 7.9 / 8.0, 9.3 / 8.6, 8.6 / 8.2 %; 0.4.0 8.2 / 8.3, 8.2 / 8.6, 14.6 / 9.2 % (one outlier): no measurable difference. The 0.4 additions cost only while on (MATCH: two K-weighting pairs; closed-loop target: two short loudness meters while the target and TRUE PEAK are both on). In the comparison with commercial plug-ins (M13) ZYGOTE COMP used the most CPU of all products measured in the same run.

# Orbit ring benchmark

Measured on this PC at 96 DPI with 33% transparency, adaptive contrast on, system theme following off, and animations enabled. Each material ran in three fresh processes with varied order. Each process opened the home ring once, then ten more times. The warm columns summarize 30 opens per material; the first-open column summarizes three. These are measurements of the native ring with an empty history mapping, not a projection of a loaded clipboard or a full tools session. The home editor was not open.

| Material | First flush (ms) | Warm submit (ms) | Warm flush (ms) | Warm flush p95 (ms) | Animation settled (ms) |
|---|---:|---:|---:|---:|---:|
| Smoked glass | 8.24 | 2.95 | 8.05 | 11.11 | 135.85 |
| Liquid glass | 26.09 | 15.04 | 18.78 | 26.01 | 144.82 |
| Frosted glass | 8.68 | 2.97 | 8.74 | 11.55 | 134.95 |
| Acrylic | 9.02 | 3.21 | 9.05 | 12.48 | 134.58 |
| Solid | 9.41 | 1.02 | 6.75 | 8.81 | 133.38 |

All timings except p95 are medians. Submit starts at the home open function and ends when it returns. Flush includes the subsequent DwmFlush call. It is a compositor synchronization point, not a measurement of pixels lighting up. Settled includes the opening animation and any hover animation. The test does not include hardware input, shortcut dispatch, focus transfer, Explorer queries or launching Orbit from disk. Liquid samples the background for refraction on every open.

| Material | Hidden working set (MiB) | Open working set (MiB) | Hidden private commit (MiB) | Open private commit (MiB) | Peak working set (MiB) |
|---|---:|---:|---:|---:|---:|
| Smoked glass | 29.24 | 29.20 | 14.75 | 14.57 | 30.61 |
| Liquid glass | 32.24 | 32.21 | 15.27 | 14.69 | 34.50 |
| Frosted glass | 29.90 | 29.93 | 14.80 | 14.83 | 30.79 |
| Acrylic | 30.19 | 30.13 | 15.24 | 15.49 | 31.39 |
| Solid | 27.51 | 27.47 | 15.03 | 15.18 | 28.00 |

Working set includes resident shared pages. Private commit is not additional physical RAM. Values are medians of per-process samples immediately after settling and 65 ms after hiding and preparing the next opening. Peak is the maximum observed process peak. No GPU or DWM allocations outside Orbit are included. Small differences may be run-to-run noise.

Raw CSV uses bytes for memory fields. Style codes 0 to 4 follow table order. Trial 0 is the first open. For a repeat run, invoke Orbit.exe --bench-style N in a writable test folder for each material. Copy checks/material-N.csv to release/checks/round-R-N.csv for rounds 1, 2 and 3, then run material-report.py.

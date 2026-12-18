# Historical ring measurements

See [current measurements](Ring-materials.md). This test predates Bubble.

[Oryn manual](../README.md) · [Change the appearance](setup.md#change-the-appearance)

In this historical test, Solid had the shortest median time to synchronize
with Windows. Liquid glass took the longest because it sampled the desktop
to create the edge effect.

## Opening time

The test ran each material in three separate processes at 96 DPI. Each process
opened the ring once, then reopened it 10 times. The first-open column covers
three samples. The remaining columns cover 30 repeat openings per material.

The test used 33% transparency, adaptive contrast, and animations. System theme
following was off. Clipboard history was empty and the editor was closed.

| Material | First flush (ms) | Warm submit (ms) | Warm flush (ms) | Warm flush p95 (ms) | Animation settled (ms) |
|---|---:|---:|---:|---:|---:|
| Smoked glass | 8.24 | 2.95 | 8.05 | 11.11 | 135.85 |
| Liquid glass | 26.09 | 15.04 | 18.78 | 26.01 | 144.82 |
| Frosted glass | 8.68 | 2.97 | 8.74 | 11.55 | 134.95 |
| Acrylic | 9.02 | 3.21 | 9.05 | 12.48 | 134.58 |
| Solid | 9.41 | 1.02 | 6.75 | 8.81 | 133.38 |

All times except p95 are medians. Submit measures the work to open the ring.
Flush includes the wait for Windows to synchronize the frame. The 95th
percentile (p95) shows the time that 95% of samples met or beat. Settled
includes the opening and hover animations.

The test excludes physical input, shortcut handling, focus changes, File
Explorer queries, and process startup. It doesn't measure when pixels appear
on the display.

## Memory use

| Material | Hidden working set (MiB) | Open working set (MiB) | Hidden private commit (MiB) | Open private commit (MiB) | Peak working set (MiB) |
|---|---:|---:|---:|---:|---:|
| Smoked glass | 29.24 | 29.20 | 14.75 | 14.57 | 30.61 |
| Liquid glass | 32.24 | 32.21 | 15.27 | 14.69 | 34.50 |
| Frosted glass | 29.90 | 29.93 | 14.80 | 14.83 | 30.79 |
| Acrylic | 30.19 | 30.13 | 15.24 | 15.49 | 31.39 |
| Solid | 27.51 | 27.47 | 15.03 | 15.18 | 28.00 |

Working set includes shared Windows pages in RAM. Private commit measures
private allocations. Don't add the two values. The table shows medians after
the animation settled and 65 ms after the ring closed. Peak is the highest
observed process value. It excludes memory that Windows or the GPU allocates
outside the process.

In the [raw measurements](Previous-materials.csv), memory values are
in bytes. Style numbers 0 through 4 follow the table order. Trial 0 is the
first opening in each process.

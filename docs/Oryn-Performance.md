# Oryn performance

[Oryn manual](../README.md) · [Ring materials](Ring-materials.md) · [Reliability checks](Reliability.md)

## Oryn 0.2.9

Measured on one Windows x64 PC on December 18, 2026. These results describe
this setup, not minimum requirements or guaranteed response times.

- **Tray with Music:** 41.8 MiB of resident memory, including shared pages.
  The process had 15.8 MiB of private commit. These numbers overlap.
  The CPU counter showed no measurable change over 12 seconds. This short
  sample does not measure playback, active visualizations, or long-term use.
- **Smoked glass:** The table of [ring measurements](Ring-materials.md)
  compares opening time and memory for all five materials.

### Rendering and search

The native render test warms up each operation 15 times. It measures
offscreen drawing or lookup, not the delay from a keypress to a visible frame.

| Operation | Runs | Median (ms) | 95th percentile (ms) |
| --- | ---: | ---: | ---: |
| Draw the ring | 400 | 1.40 | 2.02 |
| Search for `voice notes` | 400 | 0.19 | 0.32 |
| Draw the player | 200 | 1.32 | 1.90 |
| Update the record and bars | 400 | 0.44 | 0.69 |

### File and media tools

These tests use a synthetic 1080 × 640 image, a two-page PDF, and a
three-second 640 × 480 video. Media conversions used FFmpeg 9.1. Times
include work inside each operation, not file selection or user input.

| Operation | Runs | Median (ms) |
| --- | ---: | ---: |
| Capture crop | 12 | 0.85 |
| Capture full paint | 12 | 6.96 |
| Annotate toolbar paint | 20 | 0.41 |
| Clipboard PNG decode | 5 | 2.88 |
| Image WebP | 3 | 151.02 |
| Image Compress | 3 | 0.95 |
| Image Cutout | 3 | 704.34 |
| Quick Look PDF first page | 5 | 16.80 |
| PDF Split | 3 | 3.68 |
| PDF Merge | 3 | 2.55 |
| Video Trim | 3 | 345.30 |
| Video Compress | 3 | 948.05 |
| Audio MP3 | 3 | 108.90 |

[All tool samples](Tool-samples.csv) include memory snapshots that can retain
earlier caches. Don't add these values together.

### Offline language tools

Each sample starts a new worker. Translation uses one short sentence per
direction. Speech uses a synthetic voice recording. Times include startup
and model loading. Memory is the largest sampled working set across three
runs, not the tray footprint.

| Direction or worker | Median (ms) | Peak RAM (MiB) |
| --- | ---: | ---: |
| en → ar | 1629 | 361.1 |
| ar → en | 1522 | 360.9 |
| en → es | 1528 | 495.2 |
| es → en | 1521 | 368.8 |
| en → fr | 1595 | 347.3 |
| fr → en | 1444 | 347.4 |
| en → de | 1704 | 341.6 |
| de → en | 1423 | 341.9 |
| Whisper | 2927 | 216.2 |

[Worker samples](Worker-samples.csv) · [Historical translation quality examples](Benchmark.md)

## Earlier tests

The [archived report](Previous-performance.md) covers additional scenarios,
including longer recordings and live annotation. Those figures come from a
different build and aren't part of the 0.2.9 measurements.

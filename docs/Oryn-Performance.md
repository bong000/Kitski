# Oryn performance

[Benchmark Oryn on your PC](Benchmarking.md)

## Oryn 0.5.0 on Windows x64

The Bubble ring opened in **140 ms**. The ring test process used **34.9 MiB**
with Bubble open. Each result is the median of 10 openings after startup.

[Compare opening times and memory use across all five materials](Ring-materials.md).

### Rendering and search

RenderBench runs each operation 15 times before timing it. Drawing times
measure individual frames. The search test matches a command in the palette.

| Operation | Runs | Median (ms) | 95th percentile (ms) |
| --- | ---: | ---: | ---: |
| Draw the ring | 400 | 0.87 | 0.96 |
| Search for `voice notes` | 400 | 0.23 | 0.27 |
| Draw the player | 200 | 1.05 | 1.19 |
| Update the record and bars | 400 | 0.39 | 0.45 |

## Archive: Oryn 0.2.9

The file, media, and language benchmarks below ran on Windows x64 on December 18, 2026.

### File and media tools

These tests use a synthetic 1080 × 640 image, a two-page PDF, and a
three-second 640 × 480 video. Media conversions used FFmpeg 9.1.

| Operation | Runs | Median (ms) |
| --- | ---: | ---: |
| Crop a screenshot | 12 | 0.85 |
| Draw the Capture window | 12 | 6.96 |
| Draw the Live Ink toolbar | 20 | 0.41 |
| Load a PNG from the clipboard | 5 | 2.88 |
| Convert an image to WebP | 3 | 151.02 |
| Compress an image | 3 | 0.95 |
| Remove an image background | 3 | 704.34 |
| Preview the first page of a PDF | 5 | 16.80 |
| Split a PDF | 3 | 3.68 |
| Merge PDFs | 3 | 2.55 |
| Trim a video | 3 | 345.30 |
| Compress a video | 3 | 948.05 |
| Convert audio to MP3 | 3 | 108.90 |

[Download the tool measurements (CSV)](Tool-samples.csv).

### Offline language tools

Each sample starts a new worker. Translation uses one short sentence per
direction. Speech uses a synthetic voice recording. Times include startup
and model loading. Peak RAM is the highest memory use recorded for each worker across three runs.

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

[Download the worker measurements (CSV)](Worker-samples.csv) or review
[examples of translated text](Benchmark.md).

## Earlier tests

The [archived report](Previous-performance.md) covers additional scenarios,
including longer recordings and live annotation.

[Back to the Oryn manual](../README.md)

# Historical Oryn performance

For the current benchmarks, see [Oryn performance](Oryn-Performance.md).

[Oryn manual](../README.md) · [Reliability checks](Reliability.md)

This report describes one set of measurements on Windows x64 with 12 logical
processors. Use the results to compare workloads on the same machine, not to
predict response times for every PC.

## Tray memory and CPU use

| Sample | Resident memory | Private commit |
| --- | ---: | ---: |
| Tray process | 41.7 MiB | 13.9 MiB |
| Same process after 88.7 seconds with Music open | 41.7 MiB | 13.8 MiB |

The tray used 46.9 ms of CPU time over 10.6 seconds. That's 0.44% of one
logical processor or 0.037% of the total capacity. No other Oryn process was
running at the end of the sample. The later sample had 341 open handles.

Resident memory includes shared Windows pages. Private commit measures private
allocations, which aren't necessarily resident. Don't add the two values.
The results exclude GPU memory.

## Ring opening times

Each material ran in a separate process at 96 DPI with empty clipboard
history. The test measured 10 openings after the first one.

- **Submitted:** Oryn finished submitting the frame.
- **Visible:** Windows synchronized the frame. This isn't physical display latency.
- **Finished:** The opening animation ended.
- **Resident:** Total process memory in RAM while the ring was open, not extra memory on top of the tray.

| Material | Submitted ms | Visible ms | Slowest visible ms | Finished ms | Resident MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Smoke | 3.43 | 10.2 | 11.7 | 135.5 | 32.2 |
| Liquid | 15.5 | 21.0 | 28.4 | 146.4 | 37.3 |
| Frost | 3.41 | 8.81 | 16.0 | 134.7 | 35.8 |
| Acrylic | 3.84 | 8.61 | 12.0 | 134.7 | 35.6 |
| Solid | 1.10 | 6.62 | 9.35 | 133.2 | 30.1 |

## Interaction and rendering

For panels, **first** measures time to the first synchronized frame. **Open**
includes the transition. Paint times measure drawing, not launching a tool.

The Notes test used 12 synthetic tabs of 500 characters each in a separate
encrypted store. The clipboard test used isolated memory, not the Windows
clipboard.

| Test | Median ms | Fastest ms | Slowest ms | Runs |
| --- | ---: | ---: | ---: | ---: |
| Palette matching | 0.23 | 0.16 | 0.30 | 40 |
| Quick tools ring paint | 1.53 | 1.35 | 1.89 | 10 |
| Images ring paint | 1.88 | 1.71 | 2.45 | 10 |
| PDF ring paint | 1.80 | 1.27 | 2.90 | 10 |
| Video ring paint | 1.41 | 1.18 | 1.71 | 10 |
| Audio ring paint | 1.51 | 1.16 | 1.79 | 10 |
| Office ring paint | 1.09 | 1.03 | 1.21 | 10 |
| Files ring paint | 1.60 | 1.19 | 1.99 | 10 |
| Folders ring paint | 1.47 | 1.38 | 1.75 | 10 |
| Code ring paint | 1.54 | 1.26 | 2.68 | 10 |
| Timer init | 8.00 | 7.30 | 12.4 | 3 |
| Timer redraw | 0.61 | 0.53 | 3.23 | 30 |
| Timer hover | 150.7 | 121.2 | 151.6 | 3 |
| Player draw | 1.18 | 1.05 | 4.59 | 30 |
| Music vinyl and bars | 0.44 | 0.39 | 0.84 | 90 |
| Visualizer FFT | 0.0262 | 0.0251 | 0.47 | 100 |
| Customizer first | 55.0 | 48.5 | 67.9 | 6 |
| Customizer open | 221.0 | 211.7 | 236.0 | 6 |
| Customizer repaint | 1.57 | 0.95 | 2.11 | 30 |
| Customizer close | 148.0 | 142.8 | 150.8 | 6 |
| Notes first | 25.5 | 20.4 | 39.1 | 5 |
| Notes open | 148.5 | 147.2 | 160.6 | 5 |
| Notes save 12 tabs | 1.51 | 1.31 | 1.83 | 20 |
| Notes switch tab | 6.80 | 6.02 | 8.16 | 30 |
| Notes dock | 128.3 | 124.2 | 129.8 | 5 |
| Notes hover | 151.6 | 151.1 | 151.9 | 5 |
| Status notice | 6.09 | 5.73 | 7.34 | 5 |
| Clipboard text insert | 0.0061 | 0.0056 | 0.0162 | 80 |
| Clipboard 1 MiB insert | 2.29 | 0.49 | 24.9 | 20 |
| Clipboard clear | 0.28 | 0.28 | 0.28 | 1 |

Optimizing the customizer backdrop reduced its first frame from 107.3 ms to
55.0 ms. The process had 263 handles after both the first and sixth closes.

In a separate Music test, resident memory rose from 30.3 to 43.5 MiB and
private commit rose from 11.2 to 18.6 MiB. This included drawing tests and
connecting to Windows media sessions. It doesn't isolate the collapsed
player. The visualizer test used generated audio samples.

## Capture, recording, and annotation

Each run encoded five seconds of generated motion at 1920 × 1080. The test
included frame delivery and encoding, but not desktop capture or audio input.
CPU figures include the helper and FFmpeg across all processors. Memory
figures show the largest simultaneous working set, excluding the tray.

| Settings | Fresh / encoded frames | Encoder prep ms | CPU | Helper MiB | FFmpeg MiB | Combined MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Original 30 fps | 150 / 150 | 370 | 2.96% | 21.6 | 353.2 | 374.8 |
| Original 60 fps | 298 / 300 | 336 | 7.47% | 21.6 | 431.3 | 453.0 |
| Tuned 30 fps | 150 / 150 | 373 | 2.88% | 20.3 | 201.6 | 221.9 |
| Tuned 60 fps | 298 / 300 | 371 | 5.30% | 20.4 | 288.5 | 308.8 |

The shorter queue reduced peak combined memory by 32% at 60 fps and 41% at
30 fps. Both 60 fps runs repeated two frames. Each queue setting ran once,
so small differences might not repeat.

A separate synthetic test covered pause, resume, capture exclusion flags,
mixing two inputs to AAC, H.264 output, trimming, and GIF export.

Dragging a selection averaged 4.09 ms per update over 110 simulated moves.
Sampling a color from a frozen bitmap averaged 0.30 microseconds. One Live Ink
check failed without a diagnostic. The next three passed. The cause is unknown.

## Local recognition and translation

Each translation direction and speech test ran in three new processes.
Translation used one short sentence. Whisper base Q5_1 used 5.35 seconds of
synthesized English speech. Times include startup, model loading, processing,
and exit. The test didn't clear the file system cache.

| Worker | Median ms | Peak resident MiB | Peak private commit MiB |
| --- | ---: | ---: | ---: |
| en to ar | 1394.4 | 361.2 | 480.3 |
| ar to en | 1407.4 | 362.9 | 480.4 |
| en to es | 1673.9 | 369.6 | 483.6 |
| es to en | 1575.1 | 495.2 | 485.5 |
| en to fr | 1372.6 | 347.4 | 473.6 |
| fr to en | 1297.9 | 347.6 | 472.8 |
| en to de | 1657.5 | 454.5 | 470.0 |
| de to en | 1557.5 | 341.6 | 470.0 |
| Whisper | 2776.3 | 217.2 | 706.0 |

Peak memory belongs to temporary workers, not the persistent tray. On one
generated sample per language, English OCR took 343 ms and peaked at
99.2 MiB. Arabic OCR took 516 ms and peaked at 90.5 MiB.

The voice test transcribed the synthetic sentence exactly and appended it
to an isolated note. One example doesn't measure overall accuracy.

## File tools and everyday actions

The test used a 1080 × 640 image, a two-page PDF, a three-second 640 × 480
video with audio, and small text files. Times include codec startup but
exclude file selection, reviewing results, and saving copies.

Smart Paste tested duplicate lines and color parsing. PDF signing used a
synthetic signature. Clipboard compression targeted half the original PNG
size. **Image Cutout** measures background removal.

| Test | Median ms | Fastest ms | Slowest ms | Runs |
| --- | ---: | ---: | ---: | ---: |
| Clean link | 0.0032 | 0.0031 | 0.12 | 100 |
| Smart paste | 0.0038 | 0.0034 | 0.0474 | 100 |
| Rename 2 and undo | 1.99 | 1.73 | 2.17 | 5 |
| QR encode and scan | 3.47 | 3.25 | 4.67 | 5 |
| SHA256 | 0.0952 | 0.0863 | 0.40 | 10 |
| Clipboard PNG encode | 13.8 | 12.5 | 14.2 | 5 |
| Clipboard PNG decode | 2.76 | 2.58 | 2.88 | 5 |
| Clipboard shrink | 66.2 | 65.4 | 91.5 | 3 |
| Shelf 3 files paint | 5.43 | 4.13 | 22.5 | 15 |
| Annotate toolbar paint | 0.31 | 0.27 | 0.59 | 20 |
| Capture crop and redact | 0.63 | 0.51 | 0.84 | 12 |
| Capture full paint | 4.48 | 4.11 | 5.21 | 12 |
| Capture record controls | 0.42 | 0.39 | 0.92 | 12 |
| Image PNG | 11.5 | 11.4 | 21.2 | 3 |
| Image JPG | 50.9 | 49.7 | 53.2 | 3 |
| Image TIFF | 12.1 | 12.1 | 12.8 | 3 |
| Image BMP | 55.9 | 54.0 | 61.0 | 3 |
| Image WebP | 125.7 | 124.4 | 126.9 | 3 |
| Image AVIF | 158.0 | 153.2 | 159.1 | 3 |
| Image Resize | 16.4 | 16.3 | 16.8 | 3 |
| Image Square | 9.71 | 9.69 | 10.0 | 3 |
| Image Rotate | 14.5 | 14.0 | 15.0 | 3 |
| Image Mirror | 14.6 | 13.3 | 15.9 | 3 |
| Image Mono | 13.3 | 12.9 | 13.9 | 3 |
| Image Collage | 49.8 | 49.2 | 53.3 | 3 |
| Image Shield | 60.2 | 57.3 | 61.4 | 3 |
| Image PDF | 28.4 | 24.0 | 33.0 | 3 |
| Image ZIP | 41.5 | 37.4 | 45.2 | 3 |
| Image Cutout | 491.4 | 485.1 | 511.8 | 3 |
| Quick Look PDF first page | 16.6 | 13.4 | 24.6 | 5 |
| PDF Merge | 1.97 | 1.85 | 2.29 | 3 |
| PDF Pages | 1.47 | 1.43 | 1.77 | 3 |
| PDF Sign | 11.1 | 10.9 | 11.2 | 3 |
| PDF Text | 1.56 | 1.42 | 1.78 | 3 |
| PDF Split | 2.40 | 2.36 | 3.17 | 3 |
| PDF Images | 124.1 | 121.0 | 124.4 | 3 |
| PDF PNG | 123.4 | 121.4 | 123.5 | 3 |
| PDF JPG | 67.8 | 67.6 | 68.2 | 3 |
| PDF Contact | 47.8 | 45.6 | 49.2 | 3 |
| PDF Rotate | 1.82 | 1.78 | 2.01 | 3 |
| PDF Shield | 122.4 | 121.8 | 130.1 | 3 |
| JSON Format | 1.53 | 1.46 | 8.11 | 3 |
| JSON Minify | 1.50 | 1.46 | 1.56 | 3 |
| Video MP4 | 402.6 | 374.0 | 465.6 | 3 |
| Video MOV | 415.9 | 375.4 | 507.0 | 3 |
| Video Frame | 122.7 | 117.2 | 158.6 | 3 |
| Video GIF | 305.7 | 301.6 | 325.6 | 3 |
| Video MP3 | 121.7 | 116.0 | 130.2 | 3 |
| Video WAV | 99.3 | 93.6 | 102.0 | 3 |
| Video M4A | 132.4 | 122.7 | 147.6 | 3 |
| Video Compress | 863.1 | 853.1 | 917.7 | 3 |
| Video Speed | 361.7 | 357.4 | 361.9 | 3 |
| Video Trim | 379.5 | 362.9 | 383.4 | 3 |
| Video Square | 393.3 | 382.8 | 395.4 | 3 |
| Video Silent | 368.8 | 367.7 | 374.1 | 3 |
| Video Reverse | 362.1 | 359.7 | 404.1 | 3 |
| Video Mirror | 343.0 | 333.8 | 346.8 | 3 |
| Video Rotate | 391.6 | 382.5 | 400.4 | 3 |
| Audio MP3 | 91.4 | 90.9 | 93.4 | 3 |
| Audio M4A | 140.2 | 135.7 | 143.4 | 3 |
| Audio FLAC | 91.8 | 90.7 | 92.0 | 3 |
| Audio Level | 149.4 | 148.7 | 165.0 | 3 |
| Audio Compress | 167.4 | 162.2 | 169.5 | 3 |
| Audio Trim | 87.7 | 85.8 | 88.0 | 3 |
| Audio Speed | 96.6 | 89.6 | 97.2 | 3 |
| Audio Reverse | 94.5 | 91.9 | 95.7 | 3 |

In a separate test, Oryn reduced a 1920 × 1080 image from 418,738 bytes to
149,464 bytes for a 150,000-byte target. The median time was 282 ms across
three runs. The test excluded a smaller image that might already fit.

## Limitations

These tests don't measure battery life, sustained heat, or long-term memory
growth. They don't independently time microphone input, audio loopback, each
drawing gesture, real Office or Explorer interactions, the user's clipboard,
dragging files, network transfers, sign-in startup, or downloads.

Whole-test durations include setup, waits, and cleanup. Memory snapshots can
include previous work and cached resources. Don't sum them across tests.

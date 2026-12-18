# Oryn performance on this PC
Windows x64, 12 logical processors. Oryn is a native tray app with separate, on-demand workers. Times are measured here, not guarantees for other hardware or files. MiB are binary megabytes.
**Running tray:** 41.7 MiB resident, 13.9 MiB private commit. CPU used 46.9 ms over 10.6 s, or 0.037% of total CPU capacity (0.44% of one core). No other Oryn process was running at the end of this sample. At 88.7 seconds the same instance had Music open and used 41.7 MiB resident, 13.8 MiB private commit and 341 handles.
Resident memory includes shared Windows pages. Private commit is allocated private memory, not necessarily resident and not an extra amount to add. Figures below are process totals unless explicitly described as changes. GPU memory is not measured.

## How quickly the ring appears
Each material ran in its own isolated instance at 96 DPI, with empty clipboard history. The table uses ten warm opens after one initial open per material. “Visible” measures from dispatch until Windows has completed a compositor synchronization, not physical key-to-photon latency. “Finished” includes the intentional animation. RAM is sampled with the ring open; it is not added to the live tray number.

| Material | Submitted ms | Visible ms | Slowest visible ms | Finished ms | Resident MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| Smoke | 3.43 | 10.2 | 11.7 | 135.5 | 32.2 |
| Liquid | 15.5 | 21.0 | 28.4 | 146.4 | 37.3 |
| Frost | 3.41 | 8.81 | 16.0 | 134.7 | 35.8 |
| Acrylic | 3.84 | 8.61 | 12.0 | 134.7 | 35.6 |
| Solid | 1.10 | 6.62 | 9.35 | 133.2 | 30.1 |

## Interaction and rendering
“First” and “open” run from opening the panel through its first synchronized frame and the completed transition respectively. Other paint times are rendering work, not the time to launch the tool. Notes used 12 synthetic tabs with 500 characters each and a separate encrypted test store. Clipboard insertion tests use an isolated memory mapping, not the system clipboard.
Customizer first frame: 107.3 ms before optimizing backdrop generation, 55.0 ms after. Closing uses cached pixels and a reversible transition. There were 263 process handles after the first close and 263 after the sixth. This short run is not evidence of zero long-term growth.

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

Music: the separate player test rose from 30.3 to 43.5 MiB resident (+13.2 MiB) and from 11.2 to 18.6 MiB private commit. That includes render tests and the Windows session connection, not a fixed price for the minimized player. The spectrum test uses generated samples. The live output stream was not recorded.

## Capture, recording and annotation
Five seconds each at 1920 × 1080. Generated moving graphics use the actual encoder, pixel pipe and pacing logic but not the cost of copying a desktop or capturing microphone/system audio. CPU includes the streaming test helper and FFmpeg across all cores. Memory is the largest simultaneous working set sampled while streaming, excluding the tray. The two queue settings were tested once each, so small differences are not conclusive.

| Settings | Fresh / encoded frames | Encoder prep ms | CPU | Helper MiB | FFmpeg MiB | Combined MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Original 30 fps | 150 / 150 | 370 | 2.96% | 21.6 | 353.2 | 374.8 |
| Original 60 fps | 298 / 300 | 336 | 7.47% | 21.6 | 431.3 | 453.0 |
| Tuned 30 fps | 150 / 150 | 373 | 2.88% | 20.3 | 201.6 | 221.9 |
| Tuned 60 fps | 298 / 300 | 371 | 5.30% | 20.4 | 288.5 | 308.8 |

At 60 fps two output frames were repeats in each run. The reduced queue cut peak combined memory by 32%. At 30 fps it fell by 41%. The 60 fps result still requires substantial memory. Another synthetic test verified pause, resume, window capture-exclusion flags, two audio inputs mixed to AAC, H.264 output, trimming and GIF export. Live microphone, interactive games, protected video and long recordings were not measured.
1080p selection drag averaged 4.09249 ms per update across 110 synthetic moves. Color sampling from a frozen bitmap averaged 0.30 microseconds. One Live Ink regression run failed without a diagnostic, followed by three consecutive passes. No cause was established.

## Local AI workers
Three new processes for each translation direction and for transcription. One short sentence per translation, and 5.35 s of synthesized English for Whisper base Q5_1. Worker times include launching, model loading, processing and exit. OS file caches were not flushed. Peak resident and private allocation are sampled maxima, not permanent tray memory.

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

English OCR: 343 ms, 99.2 MiB peak worker memory, one generated sample.

Arabic OCR: 516 ms, 90.5 MiB peak worker memory, one generated sample.

The voice test transcribed the synthetic sentence exactly and appended it to an isolated Notes tab. This is not an accuracy evaluation. Background removal is timed below as Image Cutout.

## File tools and everyday actions
Generated 1080 × 640 artwork, a two-page PDF, a three-second 640 × 480 test clip with tone audio and small temporary text files. Includes starting codecs where needed. Timings cover processing, not human input, file pickers, or reviewing and saving copies. Smart paste here means duplicate-line and color parsing; PDF Sign applies a synthetic signature. Clipboard shrink targets half the source PNG size.
Separate smart compression test: a 1920 × 1080 image of 418,738 bytes was reduced to 149,464 bytes in a median 282 ms (three runs, 150,000-byte target). The small image test was excluded because the source might already fit.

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

## Scope and limitations
The checks exercise the major code paths. They do not measure every combination of tool, codec, monitor or third-party app. Not independently timed: real microphone input/playback, WASAPI loopback, individual drawing gestures, live Explorer/Office interactions, actual clipboard contents, real drag-and-drop, shell or network transfers, startup at sign-in, and model downloads. Synthetic rendering and short tests are not battery, sustained thermals or long-term leak tests.
Raw measurements include a regression suite CSV. Its whole-test times include fixture setup, intentional waits and cleanup. They are not per-action latencies. Memory snapshots in operations.csv and tray.csv include previous work and may retain caches. Do not sum those columns.

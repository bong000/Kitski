# Reliability checks

[Oryn manual](../README.md) · [Build and test Oryn](development.md)

## Compare rendering times

The baseline was commit `740a822`. Both versions used the same RenderBench
test. Each process warmed up, then measured 400 draws or searches, or 200
player draws. The test alternated the order of the two versions.

The table shows the mean of each run's median time in milliseconds. Read
each pair as **baseline / updated build**. The second series pinned only the
benchmark processes to the same logical processor.

| Work | Normal scheduling, 6 pairs, old / new | Same logical CPU, 8 pairs, old / new |
| --- | --- | --- |
| Ring | 1.02 / 1.12 | 1.80 / 1.71 |
| Search | 0.16 / 0.19 | 0.18 / 0.19 |
| Player | 1.11 / 1.34 | 1.95 / 1.83 |
| Vinyl and bars | 0.44 / 0.45 | 0.46 / 0.48 |

Scheduling changed which build drew the ring and player faster. The timings
include offscreen drawing and the graphics flush.

After restart with Music enabled, Oryn used 41.90 MiB of RAM and 13.98 MiB of
private commit.

## Regression tests

| Area | Checks |
| --- | --- |
| Rendering | Popup input, tray commands, Live Ink cleanup, hit targets, and layouts at 96, 120, 144, and 192 DPI. A hidden panel moved between displays at 100% and 125% scaling. |
| PDF | Reading and rendering the first page of a 128 MiB test PDF required 1,814 bytes from the file. The PDF contained a simple page and a large unused stream. |
| Office | The worker rejected a linked resource and stopped on a simulated timeout. The production timeout is 90 seconds. Office stays open. The link check covers DOCX, XLSX, and PPTX. |
| Files | A locked second input, cancellation, and copying into a source subfolder. |
| Voice | Encrypted blocks, cancellation, and transcription of a generated sample. |
| Clipboard and settings | Simulated clipboard events, helper access, shortcut persistence, profile migration, and saving and reopening a note. |
| Installation | Installation, shortcut settings, upgrades, removal, and saved preferences in a temporary profile. |
| Resource use | 200 offscreen cycles. The extended test ended early. |

## Understand shutdown behavior

Oryn waits briefly for the music provider during shutdown. If the provider
doesn't respond, the worker keeps its data alive until the request finishes. Child processes inherit only the streams and handles they
need. Transcription prepares decrypted audio on a lower-priority worker and
checks for cancellation between encrypted blocks.

See [data storage](privacy.md) for clipboard retention, Windows user
protection, and temporary files.

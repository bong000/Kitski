# Reliability checks

## Historical rendering comparison

RenderBench compared two builds, alternating their run order. After warmup,
each process measured 400 ring draws, 400 searches, 200 player draws,
and 400 updates to the record and audio bars.

Each column shows the mean of the run medians in milliseconds. The first
six pairs used normal scheduling. The next eight ran on one logical processor.

| Operation | Normal: baseline | Normal: updated | Single CPU: baseline | Single CPU: updated |
| --- | ---: | ---: | ---: | ---: |
| Draw the ring | 1.02 | 1.12 | 1.80 | 1.71 |
| Search | 0.16 | 0.19 | 0.18 | 0.19 |
| Draw the player | 1.11 | 1.34 | 1.95 | 1.83 |
| Update the record and audio bars | 0.44 | 0.45 | 0.46 | 0.48 |

Scheduling changed which build drew the ring and player faster. The timings
include offscreen drawing and the graphics flush.

After restart with Music enabled, Kitski used 41.90 MiB of RAM and 13.98 MiB of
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

Kitski waits briefly for the music provider during shutdown. If the provider
doesn't respond, the worker keeps its data alive until the request finishes. Child processes inherit only the streams and handles they
need. Transcription prepares decrypted audio on a lower-priority worker and
checks for cancellation between encrypted blocks.

See [data storage](privacy.md) for clipboard retention, Windows user
protection, and temporary files.

[Back to the Kitski manual](../README.md)

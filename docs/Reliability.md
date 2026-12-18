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

The ring and player results reversed when scheduling changed. The tests
didn't show a consistent speedup. They measure offscreen work, including a
graphics flush, not elapsed time from a keypress to the display.

After restart with Music enabled, the tray used 13.98 MiB of private commit
and 41.90 MiB of resident memory. This snapshot isn't a memory limit.
Clipboard contents, media, and active tools affect the result.

## Check behavior and limits

| Area | What the checks cover | What remains outside the test |
| --- | --- | --- |
| Rendering | Popup input, tray commands, Live Ink cleanup, hit targets, and simulated 96, 120, 144, and 192 DPI layouts. A hidden sheet also moved between real 100% and 125% displays and back. | Graphics driver resets and every combination of monitor and scale. |
| PDF | Opening and rendering the first page of a synthetic 128 MiB PDF requested 1,814 bytes through the file reader. | Total memory use. The file had a simple page and a large unused stream. Images still require decoding. |
| Office | A worker rejected a linked external resource and stopped on a simulated timeout. The production timeout is 90 seconds. | Full Office automation and prompts. Stopping the worker doesn't close the user's Office process. Legacy binary formats don't get the OOXML check. |
| Files | A locked second input, cancellation, and copying into a source subfolder. | Recovery from a power failure. Staging and rollback aren't crash-proof transactions. |
| Voice | Encrypted blocks, cancellation, and a new transcription of a generated sample with the speech pack installed. | Live microphone quality and long recordings. |
| Clipboard and settings | Isolated clipboard events, helper access, shortcut persistence, profile migration, and a note round trip. | Other apps running as the same Windows account. |
| Installation | The embedded package, shortcut opt-in, upgrade, uninstall, and preserved preferences in a temporary profile. | Interactive setup and publisher trust. |
| Resource use | The standard test runs 200 short offscreen cycles. It installs no scheduled task. | Long-term stability. The extended test ended early. |

## Understand shutdown behavior

Oryn waits briefly for the music provider during shutdown. If the provider
doesn't respond, the worker retains shared state instead of a pointer to a
destroyed window. Child processes inherit only the streams and handles they
need. Transcription prepares decrypted audio on a lower-priority worker and
checks for cancellation between encrypted blocks.

See [data storage](privacy.md) for clipboard retention, Windows user
protection, and temporary files.

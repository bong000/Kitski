# Reliability pass

Baseline: 740a822. Build using build.ps1 and installer.ps1. Run test.ps1 -IncludeDesktop -Benchmark to compile and run the non-interactive checks. Interactive demos and microphone capture are deliberately not part of this runner.

## What changed

- Live Ink and popup teardown, media worker shutdown, clipboard ownership, nested message loops and Direct2D target recovery. Shutdown waits briefly for the music provider, then releases the UI even if a provider is stuck. The worker retains shared state, not a pointer to the destroyed player.
- Child handle allowlists, Windows argument escaping, bounded input reads, translation stream setup and shell worker timeout handling. DOCX, XLSX and PPTX relationship checks reject external resources other than hyperlinks before Office automation. This is not an Office sandbox or a guarantee against all Office prompts. Legacy binary documents do not have this check.
- Separate DPAPI contexts for new notes, favourites, signatures and voice blocks. The voice reader uses a small queue instead of loading entire recordings. Transcription temporarily decodes audio to an exclusive delete-on-close stream. DPAPI is per Windows user, not isolation from other programs running as that user.
- Per-monitor tool layout and hit testing, palette backspace, folder handling, desktop selection and deferred thumbnails. Fresh profiles still require opting into global shortcuts.
- Shared profile paths and protocol constants, non-destructive migration, release/test separation and automatic installer staging cleanup. The portable binaries and local media are deliberately outside version control.

## Measurement on the development PC

Same RenderBench harness for both revisions. Values are means of run medians, milliseconds. Each process warms up, then times 400 draws or searches (200 for the player). Order alternates. These are offscreen CPU-side tests with GDI flush, not time from keypress to display. Only the benchmark processes had CPU affinity changed in the second series.

| Work | Normal scheduling, 6 pairs, old / new | Same logical CPU, 8 pairs, old / new |
| --- | --- | --- |
| Ring | 1.02 / 1.12 | 1.80 / 1.71 |
| Search | 0.16 / 0.19 | 0.18 / 0.19 |
| Player | 1.11 / 1.34 | 1.95 / 1.83 |
| Vinyl and bars | 0.44 / 0.45 | 0.46 / 0.48 |

The ring and player differences reverse with scheduling. No consistent speedup demonstrated. After restart, Music enabled, the tray sampled at 13.98 MiB private commit and 41.90 MiB working set. This is a snapshot, not a ceiling or a leak test. Clipboard contents, active tools and media affect these numbers.

Hidden regression checks passed: popup input and dismissal, tray mapping, shortcut persistence, read-only mixer enumeration, synthetic voice encryption and offline transcription, mocked clipboard and helper isolation, profile migration and notes round trip, desktop folder lookup, OOXML fixtures, Live Ink cleanup and simulated 96/120/144/192 DPI painting and hit tests. Not verified here: physical monitor transitions, driver resets, real Office automation, microphone recording or a full installation/uninstallation.

## Follow-up release checks

- PDFium reads the requested ranges from an open stream. A synthetic 128 MiB file with a simple first page and an unused data stream resulted in 1,814 requested bytes for opening and rendering. This measures callback requests, not total memory use. Image-heavy pages still need decoding and rendering memory.
- Office export now starts a short-lived Oryn.UI worker. Cancellation and a 90-second timeout terminate that worker only. A simulated hang and a rejected external relationship were tested, not a real Office export.
- Voice preparation runs on a low-priority worker with cancellation between encrypted chunks. Tests cancel and immediately restart transcription with a generated sample.
- Copies use temporary directories at the destination. Transfer errors discard unpublished files; publication failures attempt to move earlier outputs back into staging. Not a crash-proof filesystem transaction. Tests cover a locked second input, recursive destination and cancellation.
- Hidden sheets moved between two physical monitors at 96 DPI; simulated 120, 144 and 192 DPI coverage remains separate.
- The default Soak test ends after 200 offscreen cycles. No scheduled or persistent tests are installed. The extended run was stopped early, so no overnight stability conclusion is available.
- installer.ps1 -TestInstall exercises the real setup transactions and embedded package under temporary folders and a redirected registry. The workflow runs this on a clean Windows runner. It does not invoke the interactive installer or change the current user's profile.

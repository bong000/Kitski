# Run the regression tests

[Build and test instructions](../docs/development.md) · [Test results](../docs/Reliability.md)

Run `.\test.ps1` from the repository root. Use the runner instead of starting
each executable manually. It creates synthetic files, stages PDFium and the UI
helper, and isolates test preferences from your Windows profile.

| Check | What it covers |
| --- | --- |
| `MenuCheck` | Pointer input, keyboard navigation, dismissal, and graphics resources. |
| `QuickCheck` | Tray routing, shortcut changes, Peek, and mixer controls. |
| `StudioTest` | Scaling, hit targets, Live Ink cleanup, PDF reads, Office worker errors and timeouts, and staged file copies. |
| `VoiceTest` | Encrypted audio round trips. Tests cancellation and transcription when the optional speech model is present. |
| `Soak` | A finite 200-cycle offscreen check of memory and handle counts. It doesn't schedule a background task. |
| `HistoryTest` | Simulated clipboard events, exclusions, link cleaning, eviction, and helper access. |
| `HomeTest` | Shortcut and note migration, persistence, and home ring assignments in a temporary registry key. |
| `DesktopSelectionTest` | Read-only desktop folder checks with `-IncludeDesktop`. |
| `RenderBench` | Offscreen timings with `-Benchmark`. |
| `InstallTest` | Setup, upgrade, and removal. Run separately with `.\installer.ps1 -TestInstall`. |

Check `checks\<test-name>.out` and `checks\<test-name>.err` if a test fails.
A passing suite doesn't establish performance on every display or codec.
Some standalone harnesses in this directory open windows or require local
fixtures. The default suite doesn't run those interactive checks.

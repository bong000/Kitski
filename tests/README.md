# Run the regression tests

[Build and test instructions](../docs/development.md)

Run `.\test.ps1` from the repository root. The runner creates sample files,
stages PDFium and the UI helper, and isolates test settings from your Windows
profile.

| Check | What it covers |
| --- | --- |
| `MenuCheck` | Pointer input, keyboard navigation, dismissal, and graphics resources. |
| `QuickCheck` | Tray routing, shortcut changes, Peek, and mixer controls. |
| `StudioTest` | Scaling, hit targets, Live Ink cleanup, PDF reads, Office worker errors and timeouts, and staged file copies. |
| `VoiceTest` | Encrypted audio round trips. Tests cancellation and transcription when the optional speech model is present. |
| `Soak` | Tracks memory and handle counts across 200 offscreen cycles. |
| `HistoryTest` | Simulated clipboard events, exclusions, link cleaning, eviction, and helper access. |
| `HomeTest` | Shortcut and note migration, persistence, and home ring assignments in a temporary registry key. |
| `DesktopSelectionTest` | Read-only desktop folder checks with `-IncludeDesktop`. |
| `RenderBench` | Offscreen timings with `-Benchmark`. |
| `InstallTest` | Setup, upgrade, and removal. Run separately with `.\installer.ps1 -TestInstall`. |

Run `checks\Oryn.TestUI.exe --shelf-check` to verify saved links, temporary links, filtering, drag data, and URL validation with local fixtures.

Run `checks\Oryn.TestUI.exe --media-export` with FFmpeg and ffprobe on PATH to verify GIF sizing, frame counts, and saved output.
To test media downloads, put an MP4 with video and audio tracks at `checks/video-fixture/clip.mp4`, serve the fixture directory on `127.0.0.1:47475`, and add `--local-download`. The check uses yt-dlp to download the fixture and ffprobe to verify the tracks in each output format.

Check `checks\<test-name>.out` and `checks\<test-name>.err` if a test fails.
Run interactive checks individually with their required test files.

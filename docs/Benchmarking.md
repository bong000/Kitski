# Benchmark Oryn

[Download Oryn Benchmark for Windows x64](https://github.com/bong000/Oryn/releases/download/benchmark-v1.0.0/Oryn.Benchmark.exe)

1. Open **Oryn.Benchmark.exe** and select **OK**. You can run it without installing Oryn.
2. Keep the test window visible for about a minute. Press **Esc** to cancel.
3. Save the text report. To share it, review the file and attach it to your issue.

The report includes your CPU model, Windows build, memory, display settings,
power source and test results. It stays on your PC. The benchmark uses a
test background, sample text and synthetic audio.

## Read the timings

The benchmark opens each material once, then measures 20 more opens.
It repeats Bubble with a background CPU task. Times are in milliseconds.

| Measurement | What it measures |
| --- | --- |
| Submit | Time from the open request until Oryn submits the ring |
| Sync | Time from the open request through a Windows compositor flush |
| Settle | Time until Oryn finishes drawing the opening animation |
| Animation gap | Time between consecutive app frame submissions |
| Median | Typical time |
| p95 | 95% of samples finished in this time or less |
| Recovered | Memory and handles the test process holds after the idle period |

Check the material labels. Windows can render glass as opaque when
transparency is disabled. The tab tests draw at several display scales.
The ring uses the primary display's scale.

## Compare PCs

Run the same executable on each machine. Start with the desktop idle.
Repeat while playing a 1080p video, then on battery if available.
Keep the display resolution, scale, refresh rate and power mode in your notes.

For low-memory tests, use a Windows VM with fixed memory. Try 4 GB and
two virtual CPUs, then 8 GB and four virtual CPUs. Run the native profile
in the guest. Use a physical laptop to check integrated graphics and battery use.

## Run from source

Use the [build tools](../README.md) in PowerShell.

~~~powershell
.\benchmark.ps1 -Profile native
.\benchmark.ps1 -Quick
.\benchmark.ps1 -NoBuild -Profile budget,potato
~~~

The default run tests all four profiles. Each profile runs in a new process.
The script applies CPU limits to that process and its workers. Windows
schedules capped work in bursts, which can cause long frames.

| Profile | Logical CPUs available | Combined CPU budget |
| --- | ---: | ---: |
| native | All available | Host default |
| older | 4 | 3.2 logical CPUs |
| budget | 2 | 1.1 logical CPUs |
| potato | 1 | 0.35 logical CPUs |

The profiles share the host's RAM, storage and GPU. Use them to compare
builds on the same PC. Quick runs use five measured opens per material.

### Include file and media tools

Build Oryn first. Make FFmpeg and ffprobe available on PATH. Install the
OCR, background removal and English-to-Arabic packs in the build folder
to include those tests.

~~~powershell
.\build.ps1
.\benchmark.ps1 -Tools -Profile native
~~~

Find the results in **checks/bench/PROFILE**. Each run replaces the
corresponding report. **report.txt** covers the interface.
**operations.csv** includes clipboard image processing, capture, OCR,
translation, PDF tools and media conversions. The recording test sends
60 generated 1080p frames to the encoder as fast as possible.
Tool timings include workers. The memory columns cover the UI helper.
Check **skipped.txt** and **cutout-bench.log** for unavailable tests.

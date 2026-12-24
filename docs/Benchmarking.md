# Benchmark Kitski

[Download Kitski Benchmark for Windows x64](https://github.com/bong000/Kitski/releases/latest/download/Kitski.Benchmark.exe)

1. Open **Kitski.Benchmark.exe**. The standard test runs without installing Kitski.
2. Optional: Turn on **Include file and media tools** to test up to 65 more operations.
3. Select **Start benchmark**. Keep the window visible. Press **Esc** to stop.
4. Select **View details** to browse the results or **Save report** to export them.

The standard test takes about a minute. It uses a test background, sample text
and synthetic audio. The extended test creates temporary images, video and audio.
It uses PDFium and offline models from Kitski's default installation folder and
looks for FFmpeg and ffprobe there or on your PATH. View details lists skipped tests.

### Check animation smoothness

In Benchmark 1.2.0, **View details** shows the time between animation updates.
Compare **Tool opening gap** and **Tool closing gap** with the refresh interval
of the display: 16.7 ms at 60 Hz, 8.3 ms at 120 Hz or 6.1 ms at 165 Hz.
The p95 value covers 95% of updates. The maximum shows the longest pause.

**Tool first visible update** includes window activation. **Signature resize draw**
measures offscreen redraws with sample ink. The report lists the power source
and refresh rate so you can compare runs on battery and AC power.

## Share results

1. Select **Share results** and review the timing summary.
2. Review your CPU model, memory capacity, Windows build, power source and
   display settings. To share timings alone, turn off **Include hardware details**.
3. Select **Open GitHub draft**. Add any background workloads or power settings
   and submit the issue on GitHub.

The browser receives the summary in the draft URL. The saved text report
also includes available memory and individual tool measurements. You can
attach the file to an issue after reviewing it.

[Browse community benchmarks](https://github.com/bong000/Kitski/issues?q=is%3Aissue%20in%3Atitle%20%22Benchmark%22%20-%22Bug%22)

To compare submitted results, sign in to GitHub CLI and run the following
command from the repository in PowerShell. The script reads up to 500
issues and sorts reports by ring response. Hardware details are optional.

~~~powershell
.\scripts\Compare-Benchmarks.ps1 | Format-Table
~~~

## Report a problem

Right-click the Kitski tray icon and select **Settings > About > Report a problem**. The same
action is available in Kitski Benchmark. The draft includes your Windows
build, screen resolution and display scale. Add steps to reproduce the
problem and describe what you expected.

## Read the timings

The benchmark opens each material once, then measures 20 more opens.
It repeats Bubble with a background CPU task. Times are in milliseconds.

| Measurement | What it measures |
| --- | --- |
| Submit | Time from the open request until Kitski submits the ring |
| Sync | Time from the open request through a Windows compositor flush |
| Settle | Time until Kitski finishes drawing the opening animation |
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

Install the [build tools](development.md) and open PowerShell in the repository root.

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

Add FFmpeg and ffprobe to PATH. The build includes OCR and Cutout.
For translation tests, install the English-to-Arabic pack in the build folder.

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
Check **skipped.txt** for unavailable tests.

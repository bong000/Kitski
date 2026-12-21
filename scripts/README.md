# Development utilities

[Build instructions](../docs/development.md)

Run these utilities from the repository root. The Python reports use locally
collected benchmark data.

| Utility | Purpose |
| --- | --- |
| [winget-status.py](winget-status.py) | Check whether the latest stable release needs a WinGet submission. Requires GitHub CLI. |
| [Build-Acceleration.ps1](Build-Acceleration.ps1) | Build the optional Vulkan speech helper. |
| [package-acceleration.py](package-acceleration.py) | Create the GPU speech download and verify it against the component catalogue. |
| [Check-Dependencies.ps1](Check-Dependencies.ps1) | Checks the local dependency lock without network access. |
| [Watch-Dependencies.ps1](Watch-Dependencies.ps1) | Compares reviewed versions with upstream releases and source revisions. |
| [Brand.ps1](Brand.ps1) | Renders both SVGs with the verified resvg binary to generate the Windows icon in `assets/Oryn.ico`. |
| [material-report.py](material-report.py) | Combines three rounds of five ring materials from `release/checks/`. Each round contains one initial opening and ten subsequent openings. |
| [WorkloadBench.py](WorkloadBench.py) | Measures translation and speech worker processes using local models and synthetic input. Requires the optional models, test binaries, and audio fixture. |
| [PerformanceReport.py](PerformanceReport.py) | Summarizes saved measurements from `checks/` and `release/checks/`. Generates a local Markdown report and archive. |

Run `.\test.ps1 -Benchmark` for a new set of measurements.

## WinGet updates

The [Update WinGet workflow](../.github/workflows/winget.yml) checks published
stable releases and runs daily to catch up after a pending submission merges.
It waits for [the initial listing](https://github.com/microsoft/winget-pkgs/pull/512131)
and skips versions already listed or awaiting review.

Keep the `bong000/winget-pkgs` fork available. Set the repository Actions
secret `WINGET_TOKEN` to a dedicated classic GitHub token with the
`public_repo` scope required by [WinGet Releaser](https://github.com/marketplace/actions/winget-releaser).
Use **Actions > Update WinGet > Run workflow** with the preview option
enabled to check status without submitting. Microsoft reviews submissions separately.

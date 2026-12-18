# Development utilities

[Build instructions](../docs/development.md)

Run these utilities from the repository root. The Python reports use locally
collected benchmark data.

| Utility | Purpose |
| --- | --- |
| [Check-Dependencies.ps1](Check-Dependencies.ps1) | Checks the local dependency lock without network access. |
| [Watch-Dependencies.ps1](Watch-Dependencies.ps1) | Compares reviewed versions with upstream releases and source revisions. |
| [Brand.ps1](Brand.ps1) | Renders both SVGs with the verified resvg binary to generate the Windows icon in `assets/Oryn.ico`. |
| [material-report.py](material-report.py) | Combines three rounds of five ring materials from `release/checks/`. Each round contains one initial opening and ten subsequent openings. |
| [WorkloadBench.py](WorkloadBench.py) | Measures translation and speech worker processes using local models and synthetic input. Requires the optional models, test binaries, and audio fixture. |
| [PerformanceReport.py](PerformanceReport.py) | Summarizes saved measurements from `checks/` and `release/checks/`. Generates a local Markdown report and archive. |

Run `.\test.ps1 -Benchmark` for a new set of measurements.

# Build, test, and package Oryn

## Build the portable app

Use 64-bit Windows, Windows PowerShell, and a 64-bit MinGW-w64 toolchain
with C++17 support. Put `gcc`, `g++`, and `windres` on `PATH`. The Windows
workflow uses the MSYS2 UCRT64 toolchain.

From the repository root, run:

```powershell
.\build.ps1
```

Open `release\Oryn.exe`. Keep the files in `release` together. If another copy
is running, quit it from the tray first. Use `-Warnings` for additional
compiler diagnostics. Use `-ToolsOnly` to stop before rebuilding the tray.

## Run the checks

```powershell
.\test.ps1 -IncludeDesktop -Benchmark
```

| Option | What it does |
| --- | --- |
| No options | Compile separate test binaries and run the regression suite. |
| `-BuildOnly` | Compile tests without running them. |
| `-SkipCompile` | Run previously compiled checks. Use the same source and test options as the previous build. |
| `-IncludeDesktop` | Check the desktop shell folder without changing the selection. |
| `-Benchmark` | Measure offscreen rendering and command search. These times exclude keyboard input and presentation on the display. |

For details, see the [test guide](https://github.com/bong000/Oryn/blob/main/tests/README.md).

The runner writes logs and fixtures to `checks`. Test builds define
`ORYN_ENABLE_TESTS`.

## Package the app

After a successful build, run:

```powershell
.\installer.ps1 -TestInstall
```

The script creates `release\Oryn.Packs.exe` and `Oryn-Setup.exe` in the
repository root. The test uses temporary directories and a redirected registry
to install, upgrade, and remove the package without touching your own profile.

To build the optional speech accelerator, install Python 3, CMake, Ninja and a Vulkan SDK with
glslc and SPIRV-Headers. Use the x64 MinGW-w64 toolchain and run:

```powershell
.\scripts\Build-Acceleration.ps1
.\installer.ps1 -TestInstall -WithAcceleration
```

The build script verifies the whisper.cpp source archive. Packaging checks the staged executable and licence against
[`acceleration.sha256`](../scripts/acceleration.sha256). A different Vulkan
toolchain or PE timestamp can change the executable hash. Review the build
and update the lock separately before packaging a new build.
Publish `Oryn-GPU-x64.zip` as a separate asset alongside `Oryn-Setup.exe`
on the release named in `src/Catalog.hpp`. Keep that asset available to older clients.
The installer verifies the archive size and SHA-256 digest before extracting it.
The core includes one ONNX runtime for CPU and DirectML.

The installer embeds the core files. Windows `curl.exe` downloads optional
components over HTTPS. Setup checks the expected SHA-256 digests before
applying them and uses Windows `tar.exe` to extract archives.

Local builds are unsigned by default. For a signed build, pass
`-SigningThumbprint` with the full thumbprint of an existing trusted
code-signing certificate with a private key in a Windows personal store.
The script signs the five Oryn executables before packaging and the installer
afterward. It verifies the signatures and timestamps. Keep the private key in the certificate store.

## Find the source

| Path | Contents |
| --- | --- |
| `src/` | Native tray, tools, rendering, workers, settings, and setup code. |
| `assets/` | Oryn logo, standalone symbol, Windows icon, and resource definition. |
| `docs/` | App guides, development instructions, historical measurements, and test results. |
| `tests/` | Native regression tests, fixtures generated in code, and benchmark harnesses. |
| `scripts/` | Icon generation and performance reporting utilities. |
| `vendor/` | Third-party source, runtime files, recognition models, and license notices. |
| `.github/workflows/windows.yml` | Build, installer lifecycle, and regression checks on a Windows runner. |
| `build.ps1`, `installer.ps1`, `test.ps1` | Build, packaging, and test entry points. |

Git excludes local builds, installer output, optional downloaded packs, user
profiles, and generated fixtures. The README loop, screenshots, and social
preview live in `assets/`. The repository includes the third-party files needed
to build from a clean checkout.

## Review native code

See the [native code review](Native-audit.md) for findings, fixes, and remaining risks.

## Interpret measurements

Start with [performance results](Oryn-Performance.md). Use the
[material comparison](Ring-materials.md) and
[translation measurements](Benchmark.md) for specific workloads.

See the [dependency review](Dependencies.md) for version pins and update checks.

[Back to the Oryn manual](../README.md)

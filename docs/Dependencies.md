# Third-party dependency review

The December 18, 2026 review compared the Windows x64 installer for Oryn 0.2.7
with the source tree, upstream releases, and published advisories.

## Findings

- **Media tools:** The optional FFmpeg 9.0.2 package falls within the range
  in [CVE-2026-107678](https://github.com/advisories/GHSA-rp4v-7m3g-89vg).
  The catalog now selects the [9.1 essentials build](https://github.com/GyanD/codexffmpeg/releases/tag/9.1).
  The archive matched its published digest. A synthetic two-second clip
  cropped to 160 × 120 and trimmed to one second passed inspection with
  ffprobe.
  Check [FFmpeg security updates](https://ffmpeg.org/security.html) before releases.
- **Speech:** [Build b5907](https://github.com/ggml-org/whisper.cpp/releases/tag/b5907)
  follows the [1.9.5 model-loader fix](https://github.com/advisories/GHSA-v488-xqq5-cf9f).
  Oryn installs the command-line tool and runtime libraries.
  [CVE-2026-150756](https://github.com/advisories/GHSA-wvfj-wp4h-3vf2) covers the server.
- **PDFs:** PDFium processes documents in the tool helper, which runs with
  user permissions. Check the standalone PDFium build against upstream fixes when updating it.
- **Local overrides:** Oryn can find an external executable in a system or
  PATH directory when no adjacent copy exists. The package checks cover bundled files at installation time.

## Update the optional media tools

To update FFmpeg, open **Languages and components**, deselect **FFmpeg
and ffprobe** under **General**, and apply the change. Select it again and
apply. For an external installation, use its own updater.

## What matched

All 64 vendor files in the 0.2.7 core archive matched the checkout, including
notices and dictionaries. The following checks compared files to upstream
distributions independently of the local lock.

| Component | Evidence |
| --- | --- |
| PDFium 8149 | DLL matched the [pypdfium2 5.15.2](https://pypi.org/project/pypdfium2/5.15.2/) Windows x64 wheel. |
| resvg 0.51.0 | EXE matched the [Windows x86-64 release](https://github.com/linebender/resvg/releases/tag/v0.51.0). |
| ONNX Runtime 1.23.2 | DLL and both C headers matched the [Microsoft x64 release](https://github.com/microsoft/onnxruntime/releases/tag/v1.23.2). Windows validated the DLL's Microsoft signature. Test a newer runtime with OCR, translation, and background removal before replacing it. |
| JSON 3.12.0 | Header matched [nlohmann/json](https://github.com/nlohmann/json/releases/tag/v3.12.0). |
| QR | All six [quirc files](https://github.com/dlbeer/quirc/tree/92ebeb5430247769c13c7836e6855fd75b75c850/lib) and both [Nayuki files](https://github.com/nayuki/QR-Code-generator/tree/9a217d443937f60cc56c1458c39a211d7f2d3af5/cpp) matched. |
| OCR and cutout | Three OCR model hashes matched the [pinned model conversion](https://huggingface.co/OllmOne/PP-OCRv5/tree/7f1ea9170f68d4f88bf8cb457399dedc9b2acd11). The U2NetP hash matched the local source notice. |
| Optional downloads | Checked 31 Hugging Face hashes against revision metadata or file bytes. Both GitHub archive hashes matched release metadata. Setup checks file sizes and SHA-256 before use. |

## Cutout 12 Light

Cutout 12 Light is an open-weight model. Oryn loads three ONNX files
from `vendor/ocr` on demand:

| Weights | Purpose |
| --- | --- |
| `cutout12.onnx` | Separate the foreground from the background. |
| `cutout-detail.onnx` | Refine edges and partially transparent areas. |
| `cutout-select.onnx` | Select a subject with a click. |

The build verifies each file against `vendor/dependencies.sha256`.
The repository includes the inference code and weights. Training code and
training data are separate.

## Video downloads

The optional [yt-dlp Windows executable](https://github.com/yt-dlp/yt-dlp/releases/tag/2026.12.12)
uses the SHA-256 digest published with the release. Setup verifies the digest
and size before installation.

## Weekly checks

The dependency workflow compares seven release channels and two QR source
revisions every Monday. Open the run summary to compare the pinned and latest
versions with the review status. The workflow flags upstream changes for review. Maintainers update the pins
manually. Dependabot checks GitHub Actions.

Test ONNX Runtime and Whisper updates with the installed models.
Run `scripts/Watch-Dependencies.ps1` with the GitHub CLI to check locally.

## Build controls

The build and installer check the dependency lock offline. It covers vendor
code, binaries, data, notices, and the download catalog. Text checks ignore
CRLF versus LF. The installer also checks the staged PDFium and resvg copies.
The workflows pin GitHub Actions to commit IDs.
The runner image and MSYS2 compiler packages still receive rolling updates.

For an update, verify the source, license notices, and release digest before
editing the corresponding lock entry. Review changes to the lock and the
dependency together.

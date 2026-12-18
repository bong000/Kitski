# Third-party dependencies

[Build instructions](../docs/development.md) · [Component setup](../docs/setup.md)

See the [dependency review](../docs/Dependencies.md) for versions, source checks, and remaining risks.

This directory contains third-party files used by the Windows build.
These files aren't Oryn release binaries.

| Path | Purpose |
| --- | --- |
| `native/pdfium.dll` | Opens, renders, and writes PDFs. |
| `native/resvg.exe` | Renders SVG images. |
| `ocr/` | Contains ONNX Runtime, recognition dictionaries, text detection and recognition models, and the background removal model. |
| `qr/` | Encodes and decodes QR codes. |
| `json.hpp` | Parses, validates, and formats JSON. |

The source checkout includes English and Arabic recognition data. The core
installer includes English recognition. Select additional scripts during
setup. Translation models, offline speech transcription, and FFmpeg are
optional downloads, not part of the core installer.

See [license notices](licenses/) and the [JSON license](json-license.txt).
The [component catalog](../src/Catalog.hpp) records download locations,
sizes, and expected digests.

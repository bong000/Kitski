"""Package the reviewed Vulkan speech helper as a standalone release asset."""
import hashlib
from pathlib import Path
import zipfile

root = Path(__file__).resolve().parents[1]
output = root / "Oryn-GPU-x64.zip"
lock = dict(line.split("  ")[::-1] for line in
            (root / "scripts/acceleration.sha256").read_text().splitlines())
files = {}
for name in ("whisper-vulkan.exe", "Whisper-LICENSE.txt"):
    data = (root / "release/accel" / name).read_bytes()
    if hashlib.sha256(data).hexdigest() != lock[name]:
        raise SystemExit(f"Unexpected accelerator: {name}")
    files[name] = data
with zipfile.ZipFile(output, "w") as archive:
    for name, data in files.items():
        info = zipfile.ZipInfo(name)
        info.create_system = 0
        archive.writestr(info, data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=9)
digest = hashlib.sha256(output.read_bytes()).hexdigest()
size = output.stat().st_size
print(output.name, size, digest)
if f'/{output.name}",L"{digest}",{size}' not in (root / "src/Catalog.hpp").read_text(encoding="utf-8"):
    raise SystemExit("Review the new pack size and digest in src/Catalog.hpp before publishing.")

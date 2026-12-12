"""Package a built Windows executable with its source and signed display driver."""

import argparse
import hashlib
import os
import struct
import tempfile
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo


ROOT = Path(__file__).resolve().parents[1]
ARCHIVE = "EdgeMonitor-Windows-x64.zip"
DRIVER_DIGESTS = {
    "MttVDD.cat": "ee3501e3120210e16cf198b57cac55b23f4ad41a58f597199d99c47d6a5f5ac8",
    "MttVDD.dll": "b0e39e6ea01171f1dca7b047d09100400f40883ce6a4fe1b37eb80ac095d7828",
    "MttVDD.inf": "2cb2bbf71a3174bc37e5e12be245eb8b767b6b3aac0ab2b36da55ccc61f943b9",
    "vdd_settings.xml": "f2d9d56cb62ab7f406b47b0c351aebe8b22486e7567953d591f69d439e03a535",
    "LICENSE.txt": "c2285c867ddc9b88f43b4f8fa2c77a9eec66207166c1217b37353a2ccd62ac03",
}


def collect(executable):
    binary = executable.read_bytes()
    if len(binary) < 64 or binary[:2] != b"MZ":
        raise ValueError(f"{executable} is not a Windows executable")
    pe = struct.unpack_from("<I", binary, 60)[0]
    if binary[pe : pe + 6] != b"PE\0\0\x64\x86":
        raise ValueError(f"{executable} is not an x64 PE executable")
    files = {"EdgeMonitor.exe": binary}
    for name in (
        "COPYING", "COPYING.MinGW-w64.txt", "COPYING.MinGW-w64-runtime.txt",
        "COPYING.winpthreads.txt", "COPYING.winstorecompat.txt", "LLVM-LICENSE.txt",
    ):
        notice = f"licenses/llvm-mingw/{name}"
        files[notice] = (ROOT / notice).read_bytes()
    for name, digest in DRIVER_DIGESTS.items():
        data = (ROOT / "driver" / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"driver/{name} differs from the bundled 26.12.3 release")
        files[f"driver/{name}"] = data

    for directory in ("src", "tests", "design"):
        for path in sorted((ROOT / directory).rglob("*")):
            if path.is_file():
                data = path.read_bytes()
                # Match Git's LF checkout even after editing on Windows.
                if path.suffix in {".cpp", ".hpp", ".manifest", ".rc", ".md"}:
                    data = data.replace(b"\r\n", b"\n")
                files[f"Source/{path.relative_to(ROOT).as_posix()}"] = data
    for name in ("src/app.cpp", "tests/layout.cpp"):
        if f"Source/{name}" not in files:
            raise FileNotFoundError(ROOT / name)
    for name in ("BUILD.md", "build.sh"):
        files[f"Source/{name}"] = (ROOT / name).read_bytes().replace(b"\r\n", b"\n")
    for name in ("Start here.txt", "Run demo.cmd"):
        content = (ROOT / "scripts" / name).read_text(encoding="utf-8")
        files[name] = content.replace("\n", "\r\n").encode("utf-8")
    return files


def package(executable, destination):
    files = collect(executable)
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as scratch:
        output = Path(scratch) / destination.name
        with ZipFile(output, "w", compression=ZIP_DEFLATED) as archive:
            for name, content in sorted(files.items()):
                entry = ZipInfo(name, (1980, 1, 1, 0, 0, 0))
                entry.create_system = 3
                entry.external_attr = (0o100755 if name.endswith(".sh") else 0o100644) << 16
                archive.writestr(entry, content, compress_type=ZIP_DEFLATED, compresslevel=9)
        with ZipFile(output) as archive:
            if archive.testzip() is not None:
                raise ValueError("ZIP integrity check failed")
        digest = hashlib.sha256(output.read_bytes()).hexdigest()
        checksum = Path(scratch) / (destination.name + ".sha256")
        checksum.write_bytes(f"{digest}  {destination.name}\n".encode("ascii"))
        os.replace(output, destination)
        os.replace(checksum, destination.with_name(checksum.name))
    print(f"{digest}  {destination}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=ROOT / "package" / "EdgeMonitor.exe")
    parser.add_argument("--output", type=Path, default=ROOT / "docs" / "downloads" / ARCHIVE)
    args = parser.parse_args()
    package(args.exe, args.output)

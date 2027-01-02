"""Pack only the two installable plug-ins and their documentation.

Run from the root of the source tree. No git checkout or network needed.
SPDX-License-Identifier: GPL-3.0-only
"""
import argparse
import hashlib
from pathlib import Path
import plistlib
import re
import stat
import struct
import zipfile

VERSION = re.search(r'^#define MT_VERSION "(\d+\.\d+\.\d+)"$',
                    Path("source/mono_version.h").read_text(), re.M)[1]
SYSTEMS = ("linux-x64", "windows-x64", "macos-universal")
FORMATS = ("clap", "vst3")
DOCS = {
    "INSTALL.txt": "INSTALL.txt",
    "LICENSE": "LICENSE",
    "THIRD_PARTY.md": "THIRD_PARTY.md",
    "licenses/CLAP.txt": "vendor/clap/LICENSE",
    "licenses/VST3.txt": "vendor/vst3/LICENSE.txt",
}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def binary_path(system, fmt):
    bundle = f"Mono Super.{fmt}"
    if system == "macos-universal":
        return f"{bundle}/Contents/MacOS/Mono Super"
    if fmt == "clap":
        return bundle
    if system == "windows-x64":
        return f"{bundle}/Contents/x86_64-win/Mono Super.vst3"
    return f"{bundle}/Contents/x86_64-linux/Mono Super.so"


def members(system, fmt):
    files = [binary_path(system, fmt)]
    if system == "macos-universal":
        base = f"Mono Super.{fmt}/Contents"
        files += [f"{base}/Info.plist", f"{base}/_CodeSignature/CodeResources"]
    return files + list(DOCS)


def check_binary(system, data):
    if system == "macos-universal":
        magic, count = struct.unpack_from(">II", data)
        require(magic == 0xcafebabe and count == 2, "expected a universal Mach-O")
        cpus = set()
        for i in range(count):
            cpu, _, offset, size, _ = struct.unpack_from(">5I", data, 8 + 20 * i)
            require(offset + size <= len(data) and size > 0 and
                    struct.unpack_from("<II", data, offset) == (0xfeedfacf, cpu), "bad slice")
            cpus.add(cpu)
        require(cpus == {0x01000007, 0x0100000c}, "expected Intel and Apple Silicon")
    elif system == "linux-x64":
        require(data.startswith(b"\x7fELF\x02\x01") and
                struct.unpack_from("<HH", data, 16) == (3, 62), "expected an x64 ELF module")
    else:
        offset, = struct.unpack_from("<I", data, 0x3c)
        require(data.startswith(b"MZ") and data[offset:offset+6] == b"PE\0\0\x64\x86"
                and struct.unpack_from("<H", data, offset + 22)[0] & 0x2000, "expected an x64 DLL")
        # Also reject a diagnostic module renamed to match a release filename.
        require(b"Mono Super Test" not in data and "Mono Super Test".encode("utf-16le") not in data,
                "diagnostic module in release archive")


def archive(directory, system, fmt):
    return directory / f"Mono-Super-{VERSION}-{system}-{fmt}.zip"


def pack(directory, system, plugins):
    directory.mkdir(parents=True, exist_ok=True)
    for fmt in FORMATS:
        with zipfile.ZipFile(archive(directory, system, fmt), "w") as out:
            for name in members(system, fmt):
                source = Path(DOCS[name]) if name in DOCS else plugins / name
                require(source.is_file() and not source.is_symlink(), f"missing {source}")
                info = zipfile.ZipInfo(name)
                info.create_system = 3
                mode = 0o755 if name == binary_path(system, fmt) else 0o644
                info.external_attr = (stat.S_IFREG | mode) << 16
                out.writestr(info, source.read_bytes(), compress_type=zipfile.ZIP_DEFLATED,
                             compresslevel=9)


def verify(directory, system, fmt, unpack):
    path = archive(directory, system, fmt)
    with zipfile.ZipFile(path) as z:
        require(z.namelist() == members(system, fmt), f"unexpected files in {path}")
        for item in z.infolist():
            name = item.filename
            data = z.read(item)
            mode = item.external_attr >> 16
            is_binary = name == binary_path(system, fmt)
            require(data and mode == (stat.S_IFREG | (0o755 if is_binary else 0o644)),
                    f"invalid contents or permissions for {name}")
            if is_binary:
                check_binary(system, data)
            elif name in DOCS:
                require(data == Path(DOCS[name]).read_bytes(), f"incorrect {name}")
            elif name.endswith("Info.plist"):
                plist = plistlib.loads(data)
                require(plist["CFBundleShortVersionString"] == VERSION and
                        plist["CFBundleExecutable"] == "Mono Super", "bad macOS bundle")
            if unpack:
                dst = unpack / name
                dst.parent.mkdir(exist_ok=True, parents=True)
                dst.write_bytes(data)
                dst.chmod(stat.S_IMODE(mode))
    digest = hashlib.sha256(path.read_bytes()).hexdigest()
    print(f"{digest}  {path.name}")
    return f"{digest}  {path.name}\n"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["pack", "manifest", "check"])
    parser.add_argument("--system", choices=SYSTEMS)
    parser.add_argument("--plugins", type=Path, default=Path("build/ci/plugins"))
    parser.add_argument("--directory", type=Path, default=Path("build/packages"))
    parser.add_argument("--unpack", type=Path)
    parser.add_argument("--tag")
    args = parser.parse_args()
    if args.tag:
        require(args.tag == f"v{VERSION}", "version does not match the tag")
    directory = args.directory
    if args.command == "pack":
        require(args.system, "pack needs --system")
        pack(directory, args.system, args.plugins)
        for fmt in FORMATS:
            verify(directory, args.system, fmt, args.unpack)
        return
    require(not args.system and not args.unpack, "check all platforms together")
    manifest = directory / "SHA256SUMS"
    wanted = {archive(directory, s, f) for s in SYSTEMS for f in FORMATS}
    if args.command == "check":
        wanted.add(manifest)
    require(set(directory.iterdir()) == wanted, "missing or unexpected release files")
    hashes = "".join(sorted((verify(directory, s, f, None) for s in SYSTEMS for f in FORMATS),
                            key=lambda line: line.split()[1])).encode("ascii")
    if args.command == "manifest":
        manifest.write_bytes(hashes)
    else:
        require(manifest.read_bytes() == hashes, "release hashes differ")


if __name__ == "__main__":
    main()

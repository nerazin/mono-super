"""Run format validators and an independent host on the unpacked modules.
SPDX-License-Identifier: GPL-3.0-only
"""
import argparse
import hashlib
import io
from pathlib import Path
import subprocess
import sys
import tarfile
import zipfile


SDK_TAG = "v3.8.1_build_84"
SDK_COMMIT = "3cdf9ca5d1f5b1b21e0a86832aa4abe55607bd96"
CLAP_TOOLS = {
    "darwin": ("macos-universal", "bbec8cd7d18274e549d5d8c12ece3cec54be966129388dd2e742b9957f2ba9f1"),
    "linux": ("ubuntu-22.04", "49edadcfb407ea0dd946ce418300e853fbd2660fa4b0d00e4f19ff8eef24ad90"),
    "win32": ("windows", "d935c3af0a45c3911ea2e900f4aa5d6709dac82bb485f0c4ce28648ab2cd0c10"),
}
PLUGINVAL = {
    "darwin": ("macOS", "3c4c533bda0c5059eea3ddaea752d757ee2025041f0f47e6bcb0e87f6082b29f"),
    "linux": ("Linux", "c01c49d8063965c4c2dea8324468336768f5c9139e0b1caebde14c2400b55352"),
    "win32": ("Windows", "c08e61ce3b96db41636f8ec7e76f4c7e2c13ebdac7fa1b5a1f52b4f32ec715ab"),
}
EXE = ".exe" if sys.platform == "win32" else ""


def run(*args):
    print("+", *args, flush=True)
    subprocess.run(args, check=True)


def download(directory, release, name, digest):
    directory.mkdir(exist_ok=True, parents=True)
    archive = directory / name
    if not archive.is_file():
        run("curl", "--fail", "--location", "--retry", "4", "-o", archive, f"{release}/{name}")
    if hashlib.sha256(archive.read_bytes()).hexdigest() != digest:
        raise ValueError(f"{archive} failed SHA-256 verification")
    return archive


def clap_validator(tools):
    suffix, digest = CLAP_TOOLS[sys.platform]
    directory = tools / "validator"
    archive = download(directory, "https://github.com/free-audio/clap-validator/releases/download/0.4.1",
                       f"clap-validator-0.4.1-127-g152b982-{suffix}.zip", digest)
    program = directory / f"clap-validator{EXE}"
    with zipfile.ZipFile(archive) as z:
        if EXE:
            data = z.read(program.name)
        else:
            compressed, = z.namelist()
            with tarfile.open(fileobj=io.BytesIO(z.read(compressed)), mode="r:gz") as t:
                member = "binaries/clap-validator" if sys.platform == "darwin" else "clap-validator"
                data = t.extractfile(member).read()
    program.write_bytes(data)
    program.chmod(0o755)
    return program


def pluginval(tools):
    system, digest = PLUGINVAL[sys.platform]
    directory = tools / "pluginval"
    archive = download(directory, "https://github.com/Tracktion/pluginval/releases/download/v1.0.4",
                       f"pluginval_{system}.zip", digest)
    if sys.platform == "darwin":
        # macOS can block modifications to an app after its first run.
        # Reuse an intact, verified extraction of this exact download.
        target = directory / digest[:12]
        bundle = target / "pluginval.app"
        if not bundle.exists():
            run("ditto", "-x", "-k", archive, target)
        with zipfile.ZipFile(archive) as z:
            for entry in z.infolist():
                if not entry.is_dir() and (target / entry.filename).read_bytes() != z.read(entry):
                    raise ValueError(f"{bundle} differs from its pinned archive")
        run("codesign", "--verify", "--strict", bundle)
        return bundle / "Contents" / "MacOS" / "pluginval"
    program = directory / f"pluginval{EXE}"
    with zipfile.ZipFile(archive) as z:
        program.write_bytes(z.read(program.name))
    program.chmod(0o755)
    return program


def vst_validator(tools):
    sdk = tools / "sdk"
    out = tools / "sdk-out"
    if not sdk.is_dir():
        run("git", "clone", "--branch", SDK_TAG, "--depth", "1",
            "https://github.com/steinbergmedia/vst3sdk.git", sdk)
    if subprocess.check_output(["git", "-C", sdk, "rev-parse", "HEAD"]).decode().strip() != SDK_COMMIT:
        raise ValueError(f"unexpected SDK revision at {sdk}")
    run("git", "-C", sdk, "submodule", "update", "--init", "--depth", "1", "--jobs", "4",
        "base", "cmake", "pluginterfaces", "public.sdk")
    run("cmake", "-S", sdk, "-B", out, "-DCMAKE_BUILD_TYPE=Release",
        "-DSMTG_ENABLE_VST3_PLUGIN_EXAMPLES=OFF", "-DSMTG_ENABLE_VST3_HOSTING_EXAMPLES=OFF",
        "-DSMTG_ENABLE_VSTGUI_SUPPORT=OFF", "-DSMTG_RUN_VST_VALIDATOR=OFF")
    run("cmake", "--build", out, "--target", "validator", "--config", "Release", "--parallel", "3")
    candidates = list((out / "bin").rglob(f"validator{EXE}"))
    if len(candidates) != 1:
        raise ValueError(f"could not select the SDK validator in {out}")
    return candidates[0]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--plugins", type=Path, default=Path("build/unpacked"))
    parser.add_argument("--tools", type=Path, default=Path("build/tools"))
    args = parser.parse_args()
    plugins = args.plugins.resolve()
    run(clap_validator(args.tools), "validate", "-j", "3", "--only-failed", plugins / "Mono Super.clap")
    run(vst_validator(args.tools), "-e", plugins / "Mono Super.vst3")
    run(pluginval(args.tools), "--strictness-level", "10", "--timeout-ms", "120000",
        "--random-seed", "12345", "--validate", plugins / "Mono Super.vst3")


if __name__ == "__main__":
    main()

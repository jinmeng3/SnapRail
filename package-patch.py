#!/usr/bin/env python3
"""Build a resource-subset setup.exe by diffing two published portable packages."""
from __future__ import annotations

import argparse
import hashlib
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

VERSION_RE = re.compile(r"(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){3}\Z")
ENTRY_RE = re.compile(r'\{\s*(IDR_[A-Z0-9_]+)\s*,\s*L"([^"]+)"\s*(?:, true)?\s*\}')
RESOURCE_RE = re.compile(r'^\s*(IDR_[A-Z0-9_]+)\s+RCDATA\s+"([^"]+)"\s*$', re.MULTILINE)
MAX_PATCH_SIZE = 256 * 1024 * 1024


class PatchTooLarge(ValueError):
    pass


def version_parts(version: str) -> tuple[int, ...]:
    if not VERSION_RE.fullmatch(version):
        raise ValueError("Versions must have four canonical numeric components")
    parts = tuple(map(int, version.split(".")))
    if max(parts) > 65535:
        raise ValueError("Version components must fit Windows version resources")
    return parts


def sha256_stream(stream) -> tuple[str, int]:
    digest = hashlib.sha256()
    size = 0
    while chunk := stream.read(1024 * 1024):
        digest.update(chunk)
        size += len(chunk)
    return digest.hexdigest(), size


def entries_by_lower(zip_file: zipfile.ZipFile) -> dict[str, str]:
    entries: dict[str, str] = {}
    for entry in zip_file.infolist():
        if entry.is_dir():
            continue
        key = entry.filename.replace("\\", "/").casefold()
        if key in entries:
            raise ValueError(f"Case-insensitive duplicate path in package: {entry.filename}")
        entries[key] = entry.filename
    return entries


def package_path(name: str) -> str:
    if name == "SnapRail.com":
        return "SnapRail-cli.com"
    return name.replace("\\", "/")


def read_kfiles(source: str) -> list[tuple[str, str]]:
    start = source.find("} kFiles[] =")
    end = source.find("\n};", start)
    if start < 0 or end < 0:
        raise ValueError("Could not find kFiles[] in src/app/setup.c")
    result = [(rid, name.replace("\\\\", "\\")) for rid, name in ENTRY_RE.findall(source[start:end])]
    if not result:
        raise ValueError("kFiles[] is empty or has an unsupported format")
    if len({resource_id for resource_id, _ in result}) != len(result):
        raise ValueError("Duplicate resource id in kFiles[]")
    if len({package_path(name).casefold() for _, name in result}) != len(result):
        raise ValueError("Duplicate destination in kFiles[]")
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base-version", required=True)
    parser.add_argument("--target-version", required=True)
    parser.add_argument("--base-zip", required=True, type=Path)
    parser.add_argument("--target-zip", required=True, type=Path)
    args = parser.parse_args()

    if version_parts(args.base_version) >= version_parts(args.target_version):
        raise ValueError("Base version must be older than the target version")

    root = Path(__file__).resolve().parent
    common = (root / "src/common.h").read_text(encoding="utf-8")
    current = re.search(r'^#define SNAPRAIL_VERSION L"([^\"]+)"$', common, re.MULTILINE)
    if not current or current.group(1) != args.target_version:
        raise ValueError("Target version does not match src/common.h")

    setup_source = (root / "src/app/setup.c").read_text(encoding="utf-8")
    setup_rc = (root / "res/setup.rc").read_text(encoding="utf-8")
    files = read_kfiles(setup_source)
    resource_names = {rid: name for rid, name in RESOURCE_RE.findall(setup_rc)}
    for resource_id, _ in files:
        if resource_id not in resource_names:
            raise ValueError(f"No RCDATA entry for {resource_id} in res/setup.rc")

    obj = root / "build/obj"
    obj.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="update-patch-", dir=obj) as work:
        build_patch(args, root, Path(work), setup_rc, files)
    return 0


def build_patch(
    args: argparse.Namespace, root: Path, work: Path, setup_rc: str, files: list[tuple[str, str]],
) -> None:
    payload = work / "payload"
    payload.mkdir()
    changed: set[str] = set()
    with zipfile.ZipFile(args.base_zip) as base_zip, zipfile.ZipFile(args.target_zip) as target_zip:
        base_entries = entries_by_lower(base_zip)
        target_entries = entries_by_lower(target_zip)
        if "snaprail.exe" not in base_entries:
            raise ValueError("Base package is missing SnapRail.exe")
        for resource_id, destination in files:
            rel = package_path(destination).casefold()
            base_name = base_entries.get(rel)
            target_name = target_entries.get(rel)
            if target_name is None:
                raise ValueError(f"Package is missing installer-managed file: {destination}")
            if base_name is not None:
                with base_zip.open(base_name) as base_file:
                    base_hash, base_size = sha256_stream(base_file)
            else:
                base_hash, base_size = None, None
            with target_zip.open(target_name) as target_file:
                target_hash, target_size = sha256_stream(target_file)
            if not target_size:
                raise ValueError(f"Package has an empty installer-managed file: {destination}")
            if base_name is not None and base_hash == target_hash and base_size == target_size:
                continue
            output = payload / f"{resource_id}.bin"
            with target_zip.open(target_name) as source, output.open("wb") as dest_file:
                shutil.copyfileobj(source, dest_file, 1024 * 1024)
            changed.add(resource_id)

    if "IDR_APP_EXE" not in changed:
        raise ValueError("Patch must include the changed SnapRail.exe resource")

    rc_lines: list[str] = []
    seen: set[str] = set()
    for line in setup_rc.splitlines():
        match = RESOURCE_RE.fullmatch(line)
        if not match:
            rc_lines.append(line)
            continue
        resource_id = match.group(1)
        if resource_id in changed:
            rc_lines.append(f'{resource_id} RCDATA "payload/{resource_id}.bin"')
            seen.add(resource_id)
        else:
            rc_lines.append(f"/* {line.strip()} */")
    if seen != changed:
        missing = ", ".join(sorted(changed - seen))
        raise ValueError(f"Patch resources were not generated in setup.rc: {missing}")

    resource_script = work / "setup.rc"
    resource_script.write_text("\n".join(rc_lines) + "\n", encoding="utf-8")
    (work / "setup_patch_version.h").write_text(f'#define PATCH_BASE_VERSION L"{args.base_version}"\n', encoding="ascii")

    res_file = work / "setup_patch.res"
    stem = f"SnapRail_patch_{args.target_version}_from_{args.base_version}"
    exe_tmp = work / f"{stem}.exe"
    manifest_tmp = work / f"{stem}.manifest"
    subprocess.run(
        [
            "windres", "--input-format=rc", "-O", "coff", "-I", "res", "-I", str(work),
            "-DSETUP_FORMULA_RESOURCES", "-DSETUP_PATCH", "-o", str(res_file), str(resource_script),
        ],
        cwd=root,
        check=True,
    )
    subprocess.run(
        [
            "gcc", "-Isrc", "-Isrc/app", "-Isrc/overlay", "-Ires", "-I", str(work), "-std=c11", "-Os", "-Wall", "-Wextra",
            "-Wno-unused-parameter", "-Wno-missing-field-initializers", "-D_WIN32_WINNT=0x0A00", "-DWINVER=0x0A00",
            "-fno-math-errno", "-ffunction-sections", "-fdata-sections", "-fno-ident", "-DSETUP_FORMULA_RESOURCES",
            "-DSETUP_PATCH", "-DSETUP", "-Wl,--subsystem,windows", "-o", str(exe_tmp), "src/start.S",
            "src/app/setup.c", "src/app/util.c", "src/app/lang.c", "src/app/crt.c", "src/ini.c", str(res_file), "-nostdlib",
            "-nostartfiles", "-e", "start", "-s", "-Wl,--gc-sections", "-Wl,--nxcompat", "-Wl,--dynamicbase",
            "-Wl,--high-entropy-va", "-lkernel32", "-luser32", "-lgdi32", "-lole32", "-lshell32", "-lshlwapi",
            "-luuid", "-lversion", "-lgcc",
        ],
        cwd=root,
        check=True,
    )

    with exe_tmp.open("rb") as exe_file:
        digest, size = sha256_stream(exe_file)
    if size > MAX_PATCH_SIZE:
        raise PatchTooLarge(f"Patch installer exceeds the updater limit ({size} bytes)")
    manifest = (
        "SNAPRAIL-PATCH/1\n"
        f"base={args.base_version}\n"
        f"target={args.target_version}\n"
        f"size={size}\n"
        f"sha256={digest}\n"
    )
    manifest_tmp.write_text(manifest, encoding="ascii", newline="\n")
    dist = root / "build/dist"
    dist.mkdir(parents=True, exist_ok=True)
    exe_tmp.replace(dist / exe_tmp.name)
    manifest_tmp.replace(dist / manifest_tmp.name)
    print(f"Patch base: {args.base_version}; target: {args.target_version}")
    print(f"Changed resources ({len(changed)}): {', '.join(sorted(changed))}")
    print(f"Patch installer: {size} bytes; SHA-256 {digest}")


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except PatchTooLarge as error:
        print(f"Patch omitted: {error}", file=sys.stderr)
        raise SystemExit(3)
    except (OSError, ValueError, zipfile.BadZipFile, subprocess.CalledProcessError) as error:
        print(f"Patch packaging failed: {error}", file=sys.stderr)
        raise SystemExit(1)

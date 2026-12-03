#!/usr/bin/env python3
"""Build a resource-subset setup.exe by diffing two published portable packages."""
from __future__ import annotations

import argparse
import hashlib
import re
import shutil
import subprocess
import sys
import zipfile
from pathlib import Path

VERSION_RE = re.compile(r"\d+(?:\.\d+){3}\Z")
ENTRY_RE = re.compile(r'\{\s*(IDR_[A-Z0-9_]+)\s*,\s*L"([^\"]+)"\s*\}')
RESOURCE_RE = re.compile(r'^\s*(IDR_[A-Z0-9_]+)\s+RCDATA\s+"([^"]+)"\s*$', re.MULTILINE)
MAX_PATCH_SIZE = 256 * 1024 * 1024


def sha256_stream(stream) -> tuple[str, int]:
    digest = hashlib.sha256()
    size = 0
    while chunk := stream.read(1024 * 1024):
        digest.update(chunk)
        size += len(chunk)
    return digest.hexdigest(), size


def entries_by_lower(zip_file: zipfile.ZipFile) -> dict[str, str]:
    entries: dict[str, str] = {}
    for name in zip_file.namelist():
        key = name.replace("\\", "/").casefold()
        if key in entries:
            raise ValueError(f"Case-insensitive duplicate path in package: {name}")
        entries[key] = name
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
    return result


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--base-version", required=True)
    parser.add_argument("--target-version", required=True)
    parser.add_argument("--base-zip", required=True, type=Path)
    parser.add_argument("--target-zip", required=True, type=Path)
    args = parser.parse_args()

    if not VERSION_RE.fullmatch(args.base_version) or not VERSION_RE.fullmatch(args.target_version):
        raise ValueError("Versions must have four numeric components")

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

    work = root / "build/obj/update-patch"
    if work.exists():
        shutil.rmtree(work)
    payload = work / "payload"
    payload.mkdir(parents=True)
    dist = root / "build/dist"
    dist.mkdir(parents=True, exist_ok=True)

    changed: set[str] = set()
    with zipfile.ZipFile(args.base_zip) as base_zip, zipfile.ZipFile(args.target_zip) as target_zip:
        base_entries = entries_by_lower(base_zip)
        target_entries = entries_by_lower(target_zip)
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
            rc_lines.append(f'{resource_id} RCDATA "update-patch/payload/{resource_id}.bin"')
            seen.add(resource_id)
        else:
            rc_lines.append(f"/* {line.strip()} */")
    if seen != changed:
        missing = ", ".join(sorted(changed - seen))
        raise ValueError(f"Patch resources were not generated in setup.rc: {missing}")

    (work / "setup.rc").write_text("\n".join(rc_lines) + "\n", encoding="utf-8")
    (root / "build/obj/setup_patch_version.h").write_text(
        f'#define PATCH_BASE_VERSION L"{args.base_version}"\n', encoding="ascii"
    )

    res_file = root / "build/obj/setup_patch.res"
    exe_name = f"SnapRail_patch_{args.target_version}_from_{args.base_version}.exe"
    exe_path = dist / exe_name
    exe_tmp = dist / f"{exe_name}.new"
    manifest_path = dist / f"SnapRail_patch_{args.target_version}_from_{args.base_version}.manifest"
    exe_path.unlink(missing_ok=True)
    exe_tmp.unlink(missing_ok=True)
    manifest_path.unlink(missing_ok=True)
    subprocess.run(
        [
            "windres", "--input-format=rc", "-O", "coff", "-I", "res", "-I", "build/obj",
            "-DSETUP_FORMULA_RESOURCES", "-o", str(res_file), "build/obj/update-patch/setup.rc",
        ],
        cwd=root,
        check=True,
    )
    subprocess.run(
        [
            "gcc", "-Isrc", "-Isrc/app", "-Ires", "-Ibuild/obj", "-std=c11", "-Os", "-Wall", "-Wextra",
            "-Wno-unused-parameter", "-Wno-missing-field-initializers", "-D_WIN32_WINNT=0x0A00", "-DWINVER=0x0A00",
            "-fno-math-errno", "-ffunction-sections", "-fdata-sections", "-fno-ident", "-DSETUP_FORMULA_RESOURCES",
            "-DSETUP_PATCH", "-DSETUP", "-Wl,--subsystem,windows", "-o", str(exe_tmp), "src/start.S",
            "src/app/setup.c", "src/app/util.c", "src/app/lang.c", "src/app/crt.c", str(res_file), "-nostdlib",
            "-nostartfiles", "-e", "start", "-s", "-Wl,--gc-sections", "-Wl,--nxcompat", "-Wl,--dynamicbase",
            "-Wl,--high-entropy-va", "-lkernel32", "-luser32", "-lgdi32", "-lole32", "-lshell32", "-lshlwapi",
            "-luuid", "-lgcc",
        ],
        cwd=root,
        check=True,
    )

    with exe_tmp.open("rb") as exe_file:
        digest, size = sha256_stream(exe_file)
    if size > MAX_PATCH_SIZE:
        exe_tmp.unlink(missing_ok=True)
        raise ValueError(f"Patch installer exceeds the updater limit ({size} bytes)")
    exe_tmp.replace(exe_path)
    manifest = (
        "SNAPRAIL-PATCH/1\n"
        f"base={args.base_version}\n"
        f"target={args.target_version}\n"
        f"size={size}\n"
        f"sha256={digest}\n"
    )
    manifest_tmp = manifest_path.with_name(manifest_path.name + ".new")
    manifest_tmp.write_text(manifest, encoding="ascii", newline="\n")
    manifest_tmp.replace(manifest_path)
    print(f"Patch base: {args.base_version}; target: {args.target_version}")
    print(f"Changed resources ({len(changed)}): {', '.join(sorted(changed))}")
    print(f"Patch installer: {size} bytes; SHA-256 {digest}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, zipfile.BadZipFile, subprocess.CalledProcessError) as error:
        print(f"Patch packaging failed: {error}", file=sys.stderr)
        raise SystemExit(1)

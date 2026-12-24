#!/usr/bin/env python3
"""CLI for the Windhawk modular mods monorepo."""

from __future__ import annotations

import argparse
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from common import (
    DIST_DIR,
    ENTRY_PATH,
    MANIFEST_NAME,
    MODS_DIR,
    ROOT,
    amalgamate,
    dist_dir,
    discover,
    load_manifest,
    mod_dirs,
    parse_settings,
    read_metadata,
)

REQUIRED_MANIFEST = ("id", "name", "upstream", "entry", "artifact")
REQUIRED_METADATA = ("id", "version", "name", "include", "architecture", "compilerOptions")


def entry_of(mod_dir: Path, manifest: dict) -> Path:
    """Resolve the include-list entry from module.json."""
    return mod_dir / str(manifest.get("entry") or ENTRY_PATH.as_posix())


def artifact_of(mod_dir: Path, manifest: dict) -> Path:
    """Resolve the root-relative generated artifact path from module.json."""
    rel = str(manifest.get("artifact") or f"{DIST_DIR.name}/{mod_dir.name}.wh.cpp")
    return ROOT / rel


def display_path(path: Path) -> str:
    try:
        return path.relative_to(ROOT).as_posix()
    except ValueError:
        return path.as_posix()


def check_mod(mod_dir: Path) -> list[str]:
    """Validate one mod directory and return a list of failure reasons."""
    errors: list[str] = []
    manifest_path = mod_dir / MANIFEST_NAME
    if not manifest_path.is_file():
        return [f"missing {MANIFEST_NAME}"]
    try:
        manifest = load_manifest(mod_dir)
    except (OSError, ValueError) as exc:
        return [f"invalid {MANIFEST_NAME}: {exc}"]

    for key in REQUIRED_MANIFEST:
        if not manifest.get(key):
            errors.append(f"module.json missing {key}")
    mod_id = manifest.get("id")
    if mod_id and mod_id != mod_dir.name:
        errors.append(f"module.json id {mod_id!r} != directory {mod_dir.name!r}")
    expected_artifact = f"{DIST_DIR.name}/{mod_dir.name}.wh.cpp"
    if manifest.get("artifact") and manifest["artifact"] != expected_artifact:
        errors.append(
            f"module.json artifact {manifest['artifact']!r} != {expected_artifact!r}"
        )

    entry = entry_of(mod_dir, manifest)
    if not entry.is_file():
        errors.append(f"missing entry {display_path(entry)}")
        return errors

    try:
        text = amalgamate(entry)
    except (OSError, ValueError) as exc:
        errors.append(f"amalgamate failed: {exc}")
        return errors

    metadata = read_metadata(text)
    if not metadata:
        errors.append("missing // ==WindhawkMod== block")
    else:
        for key in REQUIRED_METADATA:
            if not metadata.get(key):
                errors.append(f"metadata missing @{key}")
        if mod_id and metadata.get("id") != mod_id:
            errors.append(f"@id {metadata.get('id')!r} != {mod_id!r}")

    _, settings_errors = parse_settings(text)
    errors.extend(settings_errors)

    artifact = artifact_of(mod_dir, manifest)
    if artifact.is_file():
        try:
            existing = artifact.read_bytes().decode("utf-8")
        except (OSError, UnicodeDecodeError) as exc:
            errors.append(f"cannot read {display_path(artifact)}: {exc}")
        else:
            if existing != text:
                errors.append(f"{display_path(artifact)} differs from amalgamate(entry)")
    return errors


def cmd_list(_: argparse.Namespace) -> int:
    dirs = discover()
    if not dirs:
        print("no mods found")
        return 0
    for mod_dir in dirs:
        try:
            manifest = load_manifest(mod_dir)
        except (OSError, ValueError):
            manifest = {}
        meta_path = mod_dir / "src" / "mod_meta.inc"
        metadata = read_metadata(meta_path) if meta_path.is_file() else {}
        if not metadata:
            entry = entry_of(mod_dir, manifest)
            if entry.is_file():
                try:
                    metadata = read_metadata(amalgamate(entry))
                except (OSError, ValueError):
                    pass
        mod_id = metadata.get("id") or manifest.get("id") or mod_dir.name
        version = metadata.get("version") or "-"
        name = metadata.get("name") or manifest.get("name") or "-"
        print(f"{mod_id:<28} {version:<12} {name}")
    return 0


def cmd_check(_: argparse.Namespace) -> int:
    dirs = mod_dirs()
    if not dirs:
        print("no mods found")
        return 0
    failed = 0
    for mod_dir in dirs:
        errors = check_mod(mod_dir)
        if errors:
            failed += 1
            print(f"FAIL {mod_dir.name}: {'; '.join(errors)}")
        else:
            print(f"OK   {mod_dir.name}")
    return 1 if failed else 0


def cmd_build(args: argparse.Namespace) -> int:
    selected = [MODS_DIR / args.id] if args.id else discover()
    if not selected:
        print("no mods found")
        return 0
    for mod_dir in selected:
        manifest_path = mod_dir / MANIFEST_NAME
        if not manifest_path.is_file():
            print(f"FAIL {mod_dir.name}: missing {MANIFEST_NAME}", file=sys.stderr)
            return 1
        try:
            manifest = load_manifest(mod_dir)
        except (OSError, ValueError) as exc:
            print(f"FAIL {mod_dir.name}: invalid {MANIFEST_NAME}: {exc}", file=sys.stderr)
            return 1
        try:
            text = amalgamate(entry_of(mod_dir, manifest))
        except (OSError, ValueError) as exc:
            print(f"FAIL {mod_dir.name}: {exc}", file=sys.stderr)
            return 1
        target = artifact_of(mod_dir, manifest)
        target.parent.mkdir(parents=True, exist_ok=True)
        data = text.encode("utf-8")
        target.write_bytes(data)
        lines = text.count("\n") + (0 if text.endswith("\n") or not text else 1)
        print(f"{display_path(target)}  {lines} lines  {len(data) / 1024:.1f} KB")
    return 0


def cmd_clean(_: argparse.Namespace) -> int:
    for target in [dist_dir(), *(mod_dir / "dist" for mod_dir in mod_dirs())]:
        if target.is_dir():
            shutil.rmtree(target)
            print(f"removed {display_path(target)}")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    sub.add_parser("list", help="list id, version and name for each mod").set_defaults(
        func=cmd_list
    )
    sub.add_parser("check", help="validate manifests, metadata and artifacts").set_defaults(
        func=cmd_check
    )
    build = sub.add_parser("build", help="generate single-file Windhawk artifacts")
    build.add_argument("id", nargs="?", help="build only this mod id")
    build.set_defaults(func=cmd_build)
    sub.add_parser("clean", help="remove generated dist directories").set_defaults(
        func=cmd_clean
    )
    args = parser.parse_args()
    return args.func(args)


if __name__ == "__main__":
    raise SystemExit(main())

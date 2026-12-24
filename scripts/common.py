"""Shared helpers for the Windhawk modular mods monorepo."""

from __future__ import annotations

import json
import os
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MODS_DIR = ROOT / "mods"
DIST_DIR = ROOT / "dist"  # root-level generated artifacts: dist/<id>.wh.cpp
MANIFEST_NAME = "module.json"
SOURCE_NAME = "mod.wh.cpp"
ENTRY_PATH = Path("src") / SOURCE_NAME

MOD_BLOCK = re.compile(
    r"^// ==WindhawkMod==\s*$(.*?)^// ==/WindhawkMod==\s*$",
    re.MULTILINE | re.DOTALL,
)
SETTINGS_BLOCK = re.compile(
    r"^// ==WindhawkModSettings==\s*$(.*?)^// ==/WindhawkModSettings==\s*$",
    re.MULTILINE | re.DOTALL,
)
FIELD = re.compile(r"^// @([A-Za-z0-9_:-]+)\s+(.*)$")
SETTING = re.compile(r"^-\s+([A-Za-z0-9_]+)\s*:\s*(.*)$")
INCLUDE_LINE = re.compile(r'^\s*#include\s+"([^"]+)"\s*$')
PRAGMA_ONCE = re.compile(r"^\s*#pragma\s+once\s*$")


def mod_dirs() -> list[Path]:
    """Return all mod directories, or an empty list when mods/ is absent."""
    if not MODS_DIR.is_dir():
        return []
    return sorted(p for p in MODS_DIR.iterdir() if p.is_dir())


def discover() -> list[Path]:
    """Return mod directories containing a module.json manifest."""
    return [p for p in mod_dirs() if (p / MANIFEST_NAME).is_file()]


def load_manifest(mod_dir: Path) -> dict:
    """Load module.json from a mod directory."""
    data = json.loads((mod_dir / MANIFEST_NAME).read_text(encoding="utf-8"))
    if not isinstance(data, dict):
        raise ValueError(f"{mod_dir / MANIFEST_NAME}: expected a JSON object")
    return data


def dist_dir(_: Path | None = None) -> Path:
    """Return the root-level generated artifact directory."""
    return DIST_DIR


def amalgamate(entry: Path) -> str:
    """Expand local #include "..." lines recursively into one LF-terminated source.

    The root entry is treated as an include list: its non-include lines are skipped.
    Included files are deduplicated by normalized path, and #pragma once lines are
    dropped. All other lines are preserved verbatim with LF endings.
    """
    entry = Path(entry)
    seen: set[str] = set()
    out: list[str] = []

    def visit(path: Path, *, root: bool = False) -> None:
        key = os.path.normcase(str(path.resolve()))
        if key in seen:
            return
        seen.add(key)
        if not path.is_file():
            raise ValueError(f"missing local include: {path}")
        text = path.read_text(encoding="utf-8").replace("\r\n", "\n").replace("\r", "\n")
        lines = text.split("\n")
        if lines and lines[-1] == "":
            lines.pop()
        for line in lines:
            if PRAGMA_ONCE.match(line):
                continue
            match = INCLUDE_LINE.match(line)
            if match:
                inc = path.parent / match.group(1)
                if not inc.is_file():
                    raise ValueError(
                        f"missing local include: {match.group(1)} (included from {path})"
                    )
                visit(inc)
                continue
            if not root:
                out.append(line)

    visit(entry, root=True)
    return "\n".join(out) + ("\n" if out else "")


def read_metadata(source: Path | str) -> dict[str, str]:
    """Parse the // ==WindhawkMod== header block from a .wh.cpp path or text."""
    text = (
        Path(source).read_text(encoding="utf-8")
        if isinstance(source, os.PathLike)
        else source
    )
    match = MOD_BLOCK.search(text)
    if not match:
        return {}
    return {
        m.group(1): m.group(2).strip()
        for line in match.group(1).splitlines()
        if (m := FIELD.match(line))
    }


def read_settings_block(text: str) -> str:
    """Return the // ==WindhawkModSettings== block body, validating via parse_settings."""
    _, errors = parse_settings(text)
    if errors:
        raise ValueError("; ".join(errors))
    match = SETTINGS_BLOCK.search(text)
    return match.group(1) if match else ""


def parse_settings(text: str) -> tuple[list[str], list[str]]:
    """Return (setting names, errors) for the // ==WindhawkModSettings== block."""
    opens = len(re.findall(r"^// ==WindhawkModSettings==\s*$", text, re.MULTILINE))
    closes = len(re.findall(r"^// ==/WindhawkModSettings==\s*$", text, re.MULTILINE))
    if opens == 0 and closes == 0:
        return [], []
    if opens != 1 or closes != 1:
        return [], ["unbalanced WindhawkModSettings block"]
    match = SETTINGS_BLOCK.search(text)
    if not match:
        return [], ["unbalanced WindhawkModSettings block"]
    names: list[str] = []
    errors: list[str] = []
    for line in match.group(1).splitlines():
        m = SETTING.match(line)
        if not m:
            continue
        name, default = m.group(1), m.group(2).split("#", 1)[0].strip()
        names.append(name)
        if default == "[]":
            errors.append(f"empty array default for setting {name}")
    return names, errors

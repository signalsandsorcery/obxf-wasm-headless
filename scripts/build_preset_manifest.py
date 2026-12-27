#!/usr/bin/env python3
"""
OB-Xf Headless Wasm Preset Manifest Builder (Schema-v1)

Scans OB-Xf factory .fxp presets, strips the 60-byte VST2 FXP chunk header (CcnK/FPCh),
parses the inner VC2! binary XML (<OB-Xf ...>), verifies explicit open/CC0 license
metadata (excluding unlabeled or ambiguous third-party presets by default), maps each
preset to a canonical role (pad, brass, bass, lead, keys, chord, pluck, fx), and emits
Schema-v1 preset-manifest.json.

Derived from OB-Xf (GPL-3.0-or-later).
Independent headless WebAssembly port not affiliated with or endorsed by Surge Synth Team or Oberheim.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import re
import struct
import sys
import xml.etree.ElementTree as ET
from pathlib import Path
from typing import Any

BAD_XML_CHAR_REF = re.compile(
    rb"&#(?:x0*[0-8bcefBCEF]|x1[0-9a-fA-F]|[0-8]|1[124-9]|2[0-9]|3[01]);"
)

CHORD_NAME_RE = re.compile(r"\b(?:chords?|stabs?|fifths?|5ths?|polysynth)\b", re.IGNORECASE)

CATEGORY_TO_ROLE: dict[str, str] = {
    "atmospheres": "pad",
    "basses": "bass",
    "bells": "pluck",
    "brass": "brass",
    "chords": "chord",
    "drums": "fx",
    "fx": "fx",
    "guitars": "pluck",
    "keys": "keys",
    "leads": "lead",
    "mallets": "pluck",
    "organs": "keys",
    "pads": "pad",
    "percussion": "fx",
    "plucks": "pluck",
    "soundscapes": "fx",
    "strings": "pad",
    "voices": "pad",
    "winds": "lead",
}

NON_SHUFFLE_CATEGORIES = {"drums", "percussion", "fx"}

APPROVED_LICENSE_TOKENS = ("cc0", "public domain", "gpl", "mit", "bsd", "apache")


def slugify(text: str) -> str:
    slug = re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")
    return slug or "unnamed"


def sha256_bytes(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def is_approved_license(lic: str) -> bool:
    norm = lic.strip().lower()
    if not norm:
        return False
    return any(tok in norm for tok in APPROVED_LICENSE_TOKENS)


def resolve_role(effective_category: str, folder: str, patch_name: str) -> str:
    if CHORD_NAME_RE.search(patch_name):
        return "chord"
    for candidate in (effective_category.lower(), folder.lower()):
        if candidate in CATEGORY_TO_ROLE:
            return CATEGORY_TO_ROLE[candidate]
    return "pad"


def parse_obxf_fxp(
    fxp_path: Path,
    data_dir: Path,
    include_unlicensed: bool,
) -> dict[str, Any] | None:
    raw = fxp_path.read_bytes()
    rel_fxp = fxp_path.relative_to(data_dir).as_posix()

    if len(raw) > 64 and raw[0:4] == b"CcnK" and raw[8:12] == b"FPCh":
        chunk_sz = struct.unpack_from(">I", raw, 56)[0]
        chunk = raw[60 : 60 + chunk_sz] if (0 < chunk_sz <= len(raw) - 60) else raw[60:]
        has_fxp_header = True
    else:
        chunk = raw
        has_fxp_header = False

    if len(chunk) >= 8 and chunk[0:4] == b"VC2!":
        xml_len = struct.unpack_from("<I", chunk, 4)[0]
        xml_raw = chunk[8 : 8 + xml_len].rstrip(b"\x00")
    elif chunk.lstrip().startswith(b"<"):
        xml_raw = chunk.rstrip(b"\x00")
    else:
        raise ValueError(f"Unsupported OB-Xf patch container in {rel_fxp}: magic={chunk[0:8]!r}")

    xml_clean = BAD_XML_CHAR_REF.sub(b"", xml_raw)
    root = ET.fromstring(xml_clean)
    prog_el = root.find("program") if root.find("program") is not None else root

    patch_name = (prog_el.attrib.get("programName") or fxp_path.stem).strip()
    meta_category = (prog_el.attrib.get("category") or "").strip()
    author = (prog_el.attrib.get("author") or "").strip()
    license_str = (prog_el.attrib.get("license") or "").strip()
    project = (prog_el.attrib.get("project") or "").strip()

    if not include_unlicensed and not is_approved_license(license_str):
        return None

    rel_parts = fxp_path.relative_to(data_dir).parts
    folder = rel_parts[0] if len(rel_parts) >= 2 else ""

    if folder.lower() == "general midi" and meta_category:
        effective_category = meta_category
    else:
        effective_category = meta_category or folder

    role = resolve_role(effective_category, folder, patch_name)

    hq_mode = float(prog_el.attrib.get("HQMode", "0.0")) >= 0.5
    unison = float(prog_el.attrib.get("Unison", "0.0")) >= 0.5
    four_pole = float(prog_el.attrib.get("Filter4PoleMode", "0.0")) >= 0.5
    xpander = float(prog_el.attrib.get("Filter4PoleXpander", "0.0")) >= 0.5

    filter_mode = "4-Pole Xpander" if (four_pole and xpander) else ("4-Pole Ladder" if four_pole else "2-Pole Multimode")

    vm_el = prog_el.find("VoiceMatrix")
    active_matrix_rows = 0
    if vm_el is not None:
        for row_el in vm_el.findall("row"):
            src = row_el.attrib.get("source", "None")
            tgt = row_el.attrib.get("target", "None")
            depth = abs(float(row_el.attrib.get("depth", "0.0")))
            if src != "None" and tgt != "None" and depth > 1e-6:
                active_matrix_rows += 1

    id_parts = ["factory"] + [slugify(p) for p in rel_parts[:-1]] + [slugify(fxp_path.stem)]
    preset_id = "/".join(p for p in id_parts if p)

    shuffle_eligible = effective_category.lower() not in NON_SHUFFLE_CATEGORIES

    return {
        "id": preset_id,
        "name": patch_name,
        "source": "factory",
        "folder": folder,
        "category": effective_category,
        "role": role,
        "author": author,
        "license": license_str,
        "project": project,
        "comment": "",
        "fxpPath": rel_fxp,
        "sizeBytes": len(raw),
        "sha256": sha256_bytes(raw),
        "hasFxpHeader": has_fxp_header,
        "filterType": filter_mode,
        "hqMode": hq_mode,
        "unison": unison,
        "matrixRowCount": active_matrix_rows,
        "requiredAssets": [],
        "usesAudioInput": False,
        "shuffleEligible": shuffle_eligible,
    }


def main() -> int:
    root_dir = Path(__file__).resolve().parent.parent
    default_data_dir = root_dir / "assets" / "installer" / "Surge Synth Team" / "OB-Xf" / "Patches"

    parser = argparse.ArgumentParser(
        description="Build Schema-v1 preset-manifest.json for OB-Xf headless WebAssembly."
    )
    parser.add_argument(
        "--data-dir",
        type=Path,
        default=default_data_dir,
        help="Path to OB-Xf factory Patches directory",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=root_dir / "build-wasm" / "preset-manifest.json",
        help="Output path for preset-manifest.json",
    )
    parser.add_argument(
        "--include-unlicensed",
        action="store_true",
        help="Include patches without an explicit open/CC0 license attribute",
    )
    parser.add_argument(
        "--compact",
        action="store_true",
        help="Write minified JSON without indentation",
    )
    args = parser.parse_args()

    data_dir = args.data_dir.resolve()
    if not data_dir.is_dir():
        print(f"Error: {data_dir} does not exist", file=sys.stderr)
        return 1

    presets: list[dict[str, Any]] = []
    errors: list[dict[str, str]] = []
    excluded_unlicensed = 0
    role_counts: dict[str, int] = {}

    for fxp_path in sorted(data_dir.rglob("*.fxp")):
        try:
            entry = parse_obxf_fxp(fxp_path, data_dir, args.include_unlicensed)
            if entry is None:
                excluded_unlicensed += 1
                continue
            presets.append(entry)
            role_counts[entry["role"]] = role_counts.get(entry["role"], 0) + 1
        except Exception as exc:
            errors.append(
                {
                    "path": fxp_path.relative_to(data_dir).as_posix(),
                    "error": str(exc),
                }
            )

    seen_ids: dict[str, int] = {}
    for entry in presets:
        base_id = entry["id"]
        count = seen_ids.get(base_id, 0)
        seen_ids[base_id] = count + 1
        if count > 0:
            entry["id"] = f"{base_id}-{count + 1}"

    manifest = {
        "schemaVersion": 1,
        "engine": "obxf-wasm",
        "bootPack": {
            "embeddedInWasm": [],
            "recommendedMemfsAssets": [],
        },
        "stats": {
            "totalPresets": len(presets),
            "shuffleEligible": sum(1 for p in presets if p["shuffleEligible"]),
            "excludedUnlicensed": excluded_unlicensed,
            "externalAssetCount": 0,
            "parseErrors": len(errors),
            "roles": dict(sorted(role_counts.items())),
        },
        "assets": {},
        "presets": presets,
    }

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with args.output.open("w", encoding="utf-8") as fh:
        if args.compact:
            json.dump(manifest, fh, separators=(",", ":"), ensure_ascii=False)
        else:
            json.dump(manifest, fh, indent=2, ensure_ascii=False)
            fh.write("\n")

    print(
        f"Wrote {args.output} ({args.output.stat().st_size / 1024:.1f} KB): "
        f"{manifest['stats']['totalPresets']} presets, "
        f"{manifest['stats']['shuffleEligible']} shuffle-eligible, "
        f"{excluded_unlicensed} excluded (missing license), "
        f"{len(errors)} errors, roles={manifest['stats']['roles']}"
    )
    if errors:
        for err in errors[:10]:
            print(f"  ERROR: {err['path']}: {err['error']}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

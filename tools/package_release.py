#!/usr/bin/env python3
"""Build the 1.0 release zip (Phase 5, T5.5 decision: bundle the
native addon plus the GDScript editor addon).

Layout inside the zip:
  README.md, LICENSE, CHANGELOG.md
  addons/godot_world_partition/  (.gdextension manifest, bin/windows
                                 release library, icons/*.svg)
  addons/world_partition/        (editor plugin, region dock, CLI)

Run `python setup.py build-release` first; this script refuses to
package without the release library. Usage:
  python tools/package_release.py [--version 1.0.0] [--out releases/]
"""

from __future__ import annotations

import argparse
import hashlib
import pathlib
import sys
import zipfile

REPO = pathlib.Path(__file__).resolve().parent.parent

EDITOR_ADDON_FILES = [
    "plugin.cfg",
    "plugin.gd",
    "region_canvas.gd",
    "region_preview.gd",
    "validation_actions.gd",
    "wp_export_plugin.gd",
    "cli/build_cells.gd",
    "cli/gen_bench_world.gd",
]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--version", default="1.0.0")
    parser.add_argument("--out", default="releases")
    args = parser.parse_args(sys.argv[1:] if argv is None else argv)

    library = REPO / "bin/windows/godot_world_partition.windows.template_release.x86_64.single.dll"
    manifest = REPO / "godot_world_partition.gdextension"
    for required in (library, manifest):
        if not required.is_file():
            print(f"package_release: missing {required} (run python setup.py build-release first)")
            return 1

    out_dir = pathlib.Path(args.out)
    if not out_dir.is_absolute():
        out_dir = REPO / out_dir
    out_dir.mkdir(parents=True, exist_ok=True)
    zip_path = out_dir / f"godot_world_partition-{args.version}.zip"

    entries: list[tuple[pathlib.Path, str]] = []
    for name in ("README.md", "LICENSE", "CHANGELOG.md"):
        source = REPO / name
        if source.is_file():
            entries.append((source, name))
    entries.append((manifest, "addons/godot_world_partition/godot_world_partition.gdextension"))
    entries.append((library, "addons/godot_world_partition/bin/windows/" + library.name))
    icon_dir = REPO / "icons"
    for icon in sorted(icon_dir.glob("*.svg")):
        entries.append((icon, "addons/godot_world_partition/icons/" + icon.name))
    editor_dir = REPO / "test_project/addons/world_partition"
    for rel in EDITOR_ADDON_FILES:
        source = editor_dir / rel
        if not source.is_file():
            print(f"package_release: missing editor addon file {source}")
            return 1
        entries.append((source, "addons/world_partition/" + rel))

    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED) as archive:
        for source, arcname in entries:
            archive.write(source, arcname)
            print(f"  {arcname}")
    digest = hashlib.sha256(zip_path.read_bytes()).hexdigest()
    print(f"package_release: wrote {zip_path} ({zip_path.stat().st_size} bytes, sha256 {digest})")
    return 0


if __name__ == "__main__":
    sys.exit(main())

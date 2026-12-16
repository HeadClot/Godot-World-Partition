# Godot World Partition

A Godot 4.8 GDExtension that ports Unreal's World Partition streaming model to
Godot: one persistent authoring scene, loose hierarchical cell grids, threaded
cell streaming with hysteresis and frame budgets — in both 3D and 2D.

- **Author once, stream everywhere.** Wrap content in `WorldPartitionMarker`
  nodes in a single world scene; the builder splits it into per-cell scenes, a
  bootstrap scene and a compact registry.
- **Threaded, budgeted streaming.** Cell scenes load on ResourceLoader threads
  (concurrency-capped) and instantiate/activate on the main thread inside a
  millisecond frame budget. Loaded ≠ Activated: were not processing,
  not colliding and not navigable while Loaded; activation restores captured
  authored state exactly (`TileMapLayer.enabled` included).
- **Both dimensions, one core.** `WorldPartitionWorld` (3D) and
  `WorldPartitionWorld2D` share the same scheduler core, builder and registry
  schema; the 2D variants are `WorldPartitionSource2D` /
  `WorldPartitionCellRoot2D` / `WorldPartitionMarker2D`.
- **Phase 2 layers & deltas.** Runtime data layers with hierarchy-min
  effective states, OR/AND composition, load filters and client/server roles;
  block-on-slow batch activation for loading screens; pin/force-load APIs; and
  a delta interface (`capture_cell_delta` / `apply_cell_delta`, gather/apply
  callables, binary `user://` persistence) with capture-before-unload refusal.
- **Phase 3 HLOD.** Mirror-scheduled HLOD setups: instancing generation
  (spatially partitioned `MultiMeshInstance3D` per HLOD cell), custom proxy
  scenes (3D + 2D), warm-up swap ordering, plus the FR-10 ISM cell transformer
  and an opt-in visibility-range helper.
- **Phase 4 editor.** A dock with a top-down region canvas (drag or numeric
  rect), read-only region preview in the edited scene, per-setup HLOD toggles,
  bookmarks with camera restore, persisted regions, and a validation panel
  with safe-subset repairs (GUID regeneration, stale-override cleanup).
  Exports validate every registry (schema + cell presence) by name.

Godot 4.8 only (`compatibility_minimum = "4.8"`), single-precision builds.
MIT licensed. See `CHANGELOG.md` for release notes.

> **Platform support note:** macOS and iOS builds are not supported at the
> moment. GitHub Actions repeatedly failed to pick up a runner for the
> macOS build jobs (cancelled before starting; iOS builds depend on the
> same scarce macOS runner pool), so those CI legs are currently excluded
> (`matrix.exclude` in the workflows — delete the exclude blocks to
> re-enable once runners are reliably available) and no verified
> macOS/iOS binaries are shipped.

## Install

Copy the release zip contents into your project root so both addons land in
place:

```
your_project/
  addons/
    godot_world_partition/   # native library + .gdextension manifest
    world_partition/         # editor dock plugin, CLI builder, export validator
```

Enable the editor plugin (`World Partition`) in Project Settings → Plugins.
The export validator registers itself automatically and fails loud (naming the
file) when a registry is stale or a generated cell scene is missing.

## Quickstart (3D)

Runnable demos live in `test_project/worlds/demo3d/` (authoring scene,
settings, generated cells) and `demo2d/`. The commands below are the same ones
the test suite runs.

1. **Mark content.** In your world scene, add a `WorldPartitionWorld` root
   with a `WorldPartitionSettings` resource (one `WorldPartitionPartition`:
   128 m cells, 256 m loading range), then wrap each subtree that should
   stream in a `WorldPartitionMarker` (first child = content). Everything not
   under a marker becomes always-loaded bootstrap content.

2. **Build cells** (editor dock "Build Cells", or headless):

   ```sh
   godot --headless --path . --script res://addons/world_partition/cli/build_cells.gd -- \
       --world res://worlds/demo3d/demo3d_authoring.tscn \
       --out res://worlds/demo3d \
       --settings res://worlds/demo3d/demo3d_settings.tres
   ```

   Optional: add `--instancing` to run the FR-10 ISM cell transformer
   (eligible prop subtrees become `MultiMeshInstance3D` groups).

   This writes `cells/`, `bootstrap.tscn` and
   `demo3d_authoring_registry.res`, validates the world (E1/E2/E3 errors fail
   with exit 1 and name the problem; W1/W3/W4 warnings don't), and skips
   unchanged cells on rebuild by content hash.

3. **Run a runtime scene.** Add `WorldPartitionWorld` (registry_path set to
   the generated registry, or assign the registry resource) plus
   `WorldPartitionSource` nodes under it. The world streams automatically:

   ```gdscript
   # main.gd (inside the world, or tracking a follower node)
   var source := WorldPartitionSource.new()
   $World.add_child(source)
   source.global_position = spawn_point  # cells stream around it
   ```

   Teleport staging: place a second source at the destination, wait for
   `world.is_streaming_completed(staging_source)`, then move the player.

4. **Export.** The export validator checks every `*_registry.res` under
   `res://worlds` at export time; run the CLI builder in CI before exporting
   so a stale registry fails the pipeline with a named file.

Try the shipped demos headless:

```sh
godot --headless --path test_project res://worlds/demo3d/demo3d_runtime.tscn   # prints DEMO3D_STREAM_OK
godot --headless --path test_project res://worlds/demo2d/demo2d_runtime.tscn   # prints DEMO2D_STREAM_OK
godot --headless --path test_project res://worlds/demo_hlod/demo_hlod_runtime.tscn  # HLOD flyover
```

## Quickstart (2D)

Identical flow with the 2D types: `WorldPartitionWorld2D` root,
`WorldPartitionMarker2D` wrappers around `Node2D` content (bounds measured
from `TileMapLayer` used rects, shapes, sprites, polygons and navigation
regions; unmeasurable content falls back to a point with a W-2D1 warning),
`WorldPartitionSource2D` (circle or rect), a `DIM_2D` partition (cell sizes in
pixels, e.g. 1024/2048), and the same builder CLI. While a 2D cell is Loaded
its `TileMapLayer`s are disabled (rendering, collision and navigation off) and
activation restores each layer's authored `enabled` value.

## Editor dock

Enable the `World Partition` plugin, then in the right dock:

- **Region canvas** — top-down view of the registry grid (detail green, HLOD
  blue). Drag a rect or type numeric corners; with "Preview region" on, the
  generated cells inside the rect instantiate under an internal-mode preview
  root in the edited scene (never saved, never selectable).
- **HLOD toggles** — per-setup checkboxes filter the preview.
- **Bookmarks** — capture the current rect + editor camera (+ enabled HLOD
  levels) to `res://worlds/bookmarks/`, restore or delete from the list.
- **Validation panel** — last build/validate report as ERROR/WARN lines, with
  one-click safe repairs: regenerate missing marker GUIDs in the edited scene
  (marks the scene unsaved; it never silently saves), drop stale cell
  overrides that no longer exist in the registry.

## Documentation

- [`docs/architecture.md`](docs/architecture.md) — system design: scheduler
  tick order, HLOD mirror + per-detail groups, builder pipeline, registry
  format, delta model, editor preview/bookmarks, threading contract.
- [`docs/authoring-guide.md`](docs/authoring-guide.md) — end-to-end workflow:
  markers, bounds, data layers, pinning, deltas, HLOD authoring, overrides,
  export validation, PCK patches, troubleshooting.
- [`docs/building-and-testing.md`](docs/building-and-testing.md) — repo layout,
  commands, the leak-checked GUT harness contract, AC coverage map, CI and
  the release procedure.
- In-editor class reference (Help → Search) — every bound class, property,
  method and signal, generated from `doc_classes/`.

## Building this repository

```sh
python setup.py build-debug    # editor + test library for this machine
python setup.py test           # headless GUT suites (leak-checked)
python setup.py check          # every local gate
python setup.py build-release  # release library for exports
python tools/package_release.py  # zip: native addon + editor addon + docs -> releases/
```

See `AGENTS.md` for the full workflow (red→green tests, probe-first rules,
docs generation). The specification this extension implements lives in the
accompanying spec package (`01-requirements.md` … `11-implementation-plan.md`),
including the grill decision records in `decisions/`.

## License

MIT — see `LICENSE`.

## Credits

Built on the [Godot++ template](https://github.com/nikoladevelops/godot-plus-plus)
by [nikoladevelops](https://github.com/nikoladevelops) — the build tooling,
headless leak-checked test harness, and release pipeline this plugin ships
with. Thank you!

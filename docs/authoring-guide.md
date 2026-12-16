# Authoring guide

How to build a streaming world with this extension, end to end. For the
quick version see the README quickstarts; this file is the complete workflow.

## 1. Create the world

1. New scene; root it (or add as root child) with `WorldPartitionWorld`
   (3D) or `WorldPartitionWorld2D` (2D).
2. Create a `WorldPartitionSettings` resource and assign it:
   - `partitions`: one `WorldPartitionPartition` per grid. Defaults:
     3D cell 128 m / range 256 m (2D-style cells spanning full height);
     2D cell 1024 px / range 2048 px with `dimension = DIM_2D`.
   - budgets: `max_concurrent_loads` (default 4), `frame_budget_ms`
     (default 4), `unload_dwell_seconds` (default 2), `source_poll_interval`,
     `logic_operator` (Or/AND for data layers), `hlod_warmup_frames`.
   - `hlod_setups` per partition (Phase 3): each setup doubles cell size and
     range by default (overrides available) and lists `WorldPartitionHLODLayer`s.
3. Put always-loaded content (lights, sky, game systems, spawns) directly
   under the world root — it becomes the bootstrap scene.

## 2. Mark streamed content

Wrap each subtree that should stream in exactly one marker
(`WorldPartitionMarker` / `Marker2D`); its **first child subtree** is the
content. Markers never nest. Per marker:

| Field | Meaning |
|---|---|
| `guid` | Stable actor GUID. Empty fails headless builds (E2) unless the builder option `assign_missing_guids` generates one (then save the scene to freeze it). The dock's **Repair GUIDs** does this in the edited scene. |
| `spatially_loaded` | `false` → content goes to bootstrap (always loaded). |
| `partition_id` | Must match a partition of the same dimension. |
| `data_layers` | `WorldPartitionDataLayer` resources filtering this content (Phase 2). |
| `hlod_layer` / `include_in_hlod` | HLOD membership (Phase 3). |
| `bounds_override` | World-space AABB/Rect2 overriding measured bounds. |
| `is_main_world_only` | Editor-preview-only; excluded from all generated output. |

Bounds are measured from descendants: 3D unions `VisualInstance3D` AABBs and
collision-shape extents; 2D unions TileMapLayer used rects, collision shapes,
sprite rects, `Polygon2D` points and navigation bounds. Unmeasurable 2D
content falls back to a point (W-2D1 warning). Assignment is the loose
hierarchical centre rule: lowest level whose cell fits the bounds, cell
containing the centre. Spill past the assigned cell by more than ¼ cell
warns W1 but still builds.

Keep cross-cell references out of streamed content: signal connections from
a cell subtree to another cell (or to/from bootstrap) are build errors (E1).
Connections *inside* one marker's content are fine.

## 3. Build

Editor dock **Build Cells**, or headless:

```sh
godot --headless --path . --script res://addons/world_partition/cli/build_cells.gd -- \
    --world res://worlds/my_world/my_world.tscn \
    --out res://worlds/my_world \
    --settings res://worlds/my_world/my_world_settings.tres \
    [--instancing] [--fail-on-warning] [--validate-only]
```

Outputs next to the authoring scene: `cells/`, `hlod/`, `bootstrap.tscn`,
`<scene>_registry.res`. Exit codes: 0 ok, 1 validation/build errors,
2 bad arguments. Rebuilds are incremental (content-hash gated, and the hash
includes build options); GUIDs stay stable across rebuilds, and the report
lists added/removed GUIDs so churn is visible in diffs.

Useful options (`build_cells` Dictionary): `settings`, `report_only`,
`force_rebuild`, `fail_on_warning`, `assign_missing_guids`,
`max_cell_nodes` (W3 threshold), `transformers` (`["instancing"]` for the
ISM cell transformer — 3D mesh groups, 2D sprite groups by texture),
`visibility_auto_range` (metres for the T3.6 pairing
helper), `layer_instances` (initial data-layer states).

**Overrides (FR-9):** to hand-edit one generated cell, copy it (or author a
new scene with a `WorldPartitionCellRoot` root carrying the same
`cell_key`/`partition`/`actor_guids`) into `<out>/overrides/` under the same
filename. The builder keeps it if key+GUIDs match and fails the build (E3)
if they don't; the registry then points at the override path. The dock's
**Drop stale overrides** repair removes override files whose cell no longer
exists in the registry.

## 4. Runtime wiring

`-registry` assignment: set `registry_path` on the world (loaded once,
synchronously, at startup) or assign the `WorldPartitionRegistry` resource
directly in the scene. `settings` likewise. Sources:

- `WorldPartitionSource`/`Source2D` nodes **under** the world auto-register.
  Follow a pawn/camera outside the tree via `follow_node_path`, or use the
  world's `auto_player_source` + `follow_node`.
- `target_state` = Loaded-only staging vs full activation; `radius = 0`
  means the partition range; box shape via `shape_kind`/`box_size`;
  `affected_partitions` + `include_mode` restrict partitions.
- Read `get_streaming_stats()` for live counters (cells by state, pending
  loads, concurrency watermark, instantiate totals, frame times).

Teleport staging: move a staging source to the destination, wait for
`is_streaming_completed(staging)`, then move the player (see
`worlds/demo_teleport`). Loading screens: show on `streaming_blocked`,
hide on `all_sources_completed` (see `worlds/demo_blocking`).

## 5. Data layers (Phase 2)

`WorldPartitionDataLayer` resources are assets: `id`, `kind`,
`load_filter` (Both/ClientOnly/ServerOnly), `parent` (hierarchy),
`debug_color`. The builder writes hierarchy, filters and initial states
into the registry (all Activated unless `layer_instances` overrides);
per-world runtime state lives in the world and is changed with
`set_data_layer_runtime_state(id, state)` — loaded cells flip
activate/deactivate **without reload**. Effective state =
min(own state, parent chain) per hierarchy-min rules, composed with the
spatial target by the world's logic operator (Or: any applicable layer
allows; And: all must). Cycles and conflicting redefinitions of the same
layer id are build errors.

`runtime_role` on the world (0 Client default, 1 Server) implements the
FR-21 hooks only — no replication: client-only partitions don't stream on
server worlds (pins included), and filtered layers impose no cap on the
other role.

## 6. Pinning and force-loading

`pin_cell(key, true)` holds a cell Activated regardless of sources;
unpinning lets hysteresis+dwell unload it. `force_load_cells_around(pos,
radius, target_state)` pins everything intersecting a sphere — the editor
region preview uses the same idea. Keys look like `Main:L0:2,0,-1`
(detail) or `Main:HLOD0:2,0,-1` (HLOD setup 0).

## 7. Deltas: spawned/destroyed actors (Phase 2)

Cells track runtime changes against the authored snapshot (instance ids +
relative paths + stamped `wp_guid`s on content roots).

- Leave a cell with uncaptured changes and unload is **refused** (one
  warning, cell held Loaded). Call `capture_cell_delta(key)` first, or set
  the world's `delta_gather` callable — it then auto-captures at unload.
- `delta_gather(cell_key) -> Dictionary` replaces the default harvest.
- On return, the default replay frees removed actors (by GUID first, then
  path) and respawns spawned ones as bare class+transform instances — with
  one warning per scripted/non-plain node. Set `delta_apply(cell_key,
  delta)` to own respawning entirely (default replay then applies removals
  only and hands you the full spawned list).
- `save_deltas_to_file(path)` / `load_deltas_from_file(path)` persist the
  whole store as one binary Variant under `user://` — sized by changes.
  The save *file format* beyond that is your game's.

Callable contract: hooks run on the main thread during streaming ticks;
don't free the world or its cells synchronously inside them.

## 8. HLOD authoring (Phase 3)

Per partition, `hlod_setups` is an ordered list; setup *k* defaults to
2^(k+1)× the detail grid (cell size and range). Each setup lists
`WorldPartitionHLODLayer`s: `id`, `type` (None/Instancing/Custom),
`proxy_scene` (Custom), `min_extent_filter` (Instancing). Assign layers to
markers via `hlod_layer`; `include_in_hlod = false` excludes an actor.

Generation: instancing layers collect eligible mesh instances per covered
detail cell (script/collision subtrees excluded) into spatially-partitioned
`MultiMeshInstance3D` groups — in 2D, eligible sprites into
`MultiMeshInstance2D` groups by texture, with the same exclusions and
`min_extent_filter`; custom layers instance the proxy scene at each covered
actor's anchor. Merged layers (3D only) instead merge each covered
actor's eligible meshes per detail cell and material into one simplified
static mesh (meshoptimizer, fixed build-time ratio), honoring
`hlod_material_override` when set; builds with merged layers write
`hlod_stats.csv` beside the registry and name it in the report as
`hlod_stats_path`. HLOD cells never collide in v1.

The scheduler mirror keeps HLOD cells warm (Loaded) while covered detail is
ready, activates them when no covered detail is ready and a source is in
setup range, cascades upper setups behind lower ones, and swaps per-detail
cover groups so staggered approaches never both-show or gap (see
`docs/architecture.md` for the exact rules and the known partial-coverage
trade-off during first approach).

**Visibility-range helper (optional):** builder option
`visibility_auto_range = 100.0` pairs same-parent `<name>` /
`<name>_proxy` GeometryInstance3D siblings: detail gets
`visibility_range_end = R`, proxy gets `visibility_range_begin = 0.8R`
(hysteresis band), and offset pairs anchor both to their common parent.
Co-located pairs intentionally get no `visibility_parent` (parenting to the
detail would inherit its end range and cull the proxy — probed windowed in
`worlds/demo_vis`).

## 9. Editor dock & bookmarks (Phase 4)

Enable the **World Partition** plugin. The right dock provides:

- region canvas (drag or numeric rect; XZ in 3D, XY in 2D) with cell grid
  (detail green, HLOD blue, disabled levels dimmed);
- **Preview region** — generated cells instantiate under an internal-mode
  preview root in the edited scene (never saved, cleared on rebuild);
- per-setup **HLOD toggles** filtering the preview;
- **bookmarks** — capture rect + editor camera (3D transform or 2D canvas
  centre/zoom) + enabled levels to `res://worlds/bookmarks/*.tres`,
  restore/delete from the list; last region per scene persists in the
  editor config;
- **validation panel** — last report as ERROR/WARN lines, plus safe repairs:
  *Repair GUIDs* (deterministic GUIDs stamped on the edited scene, marked
  unsaved — you save) and *Drop stale overrides*.

The authoring scene always remains the source of truth; preview cells are
never edited in place.

## 10. Export & patches

- The export validator plugin checks every `*_registry.res` under
  `res://worlds` at export (schema current, every cell scene present) and
  fails the export naming the file. Run the builder CLI in CI before
  exporting so a stale registry fails the pipeline with exit 1
  (`WorldPartitionBuilder.validate_registry(path)` does the same check
  programmatically).
- Generated files must be included in the export: commit cells/bootstrap/
  registry (they're deterministic) and make sure your preset includes
  `res://worlds/**` (the shipped demo preset uses `all_resources`).
- **PCK patches:** mount a pack in an autoload's `_init()` before any world
  scene loads:
  `ProjectSettings.load_resource_pack("user://demo_patch.zip", true)`.
  A zip (or `.pck`) containing a replacement cell at the same `res://` path
  wins over the shipped copy for threaded loads. See `worlds/demo_pck`
  (verified both patched and unpatched). The extension binary itself cannot
  be patched this way — engine-version bumps ship a new game build.

## 11. Troubleshooting

- **Cell never loads**: check `streaming_error` signals and
  `get_streaming_stats()` (`loading` count stuck ⇒ scene missing or load
  failed; `sync_cell_loads` must stay 0). Missing scene files are named in
  the error text.
- **Both detail and HLOD visible**: per-detail cover groups handle partial
  coverage; if you hand-authored HLOD scenes without `Cover_<detail>`
  groups, the cell-level swap still applies (whole-cell defer).
- **Everything unloads immediately / flaps at a boundary**: check
  `unload_dwell_seconds` and source poll interval; hysteresis is built in
  (¼ cell), so flapping usually means the source oscillates by more than
  that or two sources fight over opposite targets.
- **Registry schema refusal at startup**: the world refuses unknown
  `schema_version` values with one error — rebuild the registry with this
  version of the builder.
- **Headless CI build losses**: MultiMesh instance transforms are packed
  via the CPU buffer as well as the live API, so headless builder runs keep
  them (probed); if a generated scene ever shows props at origin, check the
  builder ran with this version.

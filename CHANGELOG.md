# Changelog

All notable changes to Godot World Partition are documented here.
Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/);
the project targets Godot 4.8 only and single-precision builds.

## [Unreleased]

### Post-1.0 — stabilization, 2D depth, merged HLOD

- HLOD swap stabilization (per-detail Cover groups) and a windowed
  AC-19 harness; threaded-load drain on world shutdown.
- 2D instancing: ISM cell transformer for sprites (per-texture
  `MultiMeshInstance2D` groups) and instancing HLOD generation in 2D.
- FR-34 merged HLOD (merge+simplify slice): `TYPE_MERGED` layers with
  vendored meshoptimizer — per-material static proxies per detail cell,
  `hlod_stats.csv` build stats. Single-atlas material bake deferred.

## [1.0.0] — 2026-12-15

First packaged release: Phases 1–4 of the implementation plan.

### Phase 1 — MVP streaming, both dimensions

- Resource layer: `WorldPartitionSettings`, `WorldPartitionPartition`
  (+ dimension/bounds helpers), `WorldPartitionHLODSetup`,
  `WorldPartitionHLODLayer`, `WorldPartitionDataLayer`,
  `WorldPartitionRegistry` (schema v1), `WorldPartitionCellDesc`.
- Scheduler core (`WPStreamerCore`): desired-set diff, priority scores,
  ¼-cell hysteresis, unload dwell, pins, data-layer cap — shared by the
  3D and 2D shells.
- Runtime: `WorldPartitionWorld`/`Source`/`CellRoot` and 2D twins with
  threaded cell loads (concurrency-capped), budgeted main-thread
  instantiation, Unloaded→Loading→Loaded→Activated transitions and
  authored-state capture/restore activation.
- Builder: authoring-scene inventory, stable GUIDs, E1/E2/E3 +
  W1/W3/W-2D1 validation, loose-grid assignment, cell/bootstrap packing,
  deterministic registry with incremental hash gate, FR-9 overrides,
  headless CLI with exit codes.
- Markers, region volumes, minimal editor dock, export validation
  (schema + cell presence by name), demo worlds for 3D and 2D.

### Phase 2 — Layers & activation polish

- Data-layer engine: hierarchy-min effective states, OR/AND operators,
  load filters + runtime roles (`runtime_role`), client-only partitions,
  layer-state load priority; registry gains optional
  `layer_hierarchy`/`layer_filters`.
- Block-on-slow batch activation with `streaming_blocked` signal and a
  loading-screen demo; pin/force-load APIs + teleport-staging demo.
- Delta interface: authored-snapshot harvest/apply on cell roots,
  `capture/get/apply_cell_delta`, `delta_gather`/`delta_apply` callables
  (callable owns respawn entirely), capture-before-unload refusal,
  binary delta persistence.

### Phase 3 — HLOD & transformers

- GUID-keyed delta identity (builder stamps `wp_guid`; harvest emits
  `removed_guids`).
- FR-10 ISM cell transformer (`WPInstanced_*` MultiMesh groups,
  transform-preserving, eligibility exclusions reported as W4).
- HLOD setups in builder + mirror scheduler: doubling grids, instancing
  generation (spatially partitioned MultiMesh, min-extent filter),
  custom proxy scenes (3D + 2D), warm-up and ordered swap, multi-level
  cascade. Seeded bench-world generator and the `demo_hlod` flyover.
- Opt-in visibility-range auto-config helper (`visibility_auto_range`).

### Phase 4 — Editor maturity

- Region dock: top-down canvas (XZ/XY), drag + numeric region rect,
  internal-mode preview root instantiating generated cells, per-setup
  HLOD toggles.
- `WorldPartitionBookmark` resources with camera capture/restore,
  bookmark list over `res://worlds/bookmarks/`, editor-persisted last
  region per scene.
- Validation panel: builder reports as ERROR/WARN lines, safe-subset
  repairs (deterministic GUID regeneration, stale-override cleanup).
- PCK patch demo: autoload loader mounting `user://demo_patch.zip`
  before streaming; patched cell verified end to end.

### Known limitations

- Windows x86_64 is the verified platform for 1.0; Linux/macOS/web/
  Android/iOS builds are CI-ready but unverified at release time.
- Double-precision builds are unsupported (recorded envelope decision).
- AC-19 swap hysteresis is verified at the property level; the
  camera-driven harness and AC-27d's live int16 fixture remain future
  work (see the implementation plan's Phase 3 notes).

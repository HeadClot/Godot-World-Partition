# Architecture

How Godot World Partition is put together, and why. For the normative API
see the in-editor class reference (`doc_classes/` in the repo root, rendered
by Help → Search). For the original design rationale see the spec package
(`04-architecture.md`, `10-2d-design-amendment.md`); this file describes the
*implemented* system.

## Shape

Source layout: `src/world_partition/core/` holds the shared scheduler,
resources and builder; `src/world_partition/3d/` and
`src/world_partition/2d/` hold the dimension shells (world, source, cell
root, marker, region volume). `src/register_types.cpp` registers everything;
`src/live_object.hpp` is the shared safe-object helper.

C++ core owns scheduling, registry and state; `PackedScene` cells are the
payload; GDScript-friendly Resources/nodes are the surface. One
dimension-agnostic scheduler core (`src/world_partition/core/wp_streamer_core.{hpp,cpp}`) serves
both shells — `WorldPartitionWorld` (3D) and `WorldPartitionWorld2D` (2D) —
parameterised by partition info (dimension, cell size, loading range, origin,
priority, client-only flag, block-on-slow flag). 2D reuses the same grid math
with XY and `coord.z == 0`.

## Scene trees

**Authoring** (what designers edit): a world root carrying
`WorldPartitionSettings`, always-loaded content (lights, systems, spawns),
`WorldPartitionMarker`/`Marker2D` wrappers (first child subtree = streamed
content; markers never nest), and editor-only `WorldPartitionRegionVolume`s.
Everything not under a marker is bootstrap content.

**Runtime** (what ships): `WorldPartitionWorld` loads the generated registry,
instantiates the bootstrap scene as a `Bootstrap` child, and streams cells
under `WorldPartitionCellRoot`/`CellRoot2D` roots directly inside it.
Generated cell scenes contain the authored content subtrees directly under
the cell root — markers are stripped by the builder.

## Scheduler (`WPStreamerCore`)

Cell state lives only in the core. Per cell record: state
(Unloaded/Loading/Loaded/Activated), desired target, distance/score,
undesired-since timestamp, block-on-slow flag + best source index, and for
HLOD records `is_hlod`/`hlod_setup_index`.

Each tick the world does, in order:

1. **Sample sources** (explicit `WorldPartitionSource` nodes registered from
   `_enter_tree`, plus the optional auto player source following
   `follow_node`) at most every `source_poll_interval`, then
   `core.update_desired()`:
   - detail pass — a cell is wanted if a source's volume (sphere radius or
     partition `loading_range`, box sources test their expanded box) reaches
     the cell bounds, with **hysteresis**: once wanted, the threshold grows
     by ¼ cell so boundary oscillation doesn't flap activation;
   - the best source (priority, then distance) sets target state and score.
     Score = source priority·10⁶ + partition priority·10³ + layer cap·500 −
     distance. Pins (`pin_cell`, `force_load_cells_around`) override.
   - **Data-layer cap**: effective target = min(spatial target, layer cap).
     Layer cap uses effective layer states (hierarchy-min over parents,
     cycle-safe), OR (any applicable layer allows) or AND (all must), and
     skips layers whose load filter doesn't match the world's
     `runtime_role` (0 client default, 1 server). Client-only partitions are
     absent entirely on server worlds, pins included.
   - **HLOD mirror pass** (Phase 3): an HLOD record warms to Loaded while
     covered detail is ready-and-wanted, Activates when in setup range and
     not fully covered, and defers to lower setups in a cascade. Coverage
     is geometric overlap of bounds (plane-aware per dimension).
2. **Abandon** loads whose desire dropped (threaded request left to finish
   harmlessly; `load_threaded_get` is never called early — the harness
   counters prove it).
3. **Start loads** up to `max_concurrent_loads`, best score first. Missing
   scenes emit `streaming_error` once and cool down 5 s instead of hot-looping.
4. **Poll loads**: on `THREAD_LOAD_LOADED`, fetch the scene and instantiate
   inside the frame budget (at least one cell per frame always progresses).
   Delta replay for a stored cell delta happens right after instantiation,
   before Loaded/Activated application.
5. **Activate** Loaded cells whose target is Activated — except
   block-on-slow batches (below).
6. **Deactivate/unload**: Activated→Loaded when the target drops, then
   Loaded→Unloaded (root freed) after `unload_dwell_seconds` outside the
   hysteresis range. HLOD deactivation rechecks covered-detail state live
   so detail and its HLOD never render in the same frame. Unload of a cell
   with uncaptured runtime changes is **refused** (one warning, held Loaded).
7. **Sync HLOD cover groups** (below), then completion tracking
   (`all_sources_completed` per partition on the incomplete→complete edge).

### Block-on-slow batching (FR-16)

When the best source (or the partition) has `block_on_slow_streaming`, that
source's whole desired set is held in Loaded until every desired cell is
Loaded, then activates as a batch. `streaming_blocked(partition)` fires when
the hold engages; `is_streaming_completed(source)` is the loading-screen gate.
Cells never block input or physics — only activation waits.

### HLOD mirror + per-detail groups (Phase 3/4 stabilization)

HLOD setups double the grid per level (overridable). An HLOD cell's desired
state is computed by the mirror pass (above). Inside each generated HLOD
scene, proxies are grouped under `Cover_<detail_key>` subtrees (one per
covered detail cell); the world syncs group visibility every tick — a group
is hidden exactly while its detail cell is Activated. That makes both
invariants hold during staggered approach: never both-visible for a
sub-region, never neither (the HLOD root stays Activated with the
not-yet-covered groups visible).

Swap ordering inside a tick is load-bearing: activate pass runs before the
deactivate pass, and the deactivate pass rechecks covered-detail **state**
(not the tick-start desired snapshot) via
`core.is_covered_by_activated_detail()`, so a detail that activated this
tick replaces its HLOD in the same tick — no rendered frame shows both or
neither for that sub-region.

### Activation semantics (capture/restore)

At instantiation the cell root captures authored state per descendant:
collision-shape `disabled`, area `monitoring`/`monitorable`, navigation
`enabled`, and (2D) `TileMapLayer.enabled`, plus the root's own
visible/process_mode. **Loaded** = root invisible + `PROCESS_MODE_DISABLED`,
shapes/areas deferred off, nav off, tilemaps disabled. **Activated** =
captured values restored exactly (deferred writes land next physics frame),
so authored-off content stays off. Runtime-spawned descendants keep their own
values; they are found by the delta harvest (below) via the authored-id
snapshot taken at capture.

## Builder (`WorldPartitionBuilder`)

One pipeline for editor, headless CLI (`addons/world_partition/cli/build_cells.gd`,
exit 0/1/2) and tests. It never packs the live edited scene: it loads the
authoring `PackedScene`, instantiates off-tree, and works on that copy.

1. **Inventory** — markers (GUID validation: missing → E2 unless
   `assign_missing_guids`, duplicates → E2, nested/empty → E2, unknown or
   dimension-mismatched partition → E2), data-layer definitions (parent
   chains registered with conflict + cycle guards).
2. **Bounds** — 3D: union of `VisualInstance3D` AABBs and collision-shape
   extents transformed to authoring-root space, `bounds_override` wins,
   point fallback. 2D: TileMapLayer used-rect corners (E-2D1 beyond int16),
   shapes, sprite rects, polygons, nav bounds; point fallback + W-2D1.
3. **Cross-cell references (E1)** — signal connections crossing a
   content-owner boundary (cell ↔ cell, cell ↔ bootstrap).
4. **Assignment** — loose hierarchical rule: lowest level whose cell size
   ≥ largest bounds dimension; cell = the one containing the bounds centre.
   Spill > ¼ cell past the assigned cell warns W1; oversized subtrees warn W3.
5. **Split** — per cell: fresh `CellRoot`/`CellRoot2D`, duplicated content
   with authoring-root transforms preserved and owners reset to the pack
   root, marker GUID stamped as `wp_guid` metadata on each content root,
   optional ISM transformer + visibility helper, `PackedScene.pack()`,
   self-check re-instantiation, `ResourceSaver.save()` to `cells/`.
   Bootstrap (unmarked content + `spatially_loaded=false` markers) packs the
   same way. Region volumes are stripped everywhere.
6. **HLOD generation** — per setup: eligible actors (spatially loaded,
   `include_in_hlod`, matching layer id) contribute instances (instancing
   type: 3D mesh instances grouped by mesh+material, 2D eligible sprites
   grouped by texture; spatially partitioned per HLOD cell with per-detail
   `Cover_<detail>` subgroups, `min_extent_filter` applied; merged type:
   eligible 3D meshes merged per detail cell and material and simplified
   with vendored meshoptimizer into static proxies) or proxy instances
   (custom type). Merged builds also emit `hlod_stats.csv`
   (verts/tris in→out per detail cell and material).
   HLOD scenes land in `hlod/`, descriptors join the registry with
   `is_hlod`/setup index/range, and detail descriptors get per-setup
   `hlod_scene_paths`.
7. **Registry** — sorted deterministically; `build_hash` covers cell keys +
   content hashes + GUIDs (no timestamps anywhere in generated files).
   Per-cell content hash gates incremental rebuilds (unchanged cells are not
   rewritten; build options such as the transformer are part of the hash).
   FR-9 hand-authored overrides under `overrides/` are validated (cell key +
   GUID set must match) and kept; validation errors abort before any file
   is written.
8. **Transformers** — `instancing` (FR-10): maximal eligible subtrees below
   content roots (no script, collision, signals, or GUID stamps anywhere in
   the subtree; never descend into a disqualified subtree) collapse into
   per-(mesh, material) `WPInstanced_*` MultiMesh nodes with transforms
   preserved exactly. The 2D twin groups eligible `Sprite2D`s by texture
   into `MultiMeshInstance2D` nodes: flips fold into the basis, centring
   and offsets into the origin, the sprite's own modulate into a trailing
   per-instance color; framed/region-cropped sprites, explicit texture
   filters and tinted ancestor chains stay as nodes. MultiMesh data is
   written through both the instance setters and a manual `set_buffer`
   (probed layouts, 12 floats/3D instance, 8+4/2D): headless dummy
   RenderingServer drops the former, and generated scenes must round-trip
   when built by the headless CLI.

## Registry format

Binary `.res` (`WorldPartitionRegistry`, `schema_version` 1): bootstrap
scene path, flat cells array (detail + HLOD descriptors — key, partition,
level, coord, content-bounds AABB, scene path, per-setup HLOD paths, layer
ids, actor GUIDs, estimated cost, content hash, optional HLOD fields),
layer instance states, layer hierarchy (id → parent id), layer filters,
world AABB, build hash. Optional Phase 2/3 fields keep old registries
loadable; the world refuses unknown schema versions with one error.
4096-cell registries save/load in ~0.1–0.2 s (spike S2).

## Delta interface (FR-32/33)

The world owns a delta store keyed by cell key. Default harvest compares
the live subtree with the capture-time authored snapshot (by instance id
and relative path, plus `wp_guid` → path for stamped content roots):

- `removed_guids` — stamped actors destroyed wholesale (path entries under
  them are suppressed);
- `removed` — other authored descendants destroyed/reparented away;
- `spawned` — runtime-added descendants with `{path, class, has_script,
  pos, rot, scale}` (local transform).

Replay at next instantiation: GUID removals first (find by meta, free),
then path removals, then respawns — **unless** a `delta_apply` callable is
set, in which case replay is removals-only and the callable owns respawning
entirely from the same delta dictionary. Without a callable, spawned nodes
respawn bare (class + transform only) with one warning per scripted or
non-plain node. `delta_gather` replaces the harvest (must return a
Dictionary) and auto-captures at unload attempt; otherwise unload of a
changed cell is refused (one warning, held Loaded) until
`capture_cell_delta()` is called. `save/load_deltas_to_file` persist the
whole store as one binary Variant — sized by changes, not world size.

## Threading contract

- **Main thread**: everything structural — instantiate, add_child,
  activate/deactivate, signals, scheduler, callable hooks.
- **ResourceLoader threads**: cell/HLOD scene loads only; we poll.
  `load_threaded_get` is called solely in the LOADED state.
- **Builder generation**: synchronous main-thread packing from off-tree
  copies (headless CI uses the same path).

Callables and signal handlers run on the main thread during streaming ticks
and must not free the world or its cells synchronously (defer structural
changes) — the same rule as for signals.

## Editor architecture (Phase 4)

The dock (`addons/world_partition/plugin.gd`, GDScript) follows ADR-3: the
authoring scene stays the source of truth; generated cells are preview-only.
Region preview instantiates intersecting generated scenes under an
**internal-mode** root (`WPPreviewRoot`, `INTERNAL_MODE_BACK`): not saved,
not selectable, cleared on rebuild/scene change/plugin exit. Bookmarks are
`WorldPartitionBookmark` resources under `res://worlds/bookmarks/`; the last
region per scene persists in the editor config dir. The export validator
(`wp_export_plugin.gd`) checks every `*_registry.res` under `res://worlds`
at export: Godot 4.8's plugin API cannot abort an export (probed), so it
names every problem, skips all files, removes the target at `_export_end`
(platform embed fails the export), and `quit(1)`s CLI exports — tamper runs
exit 1 naming the missing file; the same check is available headless via
`WorldPartitionBuilder.validate_registry()`.

## Known limitations (documented, not hidden)

- Cell-granularity HLOD swap: during staggered approach, a sub-region whose
  detail cell is not yet wanted can lack proxies while a neighbouring
  covered detail is active (per-detail groups bound the window; per-actor
  swap is a post-1.0 refinement).
- AC-27d's int16 fixture can't survive PackedScene loading (the loader
  mangles out-of-range tile coords before the builder sees them); the
  builder E-2D1 check itself is implemented.
- Windows x86_64 is the verified platform at 1.0; Linux/macOS/web/Android/
  iOS builds run through CI (`.github/workflows/`) but were unverified at
  release time.

# Tests

Every file under `tests/` is a GUT suite extending `ExtensionTest`
(`tests/common/extension_test.gd`). `python setup.py test` (or
`python tools/run_tests.py`) runs each file in its own headless Godot process
and fails it on a failed assert, an unclaimed error or warning, a new orphan
node, a leak in Godot's exit report or a script error. `tests_meta/` holds the
canaries `python setup.py self-test` uses to prove the harness still catches
all of that; they never run in the normal suite.

Every suite is listed here (the test lint fails otherwise), with the contract
it pins:

- `test_item_data.gd` — ItemData: defaults, every property round trips (ClassDB sweep), a negative price is refused with one exact error and keeps the old value, the price hint never offers what the setter refuses, object arguments are read by id (a freed node is refused, never dereferenced; arrays skip freed nodes), the 10k-number helper stays in range and warns once on an inverted range.
- `test_world_partition_settings.gd` — WorldPartitionSettings: defaults, every property round trips, a negative speed is refused with one exact error and keeps the old value (a plain Resource/Object).
- `test_world_partition_data_layer.gd` — WorldPartitionDataLayer: defaults, every property round trips, a negative speed is refused with one exact error and keeps the old value (a plain Resource/Object).
- `test_world_partition_hlod_layer.gd` — WorldPartitionHLODLayer: defaults, every property round trips, a negative speed is refused with one exact error and keeps the old value (a plain Resource/Object).
- `test_world_partition_hlod_setup.gd` — WorldPartitionHLODSetup: defaults, every property round trips, a negative speed is refused with one exact error and keeps the old value (a plain Resource/Object).
- `test_world_partition_partition.gd` — WorldPartitionPartition: defaults, every property round trips, a negative speed is refused with one exact error and keeps the old value (a plain Resource/Object).
- `test_world_partition_cell_desc.gd` — WorldPartitionCellDesc: defaults, every property round trips, a negative speed is refused with one exact error and keeps the old value (a plain Resource/Object).
- `test_world_partition_registry.gd` — WorldPartitionRegistry: defaults, every property round trips, a negative speed is refused with one exact error and keeps the old value (a plain Resource/Object).
- `test_world_partition_world.gd` — WorldPartitionWorld: defaults, round trips, mode refusal, no-registry/stale-schema startup refusals, data-layer runtime state + signal, stats keys, freed-source refusal, 4.8 compatibility minimum (AC-21 manifest half).
- `test_world_partition_world2d.gd` — WorldPartitionWorld2D: 2D twin defaults, round trips, mode refusal, startup refusal.
- `test_world_partition_source.gd` / `test_world_partition_source2d.gd` — sources: defaults, round trips, validated setters, follow-node sampling (XY for 2D).
- `test_world_partition_cell_root.gd` / `test_world_partition_cell_root2d.gd` — cell roots: level refusal; capture/restore keeps authored-off shapes/areas/TileMapLayers off through Loaded<->Activated.
- `test_world_partition_marker.gd` / `test_world_partition_marker2d.gd` — markers: defaults, round trips, data_layers null refusal.
- `test_world_partition_region_volume.gd` / `test_world_partition_region_volume2d.gd` — region volumes: defaults, round trips, size refusal.
- `test_world_partition_builder.gd` — builder acceptance: AC-1 3x3 assignments, AC-2 E1/E2 catalogue, AC-3 GUID stability/diff, AC-4 deterministic hash, AC-6 overrides, W1/W-2D1, registry export validation.
- `test_world_partition_streaming.gd` — 3D streaming acceptance: AC-8 transition cycle, AC-9 concurrency cap, AC-10 teleport staging, AC-12 hysteresis, AC-14 signals, AC-5 region preview.
- `test_world_partition_streaming_2d.gd` — 2D streaming acceptance: AC-27a crossing ≥3 cells, AC-27e teleport staging.
- `test_world_partition_data_layers.gd` — Phase 2 data-layer engine: AC-13 OR/flip-without-reload, hierarchy-min, AND operator; AC-16 load filters + client-only partitions by role; layer priority.
- `test_world_partition_blocking.gd` — Phase 2: AC-11 block-on-slow batch activation (source + partition), AC-15 pin/unpin, force-load to Loaded.
- `test_world_partition_delta.gd` — Phase 2 delta interface: AC-25 unload refusal until capture, AC-24 destroy/spawn persistence across unload-return, binary save/load, gather/apply callables.
- `test_world_partition_hlod.gd` — Phase 3 HLOD scheduler mirror: AC-18 far/near swap with never-both-visible, AC-20 warm-up no-neither-frame.
- `test_world_partition_region.gd` — Phase 4 T4.1 region helpers: canvas mapping round-trips + rect signal, preview meta plane mapping/filtering.
- `test_world_partition_validation.gd` — Phase 4 T4.3 validation helpers: report formatting, GUID repair determinism, stale override cleanup.
- `test_world_partition_soak.gd` — Phase 5 seeded soak (AC-26 subset): deterministic ops with per-step invariants, concurrency/budget caps, orphan baseline.
- `test_world_partition_bookmark.gd` — WorldPartitionBookmark: defaults, round trips, validated setters.

extends ExtensionTest
## WorldPartitionWorld: defaults, property round trips, mode validation,
## runtime startup refusals (no registry, stale schema), the data-layer
## runtime-state API and the stats dictionary shape.


func test_defaults() -> void:
	var it: WorldPartitionWorld = WorldPartitionWorld.new()
	assert_eq(it.mode, WorldPartitionWorld.MODE_AUTO)
	assert_eq(WorldPartitionWorld.MODE_AUTO, 0)
	assert_eq(WorldPartitionWorld.MODE_AUTHORING, 1)
	assert_eq(WorldPartitionWorld.MODE_RUNTIME, 2)
	assert_eq(it.auto_player_source, true)
	assert_eq(it.follow_node, NodePath(""))
	assert_eq(it.registry_path, "")
	assert_true(it.settings == null)
	assert_true(it.registry == null)
	assert_eq(it.get_cell_state(&"Main:L0:0,0,0"), WorldPartitionWorld.CELL_UNLOADED)
	it.mode = WorldPartitionWorld.MODE_AUTHORING
	add(it)


func test_every_property_round_trips() -> void:
	var it: WorldPartitionWorld = WorldPartitionWorld.new()
	it.mode = WorldPartitionWorld.MODE_AUTHORING
	add(it)
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	var overrides := {"mode": WorldPartitionWorld.MODE_RUNTIME, "runtime_role": 1}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionWorld", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		var value = overrides.get(prop.name, samples[prop.type])
		it.set(prop.name, value)
		assert_eq(it.get(prop.name), value, "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_mode_out_of_range_is_refused() -> void:
	var it: WorldPartitionWorld = WorldPartitionWorld.new()
	it.mode = 9
	expect_error_sequence(["WorldPartitionWorld: mode must be 0 (Auto), 1 (Authoring) or 2 (Runtime), keeping the old value."])
	assert_eq(it.mode, WorldPartitionWorld.MODE_AUTO)
	it.mode = WorldPartitionWorld.MODE_AUTHORING
	add(it)


func test_runtime_without_registry_refuses_once() -> void:
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	add(world)
	expect_error_sequence(["WorldPartitionWorld: no registry assigned, streaming is disabled."])
	assert_eq(world.get_streaming_stats()["cells_total"], 0)


func test_stale_schema_registry_refuses_to_start() -> void:
	var registry := WorldPartitionRegistry.new()
	registry.schema_version = 99
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	world.registry = registry
	add(world)
	expect_error_sequence(["WorldPartitionWorld: registry schema_version 99 does not match supported schema_version 1, streaming is disabled."])


func test_data_layer_runtime_state_and_signal() -> void:
	var registry := WorldPartitionRegistry.new()
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	world.registry = registry
	add(world)
	var seen: Array = []
	world.data_layer_state_changed.connect(func(layer_id: StringName, old_state: int, new_state: int) -> void:
		seen.append([layer_id, old_state, new_state])
	)
	assert_eq(world.set_data_layer_runtime_state(&"holiday", 5), false)
	expect_error_sequence(["WorldPartitionWorld: data layer state must be 0 (Unloaded), 1 (Loaded) or 2 (Activated), keeping the old value."])
	assert_eq(world.set_data_layer_runtime_state(&"holiday", 1), true)
	assert_eq(seen.size(), 1)
	assert_eq(seen[0], [&"holiday", 2, 1])
	assert_eq(world.get_data_layer_runtime_state(&"holiday"), 1)
	assert_eq(world.get_data_layer_effective_state(&"holiday"), 1)
	assert_eq(world.set_data_layer_runtime_state(&"holiday", 1), false, "unchanged state does not re-emit")


func test_stats_keys_present_on_empty_world() -> void:
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	world.registry = WorldPartitionRegistry.new()
	add(world)
	var stats: Dictionary = world.get_streaming_stats()
	for key in ["unloaded", "loading", "loaded", "activated", "pending_loads", "partitions", "active_sources", "max_concurrent_loads", "max_concurrent_seen", "sync_cell_loads", "threaded_get_violations", "instantiate_count", "total_instantiate_ms", "last_frame_ms", "frame_budget_ms", "cells_total"]:
		assert_true(stats.has(key), "stats has %s" % key)
	assert_eq(stats["sync_cell_loads"], 0)
	assert_eq(stats["threaded_get_violations"], 0)


func test_is_streaming_completed_with_freed_source_refuses() -> void:
	var registry := WorldPartitionRegistry.new()
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	world.registry = registry
	add(world)
	var source: WorldPartitionSource = WorldPartitionSource.new()
	var held: Variant = source
	source.free()
	assert_eq(world.is_streaming_completed(held), false)
	expect_error_sequence(["WorldPartitionWorld: is_streaming_completed source must be a live WorldPartitionSource."])


func test_compatibility_minimum_is_4_8() -> void:
	var path := "res://addons/godot_world_partition/godot_world_partition.gdextension"
	assert_true(ResourceLoader.exists(path), "manifest ships in the addon")
	var text := FileAccess.get_file_as_string(path)
	assert_true(text.contains('compatibility_minimum = "4.8"'), "manifest refuses older editors (AC-21 manifest half)")

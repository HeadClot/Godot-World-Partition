extends ExtensionTest
## Phase 5 seeded soak (T5.1, AC-26 subset): deterministic random
## operations (move source, toggle layers, pin/unpin, capture delta)
## over a 3x3 world with per-step invariants — counts add up, loads
## stay threaded and under the concurrency cap, no streaming hitch
## frame, and orphan nodes return to baseline after unload cycles.
## The seed is printed by every assert message on failure.


func _cell_scene(path: String, key: StringName) -> void:
	var root: WorldPartitionCellRoot = WorldPartitionCellRoot.new()
	root.name = "CellRoot"
	root.cell_key = key
	root.partition = &"Main"
	var content := Node3D.new()
	content.name = "Content"
	root.add_child(content)
	content.owner = root
	var scene := PackedScene.new()
	assert_eq(scene.pack(root), OK, "pack %s" % key)
	assert_eq(ResourceSaver.save(scene, path), OK, "save %s" % key)
	root.free()


func _wait_until(world: WorldPartitionWorld, predicate: Callable, label: String) -> void:
	var deadline := Time.get_ticks_msec() + 30000
	while Time.get_ticks_msec() < deadline:
		if predicate.call():
			return
		await idle(1)
	assert_true(bool(predicate.call()), "settled: %s (seed 20261215)" % label)


func test_seeded_soak_invariants_and_orphan_baseline() -> void:
	var rng := RandomNumberGenerator.new()
	rng.seed = 20261215
	var settings := WorldPartitionSettings.new()
	var part := WorldPartitionPartition.new()
	part.name = &"Main"
	part.dimension = WorldPartitionPartition.DIM_3D
	part.cell_size = 128.0
	part.loading_range = 192.0
	part.is_2d = true
	var parts: Array[WorldPartitionPartition] = [part]
	settings.partitions = parts
	settings.max_concurrent_loads = 3
	settings.source_poll_interval = 0.01
	settings.unload_dwell_seconds = 0.05
	var cells: Array[WorldPartitionCellDesc] = []
	var keys: Array[StringName] = []
	for gx in [-1, 0, 1]:
		for gz in [-1, 0, 1]:
			var key := &"Main:L0:%d,0,%d" % [gx, gz]
			var path := "user://wp_soak_%d_%d.tscn" % [gx, gz]
			_cell_scene(path, key)
			var desc := WorldPartitionCellDesc.new()
			desc.key = key
			desc.partition = &"Main"
			desc.coord = Vector3i(gx, 0, gz)
			desc.aabb = AABB(Vector3(gx * 128, -16, gz * 128), Vector3(128, 32, 128))
			desc.scene_path = path
			desc.layer_ids = PackedStringArray(["l0" if (gx + gz) % 2 == 0 else "l1"])
			cells.append(desc)
			keys.append(key)
	var registry := WorldPartitionRegistry.new()
	registry.cells = cells
	registry.layer_instances = {&"l0": 2, &"l1": 2}
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	world.settings = settings
	world.registry = registry
	add(world)
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = Vector3(64, 0, 64)
	await _wait_until(world, func() -> bool: return world.is_cell_activated(&"Main:L0:0,0,0"), "initial centre activation")
	var orphan_baseline := int(Performance.get_monitor(Performance.OBJECT_ORPHAN_NODE_COUNT))
	for cycle in 3:
		for step in 60:
			var action := rng.randi_range(0, 9)
			match action:
				0, 1, 2, 3, 4, 5:
					var gx := rng.randi_range(-1, 1)
					var gz := rng.randi_range(-1, 1)
					source.global_position = Vector3(gx * 128 + 64 + rng.randf_range(-40.0, 40.0), 0, gz * 128 + 64 + rng.randf_range(-40.0, 40.0))
				6:
					source.global_position = Vector3(rng.randf_range(-900.0, 900.0), 0, rng.randf_range(-900.0, 900.0))
				7:
					world.set_data_layer_runtime_state(&"l0" if rng.randi_range(0, 1) == 0 else &"l1", rng.randi_range(0, 2))
				8:
					var key: StringName = keys[rng.randi_range(0, keys.size() - 1)]
					world.pin_cell(key, rng.randi_range(0, 1) == 0)
				9:
					world.capture_cell_delta(keys[rng.randi_range(0, keys.size() - 1)])
			await idle(3)
			var stats: Dictionary = world.get_streaming_stats()
			var total := int(stats["unloaded"]) + int(stats["loading"]) + int(stats["loaded"]) + int(stats["activated"])
			assert_eq(total, 9, "counts add up at cycle %d step %d" % [cycle, step])
			assert_eq(stats["sync_cell_loads"], 0, "threaded only (cycle %d step %d)" % [cycle, step])
			assert_eq(stats["threaded_get_violations"], 0, "no early threaded_get (cycle %d step %d)" % [cycle, step])
			assert_true(int(stats["max_concurrent_seen"]) <= 3, "concurrency cap held (cycle %d step %d)" % [cycle, step])
			assert_true(float(stats["max_frame_ms"]) < 33.0, "no streaming hitch frame (cycle %d step %d, max=%s ms)" % [cycle, step, str(stats["max_frame_ms"])])
		# Settle: centre active, then everything away and unloaded.
		world.set_data_layer_runtime_state(&"l0", 2)
		world.set_data_layer_runtime_state(&"l1", 2)
		for key in keys:
			world.pin_cell(key, false)
		source.global_position = Vector3(64, 0, 64)
		await _wait_until(world, func() -> bool: return world.is_cell_activated(&"Main:L0:0,0,0"), "centre after cycle %d" % cycle)
		source.global_position = Vector3(-5000, 0, -5000)
		await _wait_until(world, func() -> bool: return int(world.get_streaming_stats()["activated"]) == 0 and int(world.get_streaming_stats()["loading"]) == 0, "all unloaded after cycle %d" % cycle)
		await idle(10)
		var orphans := int(Performance.get_monitor(Performance.OBJECT_ORPHAN_NODE_COUNT))
		assert_true(orphans <= orphan_baseline + 2, "orphans back to baseline after cycle %d (baseline=%d now=%d)" % [cycle, orphan_baseline, orphans])

extends ExtensionTest
## Headless acceptance for 3D streaming (AC-8, AC-9, AC-10, AC-12,
## AC-14 and the region-preview half of AC-5): hand-built registries
## and cell scenes drive a source across cells while signals, stats
## counters and state transitions are asserted.


func _cell_scene(path: String, key: StringName, with_shape: bool = true) -> void:
	var root: WorldPartitionCellRoot = WorldPartitionCellRoot.new()
	root.name = "CellRoot"
	root.cell_key = key
	root.partition = &"Main"
	var content := Node3D.new()
	content.name = "Content"
	if with_shape:
		var body := StaticBody3D.new()
		body.name = "Body"
		var shape := CollisionShape3D.new()
		shape.name = "Shape"
		var box := BoxShape3D.new()
		box.size = Vector3(8, 8, 8)
		shape.shape = box
		body.add_child(shape)
		content.add_child(body)
	root.add_child(content)
	for node in [content, content.get_child(0) if with_shape else null]:
		if node != null:
			node.owner = root
	if with_shape:
		content.get_child(0).get_child(0).owner = root
	var scene := PackedScene.new()
	assert_eq(scene.pack(root), OK, "pack %s" % key)
	assert_eq(ResourceSaver.save(scene, path), OK, "save %s" % key)
	root.free()


func _desc(key: StringName, coord: Vector3i, path: String) -> WorldPartitionCellDesc:
	var desc := WorldPartitionCellDesc.new()
	desc.key = key
	desc.partition = &"Main"
	desc.level = 0
	desc.coord = coord
	desc.aabb = AABB(Vector3(coord.x * 128, -16, coord.z * 128), Vector3(128, 32, 128))
	desc.scene_path = path
	return desc


func _settings(cell_size: float = 128.0, loading_range: float = 256.0, max_concurrent: int = 4) -> WorldPartitionSettings:
	var settings := WorldPartitionSettings.new()
	var part := WorldPartitionPartition.new()
	part.name = &"Main"
	part.dimension = WorldPartitionPartition.DIM_3D
	part.cell_size = cell_size
	part.loading_range = loading_range
	part.is_2d = true
	var parts: Array[WorldPartitionPartition] = [part]
	settings.partitions = parts
	settings.max_concurrent_loads = max_concurrent
	settings.source_poll_interval = 0.01
	settings.unload_dwell_seconds = 0.05
	settings.frame_budget_ms = 4.0
	return settings


func _world_with(cells: Array[WorldPartitionCellDesc], settings: WorldPartitionSettings) -> WorldPartitionWorld:
	var registry := WorldPartitionRegistry.new()
	var typed: Array[WorldPartitionCellDesc] = []
	typed.assign(cells)
	registry.cells = typed
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	world.settings = settings
	world.registry = registry
	return world


func _source_at(world: WorldPartitionWorld, pos: Vector3, target_state: int = 2) -> WorldPartitionSource:
	var source := WorldPartitionSource.new()
	source.target_state = target_state
	world.add_child(source)
	source.global_position = pos
	return source


func _wait_for(world: WorldPartitionWorld, key: StringName, state: int, max_frames: int = 900) -> bool:
	var deadline := Time.get_ticks_msec() + 30000
	while Time.get_ticks_msec() < deadline:
		if world.get_cell_state(key) == state:
			return true
		await idle(1)
	return world.get_cell_state(key) == state


func _three_cell_strip() -> Array[WorldPartitionCellDesc]:
	var cells: Array[WorldPartitionCellDesc] = []
	for gx in [0, 1, 2]:
		var path := "user://wp_stream_cell_%d.tscn" % gx
		_cell_scene(path, &"Main:L0:%d,0,0" % gx)
		cells.append(_desc(&"Main:L0:%d,0,0" % gx, Vector3i(gx, 0, 0), path))
	return cells


func test_ac8_full_transition_cycle_along_path() -> void:
	var world := _world_with(_three_cell_strip(), _settings(128.0, 128.0))
	add(world)
	var source := _source_at(world, Vector3(-500, 0, 64))
	var events: Array[String] = []
	world.cell_loading_started.connect(func(k: StringName) -> void: events.append("loading:" + String(k)))
	world.cell_loaded.connect(func(k: StringName) -> void: events.append("loaded:" + String(k)))
	world.cell_activated.connect(func(k: StringName) -> void: events.append("activated:" + String(k)))
	world.cell_deactivated.connect(func(k: StringName) -> void: events.append("deactivated:" + String(k)))
	world.cell_unloaded.connect(func(k: StringName) -> void: events.append("unloaded:" + String(k)))
	await idle(3)
	# Drive across the strip cell by cell.
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED), "cell 0 activates")
	source.global_position = Vector3(320, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:2,0,0", WorldPartitionWorld.CELL_ACTIVATED), "cell 2 activates")
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_UNLOADED), "cell 0 unloads behind")
	var cell0_events: Array[String] = []
	for event in events:
		if event.ends_with(":Main:L0:0,0,0"):
			cell0_events.append(event.split(":")[0])
	assert_eq(cell0_events, ["loading", "loaded", "activated", "deactivated", "unloaded"], "ordered transitions: %s" % str(cell0_events))
	var stats: Dictionary = world.get_streaming_stats()
	assert_eq(stats["sync_cell_loads"], 0, "cell loads are threaded, never synchronous")
	assert_eq(stats["threaded_get_violations"], 0, "threaded_get only after LOADED")
	assert_true(stats["instantiate_count"] >= 2)


func test_ac9_concurrency_cap_and_budget_stats() -> void:
	var cells: Array[WorldPartitionCellDesc] = []
	for gx in [-1, 0, 1]:
		for gz in [-1, 0, 1]:
			var path := "user://wp_stream_grid_%d_%d.tscn" % [gx, gz]
			_cell_scene(path, &"Main:L0:%d,0,%d" % [gx, gz])
			cells.append(_desc(&"Main:L0:%d,0,%d" % [gx, gz], Vector3i(gx, 0, gz), path))
	var world := _world_with(cells, _settings(128.0, 256.0, 2))
	add(world)
	_source_at(world, Vector3(64, 0, 64))
	assert_true(await _wait_for(world, &"Main:L0:1,0,1", WorldPartitionWorld.CELL_ACTIVATED), "burst destination activates")
	for i in 120:
		assert_true(world.get_streaming_stats()["max_concurrent_seen"] <= 2, "never above the concurrency cap")
		await idle(2)
	var stats: Dictionary = world.get_streaming_stats()
	assert_true(stats["max_concurrent_seen"] <= 2, "watermark %s" % str(stats["max_concurrent_seen"]))
	assert_true(stats["max_concurrent_seen"] >= 1)
	assert_true(stats["last_frame_ms"] < 33.0, "no streaming hitch frame")
	assert_eq(stats["sync_cell_loads"], 0)


func test_ac10_teleport_staging_then_origin_unloads() -> void:
	var world := _world_with(_three_cell_strip(), _settings(128.0, 128.0))
	add(world)
	var player_source := _source_at(world, Vector3(64, 0, 64))
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	# Stage a source at the destination, then gate the teleport on it.
	var staging := _source_at(world, Vector3(320, 0, 64))
	assert_false(world.is_streaming_completed(staging), "not complete before destination streams")
	assert_true(await _wait_for(world, &"Main:L0:2,0,0", WorldPartitionWorld.CELL_ACTIVATED), "destination activated by staging source")
	# Completion covers the staging source's whole desired set, whose
	# other cells may still be activating on threaded loads; wait for
	# the predicate itself. Frame budget first (ticks are frame-driven;
	# wall time alone starves under parallel CI load), wall as cap.
	var gate_deadline := Time.get_ticks_msec() + 120000
	var gate_frames := 0
	while not world.is_streaming_completed(staging) and gate_frames < 1800 and Time.get_ticks_msec() < gate_deadline:
		await idle(1)
		gate_frames += 1
	assert_true(world.is_streaming_completed(staging), "streaming completed gate opens")
	# Teleport: move the player source, disable the staging source,
	# origin cells must unload after the dwell.
	player_source.global_position = Vector3(320, 0, 64)
	staging.enabled = false
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_UNLOADED), "origin unloads within dwell")


func test_ac12_boundary_oscillation_does_not_cycle() -> void:
	var path := "user://wp_stream_hyst.tscn"
	_cell_scene(path, &"Main:L0:1,0,0")
	var world := _world_with([_desc(&"Main:L0:1,0,0", Vector3i(1, 0, 0), path)], _settings(128.0, 100.0))
	add(world)
	var source := _source_at(world, Vector3(38, 0, 64))
	var activations := [0]
	var deactivations := [0]
	world.cell_activated.connect(func(_k: StringName) -> void: activations[0] += 1)
	world.cell_deactivated.connect(func(_k: StringName) -> void: deactivations[0] += 1)
	assert_true(await _wait_for(world, &"Main:L0:1,0,0", WorldPartitionWorld.CELL_ACTIVATED), "initial activation inside range")
	# Oscillate +/-10m across the 100m loading boundary (distance to
	# the cell bounds toggles 90 <-> 110) for 10 simulated seconds.
	for step in 300:
		source.global_position = Vector3(18, 0, 64) if step % 10 < 5 else Vector3(38, 0, 64)
		await idle(2)
	assert_eq(activations[0], 1, "hysteresis holds: exactly one activation")
	assert_eq(deactivations[0], 0, "hysteresis holds: no deactivation cycle")
	assert_true(world.is_cell_activated(&"Main:L0:1,0,0"))


func test_ac14_all_signals_typed_payloads() -> void:
	var path := "user://wp_stream_signals.tscn"
	_cell_scene(path, &"Main:L0:0,0,0")
	var world := _world_with([_desc(&"Main:L0:0,0,0", Vector3i(0, 0, 0), path)], _settings())
	add(world)
	var seen: Dictionary = {}
	world.cell_loading_started.connect(func(k: StringName) -> void: seen["loading"] = k)
	world.cell_loaded.connect(func(k: StringName) -> void: seen["loaded"] = k)
	world.cell_activated.connect(func(k: StringName) -> void: seen["activated"] = k)
	world.cell_deactivated.connect(func(k: StringName) -> void: seen["deactivated"] = k)
	world.cell_unloaded.connect(func(k: StringName) -> void: seen["unloaded"] = k)
	var completed: Array = []
	world.all_sources_completed.connect(func(p: StringName) -> void: completed.append(p))
	var layer_seen: Array = []
	world.data_layer_state_changed.connect(func(layer_id: StringName, old_state: int, new_state: int) -> void: layer_seen.append([layer_id, old_state, new_state]))
	var source := _source_at(world, Vector3(64, 0, 64))
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	for key in ["loading", "loaded", "activated"]:
		assert_eq(seen[key], &"Main:L0:0,0,0", "signal %s payload" % key)
	# Completion on a clean world depends only on the good cell. (The
	# missing-scene case lives in its own test below; sharing one world
	# made completion race the error path on loaded runners.)
	var completed_deadline := Time.get_ticks_msec() + 120000
	var completed_frames := 0
	while not completed.has(&"Main") and completed_frames < 1800 and Time.get_ticks_msec() < completed_deadline:
		await idle(1)
		completed_frames += 1
	assert_true(completed.has(&"Main"), "all_sources_completed(partition) fired: %s" % str(completed))
	source.global_position = Vector3(-900, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_UNLOADED))
	assert_eq(seen["deactivated"], &"Main:L0:0,0,0")
	assert_eq(seen["unloaded"], &"Main:L0:0,0,0")
	assert_true(world.set_data_layer_runtime_state(&"holiday", 0))
	assert_eq(layer_seen.size(), 1)
	assert_eq(layer_seen[0], [&"holiday", 2, 0])


func test_ac14_missing_cell_scene_surfaces_streaming_error() -> void:
	var missing := _desc(&"Main:L0:5,0,0", Vector3i(5, 0, 0), "user://wp_stream_missing.tscn")
	var world := _world_with([missing], _settings())
	add(world)
	var errors_seen: Array = []
	world.streaming_error.connect(func(k: StringName, e: String) -> void: errors_seen.append([k, e]))
	# Pinned desire forces a load attempt; the missing scene surfaces
	# as streaming_error (desire cleared + cooldown), not a sync crash.
	world.pin_cell(&"Main:L0:5,0,0", true)
	var error_deadline := Time.get_ticks_msec() + 120000
	var error_frames := 0
	while errors_seen.is_empty() and error_frames < 1800 and Time.get_ticks_msec() < error_deadline:
		await idle(1)
		error_frames += 1
	assert_eq(errors_seen.size(), 1, "one streaming_error for the missing cell: %s" % str(errors_seen))
	assert_eq(errors_seen[0][0], &"Main:L0:5,0,0")
	assert_true(String(errors_seen[0][1]).contains("missing"), "error text names the problem")
	assert_eq(world.get_cell_state(&"Main:L0:5,0,0"), WorldPartitionWorld.CELL_UNLOADED, "failed cell stays unloaded")


func test_ac5_region_preview_loads_only_region_cells() -> void:
	var world := _world_with(_three_cell_strip(), _settings())
	add(world)
	world.auto_player_source = false
	world.force_load_cells_around(Vector3(64, 0, 64), 10.0, WorldPartitionWorld.STATE_ACTIVATED)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED), "region cell streams")
	for i in 30:
		await idle(1)
	assert_eq(world.get_cell_state(&"Main:L0:2,0,0"), WorldPartitionWorld.CELL_UNLOADED, "cells outside the region stay unloaded")
	var activated := world.get_activated_cell_keys()
	assert_true(activated.has("Main:L0:0,0,0"))
	assert_false(activated.has("Main:L0:2,0,0"))

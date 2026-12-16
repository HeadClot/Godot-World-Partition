extends ExtensionTest
## Phase 2 block-on-slow activation gating (FR-16, AC-11): with a
## block-on-slow source, no cell of its desired set activates until
## every desired cell is Loaded (no partial hole), streaming_blocked
## fires while held, and is_streaming_completed(source) gates the
## loading screen. Pin/force-load (FR-20, AC-15) is covered here too.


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


func _desc(key: StringName, coord: Vector3i, path: String) -> WorldPartitionCellDesc:
	var desc := WorldPartitionCellDesc.new()
	desc.key = key
	desc.partition = &"Main"
	desc.coord = coord
	desc.aabb = AABB(Vector3(coord.x * 128, -16, coord.z * 128), Vector3(128, 32, 128))
	desc.scene_path = path
	return desc


func _world(cells: Array, partition_block: bool = false) -> WorldPartitionWorld:
	var settings := WorldPartitionSettings.new()
	var part := WorldPartitionPartition.new()
	part.name = &"Main"
	part.dimension = WorldPartitionPartition.DIM_3D
	part.cell_size = 128.0
	part.loading_range = 128.0
	part.is_2d = true
	part.block_on_slow_streaming = partition_block
	var parts: Array[WorldPartitionPartition] = [part]
	settings.partitions = parts
	settings.max_concurrent_loads = 1
	settings.source_poll_interval = 0.01
	settings.unload_dwell_seconds = 0.05
	var registry := WorldPartitionRegistry.new()
	var typed: Array[WorldPartitionCellDesc] = []
	typed.assign(cells)
	registry.cells = typed
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	world.settings = settings
	world.registry = registry
	return world


func _wait_for(world: WorldPartitionWorld, key: StringName, state: int, max_frames: int = 1200) -> bool:
	# Threaded loads progress in wall-clock time; under parallel suite
	# load a frame-counted wait can expire before the load finishes,
	# so the real bound is a wall-clock deadline (frames are simulated).
	var deadline := Time.get_ticks_msec() + 30000
	while Time.get_ticks_msec() < deadline:
		if world.get_cell_state(key) == state:
			return true
		await idle(1)
	return world.get_cell_state(key) == state


func test_ac11_block_on_slow_source_batches_activation() -> void:
	var cells: Array = []
	for gx in [0, 1]:
		var path := "user://wp_block_cell_%d.tscn" % gx
		_cell_scene(path, &"Main:L0:%d,0,0" % gx)
		cells.append(_desc(&"Main:L0:%d,0,0" % gx, Vector3i(gx, 0, 0), path))
	var world := _world(cells)
	add(world)
	var source := WorldPartitionSource.new()
	source.block_on_slow_streaming = true
	world.add_child(source)
	source.global_position = Vector3(128, 0, 64)
	var events: Array[String] = []
	var blocked: Array[StringName] = []
	world.cell_loaded.connect(func(k: StringName) -> void: events.append("loaded:" + String(k)))
	world.cell_activated.connect(func(k: StringName) -> void: events.append("activated:" + String(k)))
	world.streaming_blocked.connect(func(p: StringName) -> void: blocked.append(p))
	assert_true(await _wait_for(world, &"Main:L0:1,0,0", WorldPartitionWorld.CELL_ACTIVATED), "batch eventually activates")
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	assert_true(blocked.has(&"Main"), "streaming_blocked fired while held: %s" % str(blocked))
	assert_true(world.is_streaming_completed(source), "gate opens after the batch")
	# Ordering: every desired cell's loaded event precedes the first activated.
	var last_loaded := -1
	var first_activated := -1
	for i in events.size():
		if events[i].begins_with("loaded:"):
			last_loaded = i
		if events[i].begins_with("activated:") and first_activated < 0:
			first_activated = i
	assert_true(first_activated > last_loaded, "no partial activation hole: events=%s" % str(events))


func test_ac11_partition_block_on_slow_also_batches() -> void:
	var path := "user://wp_block_part.tscn"
	_cell_scene(path, &"Main:L0:0,0,0")
	var world := _world([_desc(&"Main:L0:0,0,0", Vector3i.ZERO, path)], true)
	add(world)
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = Vector3(64, 0, 64)
	var blocked: Array[StringName] = []
	world.streaming_blocked.connect(func(p: StringName) -> void: blocked.append(p))
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	assert_true(blocked.has(&"Main"), "partition block-on-slow also holds and signals")


func test_ac15_pin_distant_cell_and_unpin_unloads() -> void:
	var cells: Array = []
	for gx in [0, 2]:
		var path := "user://wp_pin_cell_%d.tscn" % gx
		_cell_scene(path, &"Main:L0:%d,0,0" % gx)
		cells.append(_desc(&"Main:L0:%d,0,0" % gx, Vector3i(gx, 0, 0), path))
	var world := _world(cells)
	add(world)
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	world.pin_cell(&"Main:L0:2,0,0", true)
	assert_true(await _wait_for(world, &"Main:L0:2,0,0", WorldPartitionWorld.CELL_ACTIVATED), "pinned distant cell activates")
	source.global_position = Vector3(-900, 0, 64)
	for i in 150:
		await idle(1)
	assert_true(world.is_cell_activated(&"Main:L0:2,0,0"), "pinned cell stays while source is elsewhere")
	world.pin_cell(&"Main:L0:2,0,0", false)
	assert_true(await _wait_for(world, &"Main:L0:2,0,0", WorldPartitionWorld.CELL_UNLOADED), "unpin unloads after dwell")


func test_force_load_cells_around_loaded_target() -> void:
	var path := "user://wp_force_cell.tscn"
	_cell_scene(path, &"Main:L0:3,0,0")
	var world := _world([_desc(&"Main:L0:3,0,0", Vector3i(3, 0, 0), path)])
	add(world)
	world.auto_player_source = false
	world.force_load_cells_around(Vector3(448, 0, 64), 10.0, WorldPartitionWorld.STATE_LOADED)
	for i in 600:
		if world.get_cell_state(&"Main:L0:3,0,0") == WorldPartitionWorld.CELL_LOADED:
			break
		await idle(1)
	assert_eq(world.get_cell_state(&"Main:L0:3,0,0"), WorldPartitionWorld.CELL_LOADED, "force-loaded to Loaded, not Activated")
	for child in world.get_children():
		if child is WorldPartitionCellRoot and child.cell_key == &"Main:L0:3,0,0":
			assert_eq(child.visible, false, "Loaded root is hidden")

extends ExtensionTest
## Phase 2 data-layer engine (FR-18, FR-21): OR/AND composition with
## spatial streaming on already-loaded cells without reload (AC-13),
## hierarchy-min effective states, load filters + client-only
## partitions across client/server roles (AC-16), and layer-state
## priority in load order.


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


func _desc(key: StringName, coord: Vector3i, path: String, layers: PackedStringArray = PackedStringArray()) -> WorldPartitionCellDesc:
	var desc := WorldPartitionCellDesc.new()
	desc.key = key
	desc.partition = &"Main"
	desc.level = 0
	desc.coord = coord
	desc.aabb = AABB(Vector3(coord.x * 128, -16, coord.z * 128), Vector3(128, 32, 128))
	desc.scene_path = path
	desc.layer_ids = layers
	return desc


func _settings(logic_operator: int = 0, client_only: bool = false, max_concurrent: int = 4) -> WorldPartitionSettings:
	var settings := WorldPartitionSettings.new()
	var part := WorldPartitionPartition.new()
	part.name = &"Main"
	part.dimension = WorldPartitionPartition.DIM_3D
	part.cell_size = 128.0
	part.loading_range = 128.0
	part.is_2d = true
	part.client_only_visible = client_only
	var parts: Array[WorldPartitionPartition] = [part]
	settings.partitions = parts
	settings.logic_operator = logic_operator
	settings.max_concurrent_loads = max_concurrent
	settings.source_poll_interval = 0.01
	settings.unload_dwell_seconds = 0.05
	return settings


func _world(cells: Array, settings: WorldPartitionSettings, instances: Dictionary = {}, hierarchy: Dictionary = {}, filters: Dictionary = {}, role: int = 0) -> WorldPartitionWorld:
	var registry := WorldPartitionRegistry.new()
	var typed: Array[WorldPartitionCellDesc] = []
	typed.assign(cells)
	registry.cells = typed
	registry.layer_instances = instances
	if not hierarchy.is_empty():
		registry.layer_hierarchy = hierarchy
	if not filters.is_empty():
		registry.layer_filters = filters
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	world.settings = settings
	world.registry = registry
	world.runtime_role = role
	return world


func _source_at(world: WorldPartitionWorld, pos: Vector3) -> WorldPartitionSource:
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = pos
	return source


func _wait_for(world: WorldPartitionWorld, key: StringName, state: int, max_frames: int = 900) -> bool:
	# Threaded loads progress in wall-clock time; under parallel suite
	# load a frame-counted wait can expire before the load finishes,
	# so the real bound is a wall-clock deadline (frames are simulated).
	var deadline := Time.get_ticks_msec() + 30000
	while Time.get_ticks_msec() < deadline:
		if world.get_cell_state(key) == state:
			return true
		await idle(1)
	return world.get_cell_state(key) == state


func _cell_root(world: WorldPartitionWorld, key: StringName) -> WorldPartitionCellRoot:
	for child in world.get_children():
		if child is WorldPartitionCellRoot and child.cell_key == key:
			return child
	return null


func test_ac13_or_operator_flips_loaded_cells_without_reload() -> void:
	var path := "user://wp_layer_or.tscn"
	_cell_scene(path, &"Main:L0:0,0,0")
	var world := _world([_desc(&"Main:L0:0,0,0", Vector3i.ZERO, path, PackedStringArray(["holiday"]))], _settings(0), {&"holiday": 2})
	add(world)
	_source_at(world, Vector3(64, 0, 64))
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	assert_eq(world.get_streaming_stats()["instantiate_count"], 1)
	assert_true(world.set_data_layer_runtime_state(&"holiday", 1))
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_LOADED), "layer Loaded deactivates in place")
	var root := _cell_root(world, &"Main:L0:0,0,0")
	assert_true(root != null and not root.visible, "Loaded cell root hidden without reload")
	assert_eq(world.get_streaming_stats()["instantiate_count"], 1, "same instantiation, no reload")
	assert_true(world.set_data_layer_runtime_state(&"holiday", 2))
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED), "layer Activated reactivates in place")
	assert_eq(world.get_streaming_stats()["instantiate_count"], 1, "still the same instantiation")


func test_ac13_hierarchy_min_child_follows_parent() -> void:
	var path := "user://wp_layer_hier.tscn"
	_cell_scene(path, &"Main:L0:0,0,0")
	var world := _world(
		[_desc(&"Main:L0:0,0,0", Vector3i.ZERO, path, PackedStringArray(["child"]))],
		_settings(0),
		{&"child": 2, &"parent": 2},
		{&"child": &"parent"}
	)
	add(world)
	_source_at(world, Vector3(64, 0, 64))
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	assert_eq(world.get_data_layer_effective_state(&"child"), 2)
	world.set_data_layer_runtime_state(&"parent", 1)
	assert_eq(world.get_data_layer_effective_state(&"child"), 1, "hierarchy-min: child capped by parent")
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_LOADED), "child cell deactivates with parent cap")
	world.set_data_layer_runtime_state(&"parent", 2)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))


func test_ac13_and_operator_requires_every_layer() -> void:
	var path := "user://wp_layer_and.tscn"
	_cell_scene(path, &"Main:L0:0,0,0")
	var world := _world(
		[_desc(&"Main:L0:0,0,0", Vector3i.ZERO, path, PackedStringArray(["a", "b"]))],
		_settings(1),
		{&"a": 2, &"b": 2}
	)
	add(world)
	_source_at(world, Vector3(64, 0, 64))
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	world.set_data_layer_runtime_state(&"b", 1)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_LOADED), "AND: one Loaded layer caps the cell")
	world.set_data_layer_runtime_state(&"b", 2)
	world.set_data_layer_runtime_state(&"a", 1)
	for i in 30:
		await idle(1)
	assert_eq(world.get_cell_state(&"Main:L0:0,0,0"), WorldPartitionWorld.CELL_LOADED, "AND: a=Loaded still caps")
	world.set_data_layer_runtime_state(&"a", 2)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED), "AND: all Activated releases the cell")


func test_ac16_client_only_partition_absent_on_server() -> void:
	var path := "user://wp_layer_clientonly.tscn"
	_cell_scene(path, &"Main:L0:0,0,0")
	var cells := [_desc(&"Main:L0:0,0,0", Vector3i.ZERO, path)]
	var server := _world(cells, _settings(0, true), {}, {}, {}, 1)
	add(server)
	_source_at(server, Vector3(64, 0, 64))
	server.pin_cell(&"Main:L0:0,0,0", true)
	for i in 120:
		await idle(1)
	assert_eq(server.get_cell_state(&"Main:L0:0,0,0"), WorldPartitionWorld.CELL_UNLOADED, "client-only partition never streams on server role, pins included")
	var client := _world(cells, _settings(0, true), {}, {}, {}, 0)
	add(client)
	_source_at(client, Vector3(64, 0, 64))
	assert_true(await _wait_for(client, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED), "same partition streams on client role")


func test_ac16_layer_load_filters_by_role() -> void:
	var path := "user://wp_layer_filters.tscn"
	_cell_scene(path, &"Main:L0:0,0,0")
	var cells := [_desc(&"Main:L0:0,0,0", Vector3i.ZERO, path, PackedStringArray(["srv"])) ]
	# ServerOnly layer, state Unloaded: not applied on client.
	var client := _world(cells, _settings(), {&"srv": 0}, {}, {&"srv": 2}, 0)
	add(client)
	_source_at(client, Vector3(64, 0, 64))
	assert_true(await _wait_for(client, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED), "ServerOnly layer state not applied on client")
	# Same setup on server role: the cap applies.
	var server := _world(cells, _settings(), {&"srv": 0}, {}, {&"srv": 2}, 1)
	add(server)
	_source_at(server, Vector3(64, 0, 64))
	for i in 90:
		await idle(1)
	assert_eq(server.get_cell_state(&"Main:L0:0,0,0"), WorldPartitionWorld.CELL_UNLOADED, "ServerOnly cap applies on server")
	server.set_data_layer_runtime_state(&"srv", 2)
	assert_true(await _wait_for(server, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))


func test_hierarchy_cycle_terminates_at_minimum() -> void:
	var path := "user://wp_layer_cycle.tscn"
	_cell_scene(path, &"Main:L0:0,0,0")
	# Hand-built cyclic hierarchy (builder rejects cycles in authored
	# resources; the core must still terminate if one reaches it).
	var world := _world(
		[_desc(&"Main:L0:0,0,0", Vector3i.ZERO, path, PackedStringArray(["layer_a"]))],
		_settings(0),
		{&"layer_a": 2, &"layer_b": 1},
		{&"layer_a": &"layer_b", &"layer_b": &"layer_a"}
	)
	add(world)
	_source_at(world, Vector3(64, 0, 64))
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_LOADED), "cyclic hierarchy caps at the cycle minimum without hanging")
	assert_eq(world.get_data_layer_effective_state(&"layer_a"), 1)


func test_layer_state_priority_orders_loads() -> void:
	var path_a := "user://wp_layer_prio_a.tscn"
	var path_b := "user://wp_layer_prio_b.tscn"
	_cell_scene(path_a, &"Main:L0:0,0,0")
	_cell_scene(path_b, &"Main:L0:1,0,0")
	var cells := [
		_desc(&"Main:L0:0,0,0", Vector3i.ZERO, path_a, PackedStringArray(["hi"])),
		_desc(&"Main:L0:1,0,0", Vector3i(1, 0, 0), path_b, PackedStringArray(["lo"])),
	]
	var world := _world(cells, _settings(0, false, 1), {&"hi": 2, &"lo": 1})
	add(world)
	var started: Array[StringName] = []
	world.cell_loading_started.connect(func(k: StringName) -> void: started.append(k))
	_source_at(world, Vector3(128, 0, 64))
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	assert_true(await _wait_for(world, &"Main:L0:1,0,0", WorldPartitionWorld.CELL_LOADED), "second cell finishes loading before teardown")
	assert_true(started.size() >= 1)
	assert_eq(started[0], &"Main:L0:0,0,0", "fully-allowed layer cell loads before the capped cell")

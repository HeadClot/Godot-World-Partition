extends ExtensionTest
## Phase 3 HLOD scheduler mirror (AC-18/AC-20): HLOD cells activate
## when no covered detail cell is wanted and a source is in setup
## range, warm up to Loaded while detail is Activated, and never
## show detail and HLOD together (or neither during the swap).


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


func _desc(key: StringName, coord: Vector3i, aabb: AABB, path: String, is_hlod: bool = false, setup_index: int = 0, range_value: float = 0.0) -> WorldPartitionCellDesc:
	var desc := WorldPartitionCellDesc.new()
	desc.key = key
	desc.partition = &"Main"
	desc.level = setup_index + 1 if is_hlod else 0
	desc.coord = coord
	desc.aabb = aabb
	desc.scene_path = path
	desc.is_hlod = is_hlod
	desc.hlod_setup_index = setup_index
	desc.loading_range = range_value
	return desc


func _hlod_scene(path: String) -> void:
	var root: WorldPartitionCellRoot = WorldPartitionCellRoot.new()
	root.name = "CellRoot"
	root.cell_key = &"Main:HLOD0:0,0,0"
	root.partition = &"Main"
	for detail_key in ["Main:L0:0,0,0", "Main:L0:1,0,0"]:
		var group := Node3D.new()
		group.name = "Cover_" + detail_key.replace(":", "_").replace(",", "_")
		var mesh_instance := MeshInstance3D.new()
		var mesh := BoxMesh.new()
		mesh.size = Vector3(4, 4, 4)
		mesh_instance.mesh = mesh
		group.add_child(mesh_instance)
		root.add_child(group)
		group.owner = root
		mesh_instance.owner = root
	var scene := PackedScene.new()
	assert_eq(scene.pack(root), OK, "pack hlod grouped scene")
	assert_eq(ResourceSaver.save(scene, path), OK, "save hlod grouped scene")
	root.free()


func _hlod_group(world: WorldPartitionWorld, hlod_key: StringName, detail_key: String) -> Node:
	for child in world.get_children():
		if child is WorldPartitionCellRoot and child.cell_key == hlod_key:
			var group_name := "Cover_" + detail_key.replace(":", "_").replace(",", "_")
			return child.get_node_or_null(group_name)
	return null


func _world() -> WorldPartitionWorld:
	var settings := WorldPartitionSettings.new()
	var part := WorldPartitionPartition.new()
	part.name = &"Main"
	part.dimension = WorldPartitionPartition.DIM_3D
	part.cell_size = 128.0
	part.loading_range = 256.0
	part.is_2d = true
	var setup := WorldPartitionHLODSetup.new()
	setup.name = &"HLOD0"
	setup.cell_size_override = 256.0
	setup.loading_range_override = 512.0
	var setups: Array[WorldPartitionHLODSetup] = [setup]
	part.hlod_setups = setups
	var parts: Array[WorldPartitionPartition] = [part]
	settings.partitions = parts
	settings.source_poll_interval = 0.01
	# Long dwell: AC-20's fly-away-and-back must exercise the warm-up
	# swap (detail held Loaded), not a full unload/reload cycle.
	settings.unload_dwell_seconds = 5.0
	var detail0_path := "user://wp_hlod_detail0.tscn"
	var detail1_path := "user://wp_hlod_detail1.tscn"
	var hlod_path := "user://wp_hlod_proxy.tscn"
	_cell_scene(detail0_path, &"Main:L0:0,0,0")
	_cell_scene(detail1_path, &"Main:L0:1,0,0")
	_hlod_scene(hlod_path)
	var cells: Array[WorldPartitionCellDesc] = [
		_desc(&"Main:L0:0,0,0", Vector3i.ZERO, AABB(Vector3(0, -16, 0), Vector3(128, 32, 128)), detail0_path),
		_desc(&"Main:L0:1,0,0", Vector3i(1, 0, 0), AABB(Vector3(128, -16, 0), Vector3(128, 32, 128)), detail1_path),
		_desc(&"Main:HLOD0:0,0,0", Vector3i.ZERO, AABB(Vector3(0, -16, 0), Vector3(256, 32, 128)), hlod_path, true, 0, 512.0),
	]
	var registry := WorldPartitionRegistry.new()
	registry.cells = cells
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	world.settings = settings
	world.registry = registry
	return world


func _wait_for(world: WorldPartitionWorld, key: StringName, state: int, max_frames: int = 1500) -> bool:
	var deadline := Time.get_ticks_msec() + 30000
	while Time.get_ticks_msec() < deadline:
		if world.get_cell_state(key) == state:
			return true
		await idle(1)
	return world.get_cell_state(key) == state


func test_ac18_hlod_visible_far_detail_close_never_both() -> void:
	var world := _world()
	add(world)
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = Vector3(-400, 0, 64)
	assert_true(await _wait_for(world, &"Main:HLOD0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED), "HLOD activates from far")
	assert_eq(world.get_cell_state(&"Main:L0:0,0,0"), WorldPartitionWorld.CELL_UNLOADED, "detail stays unloaded far away")
	# Approach in steps; per-detail groups swap independently:
	# never both detail0 and its cover group visible in one frame,
	# and after the HLOD first shows, never neither for that region.
	var both_seen := false
	var gap_seen := false
	var seen_hlod := true
	var x := -400.0
	while x < 64.0:
		x += 24.0
		source.global_position = Vector3(x, 0, 64)
		for i in 8:
			await idle(1)
			var detail_on := world.is_cell_activated(&"Main:L0:0,0,0")
			var hlod_on := world.is_cell_activated(&"Main:HLOD0:0,0,0")
			var group := _hlod_group(world, &"Main:HLOD0:0,0,0", "Main:L0:0,0,0") as Node3D
			var group_visible: bool = hlod_on and group != null and group.visible
			if detail_on and group_visible:
				both_seen = true
			if seen_hlod and not detail_on and not group_visible:
				gap_seen = true
	assert_false(both_seen, "detail and its cover group never both visible in one frame")
	assert_false(gap_seen, "no neither-visible frame during the swap")
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED), "detail activates on arrival")
	await idle(3)
	var arrived_group := _hlod_group(world, &"Main:HLOD0:0,0,0", "Main:L0:0,0,0") as Node3D
	assert_true(arrived_group != null and not arrived_group.visible, "cover group hidden once its detail is Activated")
	# The second covered detail may still be loading on slow runners;
	# wait (wall-clock) for full coverage before asserting warm state.
	assert_true(await _wait_for(world, &"Main:HLOD0:0,0,0", WorldPartitionWorld.CELL_LOADED), "HLOD held Loaded (warm) under active detail")


func test_ac20_fly_away_and_back_no_neither_frame() -> void:
	var world := _world()
	add(world)
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	assert_true(await _wait_for(world, &"Main:HLOD0:0,0,0", WorldPartitionWorld.CELL_LOADED), "warm-up: HLOD Loaded while detail Activated")
	# Fast fly-away then straight back; every sampled frame must show
	# detail or HLOD Activated for cell 0's region.
	source.global_position = Vector3(-400, 0, 64)
	var gap_seen := false
	for i in 240:
		await idle(1)
		var detail_on := world.is_cell_activated(&"Main:L0:0,0,0")
		var hlod_on := world.is_cell_activated(&"Main:HLOD0:0,0,0")
		if not detail_on and not hlod_on:
			gap_seen = true
		if i == 120:
			source.global_position = Vector3(64, 0, 64)
	assert_false(gap_seen, "no frame shows neither detail nor HLOD")
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED), "detail back on return")

extends ExtensionTest
## Headless acceptance for 2D streaming (AC-27a, AC-27e): full state
## cycle across >= 3 cells with no synchronous loads, TileMapLayer
## Loaded/Activated behaviour, and teleport staging through
## is_streaming_completed with no fall-through hole.


func _tile_cell_scene(path: String, key: StringName) -> void:
	var root: WorldPartitionCellRoot2D = WorldPartitionCellRoot2D.new()
	root.name = "CellRoot"
	root.cell_key = key
	root.partition = &"Main"
	var content := Node2D.new()
	content.name = "Content"
	var tileset := TileSet.new()
	tileset.tile_size = Vector2i(16, 16)
	var source := TileSetAtlasSource.new()
	var image := Image.create(16, 16, false, Image.FORMAT_RGBA8)
	image.fill(Color.RED)
	source.texture = ImageTexture.create_from_image(image)
	source.texture_region_size = Vector2i(16, 16)
	tileset.add_source(source, 0)
	var layer := TileMapLayer.new()
	layer.name = "Tiles"
	layer.tile_set = tileset
	for x in range(8):
		for y in range(8):
			layer.set_cell(Vector2i(x, y), 0, Vector2i(0, 0))
	content.add_child(layer)
	var body := StaticBody2D.new()
	body.name = "Body"
	body.position = Vector2(32, 32)
	var shape := CollisionShape2D.new()
	shape.name = "Shape"
	var rect := RectangleShape2D.new()
	rect.size = Vector2(16, 16)
	shape.shape = rect
	body.add_child(shape)
	content.add_child(body)
	root.add_child(content)
	content.owner = root
	layer.owner = root
	body.owner = root
	shape.owner = root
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
	desc.aabb = AABB(Vector3(coord.x * 1024, coord.y * 1024, 0), Vector3(1024, 1024, 0))
	desc.scene_path = path
	return desc


func _world_with(cells: Array[WorldPartitionCellDesc]) -> WorldPartitionWorld2D:
	var settings := WorldPartitionSettings.new()
	var part := WorldPartitionPartition.new()
	part.name = &"Main"
	part.dimension = WorldPartitionPartition.DIM_2D
	part.cell_size = 1024.0
	part.loading_range = 1024.0
	var parts: Array[WorldPartitionPartition] = [part]
	settings.partitions = parts
	settings.source_poll_interval = 0.01
	settings.unload_dwell_seconds = 0.05
	var registry := WorldPartitionRegistry.new()
	var typed: Array[WorldPartitionCellDesc] = []
	typed.assign(cells)
	registry.cells = typed
	var world: WorldPartitionWorld2D = WorldPartitionWorld2D.new()
	world.settings = settings
	world.registry = registry
	return world


func _wait_for(world: WorldPartitionWorld2D, key: StringName, state: int, max_frames: int = 900) -> bool:
	var deadline := Time.get_ticks_msec() + 30000
	while Time.get_ticks_msec() < deadline:
		if world.get_cell_state(key) == state:
			return true
		await idle(1)
	return world.get_cell_state(key) == state


func _tilemap_of(world: WorldPartitionWorld2D, key: StringName) -> TileMapLayer:
	for child in world.get_children():
		if child is WorldPartitionCellRoot2D and child.cell_key == key:
			return child.get_node_or_null("Content/Tiles") as TileMapLayer
	return null


func test_ac27a_crossing_three_cells_full_cycle() -> void:
	var cells: Array[WorldPartitionCellDesc] = []
	for gx in [0, 1, 2]:
		var path := "user://wp_stream2d_cell_%d.tscn" % gx
		_tile_cell_scene(path, &"Main:L0:%d,0,0" % gx)
		cells.append(_desc(&"Main:L0:%d,0,0" % gx, Vector3i(gx, 0, 0), path))
	var world := _world_with(cells)
	add(world)
	var source := WorldPartitionSource2D.new()
	world.add_child(source)
	source.global_position = Vector2(512, 512)
	var events: Array[String] = []
	world.cell_activated.connect(func(k: StringName) -> void: events.append("activated:" + String(k)))
	world.cell_unloaded.connect(func(k: StringName) -> void: events.append("unloaded:" + String(k)))
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld2D.CELL_ACTIVATED), "cell 0 activates")
	var layer := _tilemap_of(world, &"Main:L0:0,0,0")
	assert_true(layer != null, "tilemap present in Activated cell")
	assert_true(layer.enabled, "TileMapLayer content present only when Activated (enabled restored)")
	source.global_position = Vector2(2560, 512)
	assert_true(await _wait_for(world, &"Main:L0:2,0,0", WorldPartitionWorld2D.CELL_ACTIVATED), "cell 2 activates after crossing")
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld2D.CELL_UNLOADED), "cell 0 unloads behind")
	assert_true(events.has("activated:Main:L0:0,0,0"))
	assert_true(events.has("unloaded:Main:L0:0,0,0"))
	var stats: Dictionary = world.get_streaming_stats()
	assert_eq(stats["sync_cell_loads"], 0, "no synchronous loads in 2D either")
	assert_eq(stats["threaded_get_violations"], 0)


func test_ac27e_teleport_staging_no_hole() -> void:
	var cells: Array[WorldPartitionCellDesc] = []
	for gx in [0, 2]:
		var path := "user://wp_stream2d_stage_%d.tscn" % gx
		_tile_cell_scene(path, &"Main:L0:%d,0,0" % gx)
		cells.append(_desc(&"Main:L0:%d,0,0" % gx, Vector3i(gx, 0, 0), path))
	var world := _world_with(cells)
	add(world)
	var player := WorldPartitionSource2D.new()
	world.add_child(player)
	player.global_position = Vector2(512, 512)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld2D.CELL_ACTIVATED))
	# Stage at the destination and gate the teleport on completion:
	# the destination cell is fully Activated (tilemap enabled)
	# before the player source moves, so there is no hole to fall
	# through at the destination.
	var staging := WorldPartitionSource2D.new()
	world.add_child(staging)
	staging.global_position = Vector2(2560, 512)
	assert_false(world.is_streaming_completed(staging))
	assert_true(await _wait_for(world, &"Main:L0:2,0,0", WorldPartitionWorld2D.CELL_ACTIVATED))
	assert_true(world.is_streaming_completed(staging), "destination ready before the teleport")
	var layer := _tilemap_of(world, &"Main:L0:2,0,0")
	assert_true(layer != null and layer.enabled, "destination tilemap live before arrival")
	player.global_position = Vector2(2560, 512)
	await physics(3)
	assert_true(world.is_cell_activated(&"Main:L0:2,0,0"), "still activated on arrival frame")


func _point_query_hits(world: WorldPartitionWorld2D, at: Vector2) -> bool:
	var query := PhysicsPointQueryParameters2D.new()
	query.position = at
	query.collide_with_bodies = true
	query.collide_with_areas = false
	return not world.get_world_2d().direct_space_state.intersect_point(query).is_empty()


func test_ac27b_loaded_cell_has_no_collision_or_tilemap() -> void:
	var path := "user://wp_stream2d_loaded.tscn"
	_tile_cell_scene(path, &"Main:L0:0,0,0")
	var world := _world_with([_desc(&"Main:L0:0,0,0", Vector3i.ZERO, path)])
	add(world)
	var source := WorldPartitionSource2D.new()
	source.target_state = 1 # Loaded only
	world.add_child(source)
	source.global_position = Vector2(512, 512)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld2D.CELL_LOADED), "cell reaches Loaded")
	await physics(4) # deferred shape toggles land on physics frames
	var layer := _tilemap_of(world, &"Main:L0:0,0,0")
	assert_true(layer != null and not layer.enabled, "TileMapLayer disabled while Loaded")
	assert_false(_point_query_hits(world, Vector2(32, 32)), "no collision from Loaded cell shapes")
	source.target_state = 2
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld2D.CELL_ACTIVATED), "cell activates on target change")
	await physics(4)
	assert_true(layer.enabled, "authored TileMapLayer enabled restored on Activated")
	assert_true(_point_query_hits(world, Vector2(32, 32)), "collision live again when Activated")


func test_ac27b_data_layer_cap_applies_in_2d() -> void:
	var path := "user://wp_stream2d_layer.tscn"
	_tile_cell_scene(path, &"Main:L0:0,0,0")
	var cell := _desc(&"Main:L0:0,0,0", Vector3i.ZERO, path)
	cell.layer_ids = PackedStringArray(["season"])
	var world := _world_with([cell])
	world.registry.layer_instances = {&"season": 2}
	world.registry.layer_hierarchy = {&"season": &"climate"}
	world.registry.layer_instances[&"climate"] = 2
	# Rebuild the registry assignment so core setup sees the dicts:
	var registry := WorldPartitionRegistry.new()
	var typed: Array[WorldPartitionCellDesc] = [cell]
	registry.cells = typed
	registry.layer_instances = {&"season": 2, &"climate": 2}
	registry.layer_hierarchy = {&"season": &"climate"}
	world.registry = registry
	add(world)
	var source := WorldPartitionSource2D.new()
	world.add_child(source)
	source.global_position = Vector2(512, 512)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld2D.CELL_ACTIVATED))
	world.set_data_layer_runtime_state(&"climate", 1)
	assert_eq(world.get_data_layer_effective_state(&"season"), 1, "2D hierarchy-min matches the 3D engine")
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld2D.CELL_LOADED), "2D cell capped by parent layer")

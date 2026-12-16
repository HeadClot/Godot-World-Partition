extends ExtensionTest
## Phase 2 delta interface (FR-32/FR-33, AC-24/AC-25): runtime-spawned
## and destroyed actors are tracked against the authored snapshot;
## unload without capture is refused with one warning (cell held);
## capture + return applies the delta exactly once; deltas persist to
## a small binary user:// file; gather/apply Callable hooks override
## the default harvest.


func _cell_scene_with_barrel(path: String, key: StringName) -> void:
	var root: WorldPartitionCellRoot = WorldPartitionCellRoot.new()
	root.name = "CellRoot"
	root.cell_key = key
	root.partition = &"Main"
	var content := Node3D.new()
	content.name = "Content"
	var barrel := Node3D.new()
	barrel.name = "Barrel"
	barrel.position = Vector3(10, 0, 10)
	content.add_child(barrel)
	root.add_child(content)
	content.owner = root
	barrel.owner = root
	var scene := PackedScene.new()
	assert_eq(scene.pack(root), OK, "pack %s" % key)
	assert_eq(ResourceSaver.save(scene, path), OK, "save %s" % key)
	root.free()


func _world_with_barrel_cell() -> WorldPartitionWorld:
	var path := "user://wp_delta_cell.tscn"
	_cell_scene_with_barrel(path, &"Main:L0:0,0,0")
	var settings := WorldPartitionSettings.new()
	var part := WorldPartitionPartition.new()
	part.name = &"Main"
	part.dimension = WorldPartitionPartition.DIM_3D
	part.cell_size = 128.0
	part.loading_range = 128.0
	part.is_2d = true
	var parts: Array[WorldPartitionPartition] = [part]
	settings.partitions = parts
	settings.source_poll_interval = 0.01
	settings.unload_dwell_seconds = 0.05
	var desc := WorldPartitionCellDesc.new()
	desc.key = &"Main:L0:0,0,0"
	desc.partition = &"Main"
	desc.coord = Vector3i.ZERO
	desc.aabb = AABB(Vector3(0, -16, 0), Vector3(128, 32, 128))
	desc.scene_path = path
	var registry := WorldPartitionRegistry.new()
	var cells: Array[WorldPartitionCellDesc] = [desc]
	registry.cells = cells
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	world.settings = settings
	world.registry = registry
	return world


func _wait_for(world: WorldPartitionWorld, key: StringName, state: int, max_frames: int = 900) -> bool:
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


func _count_named(root: Node, wanted: String) -> int:
	var count := 0
	var stack: Array[Node] = [root]
	while not stack.is_empty():
		var node: Node = stack.pop_back()
		if node != root and String(node.name) == wanted:
			count += 1
		for child in node.get_children():
			stack.push_back(child)
	return count


func test_ac25_unload_refused_until_capture_then_delta_applies_once() -> void:
	var world := _world_with_barrel_cell()
	add(world)
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	var root := _cell_root(world, &"Main:L0:0,0,0")
	assert_true(root != null)
	var content: Node = root.get_node("Content")
	var barrel: Node = content.get_node("Barrel")
	# Runtime changes: spawn an enemy, destroy the authored barrel.
	var enemy := Node3D.new()
	enemy.name = "Enemy"
	enemy.position = Vector3(20, 0, 20)
	content.add_child(enemy)
	barrel.queue_free()
	await idle(3)
	assert_true(root.has_content_changes(), "spawn+destroy detected against authored snapshot")
	# Leave without capturing: unload must be refused (warning + held).
	source.global_position = Vector3(-900, 0, 64)
	for i in 90:
		await idle(1)
	expect_warning_sequence(["WorldPartitionWorld: cell Main:L0:0,0,0 has runtime changes that are not captured; unload refused until capture_cell_delta() is called or a delta_gather callable is set."])
	assert_eq(world.get_cell_state(&"Main:L0:0,0,0"), WorldPartitionWorld.CELL_LOADED, "cell held Loaded, not unloaded")
	# Capture, then unload proceeds.
	var delta: Dictionary = world.capture_cell_delta(&"Main:L0:0,0,0")
	assert_true(str(delta.get("removed", [])).contains("Content/Barrel"), "destroyed barrel recorded: %s" % str(delta))
	var spawned_text := str(delta.get("spawned", []))
	assert_true(spawned_text.contains("Enemy"), "spawned enemy recorded: %s" % spawned_text)
	assert_eq(world.get_cell_delta(&"Main:L0:0,0,0"), delta)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_UNLOADED), "captured cell unloads")
	# Return: barrel stays destroyed, enemy respawns exactly once.
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	var root2 := _cell_root(world, &"Main:L0:0,0,0")
	assert_true(root2 != null)
	await idle(3)
	assert_eq(_count_named(root2, "Barrel"), 0, "destroyed barrel does not resurrect")
	assert_eq(_count_named(root2, "Enemy"), 1, "spawned enemy respawns once")
	# Binary persistence: small file, round-trips through a fresh read.
	var delta_path := "user://wp_deltas.bin"
	assert_true(world.save_deltas_to_file(delta_path))
	var file := FileAccess.open(delta_path, FileAccess.READ)
	assert_true(file != null)
	var size := file.get_length()
	file = null
	assert_true(size > 0 and size < 4096, "delta file is change-sized, not world-sized: %d bytes" % size)
	assert_true(world.load_deltas_from_file(delta_path))
	assert_eq(world.get_cell_delta(&"Main:L0:0,0,0"), delta)


func test_delta_gather_and_apply_callables_override_harvest() -> void:
	var world := _world_with_barrel_cell()
	add(world)
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	var applied: Array = []
	world.delta_gather = func(k: StringName) -> Dictionary: return {"custom": String(k)}
	world.delta_apply = func(k: StringName, d: Dictionary) -> void: applied.append([String(k), d])
	var captured: Dictionary = world.capture_cell_delta(&"Main:L0:0,0,0")
	assert_eq(captured, {"custom": "Main:L0:0,0,0"}, "gather callable result stored verbatim")
	# A gather callable returning a non-Dictionary is refused loudly once.
	world.delta_gather = func(_k: StringName) -> int: return 42
	var bad: Dictionary = world.capture_cell_delta(&"Main:L0:0,0,0")
	expect_error_sequence(["WorldPartitionWorld: delta_gather must return a Dictionary, nothing stored."])
	assert_eq(bad, {})
	# Unknown cells are refused on apply.
	assert_eq(world.apply_cell_delta(&"Main:L0:9,0,0", {"x": 1}), false)
	expect_error_sequence(["WorldPartitionWorld: apply_cell_delta for unknown cell Main:L0:9,0,0."])
	# Save/load failures name the file once.
	assert_eq(world.save_deltas_to_file("user://wp_no_such_dir/d.bin"), false)
	expect_error_sequence(["WorldPartitionWorld: cannot open delta file for writing: user://wp_no_such_dir/d.bin"])


func test_delta_apply_callable_owns_respawn_entirely() -> void:
	var world := _world_with_barrel_cell()
	add(world)
	var applied: Array = []
	world.delta_apply = func(k: StringName, d: Dictionary) -> void: applied.append([String(k), d])
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	var root := _cell_root(world, &"Main:L0:0,0,0")
	var content: Node = root.get_node("Content")
	var enemy := Node3D.new()
	enemy.name = "Enemy"
	content.add_child(enemy)
	content.get_node("Barrel").queue_free()
	await idle(3)
	world.capture_cell_delta(&"Main:L0:0,0,0")
	source.global_position = Vector3(-900, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_UNLOADED))
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	await idle(3)
	assert_eq(applied.size(), 1, "callable received the delta at re-instantiation")
	assert_true(str(applied[0][1].get("spawned", [])).contains("Enemy"), "callable sees the spawned list: %s" % str(applied[0][1]))
	var root2 := _cell_root(world, &"Main:L0:0,0,0")
	assert_eq(_count_named(root2, "Enemy"), 0, "no bare husk: callable owns respawn and chose not to recreate")
	assert_eq(_count_named(root2, "Barrel"), 0, "removals still replay without a respawn")


func test_scripted_spawn_respawn_warns_without_callable() -> void:
	var world := _world_with_barrel_cell()
	add(world)
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	var root := _cell_root(world, &"Main:L0:0,0,0")
	var content: Node = root.get_node("Content")
	var script := GDScript.new()
	script.source_code = "extends Node3D\nvar hp := 5\n"
	assert_eq(script.reload(), OK)
	var enemy := Node3D.new()
	enemy.name = "Enemy"
	enemy.set_script(script)
	content.add_child(enemy)
	await idle(3)
	world.capture_cell_delta(&"Main:L0:0,0,0")
	source.global_position = Vector3(-900, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_UNLOADED))
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	await idle(3)
	expect_warning_sequence(["WorldPartitionCellRoot: respawned 'Content/Enemy' as bare Node3D without its script or runtime state; set delta_apply on the world for full-fidelity reconstruction."])
	var root2 := _cell_root(world, &"Main:L0:0,0,0")
	assert_eq(_count_named(root2, "Enemy"), 1, "bare husk respawned and loudly marked")


func test_guid_keyed_removal_of_whole_actor() -> void:
	# Two authored actors (content roots carrying wp_guid meta, as the
	# builder stamps them). Destroying actor B's whole subtree must
	# harvest as removed_guids=[guid_b] with no path entries under it.
	var path := "user://wp_delta_guid.tscn"
	var root: WorldPartitionCellRoot = WorldPartitionCellRoot.new()
	root.name = "CellRoot"
	root.cell_key = &"Main:L0:0,0,0"
	root.partition = &"Main"
	for pair in [["ContentA", "guid_a"], ["ContentB", "guid_b"]]:
		var content := Node3D.new()
		content.name = pair[0]
		content.set_meta("wp_guid", pair[1])
		var part := Node3D.new()
		part.name = "Part"
		content.add_child(part)
		root.add_child(content)
		part.owner = root
		content.owner = root
	var scene := PackedScene.new()
	assert_eq(scene.pack(root), OK)
	assert_eq(ResourceSaver.save(scene, path), OK)
	root.free()
	var settings := WorldPartitionSettings.new()
	var part := WorldPartitionPartition.new()
	part.name = &"Main"
	part.dimension = WorldPartitionPartition.DIM_3D
	part.cell_size = 128.0
	part.loading_range = 128.0
	part.is_2d = true
	var parts: Array[WorldPartitionPartition] = [part]
	settings.partitions = parts
	settings.source_poll_interval = 0.01
	settings.unload_dwell_seconds = 0.05
	var desc := WorldPartitionCellDesc.new()
	desc.key = &"Main:L0:0,0,0"
	desc.partition = &"Main"
	desc.coord = Vector3i.ZERO
	desc.aabb = AABB(Vector3(0, -16, 0), Vector3(128, 32, 128))
	desc.scene_path = path
	var registry := WorldPartitionRegistry.new()
	var cells: Array[WorldPartitionCellDesc] = [desc]
	registry.cells = cells
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	world.settings = settings
	world.registry = registry
	add(world)
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	var live_root := _cell_root(world, &"Main:L0:0,0,0")
	assert_eq(String(live_root.get_node("ContentB").get_meta("wp_guid")), "guid_b", "builder-style meta survives packing")
	live_root.get_node("ContentB").queue_free()
	await idle(3)
	var captured: Dictionary = world.capture_cell_delta(&"Main:L0:0,0,0")
	assert_eq(captured.get("removed_guids"), PackedStringArray(["guid_b"]), "whole actor harvested by GUID: %s" % str(captured))
	assert_false(str(captured.get("removed", [])).contains("ContentB"), "path entries under the GUID root are suppressed: %s" % str(captured.get("removed", [])))
	source.global_position = Vector3(-900, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_UNLOADED))
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	await idle(3)
	var root2 := _cell_root(world, &"Main:L0:0,0,0")
	assert_true(root2.get_node_or_null("ContentA") != null, "surviving GUID actor present")
	assert_true(root2.get_node_or_null("ContentB") == null, "GUID-removed actor stays gone")


func test_delta_gather_enables_automatic_capture_on_unload() -> void:
	var world := _world_with_barrel_cell()
	add(world)
	world.delta_gather = func(_k: StringName) -> Dictionary: return {"auto": true}
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = Vector3(64, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_ACTIVATED))
	var root := _cell_root(world, &"Main:L0:0,0,0")
	root.get_node("Content/Barrel").queue_free()
	await idle(3)
	source.global_position = Vector3(-900, 0, 64)
	assert_true(await _wait_for(world, &"Main:L0:0,0,0", WorldPartitionWorld.CELL_UNLOADED), "gather callable auto-captures, unload proceeds without warning")
	assert_eq(world.get_cell_delta(&"Main:L0:0,0,0"), {"auto": true})

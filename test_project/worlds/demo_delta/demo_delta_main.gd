extends Node3D
## Delta-interface demo (T2.4 / AC-24/25): destroy the authored
## barrel, spawn an enemy, leave (unload refused until capture),
## capture the delta, return: barrel stays destroyed, enemy returns
## once, and the delta persists to a small binary user:// file.

var _world: WorldPartitionWorld
var _source: WorldPartitionSource
var _phase := 0
var _elapsed := 0.0


func _ready() -> void:
	_world = $World
	_source = WorldPartitionSource.new()
	_world.add_child(_source)
	_source.global_position = Vector3(64, 0, 64)


func _cell_root() -> WorldPartitionCellRoot:
	for child in _world.get_children():
		if child is WorldPartitionCellRoot and child.cell_key == &"Main:L0:0,0,0":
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


func _process(delta: float) -> void:
	_elapsed += delta
	if _elapsed > 60.0:
		print("DELTA_DEMO_FAIL timeout phase=%d" % _phase)
		get_tree().quit(1)
		return
	match _phase:
		0:
			if _world.is_cell_activated(&"Main:L0:0,0,0"):
				var root := _cell_root()
				var content: Node = root.get_node("Content")
				var enemy := Node3D.new()
				enemy.name = "Enemy"
				enemy.position = Vector3(20, 0, 20)
				content.add_child(enemy)
				content.get_node("Barrel").queue_free()
				_phase = 1
		1:
			# Leave: unload must be refused while changes are uncaptured.
			_source.global_position = Vector3(-900, 0, 64)
			_phase = 2
		2:
			if _world.get_cell_state(&"Main:L0:0,0,0") == WorldPartitionWorld.CELL_LOADED:
				_world.capture_cell_delta(&"Main:L0:0,0,0")
				_phase = 3
		3:
			if _world.get_cell_state(&"Main:L0:0,0,0") == WorldPartitionWorld.CELL_UNLOADED:
				_source.global_position = Vector3(64, 0, 64)
				_phase = 4
		4:
			if _world.is_cell_activated(&"Main:L0:0,0,0"):
				var root := _cell_root()
				await get_tree().process_frame
				await get_tree().process_frame
				var barrels := _count_named(root, "Barrel")
				var enemies := _count_named(root, "Enemy")
				var saved := _world.save_deltas_to_file("user://demo_deltas.bin")
				if barrels == 0 and enemies == 1 and saved:
					print("DELTA_DEMO_OK barrels=%d enemies=%d" % [barrels, enemies])
					get_tree().quit(0)
				else:
					print("DELTA_DEMO_FAIL barrels=%d enemies=%d saved=%s" % [barrels, enemies, str(saved)])
					get_tree().quit(1)

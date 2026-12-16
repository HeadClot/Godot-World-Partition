extends Node3D
## Streams demo3d cell (0,0,0) and reports whether the loaded
## content came from the patch pack (red material) or the shipped
## cell (no override). Exits 0 either way: the pack is optional.

var _elapsed := 0.0


func _ready() -> void:
	var world: WorldPartitionWorld = $World
	var source := WorldPartitionSource.new()
	world.add_child(source)
	source.global_position = Vector3(64, 0, 64)


func _process(delta: float) -> void:
	_elapsed += delta
	var world: WorldPartitionWorld = $World
	if world.is_cell_activated(&"Main:L0:0,0,0"):
		var patched := false
		for child in world.get_children():
			if child is WorldPartitionCellRoot and child.cell_key == &"Main:L0:0,0,0":
				var box: MeshInstance3D = child.get_node_or_null("Content/Box")
				if box != null and box.material_override is StandardMaterial3D:
					patched = (box.material_override as StandardMaterial3D).albedo_color.is_equal_approx(Color(1, 0, 0))
		print("PCK_DEMO_OK patched=%s" % str(patched))
		get_tree().quit(0)
	if _elapsed > 60.0:
		print("PCK_DEMO_FAIL timeout")
		get_tree().quit(1)

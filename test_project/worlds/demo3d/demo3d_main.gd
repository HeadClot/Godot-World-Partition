extends Node3D
## Demo3D runtime driver: streams cells as the source flies across
## the 3x3 world, then waits at the far cell for its threaded load
## to finish, prints DEMO3D_STREAM_OK and quits 0.

var _source: WorldPartitionSource
var _elapsed := 0.0


func _ready() -> void:
	var world: WorldPartitionWorld = $World
	_source = WorldPartitionSource.new()
	world.add_child(_source)
	_source.global_position = Vector3(-260, 0, 64)


func _process(delta: float) -> void:
	_elapsed += delta
	if _source.global_position.x < 192.0:
		_source.global_position.x = minf(_source.global_position.x + 60.0 * delta, 192.0)
	var world: WorldPartitionWorld = $World
	if world.is_cell_activated(&"Main:L0:1,0,0"):
		print("DEMO3D_STREAM_OK activated=%s" % str(world.get_activated_cell_keys()))
		get_tree().quit(0)
	if _elapsed > 60.0:
		print("DEMO3D_STREAM_FAIL timeout activated=%s" % str(world.get_activated_cell_keys()))
		get_tree().quit(1)

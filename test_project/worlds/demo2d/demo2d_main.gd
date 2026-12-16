extends Node2D
## Demo2D runtime driver: streams 2D cells as the source crosses
## three cells, then waits at the far cell, prints DEMO2D_STREAM_OK
## and quits 0 once it is Activated.

var _source: WorldPartitionSource2D
var _elapsed := 0.0


func _ready() -> void:
	var world: WorldPartitionWorld2D = $World
	_source = WorldPartitionSource2D.new()
	world.add_child(_source)
	_source.global_position = Vector2(-600, 512)


func _process(delta: float) -> void:
	_elapsed += delta
	if _source.global_position.x < 2560.0:
		_source.global_position.x = minf(_source.global_position.x + 300.0 * delta, 2560.0)
	var world: WorldPartitionWorld2D = $World
	if world.is_cell_activated(&"Main:L0:2,0,0"):
		print("DEMO2D_STREAM_OK activated=%s" % str(world.get_activated_cell_keys()))
		get_tree().quit(0)
	if _elapsed > 60.0:
		print("DEMO2D_STREAM_FAIL timeout activated=%s" % str(world.get_activated_cell_keys()))
		get_tree().quit(1)

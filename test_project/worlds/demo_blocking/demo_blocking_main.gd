extends Node3D
## Loading-screen pattern demo (T2.2 / AC-11): a block-on-slow source
## holds activation until its whole desired set is Loaded; the
## "Loading..." label hides only when streaming completes for it.

var _source: WorldPartitionSource
var _elapsed := 0.0
var _blocked_seen := false


func _ready() -> void:
	var world: WorldPartitionWorld = $World
	world.streaming_blocked.connect(func(_partition: StringName) -> void:
		_blocked_seen = true
		$LoadingLabel.visible = true
	)
	_source = WorldPartitionSource.new()
	_source.block_on_slow_streaming = true
	world.add_child(_source)
	_source.global_position = Vector3(192, 0, 64)
	$LoadingLabel.visible = true


func _process(delta: float) -> void:
	_elapsed += delta
	var world: WorldPartitionWorld = $World
	if world.is_streaming_completed(_source):
		$LoadingLabel.visible = false
		print("BLOCKING_DEMO_OK blocked_signal=%s" % str(_blocked_seen))
		get_tree().quit(0)
	if _elapsed > 60.0:
		print("BLOCKING_DEMO_FAIL timeout")
		get_tree().quit(1)

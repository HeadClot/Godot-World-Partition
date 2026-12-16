extends Node3D
## Teleport-staging demo (T2.3 / AC-10): a staging source streams the
## destination while the player source is still at the origin; the
## player teleports only after is_streaming_completed(staging).

var _player: WorldPartitionSource
var _staging: WorldPartitionSource
var _elapsed := 0.0
var _teleported := false


func _ready() -> void:
	var world: WorldPartitionWorld = $World
	_player = WorldPartitionSource.new()
	world.add_child(_player)
	_player.global_position = Vector3(-64, 0, 64)
	_staging = WorldPartitionSource.new()
	world.add_child(_staging)
	_staging.global_position = Vector3(192, 0, 64)


func _process(delta: float) -> void:
	_elapsed += delta
	var world: WorldPartitionWorld = $World
	if not _teleported and world.is_streaming_completed(_staging):
		_player.global_position = Vector3(192, 0, 64)
		_staging.enabled = false
		_teleported = true
	if _teleported and world.is_cell_activated(&"Main:L0:1,0,0"):
		print("TELEPORT_DEMO_OK")
		get_tree().quit(0)
	if _elapsed > 60.0:
		print("TELEPORT_DEMO_FAIL teleported=%s" % str(_teleported))
		get_tree().quit(1)

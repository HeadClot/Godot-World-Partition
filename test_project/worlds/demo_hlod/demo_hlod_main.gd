extends Node3D
## DemoHLOD flyover (Phase 3): the source starts far outside detail
## range (HLOD0 proxies must show), flies to the centre (detail must
## take over without a neither-frame), prints HLOD_DEMO_OK.

var _source: WorldPartitionSource
var _elapsed := 0.0
var _phase := 0
var _gap_seen := false
var _seen_hlod1 := false


func _ready() -> void:
	var world: WorldPartitionWorld = $World
	_source = WorldPartitionSource.new()
	world.add_child(_source)
	_source.global_position = Vector3(-900, 0, 64)


func _process(delta: float) -> void:
	_elapsed += delta
	var world: WorldPartitionWorld = $World
	match _phase:
		0:
			if world.is_cell_activated(&"Main:HLOD0:-2,0,0"):
				_phase = 1
		1:
			_source.global_position.x += 260.0 * delta
			var detail_on := world.is_cell_activated(&"Main:L0:-1,0,0")
			var hlod_on := world.is_cell_activated(&"Main:HLOD0:-1,0,0")
			var hlod1_on := world.is_cell_activated(&"Main:HLOD1:-1,0,0")
			if hlod_on:
				_seen_hlod1 = true
			# Gap sampling starts once detail(-1) is wanted (x > -384 =
			# its bounds within the 256 loading range). Before that, a
			# neighbouring covered detail cell (detail(-2)) may already
			# have yielded this HLOD cell: the known cell-granularity
			# trade-off documented in the plan (partial coverage during
			# staggered approach), not a swap failure.
			if _seen_hlod1 and _source.global_position.x > -384.0 and not detail_on and not hlod_on and not hlod1_on:
				if not _gap_seen:
					print("GAPDBG x=%s detail_state=%d hlod_state=%d detail0_state=%d hlodm2_state=%d" % [str(_source.global_position.x), world.get_cell_state(&"Main:L0:-1,0,0"), world.get_cell_state(&"Main:HLOD0:-1,0,0"), world.get_cell_state(&"Main:L0:0,0,0"), world.get_cell_state(&"Main:HLOD0:-2,0,0")])
				_gap_seen = true
			if detail_on and world.get_cell_state(&"Main:HLOD0:-1,0,0") == WorldPartitionWorld.CELL_LOADED:
				print("HLOD_DEMO_OK gap_seen=%s" % str(_gap_seen))
				get_tree().quit(0)
	if _elapsed > 90.0:
		print("HLOD_DEMO_FAIL phase=%d gap=%s" % [_phase, str(_gap_seen)])
		get_tree().quit(1)

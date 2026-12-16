extends ExtensionTest
## WorldPartitionWorld2D: 2D twin surface — defaults, mode validation,
## runtime startup refusal, stats shape.


func test_defaults() -> void:
	var it: WorldPartitionWorld2D = WorldPartitionWorld2D.new()
	assert_eq(it.mode, WorldPartitionWorld2D.MODE_AUTO)
	assert_eq(it.auto_player_source, true)
	assert_true(it.registry == null)
	assert_eq(it.get_cell_state(&"Main:L0:0,0,0"), WorldPartitionWorld2D.CELL_UNLOADED)
	it.mode = WorldPartitionWorld2D.MODE_AUTHORING
	add(it)


func test_every_property_round_trips() -> void:
	var it: WorldPartitionWorld2D = WorldPartitionWorld2D.new()
	it.mode = WorldPartitionWorld2D.MODE_AUTHORING
	add(it)
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	var overrides := {"mode": WorldPartitionWorld2D.MODE_AUTHORING, "runtime_role": 1}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionWorld2D", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		var value = overrides.get(prop.name, samples[prop.type])
		it.set(prop.name, value)
		assert_eq(it.get(prop.name), value, "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_mode_out_of_range_is_refused() -> void:
	var it: WorldPartitionWorld2D = WorldPartitionWorld2D.new()
	it.mode = WorldPartitionWorld2D.MODE_AUTHORING
	add(it)
	it.mode = -1
	expect_error_sequence(["WorldPartitionWorld2D: mode must be 0 (Auto), 1 (Authoring) or 2 (Runtime), keeping the old value."])


func test_runtime_without_registry_refuses_once() -> void:
	var world: WorldPartitionWorld2D = WorldPartitionWorld2D.new()
	add(world)
	expect_error_sequence(["WorldPartitionWorld2D: no registry assigned, streaming is disabled."])
	assert_eq(world.get_streaming_stats()["cells_total"], 0)

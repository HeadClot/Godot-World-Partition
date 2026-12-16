extends ExtensionTest
## WorldPartitionHLODSetup: defaults, every property round trips, invalid
## name/overrides are refused with one exact error, and a layers array with a
## null entry is refused as a whole.


func test_defaults() -> void:
	var it: WorldPartitionHLODSetup = WorldPartitionHLODSetup.new()
	assert_eq(it.name, &"")
	assert_eq(it.layers.size(), 0)
	assert_eq(it.cell_size_override, 0.0)
	assert_eq(it.loading_range_override, 0.0)
	assert_eq(it.spatially_loaded, true)


func test_every_property_round_trips() -> void:
	var it: WorldPartitionHLODSetup = WorldPartitionHLODSetup.new()
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionHLODSetup", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		it.set(prop.name, samples[prop.type])
		assert_eq(it.get(prop.name), samples[prop.type], "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_name_round_trips_and_empty_is_refused() -> void:
	var it: WorldPartitionHLODSetup = WorldPartitionHLODSetup.new()
	it.name = &"HLOD0"
	assert_eq(it.name, &"HLOD0")
	it.name = &""
	expect_error_sequence(["WorldPartitionHLODSetup: name must not be empty, keeping the old value."])
	assert_eq(it.name, &"HLOD0", "old value kept")


func test_layers_round_trip_and_null_entry_is_refused_as_a_whole() -> void:
	var it: WorldPartitionHLODSetup = WorldPartitionHLODSetup.new()
	var a := WorldPartitionHLODLayer.new()
	a.id = &"near"
	var b := WorldPartitionHLODLayer.new()
	b.id = &"far"
	var layers: Array[WorldPartitionHLODLayer] = [a, b]
	it.layers = layers
	assert_eq(it.layers.size(), 2)
	assert_eq(it.layers[0], a)
	assert_eq(it.layers[1], b)
	var bad: Array[WorldPartitionHLODLayer] = [a, null]
	it.layers = bad
	expect_error_sequence(["WorldPartitionHLODSetup: layers must not contain null entries, keeping the old value."])
	assert_eq(it.layers.size(), 2, "old value kept")
	assert_eq(it.layers[1], b, "old value kept")
	var empty: Array[WorldPartitionHLODLayer] = []
	it.layers = empty
	assert_eq(it.layers.size(), 0)


func test_cell_size_override_must_be_finite_and_non_negative() -> void:
	var it: WorldPartitionHLODSetup = WorldPartitionHLODSetup.new()
	it.cell_size_override = 256.0
	it.cell_size_override = -1.0
	expect_error_sequence(["WorldPartitionHLODSetup: cell_size_override must be a finite number >= 0, keeping the old value."])
	assert_eq(it.cell_size_override, 256.0, "old value kept")
	it.cell_size_override = NAN
	expect_error_sequence(["WorldPartitionHLODSetup: cell_size_override must be a finite number >= 0, keeping the old value."])
	assert_eq(it.cell_size_override, 256.0, "old value kept")


func test_loading_range_override_must_be_finite_and_non_negative() -> void:
	var it: WorldPartitionHLODSetup = WorldPartitionHLODSetup.new()
	it.loading_range_override = 512.0
	it.loading_range_override = -0.5
	expect_error_sequence(["WorldPartitionHLODSetup: loading_range_override must be a finite number >= 0, keeping the old value."])
	assert_eq(it.loading_range_override, 512.0, "old value kept")

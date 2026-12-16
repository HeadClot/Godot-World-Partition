extends ExtensionTest
## WorldPartitionMarker2D: defaults and the data_layers null-entry refusal.


func test_defaults() -> void:
	var it: WorldPartitionMarker2D = WorldPartitionMarker2D.new()
	add(it)
	assert_eq(it.guid, &"")
	assert_eq(it.spatially_loaded, true)
	assert_eq(it.partition_id, &"Main")
	assert_eq(it.data_layers.size(), 0)
	assert_true(it.hlod_layer == null)
	assert_eq(it.include_in_hlod, true)
	assert_eq(it.bounds_override, Rect2())
	assert_eq(it.is_main_world_only, false)


func test_every_property_round_trips() -> void:
	var it: WorldPartitionMarker2D = WorldPartitionMarker2D.new()
	add(it)
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionMarker2D", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		it.set(prop.name, samples[prop.type])
		assert_eq(it.get(prop.name), samples[prop.type], "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_fields_round_trip() -> void:
	var it: WorldPartitionMarker2D = WorldPartitionMarker2D.new()
	add(it)
	it.guid = &"wp_xyz"
	var rect := Rect2(Vector2(-10, 5), Vector2(640, 480))
	it.bounds_override = rect
	assert_eq(it.guid, &"wp_xyz")
	assert_eq(it.bounds_override, rect)


func test_data_layers_round_trip_and_null_entry_is_refused_as_a_whole() -> void:
	var it: WorldPartitionMarker2D = WorldPartitionMarker2D.new()
	add(it)
	var layer := WorldPartitionDataLayer.new()
	layer.id = &"quest"
	var layers: Array[WorldPartitionDataLayer] = [layer]
	it.data_layers = layers
	assert_eq(it.data_layers.size(), 1)
	var bad: Array[WorldPartitionDataLayer] = [layer, null]
	it.data_layers = bad
	expect_error_sequence(["WorldPartitionMarker2D: data_layers must not contain null entries, keeping the old value."])
	assert_eq(it.data_layers.size(), 1, "old value kept")

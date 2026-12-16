extends ExtensionTest
## WorldPartitionMarker: defaults and the data_layers null-entry refusal.


func test_defaults() -> void:
	var it: WorldPartitionMarker = WorldPartitionMarker.new()
	add(it)
	assert_eq(it.guid, &"")
	assert_eq(it.spatially_loaded, true)
	assert_eq(it.partition_id, &"Main")
	assert_eq(it.data_layers.size(), 0)
	assert_true(it.hlod_layer == null)
	assert_eq(it.include_in_hlod, true)
	assert_eq(it.bounds_override, AABB())
	assert_eq(it.is_main_world_only, false)


func test_every_property_round_trips() -> void:
	var it: WorldPartitionMarker = WorldPartitionMarker.new()
	add(it)
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionMarker", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		it.set(prop.name, samples[prop.type])
		assert_eq(it.get(prop.name), samples[prop.type], "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_fields_round_trip() -> void:
	var it: WorldPartitionMarker = WorldPartitionMarker.new()
	add(it)
	it.guid = &"wp_abc"
	it.partition_id = &"Interiors"
	it.spatially_loaded = false
	it.include_in_hlod = false
	it.is_main_world_only = true
	var box := AABB(Vector3.ZERO, Vector3(10, 20, 30))
	it.bounds_override = box
	var hlod := WorldPartitionHLODLayer.new()
	it.hlod_layer = hlod
	assert_eq(it.guid, &"wp_abc")
	assert_eq(it.partition_id, &"Interiors")
	assert_eq(it.bounds_override, box)
	assert_eq(it.hlod_layer, hlod)


func test_data_layers_round_trip_and_null_entry_is_refused_as_a_whole() -> void:
	var it: WorldPartitionMarker = WorldPartitionMarker.new()
	add(it)
	var layer := WorldPartitionDataLayer.new()
	layer.id = &"holiday"
	var layers: Array[WorldPartitionDataLayer] = [layer]
	it.data_layers = layers
	assert_eq(it.data_layers.size(), 1)
	assert_eq(it.data_layers[0], layer)
	var bad: Array[WorldPartitionDataLayer] = [layer, null]
	it.data_layers = bad
	expect_error_sequence(["WorldPartitionMarker: data_layers must not contain null entries, keeping the old value."])
	assert_eq(it.data_layers.size(), 1, "old value kept")

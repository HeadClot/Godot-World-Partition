extends ExtensionTest
## WorldPartitionDataLayer: defaults, every property round trips, and invalid
## id/kind/load_filter/parent values are refused with one exact error and keep
## the old value.


func test_defaults() -> void:
	var it: WorldPartitionDataLayer = WorldPartitionDataLayer.new()
	assert_eq(it.id, &"")
	assert_eq(it.display_name, "")
	assert_eq(it.kind, WorldPartitionDataLayer.KIND_RUNTIME)
	assert_eq(WorldPartitionDataLayer.KIND_EDITOR, 0)
	assert_eq(WorldPartitionDataLayer.KIND_RUNTIME, 1)
	assert_eq(it.load_filter, WorldPartitionDataLayer.FILTER_BOTH)
	assert_eq(WorldPartitionDataLayer.FILTER_CLIENT_ONLY, 1)
	assert_eq(WorldPartitionDataLayer.FILTER_SERVER_ONLY, 2)
	assert_eq(it.debug_color, Color(1, 1, 1))
	assert_true(it.parent == null)


func test_every_property_round_trips() -> void:
	var it: WorldPartitionDataLayer = WorldPartitionDataLayer.new()
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	# The generic int sample (42) is out of range for both enums.
	var overrides := {"kind": WorldPartitionDataLayer.KIND_EDITOR, "load_filter": WorldPartitionDataLayer.FILTER_CLIENT_ONLY}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionDataLayer", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		var value = overrides.get(prop.name, samples[prop.type])
		it.set(prop.name, value)
		assert_eq(it.get(prop.name), value, "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_id_round_trips_and_empty_is_refused() -> void:
	var it: WorldPartitionDataLayer = WorldPartitionDataLayer.new()
	it.id = &"holiday_event"
	assert_eq(it.id, &"holiday_event")
	it.id = &""
	expect_error_sequence(["WorldPartitionDataLayer: id must not be empty, keeping the old value."])
	assert_eq(it.id, &"holiday_event", "old value kept")


func test_kind_out_of_range_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionDataLayer = WorldPartitionDataLayer.new()
	it.kind = WorldPartitionDataLayer.KIND_EDITOR
	it.kind = 99
	expect_error_sequence(["WorldPartitionDataLayer: kind must be 0 (Editor) or 1 (Runtime), keeping the old value."])
	assert_eq(it.kind, WorldPartitionDataLayer.KIND_EDITOR, "old value kept")


func test_load_filter_out_of_range_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionDataLayer = WorldPartitionDataLayer.new()
	it.load_filter = WorldPartitionDataLayer.FILTER_SERVER_ONLY
	it.load_filter = 3
	expect_error_sequence(["WorldPartitionDataLayer: load_filter must be 0 (Both), 1 (Client Only) or 2 (Server Only), keeping the old value."])
	assert_eq(it.load_filter, WorldPartitionDataLayer.FILTER_SERVER_ONLY, "old value kept")


func test_parent_round_trips_and_self_parent_is_refused() -> void:
	var it: WorldPartitionDataLayer = WorldPartitionDataLayer.new()
	var parent: WorldPartitionDataLayer = WorldPartitionDataLayer.new()
	it.parent = parent
	assert_eq(it.parent, parent)
	it.parent = it
	expect_error_sequence(["WorldPartitionDataLayer: parent must not be the layer itself, keeping the old value."])
	assert_eq(it.parent, parent, "old value kept")
	it.parent = null
	assert_true(it.parent == null)

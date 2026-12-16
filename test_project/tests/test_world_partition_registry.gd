extends ExtensionTest
## WorldPartitionRegistry: defaults, round trips, and refusals (schema,
## null cells, malformed layer_instances) with exact errors.


func test_defaults() -> void:
	var it: WorldPartitionRegistry = WorldPartitionRegistry.new()
	assert_eq(WorldPartitionRegistry.get_current_schema_version(), 1)
	assert_eq(it.schema_version, WorldPartitionRegistry.get_current_schema_version())
	assert_eq(it.bootstrap_scene_path, "")
	assert_eq(it.cells.size(), 0)
	assert_eq(it.layer_instances.size(), 0)
	assert_eq(it.world_aabb, AABB())
	assert_eq(it.build_hash, "")


func test_every_property_round_trips() -> void:
	var it: WorldPartitionRegistry = WorldPartitionRegistry.new()
	it.schema_version = 1
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionRegistry", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		it.set(prop.name, samples[prop.type])
		assert_eq(it.get(prop.name), samples[prop.type], "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")
	it.schema_version = 1


func test_schema_version_negative_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionRegistry = WorldPartitionRegistry.new()
	it.schema_version = -1
	expect_error_sequence(["WorldPartitionRegistry: schema_version must be >= 0, keeping the old value."])
	assert_eq(it.schema_version, 1, "old value kept")


func test_cells_round_trip_and_null_entry_is_refused_as_a_whole() -> void:
	var it: WorldPartitionRegistry = WorldPartitionRegistry.new()
	var cell := WorldPartitionCellDesc.new()
	cell.key = &"Main:L0:0,0,0"
	var cells: Array[WorldPartitionCellDesc] = [cell]
	it.cells = cells
	assert_eq(it.cells.size(), 1)
	assert_eq(it.cells[0], cell)
	var bad: Array[WorldPartitionCellDesc] = [cell, null]
	it.cells = bad
	expect_error_sequence(["WorldPartitionRegistry: cells must not contain null entries, keeping the old value."])
	assert_eq(it.cells.size(), 1, "old value kept")


func test_layer_instances_round_trip() -> void:
	var it: WorldPartitionRegistry = WorldPartitionRegistry.new()
	it.layer_instances = {"holiday_event": 2, "quest_x": 1}
	assert_eq(it.layer_instances.size(), 2)
	assert_eq(it.layer_instances["holiday_event"], 2)
	assert_eq(it.layer_instances["quest_x"], 1)
	var by_name: Dictionary = {&"seasonal": 0}
	it.layer_instances = by_name
	assert_eq(it.layer_instances[&"seasonal"], 0)


func test_layer_instances_bad_entries_are_refused_as_a_whole() -> void:
	var it: WorldPartitionRegistry = WorldPartitionRegistry.new()
	it.layer_instances = {"good": 2}
	it.layer_instances = {"bad_state": 7}
	expect_error_sequence(["WorldPartitionRegistry: layer_instances must map layer ids to states 0 (Unloaded), 1 (Loaded) or 2 (Activated), keeping the old value."])
	assert_eq(it.layer_instances, {"good": 2}, "old value kept")
	it.layer_instances = {"": 1}
	expect_error_sequence(["WorldPartitionRegistry: layer_instances must map layer ids to states 0 (Unloaded), 1 (Loaded) or 2 (Activated), keeping the old value."])
	assert_eq(it.layer_instances, {"good": 2}, "old value kept")
	it.layer_instances = {"wrong_type": "activated"}
	expect_error_sequence(["WorldPartitionRegistry: layer_instances must map layer ids to states 0 (Unloaded), 1 (Loaded) or 2 (Activated), keeping the old value."])
	assert_eq(it.layer_instances, {"good": 2}, "old value kept")

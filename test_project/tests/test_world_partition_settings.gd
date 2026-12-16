extends ExtensionTest
## WorldPartitionSettings: spec defaults, every property round trips, and every
## out-of-range value is refused with one exact error and keeps the old value.


func test_defaults() -> void:
	var it: WorldPartitionSettings = WorldPartitionSettings.new()
	assert_eq(it.logic_operator, WorldPartitionSettings.LOGIC_OR)
	assert_eq(WorldPartitionSettings.LOGIC_OR, 0)
	assert_eq(WorldPartitionSettings.LOGIC_AND, 1)
	assert_eq(it.max_concurrent_loads, 4)
	assert_eq(it.frame_budget_ms, 4.0)
	assert_eq(it.unload_dwell_seconds, 2.0)
	assert_eq(it.max_loaded_inactive_cells, 256)
	assert_eq(it.source_poll_interval, 0.1)
	assert_eq(it.hlod_warmup_frames, 5)
	assert_eq(it.angle_importance_weight, 0.25)
	assert_eq(it.show_grid_in_editor, false)
	assert_eq(it.partitions.size(), 0)
	assert_true(it.default_hlod_layer == null)


func test_every_property_round_trips() -> void:
	var it: WorldPartitionSettings = WorldPartitionSettings.new()
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	# The generic samples are out of range for these two validated properties.
	var overrides := {"logic_operator": WorldPartitionSettings.LOGIC_AND, "angle_importance_weight": 0.5}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionSettings", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		var value = overrides.get(prop.name, samples[prop.type])
		it.set(prop.name, value)
		assert_eq(it.get(prop.name), value, "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_logic_operator_out_of_range_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionSettings = WorldPartitionSettings.new()
	it.logic_operator = WorldPartitionSettings.LOGIC_AND
	it.logic_operator = 2
	expect_error_sequence(["WorldPartitionSettings: logic_operator must be 0 (Or) or 1 (And), keeping the old value."])
	assert_eq(it.logic_operator, WorldPartitionSettings.LOGIC_AND, "old value kept")


func test_max_concurrent_loads_below_one_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionSettings = WorldPartitionSettings.new()
	it.max_concurrent_loads = 7
	it.max_concurrent_loads = 0
	expect_error_sequence(["WorldPartitionSettings: max_concurrent_loads must be >= 1, keeping the old value."])
	assert_eq(it.max_concurrent_loads, 7, "old value kept")


func test_frame_budget_ms_must_be_positive_and_finite() -> void:
	var it: WorldPartitionSettings = WorldPartitionSettings.new()
	it.frame_budget_ms = 2.5
	it.frame_budget_ms = 0.0
	expect_error_sequence(["WorldPartitionSettings: frame_budget_ms must be a finite number > 0, keeping the old value."])
	assert_eq(it.frame_budget_ms, 2.5, "old value kept")
	it.frame_budget_ms = NAN
	expect_error_sequence(["WorldPartitionSettings: frame_budget_ms must be a finite number > 0, keeping the old value."])
	assert_eq(it.frame_budget_ms, 2.5, "old value kept")


func test_unload_dwell_seconds_negative_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionSettings = WorldPartitionSettings.new()
	it.unload_dwell_seconds = 3.0
	it.unload_dwell_seconds = -0.5
	expect_error_sequence(["WorldPartitionSettings: unload_dwell_seconds must be a finite number >= 0, keeping the old value."])
	assert_eq(it.unload_dwell_seconds, 3.0, "old value kept")


func test_max_loaded_inactive_cells_negative_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionSettings = WorldPartitionSettings.new()
	it.max_loaded_inactive_cells = 12
	it.max_loaded_inactive_cells = -1
	expect_error_sequence(["WorldPartitionSettings: max_loaded_inactive_cells must be >= 0, keeping the old value."])
	assert_eq(it.max_loaded_inactive_cells, 12, "old value kept")


func test_source_poll_interval_must_be_positive_and_finite() -> void:
	var it: WorldPartitionSettings = WorldPartitionSettings.new()
	it.source_poll_interval = 0.25
	it.source_poll_interval = 0.0
	expect_error_sequence(["WorldPartitionSettings: source_poll_interval must be a finite number > 0, keeping the old value."])
	assert_eq(it.source_poll_interval, 0.25, "old value kept")
	it.source_poll_interval = INF
	expect_error_sequence(["WorldPartitionSettings: source_poll_interval must be a finite number > 0, keeping the old value."])
	assert_eq(it.source_poll_interval, 0.25, "old value kept")


func test_hlod_warmup_frames_negative_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionSettings = WorldPartitionSettings.new()
	it.hlod_warmup_frames = 9
	it.hlod_warmup_frames = -1
	expect_error_sequence(["WorldPartitionSettings: hlod_warmup_frames must be >= 0, keeping the old value."])
	assert_eq(it.hlod_warmup_frames, 9, "old value kept")


func test_angle_importance_weight_out_of_range_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionSettings = WorldPartitionSettings.new()
	it.angle_importance_weight = 0.75
	it.angle_importance_weight = 1.5
	expect_error_sequence(["WorldPartitionSettings: angle_importance_weight must be a finite number between 0 and 1, keeping the old value."])
	assert_eq(it.angle_importance_weight, 0.75, "old value kept")
	it.angle_importance_weight = -0.1
	expect_error_sequence(["WorldPartitionSettings: angle_importance_weight must be a finite number between 0 and 1, keeping the old value."])
	assert_eq(it.angle_importance_weight, 0.75, "old value kept")


func test_partitions_round_trip_and_null_entry_is_refused_as_a_whole() -> void:
	var it: WorldPartitionSettings = WorldPartitionSettings.new()
	var partition := WorldPartitionPartition.new()
	partition.name = &"Main"
	var partitions: Array[WorldPartitionPartition] = [partition]
	it.partitions = partitions
	assert_eq(it.partitions.size(), 1)
	assert_eq(it.partitions[0], partition)
	var bad: Array[WorldPartitionPartition] = [partition, null]
	it.partitions = bad
	expect_error_sequence(["WorldPartitionSettings: partitions must not contain null entries, keeping the old value."])
	assert_eq(it.partitions.size(), 1, "old value kept")
	assert_eq(it.partitions[0], partition, "old value kept")


func test_default_hlod_layer_round_trips() -> void:
	var it: WorldPartitionSettings = WorldPartitionSettings.new()
	var layer := WorldPartitionHLODLayer.new()
	it.default_hlod_layer = layer
	assert_eq(it.default_hlod_layer, layer)
	it.default_hlod_layer = null
	assert_true(it.default_hlod_layer == null)

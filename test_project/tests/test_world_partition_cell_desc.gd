extends ExtensionTest
## WorldPartitionCellDesc: defaults, round trips, and the two validated
## fields (level, est_cost) refusing bad input with one exact error.


func test_defaults() -> void:
	var it: WorldPartitionCellDesc = WorldPartitionCellDesc.new()
	assert_eq(it.key, &"")
	assert_eq(it.partition, &"")
	assert_eq(it.level, 0)
	assert_eq(it.coord, Vector3i.ZERO)
	assert_eq(it.aabb, AABB())
	assert_eq(it.scene_path, "")
	assert_eq(it.hlod_scene_paths.size(), 0)
	assert_eq(it.layer_ids.size(), 0)
	assert_eq(it.actor_guids.size(), 0)
	assert_eq(it.est_cost, 0.0)
	assert_eq(it.content_hash, "")


func test_every_property_round_trips() -> void:
	var it: WorldPartitionCellDesc = WorldPartitionCellDesc.new()
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionCellDesc", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		it.set(prop.name, samples[prop.type])
		assert_eq(it.get(prop.name), samples[prop.type], "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_identity_and_bounds_fields_round_trip() -> void:
	var it: WorldPartitionCellDesc = WorldPartitionCellDesc.new()
	it.key = &"Main:L0:1,0,-1"
	it.partition = &"Main"
	it.level = 0
	it.coord = Vector3i(1, 0, -1)
	var box := AABB(Vector3(128, -2000000, -128), Vector3(128, 4000000, 128))
	it.aabb = box
	it.scene_path = "res://worlds/w/cells/cell_Main_L0_1_0_-1.tscn"
	assert_eq(it.key, &"Main:L0:1,0,-1")
	assert_eq(it.partition, &"Main")
	assert_eq(it.coord, Vector3i(1, 0, -1))
	assert_eq(it.aabb, box)
	assert_eq(it.scene_path, "res://worlds/w/cells/cell_Main_L0_1_0_-1.tscn")


func test_packed_arrays_round_trip() -> void:
	var it: WorldPartitionCellDesc = WorldPartitionCellDesc.new()
	it.hlod_scene_paths = PackedStringArray(["res://hlod0.tscn", "res://hlod1.tscn"])
	it.layer_ids = PackedStringArray(["holiday_event"])
	it.actor_guids = PackedStringArray(["wp_a1", "wp_b2"])
	assert_eq(it.hlod_scene_paths, PackedStringArray(["res://hlod0.tscn", "res://hlod1.tscn"]))
	assert_eq(it.layer_ids, PackedStringArray(["holiday_event"]))
	assert_eq(it.actor_guids, PackedStringArray(["wp_a1", "wp_b2"]))


func test_level_negative_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionCellDesc = WorldPartitionCellDesc.new()
	it.level = 2
	it.level = -1
	expect_error_sequence(["WorldPartitionCellDesc: level must be >= 0, keeping the old value."])
	assert_eq(it.level, 2, "old value kept")


func test_est_cost_must_be_finite_and_non_negative() -> void:
	var it: WorldPartitionCellDesc = WorldPartitionCellDesc.new()
	it.est_cost = 12.5
	it.est_cost = -1.0
	expect_error_sequence(["WorldPartitionCellDesc: est_cost must be a finite number >= 0, keeping the old value."])
	assert_eq(it.est_cost, 12.5, "old value kept")
	it.est_cost = NAN
	expect_error_sequence(["WorldPartitionCellDesc: est_cost must be a finite number >= 0, keeping the old value."])
	assert_eq(it.est_cost, 12.5, "old value kept")

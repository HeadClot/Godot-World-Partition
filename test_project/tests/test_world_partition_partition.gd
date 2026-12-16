extends ExtensionTest
## WorldPartitionPartition: defaults, property round trips, validated setters,
## and the grid helpers (the loose-hierarchical coord/bounds math both the
## builder and the scheduler are built on).


func test_defaults() -> void:
	var it: WorldPartitionPartition = WorldPartitionPartition.new()
	assert_eq(it.name, &"")
	assert_eq(it.dimension, WorldPartitionPartition.DIM_3D)
	assert_eq(WorldPartitionPartition.DIM_3D, 0)
	assert_eq(WorldPartitionPartition.DIM_2D, 1)
	assert_eq(it.cell_size, 128.0)
	assert_eq(it.loading_range, 256.0)
	assert_eq(it.is_2d, true)
	assert_eq(it.origin, Vector3.ZERO)
	assert_eq(it.bounds_method, WorldPartitionPartition.USE_CONTENT)
	assert_eq(WorldPartitionPartition.USE_CELL, 1)
	assert_eq(WorldPartitionPartition.USE_INTERSECTION, 2)
	assert_eq(it.block_on_slow_streaming, false)
	assert_eq(it.client_only_visible, false)
	assert_eq(it.priority, 0)
	assert_eq(it.hlod_setups.size(), 0)
	assert_eq(it.debug_color, Color(1, 1, 1))


func test_every_property_round_trips() -> void:
	var it: WorldPartitionPartition = WorldPartitionPartition.new()
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	# The generic int sample (42) is out of range for both enums.
	var overrides := {"dimension": WorldPartitionPartition.DIM_2D, "bounds_method": WorldPartitionPartition.USE_CELL}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionPartition", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		var value = overrides.get(prop.name, samples[prop.type])
		it.set(prop.name, value)
		assert_eq(it.get(prop.name), value, "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_name_round_trips_and_empty_is_refused() -> void:
	var it: WorldPartitionPartition = WorldPartitionPartition.new()
	it.name = &"Main"
	assert_eq(it.name, &"Main")
	# The name property is ours (StringName id); Resource.resource_name is untouched.
	assert_eq(it.resource_name, "")
	it.name = &""
	expect_error_sequence(["WorldPartitionPartition: name must not be empty, keeping the old value."])
	assert_eq(it.name, &"Main", "old value kept")


func test_dimension_out_of_range_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionPartition = WorldPartitionPartition.new()
	it.dimension = WorldPartitionPartition.DIM_2D
	it.dimension = 99
	expect_error_sequence(["WorldPartitionPartition: dimension must be 0 (3D) or 1 (2D), keeping the old value."])
	assert_eq(it.dimension, WorldPartitionPartition.DIM_2D, "old value kept")


func test_cell_size_and_loading_range_must_be_positive_and_finite() -> void:
	var it: WorldPartitionPartition = WorldPartitionPartition.new()
	it.cell_size = 64.0
	it.cell_size = 0.0
	expect_error_sequence(["WorldPartitionPartition: cell_size must be a finite number > 0, keeping the old value."])
	assert_eq(it.cell_size, 64.0, "old value kept")
	it.cell_size = NAN
	expect_error_sequence(["WorldPartitionPartition: cell_size must be a finite number > 0, keeping the old value."])
	assert_eq(it.cell_size, 64.0, "old value kept")
	it.loading_range = 128.0
	it.loading_range = INF
	expect_error_sequence(["WorldPartitionPartition: loading_range must be a finite number > 0, keeping the old value."])
	assert_eq(it.loading_range, 128.0, "old value kept")


func test_bounds_method_out_of_range_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionPartition = WorldPartitionPartition.new()
	it.bounds_method = WorldPartitionPartition.USE_INTERSECTION
	it.bounds_method = 3
	expect_error_sequence(["WorldPartitionPartition: bounds_method must be 0 (Use Content), 1 (Use Cell) or 2 (Use Intersection), keeping the old value."])
	assert_eq(it.bounds_method, WorldPartitionPartition.USE_INTERSECTION, "old value kept")


func test_hlod_setups_round_trip_and_null_entry_is_refused_as_a_whole() -> void:
	var it: WorldPartitionPartition = WorldPartitionPartition.new()
	var setup := WorldPartitionHLODSetup.new()
	setup.name = &"HLOD0"
	var setups: Array[WorldPartitionHLODSetup] = [setup]
	it.hlod_setups = setups
	assert_eq(it.hlod_setups.size(), 1)
	assert_eq(it.hlod_setups[0], setup)
	var bad: Array[WorldPartitionHLODSetup] = [setup, null]
	it.hlod_setups = bad
	expect_error_sequence(["WorldPartitionPartition: hlod_setups must not contain null entries, keeping the old value."])
	assert_eq(it.hlod_setups.size(), 1, "old value kept")


func test_grid_helpers_3d_two_dimensional_cells() -> void:
	var it: WorldPartitionPartition = WorldPartitionPartition.new()
	# Default: DIM_3D + is_2d, 128 m cells; Y is ignored, cells span full height.
	assert_eq(it.cell_coord_for_position(Vector3(200, 9999, -50), 0), Vector3i(1, 0, -1))
	assert_eq(it.cell_coord_for_position(Vector3(200, 9999, -50), 1), Vector3i(0, 0, -1))
	assert_eq(it.cell_coord_for_position(Vector3(-1, 0, -1), 0), Vector3i(-1, 0, -1))
	assert_eq(
		it.cell_bounds(Vector3i(1, 0, -1), 0),
		AABB(Vector3(128, -2000000, -128), Vector3(128, 4000000, 128))
	)
	assert_eq(
		it.cell_bounds(Vector3i(0, 0, -1), 1),
		AABB(Vector3(0, -2000000, -256), Vector3(256, 4000000, 256))
	)


func test_grid_helpers_3d_volume_cells() -> void:
	var it: WorldPartitionPartition = WorldPartitionPartition.new()
	it.is_2d = false
	assert_eq(it.cell_coord_for_position(Vector3(200, 300, -50), 0), Vector3i(1, 2, -1))
	assert_eq(
		it.cell_bounds(Vector3i(1, 2, -1), 0),
		AABB(Vector3(128, 256, -128), Vector3(128, 128, 128))
	)


func test_grid_helpers_2d_dimension() -> void:
	var it: WorldPartitionPartition = WorldPartitionPartition.new()
	it.dimension = WorldPartitionPartition.DIM_2D
	it.cell_size = 1024.0
	assert_eq(it.cell_coord_for_position(Vector3(2000, -100, 55), 0), Vector3i(1, -1, 0))
	assert_eq(it.cell_coord_for_position(Vector3(2000, -100, 55), 1), Vector3i(0, -1, 0))
	assert_eq(
		it.cell_bounds(Vector3i(1, -1, 0), 0),
		AABB(Vector3(1024, -1024, 0), Vector3(1024, 1024, 0))
	)


func test_grid_helpers_origin_offsets_the_grid() -> void:
	var it: WorldPartitionPartition = WorldPartitionPartition.new()
	it.origin = Vector3(10, 0, 20)
	assert_eq(it.cell_coord_for_position(Vector3(200, 0, -50), 0), Vector3i(1, 0, -1))
	assert_eq(it.cell_bounds(Vector3i(1, 0, -1), 0).position, Vector3(138, -2000000, -108))


func test_grid_helpers_invalid_level_is_refused() -> void:
	var it: WorldPartitionPartition = WorldPartitionPartition.new()
	assert_eq(it.cell_coord_for_position(Vector3.ZERO, -1), Vector3i.ZERO)
	expect_error_sequence(["WorldPartitionPartition: level must be between 0 and 30."])
	assert_eq(it.cell_bounds(Vector3i.ZERO, 31), AABB())
	expect_error_sequence(["WorldPartitionPartition: level must be between 0 and 30."])

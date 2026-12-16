extends ExtensionTest
## WorldPartitionSource: defaults, property round trips, validated setters,
## follow-node sampling and registration under a world.


func test_defaults() -> void:
	var it: WorldPartitionSource = WorldPartitionSource.new()
	add(it)
	assert_eq(it.enabled, true)
	assert_eq(it.priority, 0)
	assert_eq(it.target_state, 2)
	assert_eq(it.shape_kind, WorldPartitionSource.SHAPE_SPHERE)
	assert_eq(WorldPartitionSource.SHAPE_SPHERE, 0)
	assert_eq(WorldPartitionSource.SHAPE_BOX, 1)
	assert_eq(it.radius, 0.0)
	assert_eq(it.box_size, Vector3.ZERO)
	assert_eq(it.affected_partitions.size(), 0)
	assert_eq(it.include_mode, true)
	assert_eq(it.follow_node_path, NodePath(""))
	assert_eq(it.block_on_slow_streaming, false)


func test_every_property_round_trips() -> void:
	var it: WorldPartitionSource = WorldPartitionSource.new()
	add(it)
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	var overrides := {"target_state": 1, "shape_kind": WorldPartitionSource.SHAPE_BOX}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionSource", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		var value = overrides.get(prop.name, samples[prop.type])
		it.set(prop.name, value)
		assert_eq(it.get(prop.name), value, "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_validated_setters_refuse_and_keep_the_old_value() -> void:
	var it: WorldPartitionSource = WorldPartitionSource.new()
	add(it)
	it.radius = 12.0
	it.radius = -1.0
	expect_error_sequence(["WorldPartitionSource: radius must be a finite number >= 0, keeping the old value."])
	assert_eq(it.radius, 12.0, "old value kept")
	it.target_state = 9
	expect_error_sequence(["WorldPartitionSource: target_state must be 1 (Loaded) or 2 (Activated), keeping the old value."])
	assert_eq(it.target_state, 2, "old value kept")
	it.shape_kind = 7
	expect_error_sequence(["WorldPartitionSource: shape_kind must be 0 (Sphere) or 1 (Box), keeping the old value."])
	it.box_size = Vector3(-1, 0, 0)
	expect_error_sequence(["WorldPartitionSource: box_size components must be finite and >= 0, keeping the old value."])


func test_streaming_enabled_alias_and_follow_position() -> void:
	var world: WorldPartitionWorld = WorldPartitionWorld.new()
	world.mode = WorldPartitionWorld.MODE_AUTHORING
	add(world)
	var source: WorldPartitionSource = WorldPartitionSource.new()
	world.add_child(source)
	var target := Node3D.new()
	target.position = Vector3(5, 6, 7)
	add(target)
	source.position = Vector3(100, 0, 0)
	source.follow_node_path = source.get_path_to(target)
	assert_eq(source.get_source_position(), Vector3(5, 6, 7))
	source.set_streaming_enabled(false)
	assert_eq(source.enabled, false)
	assert_eq(source.is_streaming_enabled(), false)
	# A freed follow target falls back to the source's own position.
	target.free()
	await idle(2)
	assert_eq(source.get_source_position(), Vector3(100, 0, 0))

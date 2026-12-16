extends ExtensionTest
## WorldPartitionSource2D: 2D twin of WorldPartitionSource — defaults,
## round trips, validated setters, follow-node sampling in XY.


func test_defaults() -> void:
	var it: WorldPartitionSource2D = WorldPartitionSource2D.new()
	add(it)
	assert_eq(it.enabled, true)
	assert_eq(it.priority, 0)
	assert_eq(it.target_state, 2)
	assert_eq(it.radius, 0.0)
	assert_eq(it.get_source_position_2d(), Vector2.ZERO)


func test_every_property_round_trips() -> void:
	var it: WorldPartitionSource2D = WorldPartitionSource2D.new()
	add(it)
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	var overrides := {"target_state": 1, "shape_kind": WorldPartitionSource2D.SHAPE_BOX}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionSource2D", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		var value = overrides.get(prop.name, samples[prop.type])
		it.set(prop.name, value)
		assert_eq(it.get(prop.name), value, "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_validated_setters_refuse_and_keep_the_old_value() -> void:
	var it: WorldPartitionSource2D = WorldPartitionSource2D.new()
	add(it)
	it.radius = 10.0
	it.radius = NAN
	expect_error_sequence(["WorldPartitionSource2D: radius must be a finite number >= 0, keeping the old value."])
	assert_eq(it.radius, 10.0, "old value kept")
	it.target_state = 0
	expect_error_sequence(["WorldPartitionSource2D: target_state must be 1 (Loaded) or 2 (Activated), keeping the old value."])


func test_follow_position_is_xy() -> void:
	var world: WorldPartitionWorld2D = WorldPartitionWorld2D.new()
	world.mode = WorldPartitionWorld2D.MODE_AUTHORING
	add(world)
	var source: WorldPartitionSource2D = WorldPartitionSource2D.new()
	world.add_child(source)
	var target := Node2D.new()
	target.position = Vector2(40, -25)
	add(target)
	source.position = Vector2(900, 900)
	source.follow_node_path = source.get_path_to(target)
	assert_eq(source.get_source_position_2d(), Vector2(40, -25))
	assert_eq(source.get_source_position(), Vector3(40, -25, 0))

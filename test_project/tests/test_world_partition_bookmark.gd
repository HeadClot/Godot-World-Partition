extends ExtensionTest
## WorldPartitionBookmark: defaults, round trips, validated setters.


func test_defaults() -> void:
	var it: WorldPartitionBookmark = WorldPartitionBookmark.new()
	assert_eq(it.region_rect, Rect2())
	assert_eq(it.camera_transform, Transform3D.IDENTITY)
	assert_eq(it.enabled_hlod_levels.size(), 0)


func test_every_property_round_trips() -> void:
	var it: WorldPartitionBookmark = WorldPartitionBookmark.new()
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	var overrides := {
		"region_rect": Rect2(10, 20, 300, 200),
		"camera_transform": Transform3D(Basis.IDENTITY, Vector3(5, 6, 7)),
		"enabled_hlod_levels": PackedInt32Array([0, 1]),
	}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionBookmark", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR):
			continue
		if not samples.has(prop.type) and not overrides.has(prop.name):
			continue
		var value = overrides[prop.name] if overrides.has(prop.name) else samples[prop.type]
		it.set(prop.name, value)
		assert_eq(it.get(prop.name), value, "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_validated_setters_refuse_and_keep_the_old_value() -> void:
	var it: WorldPartitionBookmark = WorldPartitionBookmark.new()
	it.region_rect = Rect2(1, 2, 30, 40)
	it.region_rect = Rect2(NAN, 0, 10, 10)
	expect_error_sequence(["WorldPartitionBookmark: region_rect components must be finite, keeping the old value."])
	assert_eq(it.region_rect, Rect2(1, 2, 30, 40), "old value kept")
	it.enabled_hlod_levels = PackedInt32Array([0, -1])
	expect_error_sequence(["WorldPartitionBookmark: enabled_hlod_levels must not contain negative levels, keeping the old value."])
	assert_eq(it.enabled_hlod_levels.size(), 0, "old value kept")

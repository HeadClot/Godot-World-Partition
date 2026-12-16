extends ExtensionTest
## WorldPartitionRegionVolume2D: defaults, round trips, size refusal.


func test_defaults_and_round_trips() -> void:
	var it: WorldPartitionRegionVolume2D = WorldPartitionRegionVolume2D.new()
	add(it)
	assert_eq(it.region_name, &"")
	assert_eq(it.size, Vector2(1024, 1024))
	it.region_name = &"Town"
	it.size = Vector2(512, 256)
	assert_eq(it.region_name, &"Town")
	assert_eq(it.size, Vector2(512, 256))
	it.size = Vector2(512, -1)
	expect_error_sequence(["WorldPartitionRegionVolume2D: size components must be finite and > 0, keeping the old value."])
	assert_eq(it.size, Vector2(512, 256), "old value kept")

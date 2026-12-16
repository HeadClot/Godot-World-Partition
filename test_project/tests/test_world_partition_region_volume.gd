extends ExtensionTest
## WorldPartitionRegionVolume: defaults, round trips, size refusal.


func test_defaults_and_round_trips() -> void:
	var it: WorldPartitionRegionVolume = WorldPartitionRegionVolume.new()
	add(it)
	assert_eq(it.region_name, &"")
	assert_eq(it.size, Vector3(128, 32, 128))
	it.region_name = &"Village"
	it.size = Vector3(10, 5, 20)
	assert_eq(it.region_name, &"Village")
	assert_eq(it.size, Vector3(10, 5, 20))
	it.size = Vector3(0, 5, 20)
	expect_error_sequence(["WorldPartitionRegionVolume: size components must be finite and > 0, keeping the old value."])
	assert_eq(it.size, Vector3(10, 5, 20), "old value kept")
	it.size = Vector3(INF, 5, 20)
	expect_error_sequence(["WorldPartitionRegionVolume: size components must be finite and > 0, keeping the old value."])

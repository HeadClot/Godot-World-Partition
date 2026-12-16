extends ExtensionTest
## Phase 4 T4.1 region helpers (game-mode unit coverage for the
## editor dock pieces): canvas world<->screen mapping round-trips,
## region rect signals, and preview meta filtering/plane mapping.
## The editor-side lifecycle (internal preview root) is covered by
## tests/editor_smoke/region_dock_smoke.tscn.


func test_canvas_mapping_round_trips() -> void:
	var canvas_script: GDScript = load("res://addons/world_partition/region_canvas.gd")
	var canvas: Control = canvas_script.new()
	canvas.size = Vector2(544, 416)
	canvas.set_world_bounds(Rect2(0, 0, 512, 384))
	for point in [Vector2(0, 0), Vector2(512, 384), Vector2(100, 50), Vector2(-64, 700)]:
		var round_trip: Vector2 = canvas.canvas_to_world(canvas.world_to_canvas(point))
		assert_true(round_trip.is_equal_approx(point), "%s round-trips through canvas (got %s)" % [str(point), str(round_trip)])
	canvas.free()


func test_canvas_region_rect_signal() -> void:
	var canvas_script: GDScript = load("res://addons/world_partition/region_canvas.gd")
	var canvas: Control = canvas_script.new()
	canvas.size = Vector2(544, 416)
	canvas.set_world_bounds(Rect2(0, 0, 512, 384))
	var seen: Array = []
	canvas.region_changed.connect(func(rect: Rect2) -> void: seen.append(rect))
	canvas.set_region_rect(Rect2(10, 20, 100, 50))
	assert_eq(seen.size(), 1)
	assert_eq(canvas.get_region_rect(), Rect2(10, 20, 100, 50))
	canvas.free()


func test_preview_metas_plane_mapping_and_filter() -> void:
	var preview_script: GDScript = load("res://addons/world_partition/region_preview.gd")
	var registry := WorldPartitionRegistry.new()
	var detail := WorldPartitionCellDesc.new()
	detail.key = &"Main:L0:0,0,0"
	detail.coord = Vector3i.ZERO
	detail.aabb = AABB(Vector3(0, -5, 0), Vector3(128, 10, 128))
	var hlod := WorldPartitionCellDesc.new()
	hlod.key = &"Main:HLOD0:0,0,0"
	hlod.coord = Vector3i.ZERO
	hlod.aabb = AABB(Vector3(0, -5, 0), Vector3(256, 10, 256))
	hlod.is_hlod = true
	var cells: Array[WorldPartitionCellDesc] = [detail, hlod]
	registry.cells = cells
	var metas_3d: Array = preview_script.metas_from_registry(registry, false)
	assert_eq(metas_3d.size(), 2)
	assert_eq(metas_3d[0]["rect"], Rect2(0, 0, 128, 128), "3D plane rect uses X/Z")
	assert_eq(metas_3d[1]["is_hlod"], true)
	var metas_2d: Array = preview_script.metas_from_registry(registry, true)
	assert_eq(metas_2d[0]["rect"], Rect2(0, -5, 128, 10), "2D plane rect uses X/Y")
	var inside: Array = preview_script.cells_in_rect(metas_3d, Rect2(64, 64, 10, 10))
	assert_eq(inside.size(), 2, "both cells intersect the probe rect")
	var outside: Array = preview_script.cells_in_rect(metas_3d, Rect2(1000, 1000, 10, 10))
	assert_eq(outside.size(), 0)

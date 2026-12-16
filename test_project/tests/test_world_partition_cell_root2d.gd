extends ExtensionTest
## WorldPartitionCellRoot2D: capture/restore incl. TileMapLayer.enabled
## (AC-27b/c facets: Loaded disables tilemaps, Activated restores the
## authored enabled value, authored-off stays off).


func test_defaults_and_level_refusal() -> void:
	var it: WorldPartitionCellRoot2D = WorldPartitionCellRoot2D.new()
	add(it)
	assert_eq(it.cell_key, &"")
	it.level = -2
	expect_error_sequence(["WorldPartitionCellRoot2D: level must be >= 0, keeping the old value."])


func test_tilemap_and_shape_capture_restore() -> void:
	var root: WorldPartitionCellRoot2D = add(WorldPartitionCellRoot2D.new())
	var on_layer := TileMapLayer.new()
	on_layer.name = "OnLayer"
	on_layer.enabled = true
	root.add_child(on_layer)
	var off_layer := TileMapLayer.new()
	off_layer.name = "OffLayer"
	off_layer.enabled = false # authored off must stay off
	root.add_child(off_layer)
	var body := StaticBody2D.new()
	body.name = "Body"
	var shape := CollisionShape2D.new()
	shape.name = "Shape"
	var rect := RectangleShape2D.new()
	rect.size = Vector2(16, 16)
	shape.shape = rect
	shape.disabled = true # authored off
	body.add_child(shape)
	root.add_child(body)
	await idle(2)
	root.capture_authored_state()
	root.apply_loaded_state()
	await idle(2)
	assert_eq(on_layer.enabled, false, "Loaded disables TileMapLayers")
	assert_eq(off_layer.enabled, false)
	assert_true(shape.disabled)
	root.apply_activated_state()
	await idle(3)
	assert_eq(on_layer.enabled, true, "authored-on TileMapLayer restored")
	assert_eq(off_layer.enabled, false, "authored-off TileMapLayer stays off")
	assert_true(shape.disabled, "authored-disabled shape stays disabled")
	assert_eq(root.visible, true)

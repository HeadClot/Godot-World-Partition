extends ExtensionTest
## WorldPartitionCellRoot: identity properties and the capture/restore
## activation contract (authored-off content stays off after a
## Loaded -> Activated cycle).


func test_defaults_and_level_refusal() -> void:
	var it: WorldPartitionCellRoot = WorldPartitionCellRoot.new()
	add(it)
	assert_eq(it.cell_key, &"")
	assert_eq(it.level, 0)
	it.level = -1
	expect_error_sequence(["WorldPartitionCellRoot: level must be >= 0, keeping the old value."])
	it.cell_key = &"Main:L0:1,0,0"
	it.partition = &"Main"
	it.level = 2
	it.actor_guids = PackedStringArray(["wp_a"])
	assert_eq(it.cell_key, &"Main:L0:1,0,0")
	assert_eq(it.level, 2)
	assert_eq(it.actor_guids, PackedStringArray(["wp_a"]))


func test_capture_restore_keeps_authored_off_state() -> void:
	var root: WorldPartitionCellRoot = add(WorldPartitionCellRoot.new())
	var body := StaticBody3D.new()
	body.name = "Body"
	var shape := CollisionShape3D.new()
	shape.name = "Shape"
	var box := BoxShape3D.new()
	box.size = Vector3(4, 4, 4)
	shape.shape = box
	shape.disabled = true # authored off
	body.add_child(shape)
	root.add_child(body)
	var area := Area3D.new()
	area.name = "Area"
	area.monitoring = false # authored off
	root.add_child(area)
	var hidden := MeshInstance3D.new()
	hidden.name = "Hidden"
	hidden.visible = false # authored hidden descendant
	root.add_child(hidden)
	await idle(2)
	root.capture_authored_state()
	root.apply_loaded_state()
	assert_eq(root.visible, false)
	assert_eq(root.process_mode, Node.PROCESS_MODE_DISABLED)
	await idle(2)
	assert_true(shape.disabled, "shape stays disabled while Loaded")
	assert_eq(area.monitoring, false)
	root.apply_activated_state()
	await idle(3)
	assert_eq(root.visible, true)
	assert_eq(root.process_mode, Node.PROCESS_MODE_INHERIT)
	assert_true(shape.disabled, "authored-disabled shape stays disabled after activation")
	assert_eq(area.monitoring, false, "authored monitoring=false stays off")
	assert_eq(hidden.visible, false, "authored hidden descendant unchanged")

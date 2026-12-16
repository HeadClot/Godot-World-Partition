extends ExtensionTest
## WorldPartitionBuilder: authoring-scene inventory, loose-grid cell
## assignment (AC-1), validation catalogue (AC-2), GUID stability and
## diffs (AC-3), deterministic rebuild hashes (AC-4), hand-authored
## cell overrides (AC-6), and the 2D bounds warnings (W-2D1).
##
## Authoring scenes are packed programmatically to user:// so the
## builder under test reads exactly what a designer's scene contains.


func _settings_3d() -> WorldPartitionSettings:
	var settings := WorldPartitionSettings.new()
	var part := WorldPartitionPartition.new()
	part.name = &"Main"
	part.dimension = WorldPartitionPartition.DIM_3D
	part.cell_size = 128.0
	part.loading_range = 256.0
	part.is_2d = true
	var parts: Array[WorldPartitionPartition] = [part]
	settings.partitions = parts
	settings.source_poll_interval = 0.05
	settings.unload_dwell_seconds = 0.05
	return settings


func _settings_2d() -> WorldPartitionSettings:
	var settings := WorldPartitionSettings.new()
	var part := WorldPartitionPartition.new()
	part.name = &"Main"
	part.dimension = WorldPartitionPartition.DIM_2D
	part.cell_size = 1024.0
	part.loading_range = 2048.0
	var parts: Array[WorldPartitionPartition] = [part]
	settings.partitions = parts
	return settings


func _own_all(root: Node) -> void:
	var stack: Array[Node] = [root]
	while not stack.is_empty():
		var node: Node = stack.pop_back()
		for child in node.get_children():
			child.owner = root
			stack.push_back(child)


func _pack_to(root: Node, path: String) -> void:
	_own_all(root)
	var scene := PackedScene.new()
	assert_eq(scene.pack(root), OK, "pack %s" % path)
	assert_eq(ResourceSaver.save(scene, path), OK, "save %s" % path)


func _mesh_box(size: float) -> MeshInstance3D:
	var mesh_instance := MeshInstance3D.new()
	var mesh := BoxMesh.new()
	mesh.size = Vector3(size, size, size)
	mesh_instance.mesh = mesh
	return mesh_instance


func _marker_3d(guid: StringName, at: Vector3, box_size: float) -> WorldPartitionMarker:
	var marker := WorldPartitionMarker.new()
	marker.position = at
	marker.guid = guid
	var content := Node3D.new()
	content.name = "Content"
	content.add_child(_mesh_box(box_size))
	marker.add_child(content)
	return marker


## 3x3 authoring world: one marker at each cell centre of the
## 128m grid centred on the origin (cells (-1..1, -1..1) in XZ).
func _authoring_3x3(path: String, skip_guid: String = "", duplicate_guid: bool = false) -> void:
	var root := Node3D.new()
	root.name = "Authoring"
	var systems := Node.new()
	systems.name = "GameSystems"
	root.add_child(systems)
	for gx in [-1, 0, 1]:
		for gz in [-1, 0, 1]:
			var guid := &"wp_c_%d_%d" % [gx, gz]
			if skip_guid == String(guid):
				guid = &""
			if duplicate_guid and gx == 1 and gz == 1:
				guid = &"wp_c_0_0"
			var marker := _marker_3d(guid, Vector3(gx * 128 + 64, 0, gz * 128 + 64), 20.0)
			root.add_child(marker)
	_pack_to(root, path)
	root.free()


func _build(path: String, out_dir: String, settings: Resource, extra: Dictionary = {}) -> Dictionary:
	var options := {"settings": settings}
	options.merge(extra)
	return WorldPartitionBuilder.new().build_cells(path, out_dir, options)


func _errors_text(report: Dictionary) -> String:
	return str(report.get("errors", []))


func test_ac1_builds_3x3_world_with_hand_computed_assignments() -> void:
	var out_dir := "user://wp_builder_ac1"
	var authoring := "user://wp_authoring_3x3.tscn"
	_authoring_3x3(authoring)
	var report := _build(authoring, out_dir, _settings_3d(), {"force_rebuild": true})
	assert_true(report["ok"], "build ok: %s" % _errors_text(report))
	assert_eq(report["errors"].size(), 0)
	assert_eq(report["cells"], 9)
	assert_true(ResourceLoader.exists(report["registry_path"]), "registry written")
	assert_true(ResourceLoader.exists(report["bootstrap_path"]), "bootstrap written")
	var registry: WorldPartitionRegistry = ResourceLoader.load(report["registry_path"])
	assert_eq(registry.cells.size(), 9)
	var expected_keys: Array[String] = []
	for gx in [-1, 0, 1]:
		for gz in [-1, 0, 1]:
			expected_keys.append("Main:L0:%d,0,%d" % [gx, gz])
			var cell_path := "%s/cells/cell_Main_L0_%d_0_%d.tscn" % [out_dir, gx, gz]
			assert_true(ResourceLoader.exists(cell_path), "cell scene %s" % cell_path)
	var got_keys: Array[String] = []
	for desc in registry.cells:
		got_keys.append(String(desc.key))
		# Hand-computed centre rule: the marker for cell (x,z) carries
		# guid wp_c_x_z and must land in exactly that cell.
		assert_eq(desc.actor_guids.size(), 1)
		var parts := String(desc.key).split(":")
		var coords := parts[2].split(",")
		assert_eq(String(desc.actor_guids[0]), "wp_c_%s_%s" % [coords[0], coords[2]], "guid lands in its centre cell: %s" % String(desc.key))
	got_keys.sort()
	expected_keys.sort()
	assert_eq(got_keys, expected_keys)
	# Generated cell content roots carry the marker GUID as meta
	# (Phase 3 GUID-keyed delta identity).
	var cell_scene: PackedScene = ResourceLoader.load(registry.cells[0].scene_path, "PackedScene", ResourceLoader.CACHE_MODE_REPLACE)
	var cell_instance: Node = cell_scene.instantiate()
	var stamped: Array[String] = []
	var walk_stack: Array[Node] = [cell_instance]
	while not walk_stack.is_empty():
		var wn: Node = walk_stack.pop_back()
		if wn.has_meta("wp_guid"):
			stamped.append(String(wn.get_meta("wp_guid")))
		for wc in wn.get_children():
			walk_stack.push_back(wc)
	assert_eq(stamped.size(), 1, "exactly one GUID-stamped content root per cell: %s" % str(stamped))
	assert_true(String(registry.cells[0].actor_guids[0]) == stamped[0], "meta GUID matches the registry actor GUID")
	cell_instance.free()
	# Bootstrap contains the unmarked systems node, no markers.
	var bootstrap: PackedScene = ResourceLoader.load(report["bootstrap_path"])
	var instance: Node = bootstrap.instantiate()
	assert_true(instance.get_node_or_null("GameSystems") != null, "bootstrap keeps unmarked content")
	instance.free()


func test_ac3_rebuild_is_stable_and_guid_diff_is_reported() -> void:
	var out_dir := "user://wp_builder_ac3"
	var authoring := "user://wp_authoring_ac3.tscn"
	_authoring_3x3(authoring)
	var settings := _settings_3d()
	var first := _build(authoring, out_dir, settings)
	assert_true(first["ok"], "%s" % _errors_text(first))
	assert_eq(first["packed_cells"], 9)
	var second := _build(authoring, out_dir, settings)
	assert_true(second["ok"], "%s" % _errors_text(second))
	# AC-4 facet: identical registry hash on rebuild.
	assert_eq(second["build_hash"], first["build_hash"], "deterministic build hash")
	assert_eq(second["packed_cells"], 0, "unchanged cells are not rewritten")
	assert_eq(second["skipped_cells"], 9)
	# Delete one marker, add a different GUID in the same cell.
	var root := Node3D.new()
	root.name = "Authoring"
	root.add_child(_marker_3d(&"wp_c_0_0", Vector3(64, 0, 64), 20.0))
	root.add_child(_marker_3d(&"wp_replacement", Vector3(192, 0, 64), 20.0))
	_pack_to(root, authoring)
	root.free()
	var third := _build(authoring, out_dir, settings)
	assert_true(third["ok"], "%s" % _errors_text(third))
	assert_eq(third["guids_removed"].size(), 8, "the 8 dropped markers report as removed: %s" % str(third["guids_removed"]))
	assert_true(third["guids_added"].has("wp_replacement"), "added GUID reported")
	assert_true(third["guids_removed"].has("wp_c_1_0"), "removed GUID named")


func test_ac2_missing_and_duplicate_guids_fail_without_writing() -> void:
	var settings := _settings_3d()
	_authoring_3x3("user://wp_authoring_missing.tscn", "wp_c_0_0")
	var missing := _build("user://wp_authoring_missing.tscn", "user://wp_builder_missing", settings)
	assert_eq(missing["ok"], false)
	assert_true(_errors_text(missing).contains("E2"), "missing GUID is E2: %s" % _errors_text(missing))
	assert_true(_errors_text(missing).contains("no GUID"), "missing GUID named: %s" % _errors_text(missing))
	assert_false(ResourceLoader.exists("user://wp_builder_missing/wp_authoring_missing_registry.res"), "failed build writes no registry")
	_authoring_3x3("user://wp_authoring_dup.tscn", "", true)
	var dup := _build("user://wp_authoring_dup.tscn", "user://wp_builder_dup", settings)
	assert_eq(dup["ok"], false)
	assert_true(_errors_text(dup).contains("duplicate marker GUID"), "duplicate GUID named: %s" % _errors_text(dup))


func test_ac2_nested_marker_and_empty_marker_fail() -> void:
	var settings := _settings_3d()
	var root := Node3D.new()
	root.name = "Authoring"
	var outer := _marker_3d(&"wp_outer", Vector3.ZERO, 10.0)
	var inner := WorldPartitionMarker.new()
	inner.guid = &"wp_inner"
	var inner_content := Node3D.new()
	inner_content.name = "InnerContent"
	inner.add_child(inner_content)
	outer.get_child(0).add_child(inner)
	root.add_child(outer)
	var empty := WorldPartitionMarker.new()
	empty.guid = &"wp_empty"
	root.add_child(empty)
	_pack_to(root, "user://wp_authoring_nested.tscn")
	root.free()
	var report := _build("user://wp_authoring_nested.tscn", "user://wp_builder_nested", settings)
	assert_eq(report["ok"], false)
	assert_true(_errors_text(report).contains("nested marker"), "nested: %s" % _errors_text(report))
	assert_true(_errors_text(report).contains("no content child"), "empty: %s" % _errors_text(report))


func test_ac2_cross_cell_signal_is_e1() -> void:
	var settings := _settings_3d()
	var root := Node3D.new()
	root.name = "Authoring"
	var marker_a := _marker_3d(&"wp_a", Vector3(64, 0, 64), 10.0)
	var marker_b := _marker_3d(&"wp_b", Vector3(192, 0, 64), 10.0)
	root.add_child(marker_a)
	root.add_child(marker_b)
	_pack_to(root, "user://wp_authoring_xcell.tscn")
	# Rebuild the scene with a live connection A -> B: pack loses
	# runtime-only connections, so author it through a second pack
	# where the connection exists before packing.
	var emitter := Area3D.new()
	emitter.name = "Emitter"
	marker_a.get_child(0).add_child(emitter)
	var target: Node = marker_b.get_child(0)
	# A built-in signal connected persistently is what an editor-made
	# connection looks like in a packed scene (runtime-only user
	# signals do not pack; probed).
	emitter.connect("body_entered", Callable(target, "queue_free"), CONNECT_PERSIST)
	_pack_to(root, "user://wp_authoring_xcell.tscn")
	root.free()
	var report := _build("user://wp_authoring_xcell.tscn", "user://wp_builder_xcell", settings)
	assert_eq(report["ok"], false)
	assert_true(_errors_text(report).contains("E1"), "cross-cell signal is E1: %s" % _errors_text(report))


func test_w1_spill_warning_and_fail_on_warning() -> void:
	var settings := _settings_3d()
	var root := Node3D.new()
	root.name = "Authoring"
	# 100m box centred exactly on the x=128 cell edge: assigned by
	# centre rule to cell (1,0,0), spilling 50m (> 1/4 of 128) left.
	root.add_child(_marker_3d(&"wp_spill", Vector3(128, 0, 64), 100.0))
	_pack_to(root, "user://wp_authoring_spill.tscn")
	root.free()
	var report := _build("user://wp_authoring_spill.tscn", "user://wp_builder_spill", settings)
	assert_true(report["ok"], "warning does not fail by default: %s" % _errors_text(report))
	assert_true(str(report["warnings"]).contains("W1"), "spill warns W1: %s" % str(report["warnings"]))
	var strict := _build("user://wp_authoring_spill.tscn", "user://wp_builder_spill_strict", settings, {"fail_on_warning": true})
	assert_eq(strict["ok"], false, "fail_on_warning turns W1 into a failed build")


func test_ac6_override_scene_is_kept_and_wrong_guids_fail() -> void:
	var out_dir := "user://wp_builder_ac6"
	# user:// persists across runs: drop any stale override (the
	# wrong-GUID one from a previous run must not poison this build).
	var stale_override := ProjectSettings.globalize_path(out_dir + "/overrides/cell_Main_L0_0_0_0.tscn")
	if FileAccess.file_exists(stale_override):
		DirAccess.remove_absolute(stale_override)
	_authoring_3x3("user://wp_authoring_ac6.tscn")
	var settings := _settings_3d()
	var first := _build("user://wp_authoring_ac6.tscn", out_dir, settings)
	assert_true(first["ok"], "%s" % _errors_text(first))
	# Hand-author an override for cell (0,0,0) with the right GUID/key.
	var override_root: WorldPartitionCellRoot = WorldPartitionCellRoot.new()
	override_root.name = "CellRoot"
	override_root.cell_key = &"Main:L0:0,0,0"
	override_root.partition = &"Main"
	override_root.actor_guids = PackedStringArray(["wp_c_0_0"])
	var extra := Node3D.new()
	extra.name = "HandPlaced"
	override_root.add_child(extra)
	var overrides_dir := DirAccess.open("user://wp_builder_ac6")
	assert_true(overrides_dir != null)
	assert_eq(overrides_dir.make_dir_recursive("overrides"), OK)
	_pack_to(override_root, out_dir + "/overrides/cell_Main_L0_0_0_0.tscn")
	override_root.free()
	var second := _build("user://wp_authoring_ac6.tscn", out_dir, settings)
	assert_true(second["ok"], "override kept: %s" % _errors_text(second))
	assert_eq(second["overrides_kept"], 1)
	var override_scene: PackedScene = ResourceLoader.load(out_dir + "/overrides/cell_Main_L0_0_0_0.tscn")
	var override_instance: Node = override_scene.instantiate()
	assert_true(override_instance.get_node_or_null("HandPlaced") != null, "override content survives the rebuild")
	override_instance.free()
	# Wrong GUIDs in the override fail the build with E3.
	var bad_root: WorldPartitionCellRoot = WorldPartitionCellRoot.new()
	bad_root.name = "CellRoot"
	bad_root.cell_key = &"Main:L0:0,0,0"
	bad_root.partition = &"Main"
	bad_root.actor_guids = PackedStringArray(["wp_wrong"])
	_pack_to(bad_root, out_dir + "/overrides/cell_Main_L0_0_0_0.tscn")
	bad_root.free()
	var third := _build("user://wp_authoring_ac6.tscn", out_dir, settings)
	assert_eq(third["ok"], false)
	assert_true(_errors_text(third).contains("override"), "wrong-GUID override named: %s" % _errors_text(third))


func test_builder_2d_assignments_and_w2d1() -> void:
	var settings := _settings_2d()
	var root := Node2D.new()
	root.name = "Authoring2D"
	for gx in [0, 1, 2]:
		var marker := WorldPartitionMarker2D.new()
		marker.position = Vector2(gx * 1024 + 512, 512)
		marker.guid = &"wp_2d_%d" % gx
		var content := Node2D.new()
		content.name = "Content"
		var polygon := Polygon2D.new()
		polygon.polygon = PackedVector2Array([Vector2(-10, -10), Vector2(10, -10), Vector2(10, 10), Vector2(-10, 10)])
		content.add_child(polygon)
		marker.add_child(content)
		root.add_child(marker)
	# Bounds-less marker: point fallback + W-2D1.
	var bare := WorldPartitionMarker2D.new()
	bare.position = Vector2(512, 1536)
	bare.guid = &"wp_2d_bare"
	var bare_content := Node2D.new()
	bare_content.name = "BareContent"
	bare.add_child(bare_content)
	root.add_child(bare)
	_pack_to(root, "user://wp_authoring_2d.tscn")
	root.free()
	var report := _build("user://wp_authoring_2d.tscn", "user://wp_builder_2d", settings)
	assert_true(report["ok"], "%s" % _errors_text(report))
	assert_true(str(report["warnings"]).contains("W-2D1"), "point fallback warns: %s" % str(report["warnings"]))
	assert_eq(report["cells"], 4)
	var registry: WorldPartitionRegistry = ResourceLoader.load(report["registry_path"])
	var keys: Array[String] = []
	for desc in registry.cells:
		keys.append(String(desc.key))
	keys.sort()
	assert_eq(keys, ["Main:L0:0,0,0", "Main:L0:0,1,0", "Main:L0:1,0,0", "Main:L0:2,0,0"])
	var cell_scene: PackedScene = ResourceLoader.load(registry.cells[0].scene_path)
	var cell_instance: Node = cell_scene.instantiate()
	assert_true(cell_instance is WorldPartitionCellRoot2D, "2D cell root type")
	cell_instance.free()


func test_validate_world_reports_without_writing() -> void:
	_authoring_3x3("user://wp_authoring_validate.tscn", "wp_c_0_0")
	var report: Dictionary = WorldPartitionBuilder.new().validate_world("user://wp_authoring_validate.tscn", {"settings": _settings_3d()})
	assert_eq(report["ok"], false)
	assert_true(_errors_text(report).contains("E2"))
	assert_false(ResourceLoader.exists("user://wp_authoring_validate_registry.res"), "validate writes nothing")


func test_validate_registry_catches_missing_cell_scene() -> void:
	var out_dir := "user://wp_builder_ac22"
	_authoring_3x3("user://wp_authoring_ac22.tscn")
	var report := _build("user://wp_authoring_ac22.tscn", out_dir, _settings_3d())
	assert_true(report["ok"], "%s" % _errors_text(report))
	var good: Dictionary = WorldPartitionBuilder.validate_registry(report["registry_path"])
	assert_true(good["ok"], "fresh registry validates: %s" % str(good.get("errors")))
	var cell_file := "user://wp_builder_ac22/cells/cell_Main_L0_0_0_0.tscn"
	var absolute := ProjectSettings.globalize_path(cell_file)
	assert_eq(DirAccess.remove_absolute(absolute), OK)
	var bad: Dictionary = WorldPartitionBuilder.validate_registry(report["registry_path"])
	assert_eq(bad["ok"], false)
	assert_true(str(bad["errors"]).contains("cell_Main_L0_0_0_0.tscn"), "missing file named: %s" % str(bad["errors"]))


func _count_nodes(root: Node) -> int:
	var count := 0
	var stack: Array[Node] = [root]
	while not stack.is_empty():
		var node: Node = stack.pop_back()
		count += 1
		for child in node.get_children():
			stack.push_back(child)
	return count


func _find_all(root: Node, wanted_class: String) -> Array[Node]:
	var found: Array[Node] = []
	var stack: Array[Node] = [root]
	while not stack.is_empty():
		var node: Node = stack.pop_back()
		if node.is_class(wanted_class):
			found.append(node)
		for child in node.get_children():
			stack.push_back(child)
	return found


func test_ac7_instancing_transformer_preserves_transforms() -> void:
	var settings := _settings_3d()
	var root := Node3D.new()
	root.name = "Authoring"
	var marker := WorldPartitionMarker.new()
	marker.position = Vector3(64, 0, 64)
	marker.guid = &"wp_props"
	var content := Node3D.new()
	content.name = "Content"
	var shared_mesh := BoxMesh.new()
	shared_mesh.size = Vector3(2, 2, 2)
	var expected: Array[Vector3] = []
	for i in 60:
		var mi := MeshInstance3D.new()
		mi.name = "Prop_%d" % i
		mi.mesh = shared_mesh
		var local := Vector3((i % 10) * 8, 0, (i / 10) * 8)
		mi.position = local
		content.add_child(mi)
		expected.append(Vector3(64, 0, 64) + local)
	var scripted := _mesh_box(4.0)
	scripted.name = "ScriptedProp"
	var gdscript := GDScript.new()
	gdscript.source_code = "extends MeshInstance3D\n"
	assert_eq(gdscript.reload(), OK)
	scripted.set_script(gdscript)
	content.add_child(scripted)
	var body := StaticBody3D.new()
	body.name = "SolidProp"
	var shape := CollisionShape3D.new()
	var box_shape := BoxShape3D.new()
	box_shape.size = Vector3(4, 4, 4)
	shape.shape = box_shape
	body.add_child(shape)
	body.add_child(_mesh_box(4.0))
	content.add_child(body)
	marker.add_child(content)
	root.add_child(marker)
	_pack_to(root, "user://wp_authoring_transform.tscn")
	root.free()
	var plain := _build("user://wp_authoring_transform.tscn", "user://wp_transform_plain", settings, {"force_rebuild": true})
	assert_true(plain["ok"], "%s" % _errors_text(plain))
	var instanced := _build("user://wp_authoring_transform.tscn", "user://wp_transform_inst", settings, {"force_rebuild": true, "transformers": PackedStringArray(["instancing"])})
	assert_true(instanced["ok"], "%s" % _errors_text(instanced))
	assert_true(str(instanced["warnings"]).contains("W4"), "exclusions reported: %s" % str(instanced["warnings"]))
	var plain_registry: WorldPartitionRegistry = ResourceLoader.load(plain["registry_path"], "WorldPartitionRegistry", ResourceLoader.CACHE_MODE_REPLACE)
	var inst_registry: WorldPartitionRegistry = ResourceLoader.load(instanced["registry_path"], "WorldPartitionRegistry", ResourceLoader.CACHE_MODE_REPLACE)
	var plain_inst: Node = (ResourceLoader.load(plain_registry.cells[0].scene_path, "PackedScene", ResourceLoader.CACHE_MODE_REPLACE) as PackedScene).instantiate()
	var plain_count := _count_nodes(plain_inst)
	plain_inst.free()
	var cell: Node = (ResourceLoader.load(inst_registry.cells[0].scene_path, "PackedScene", ResourceLoader.CACHE_MODE_REPLACE) as PackedScene).instantiate()
	var inst_count := _count_nodes(cell)
	assert_true(inst_count < plain_count * 0.2, "node count drops >=80%%: plain=%d instanced=%d" % [plain_count, inst_count])
	var meshes := _find_all(cell, "MeshInstance3D")
	assert_eq(meshes.size(), 2, "only the scripted and collision props remain as nodes")
	var multimeshes := _find_all(cell, "MultiMeshInstance3D")
	assert_eq(multimeshes.size(), 1, "one instanced group for the shared mesh")
	var mm: MultiMesh = multimeshes[0].multimesh
	assert_eq(mm.instance_count, 60)
	# Headless dummy RenderingServer drops get_instance_transform
	# readbacks; the CPU buffer (PackedFloat32Array, 12 floats per
	# instance: basis columns with origin interleaved at offsets
	# 3/7/11) is what packs and loads anywhere. Probed layout.
	var buffer := mm.get_buffer()
	assert_eq(buffer.size(), 60 * 12, "buffer carries every transform")
	var got: Array[Vector3] = []
	for i in mm.instance_count:
		var base := i * 12
		got.append(Vector3(buffer[base + 3], buffer[base + 7], buffer[base + 11]))
	var sort_by_xz := func(a: Vector3, b: Vector3) -> bool: return a.x < b.x or (a.x == b.x and a.z < b.z)
	expected.sort_custom(sort_by_xz)
	got.sort_custom(sort_by_xz)
	for i in 60:
		assert_true(got[i].is_equal_approx(expected[i]), "transform %d preserved: %s vs %s" % [i, str(got[i]), str(expected[i])])
	cell.free()


func test_ac7_2d_instancing_transformer_preserves_transforms() -> void:
	var settings := _settings_2d()
	var root := Node2D.new()
	root.name = "Authoring2D"
	var marker := WorldPartitionMarker2D.new()
	marker.position = Vector2(512, 512)
	marker.guid = &"wp_2d_props"
	var content := Node2D.new()
	content.name = "Content"
	var img := Image.create(16, 16, false, Image.FORMAT_RGBA8)
	img.fill(Color(1, 0, 0))
	var tex := ImageTexture.create_from_image(img)
	var expected: Array[Vector2] = []
	var pink_origin := Vector2.ZERO
	var flip_origin := Vector2.ZERO
	for i in 60:
		var spr := Sprite2D.new()
		spr.name = "Prop_%d" % i
		spr.texture = tex
		var local := Vector2((i % 10) * 32, (i / 10) * 32)
		spr.position = local
		# 16px texture, centred by default: quad origin is local - (8, 8).
		var expected_origin := local - Vector2(8, 8)
		if i == 0:
			spr.modulate = Color(1.0, 0.25, 0.5, 1.0)
			pink_origin = Vector2(512, 512) + expected_origin
		elif i == 1:
			spr.flip_h = true
			# Flipping mirrors the texture inside the same quad: the
			# instance origin (texture pixel 0) lands on the quad's
			# right edge, so origin = local + (8, -8) with basis x = -1.
			expected_origin = local + Vector2(8, -8)
			flip_origin = Vector2(512, 512) + expected_origin
		elif i == 2:
			spr.centered = false
			expected_origin = local
		content.add_child(spr)
		expected.append(Vector2(512, 512) + expected_origin)
	var scripted := Sprite2D.new()
	scripted.name = "ScriptedProp"
	scripted.texture = tex
	var spr_script := GDScript.new()
	spr_script.source_code = "extends Sprite2D\n"
	assert_eq(spr_script.reload(), OK)
	scripted.set_script(spr_script)
	content.add_child(scripted)
	var body := StaticBody2D.new()
	body.name = "SolidProp"
	var shape := CollisionShape2D.new()
	var rect_shape := RectangleShape2D.new()
	rect_shape.size = Vector2(32, 32)
	shape.shape = rect_shape
	body.add_child(shape)
	var body_sprite := Sprite2D.new()
	body_sprite.texture = tex
	body.add_child(body_sprite)
	content.add_child(body)
	marker.add_child(content)
	root.add_child(marker)
	_pack_to(root, "user://wp_authoring_transform2d.tscn")
	root.free()
	var plain := _build("user://wp_authoring_transform2d.tscn", "user://wp_transform2d_plain", settings, {"force_rebuild": true})
	assert_true(plain["ok"], "%s" % _errors_text(plain))
	var instanced := _build("user://wp_authoring_transform2d.tscn", "user://wp_transform2d_inst", settings, {"force_rebuild": true, "transformers": PackedStringArray(["instancing"])})
	assert_true(instanced["ok"], "%s" % _errors_text(instanced))
	assert_true(str(instanced["warnings"]).contains("W4"), "exclusions reported: %s" % str(instanced["warnings"]))
	var plain_registry: WorldPartitionRegistry = ResourceLoader.load(plain["registry_path"], "WorldPartitionRegistry", ResourceLoader.CACHE_MODE_REPLACE)
	var inst_registry: WorldPartitionRegistry = ResourceLoader.load(instanced["registry_path"], "WorldPartitionRegistry", ResourceLoader.CACHE_MODE_REPLACE)
	var plain_inst: Node = (ResourceLoader.load(plain_registry.cells[0].scene_path, "PackedScene", ResourceLoader.CACHE_MODE_REPLACE) as PackedScene).instantiate()
	var plain_count := _count_nodes(plain_inst)
	plain_inst.free()
	var cell: Node = (ResourceLoader.load(inst_registry.cells[0].scene_path, "PackedScene", ResourceLoader.CACHE_MODE_REPLACE) as PackedScene).instantiate()
	var inst_count := _count_nodes(cell)
	assert_true(inst_count < plain_count * 0.2, "node count drops >=80%%: plain=%d instanced=%d" % [plain_count, inst_count])
	var sprites := _find_all(cell, "Sprite2D")
	assert_eq(sprites.size(), 2, "only the scripted and collision sprites remain as nodes")
	var multimeshes := _find_all(cell, "MultiMeshInstance2D")
	assert_eq(multimeshes.size(), 1, "one instanced group for the shared texture")
	if multimeshes.is_empty():
		cell.free()
		return
	var mm: MultiMesh = multimeshes[0].multimesh
	assert_eq(mm.instance_count, 60)
	# 12 floats per instance (8 transform + 4 trailing color; one prop
	# is tinted). Layout probed: [x.x, y.x, 0, ox, x.y, y.y, 0, oy, r,
	# g, b, a]. Headless readbacks are identity; the CPU buffer is the
	# packed truth (AC-7 3D pattern).
	var buffer := mm.get_buffer()
	assert_eq(buffer.size(), 60 * 12, "buffer carries every transform and color")
	var got: Array[Vector2] = []
	for i in mm.instance_count:
		var base := i * 12
		got.append(Vector2(buffer[base + 3], buffer[base + 7]))
	var sorted_got: Array[Vector2] = []
	sorted_got.append_array(got)
	var sort_by_xy := func(a: Vector2, b: Vector2) -> bool: return a.x < b.x or (a.x == b.x and a.y < b.y)
	expected.sort_custom(sort_by_xy)
	sorted_got.sort_custom(sort_by_xy)
	for i in 60:
		assert_true(sorted_got[i].is_equal_approx(expected[i]), "transform %d preserved: %s vs %s" % [i, str(sorted_got[i]), str(expected[i])])
	var pink_idx := -1
	var flip_idx := -1
	for i in mm.instance_count:
		if got[i].distance_to(pink_origin) < 0.01:
			pink_idx = i
		if got[i].distance_to(flip_origin) < 0.01:
			flip_idx = i
	assert_true(pink_idx >= 0, "tinted prop origin found in buffer")
	assert_true(flip_idx >= 0, "flipped prop origin found in buffer")
	if pink_idx >= 0:
		var pbase := pink_idx * 12
		assert_true(is_equal_approx(buffer[pbase + 8], 1.0) and is_equal_approx(buffer[pbase + 9], 0.25) and is_equal_approx(buffer[pbase + 10], 0.5) and is_equal_approx(buffer[pbase + 11], 1.0), "tinted prop color trails its transform")
	if flip_idx >= 0:
		var fbase := flip_idx * 12
		assert_true(is_equal_approx(buffer[fbase + 0], -1.0) and is_equal_approx(buffer[fbase + 1], 0.0) and is_equal_approx(buffer[fbase + 4], 0.0) and is_equal_approx(buffer[fbase + 5], 1.0), "flipped prop basis x mirrored")
	cell.free()


func _settings_with_hlod(layer: WorldPartitionHLODLayer) -> WorldPartitionSettings:
	var settings := _settings_3d()
	var part: WorldPartitionPartition = settings.partitions[0]
	var setup := WorldPartitionHLODSetup.new()
	setup.name = &"HLOD0"
	var layers: Array[WorldPartitionHLODLayer] = [layer]
	setup.layers = layers
	var setups: Array[WorldPartitionHLODSetup] = [setup]
	part.hlod_setups = setups
	return settings


func test_builder_generates_instancing_hlod_cells() -> void:
	var layer := WorldPartitionHLODLayer.new()
	layer.id = &"PropsInst"
	layer.type = WorldPartitionHLODLayer.TYPE_INSTANCING
	var settings := _settings_with_hlod(layer)
	var root := Node3D.new()
	root.name = "Authoring"
	var shared := BoxMesh.new()
	shared.size = Vector3(3, 3, 3)
	for gx in [0, 1]:
		var marker := _marker_3d(&"wp_hlod_%d" % gx, Vector3(gx * 128 + 64, 0, 64), 20.0)
		marker.hlod_layer = layer
		var content: Node = marker.get_child(0)
		for p in 5:
			var prop := MeshInstance3D.new()
			prop.name = "Prop_%d" % p
			prop.mesh = shared
			prop.position = Vector3(p * 10 - 20, 4, p * 7)
			content.add_child(prop)
		root.add_child(marker)
	_pack_to(root, "user://wp_authoring_hlod.tscn")
	root.free()
	var report := _build("user://wp_authoring_hlod.tscn", "user://wp_builder_hlod", settings, {"force_rebuild": true})
	assert_true(report["ok"], "%s" % _errors_text(report))
	assert_eq(report["hlod_cells"], 1, "both detail cells fall in one 256m HLOD cell")
	var registry: WorldPartitionRegistry = ResourceLoader.load(report["registry_path"], "WorldPartitionRegistry", ResourceLoader.CACHE_MODE_REPLACE)
	var hlod_descs: Array = []
	var detail_descs: Array = []
	for desc in registry.cells:
		(detail_descs if not desc.is_hlod else hlod_descs).append(desc)
	assert_eq(detail_descs.size(), 2)
	assert_eq(hlod_descs.size(), 1)
	var hlod_desc: WorldPartitionCellDesc = hlod_descs[0]
	assert_eq(hlod_desc.key, &"Main:HLOD0:0,0,0")
	assert_eq(hlod_desc.hlod_setup_index, 0)
	assert_eq(hlod_desc.loading_range, 512.0)
	for desc in detail_descs:
		assert_eq(desc.hlod_scene_paths.size(), 1)
		assert_eq(desc.hlod_scene_paths[0], hlod_desc.scene_path, "detail points at its HLOD scene")
	var hlod_scene: PackedScene = ResourceLoader.load(hlod_desc.scene_path, "PackedScene", ResourceLoader.CACHE_MODE_REPLACE)
	var hlod_inst: Node = hlod_scene.instantiate()
	var mms := _find_all(hlod_inst, "MultiMeshInstance3D")
	# Groups are per covering detail cell: shared props + each
	# marker's own ground mesh, × 2 detail cells (Phase 4 groups).
	assert_eq(mms.size(), 4)
	assert_true(hlod_inst.get_node_or_null("Cover_Main_L0_0_0_0") != null, "per-detail cover group for cell 0")
	assert_true(hlod_inst.get_node_or_null("Cover_Main_L0_1_0_0") != null, "per-detail cover group for cell 1")
	var total_instances := 0
	for mmi_node in mms:
		total_instances += mmi_node.multimesh.instance_count
	assert_eq(total_instances, 12, "5 props + 1 ground mesh from each of the 2 actors")
	hlod_inst.free()


func test_builder_generates_2d_instancing_hlod_cells() -> void:
	var layer := WorldPartitionHLODLayer.new()
	layer.id = &"PropsInst2D"
	layer.type = WorldPartitionHLODLayer.TYPE_INSTANCING
	layer.min_extent_filter = 20.0
	var settings := _settings_2d()
	var part: WorldPartitionPartition = settings.partitions[0]
	var setup := WorldPartitionHLODSetup.new()
	setup.name = &"HLOD0"
	var layers: Array[WorldPartitionHLODLayer] = [layer]
	setup.layers = layers
	var setups: Array[WorldPartitionHLODSetup] = [setup]
	part.hlod_setups = setups
	var root := Node2D.new()
	root.name = "Authoring2D"
	var img := Image.create(16, 16, false, Image.FORMAT_RGBA8)
	img.fill(Color(0, 1, 0))
	var tex := ImageTexture.create_from_image(img)
	for gx in [0, 1]:
		var marker := WorldPartitionMarker2D.new()
		marker.position = Vector2(gx * 1024 + 512, 512)
		marker.guid = &"wp_hlod2d_%d" % gx
		marker.hlod_layer = layer
		var content := Node2D.new()
		content.name = "Content"
		for p in 5:
			var spr := Sprite2D.new()
			spr.name = "Prop_%d" % p
			spr.texture = tex
			spr.scale = Vector2(2, 2)
			spr.position = Vector2(p * 40 - 80, 20)
			content.add_child(spr)
		if gx == 0:
			# Below the layer's min-extent filter (16px < 20): excluded.
			var tiny := Sprite2D.new()
			tiny.name = "Tiny"
			tiny.texture = tex
			tiny.position = Vector2(0, 100)
			content.add_child(tiny)
		marker.add_child(content)
		root.add_child(marker)
	_pack_to(root, "user://wp_authoring_hlod2d.tscn")
	root.free()
	var report := _build("user://wp_authoring_hlod2d.tscn", "user://wp_builder_hlod2d", settings, {"force_rebuild": true})
	assert_true(report["ok"], "%s" % _errors_text(report))
	assert_eq(report["hlod_cells"], 1, "both detail cells fall in one 2048px HLOD cell")
	var registry: WorldPartitionRegistry = ResourceLoader.load(report["registry_path"], "WorldPartitionRegistry", ResourceLoader.CACHE_MODE_REPLACE)
	var hlod_descs: Array = []
	var detail_descs: Array = []
	for desc in registry.cells:
		(detail_descs if not desc.is_hlod else hlod_descs).append(desc)
	assert_eq(detail_descs.size(), 2)
	assert_eq(hlod_descs.size(), 1)
	if hlod_descs.is_empty():
		return
	var hlod_desc: WorldPartitionCellDesc = hlod_descs[0]
	assert_eq(hlod_desc.key, &"Main:HLOD0:0,0,0")
	assert_eq(hlod_desc.hlod_setup_index, 0)
	assert_eq(hlod_desc.loading_range, 4096.0)
	for desc in detail_descs:
		assert_eq(desc.hlod_scene_paths.size(), 1)
		assert_eq(desc.hlod_scene_paths[0], hlod_desc.scene_path, "detail points at its HLOD scene")
	var hlod_scene: PackedScene = ResourceLoader.load(hlod_desc.scene_path, "PackedScene", ResourceLoader.CACHE_MODE_REPLACE)
	var hlod_inst: Node = hlod_scene.instantiate()
	assert_true(hlod_inst is WorldPartitionCellRoot2D, "2D HLOD root type")
	var cover0: Node = hlod_inst.get_node_or_null("Cover_Main_L0_0_0_0")
	var cover1: Node = hlod_inst.get_node_or_null("Cover_Main_L0_1_0_0")
	assert_true(cover0 != null, "per-detail cover group for cell 0")
	assert_true(cover1 != null, "per-detail cover group for cell 1")
	var mms := _find_all(hlod_inst, "MultiMeshInstance2D")
	# One texture group per covering detail cell.
	assert_eq(mms.size(), 2)
	var total_instances := 0
	for mmi_node in mms:
		total_instances += mmi_node.multimesh.instance_count
	assert_eq(total_instances, 10, "5 props from each of the 2 actors (tiny filtered out)")
	# World-space buffer origins (8 floats/instance, no tint):
	# marker0 prop0 centre (432, 532), draw shift (-8,-8) scaled x2.
	if cover0 != null:
		var found_origin := false
		for node in _find_all(cover0, "MultiMeshInstance2D"):
			var buf: PackedFloat32Array = node.multimesh.get_buffer()
			for i in node.multimesh.instance_count:
				var base: int = i * 8
				if Vector2(buf[base + 3], buf[base + 7]).distance_to(Vector2(416, 516)) < 0.01:
					found_origin = true
		assert_true(found_origin, "prop0 world transform preserved in cover group buffer")
	hlod_inst.free()


func _surface_tris(mesh: Mesh) -> int:
	var arrays := mesh.surface_get_arrays(0)
	if arrays[Mesh.ARRAY_INDEX] != null:
		var idx: PackedInt32Array = arrays[Mesh.ARRAY_INDEX]
		return idx.size() / 3
	return arrays[Mesh.ARRAY_VERTEX].size() / 3


func test_builder_generates_merged_hlod_cells() -> void:
	var layer := WorldPartitionHLODLayer.new()
	layer.id = &"MergedProps"
	layer.type = WorldPartitionHLODLayer.TYPE_MERGED
	var settings := _settings_with_hlod(layer)
	var root := Node3D.new()
	root.name = "Authoring"
	var shared := SphereMesh.new()
	shared.radius = 1.5
	shared.height = 3.0
	shared.radial_segments = 24
	shared.rings = 12
	var prop_tris := _surface_tris(shared)
	var ground_tris := 12 # BoxMesh 20^3 from _marker_3d (indexed, 36 indices)
	for gx in [0, 1]:
		var marker := _marker_3d(&"wp_merged_%d" % gx, Vector3(gx * 128 + 64, 0, 64), 20.0)
		marker.hlod_layer = layer
		var content: Node = marker.get_child(0)
		for p in 5:
			var prop := MeshInstance3D.new()
			prop.name = "Prop_%d" % p
			prop.mesh = shared
			prop.position = Vector3(p * 10 - 20, 4, p * 7)
			content.add_child(prop)
		root.add_child(marker)
	_pack_to(root, "user://wp_authoring_merged.tscn")
	root.free()
	var report := _build("user://wp_authoring_merged.tscn", "user://wp_builder_merged", settings, {"force_rebuild": true})
	assert_true(report["ok"], "%s" % _errors_text(report))
	assert_eq(report["hlod_cells"], 1, "both detail cells fall in one 256m HLOD cell")
	var registry: WorldPartitionRegistry = ResourceLoader.load(report["registry_path"], "WorldPartitionRegistry", ResourceLoader.CACHE_MODE_REPLACE)
	var hlod_descs: Array = []
	var detail_descs: Array = []
	for desc in registry.cells:
		(detail_descs if not desc.is_hlod else hlod_descs).append(desc)
	assert_eq(detail_descs.size(), 2)
	assert_eq(hlod_descs.size(), 1)
	if hlod_descs.is_empty():
		return
	var hlod_desc: WorldPartitionCellDesc = hlod_descs[0]
	assert_eq(hlod_desc.key, &"Main:HLOD0:0,0,0")
	for desc in detail_descs:
		assert_eq(desc.hlod_scene_paths.size(), 1)
		assert_eq(desc.hlod_scene_paths[0], hlod_desc.scene_path, "detail points at its HLOD scene")
	var hlod_scene: PackedScene = ResourceLoader.load(hlod_desc.scene_path, "PackedScene", ResourceLoader.CACHE_MODE_REPLACE)
	var hlod_inst: Node = hlod_scene.instantiate()
	assert_true(hlod_inst.get_node_or_null("Cover_Main_L0_0_0_0") != null, "per-detail cover group for cell 0")
	assert_true(hlod_inst.get_node_or_null("Cover_Main_L0_1_0_0") != null, "per-detail cover group for cell 1")
	var merged_nodes := _find_all(hlod_inst, "MeshInstance3D")
	assert_eq(merged_nodes.size(), 2, "one merged node per cover group (single material)")
	# Input per detail cell: ground box (12 tris) + 5 dense sphere
	# props. Simplification must strictly reduce the total while
	# keeping the shapes (boxes cannot collapse within the 1cm error
	# cap; spheres are the realistic merged-HLOD content).
	var total_tris := 0
	var total_aabb := AABB()
	var first := true
	for node in merged_nodes:
		var mesh: Mesh = node.mesh
		assert_true(mesh is ArrayMesh, "merged proxy is an ArrayMesh")
		total_tris += _surface_tris(mesh)
		var aabb: AABB = node.get_aabb()
		total_aabb = aabb if first else total_aabb.merge(aabb)
		first = false
	assert_gt(total_tris, 0, "merged geometry exists")
	var expected_input := 2 * (5 * prop_tris + ground_tris)
	assert_lt(total_tris, expected_input, "simplified below the %d input triangles (got %d)" % [expected_input, total_tris])
	assert_gt(total_tris, expected_input / 4, "simplification keeps the shapes (got %d of %d)" % [total_tris, expected_input])
	assert_true(total_aabb.has_point(Vector3(44, 4, 64)), "merged bounds cover prop0 of cell 0: %s" % str(total_aabb))
	hlod_inst.free()
	# Stats CSV: header + quoted rows, tris_out below tris_in overall.
	var stats_path: String = report.get("hlod_stats_path", "")
	assert_true(not stats_path.is_empty(), "report names the stats CSV")
	assert_true(ResourceLoader.exists(stats_path) or FileAccess.file_exists(stats_path), "stats CSV written: %s" % stats_path)
	if FileAccess.file_exists(stats_path):
		var text := FileAccess.get_file_as_string(stats_path)
		assert_true(text.contains("tris_in") and text.contains("tris_out"), "CSV header names triangle counts")
		assert_true(text.contains("Main:HLOD0:0,0,0"), "CSV row names the HLOD cell")
		var tris_in_total := 0
		var tris_out_total := 0
		for line in text.split("\n"):
			if line.begins_with("hlod_key") or line.strip_edges() == "":
				continue
			var fields: Array[String] = []
			var cur := ""
			var in_quotes := false
			for ch in line:
				if ch == "\"":
					in_quotes = not in_quotes
				elif ch == "," and not in_quotes:
					fields.append(cur)
					cur = ""
				else:
					cur += ch
			fields.append(cur)
			assert_eq(fields.size(), 7, "csv row shape: %s" % line)
			tris_in_total += int(fields[4])
			tris_out_total += int(fields[6])
		assert_gt(tris_in_total, 0, "csv recorded input triangles")
		assert_lt(tris_out_total, tris_in_total, "csv shows simplification pays off")


func test_builder_generates_custom_hlod_proxies() -> void:
	var proxy_root := Node3D.new()
	proxy_root.name = "FarProxy"
	var block := MeshInstance3D.new()
	var block_mesh := BoxMesh.new()
	block_mesh.size = Vector3(10, 10, 10)
	block.mesh = block_mesh
	proxy_root.add_child(block)
	_pack_to(proxy_root, "user://wp_far_proxy.tscn")
	proxy_root.free()
	var layer := WorldPartitionHLODLayer.new()
	layer.id = &"FarCustom"
	layer.type = WorldPartitionHLODLayer.TYPE_CUSTOM
	layer.proxy_scene = ResourceLoader.load("user://wp_far_proxy.tscn", "PackedScene", ResourceLoader.CACHE_MODE_REPLACE)
	var settings := _settings_with_hlod(layer)
	var root := Node3D.new()
	root.name = "Authoring"
	var marker := _marker_3d(&"wp_far", Vector3(64, 0, 64), 20.0)
	var marker_layer := WorldPartitionHLODLayer.new()
	marker_layer.id = &"FarCustom"
	marker.hlod_layer = marker_layer
	root.add_child(marker)
	_pack_to(root, "user://wp_authoring_far.tscn")
	root.free()
	var report := _build("user://wp_authoring_far.tscn", "user://wp_builder_far", settings, {"force_rebuild": true})
	assert_true(report["ok"], "%s" % _errors_text(report))
	assert_eq(report["hlod_cells"], 1)
	var registry: WorldPartitionRegistry = ResourceLoader.load(report["registry_path"], "WorldPartitionRegistry", ResourceLoader.CACHE_MODE_REPLACE)
	var hlod_desc: WorldPartitionCellDesc = null
	for desc in registry.cells:
		if desc.is_hlod:
			hlod_desc = desc
	assert_true(hlod_desc != null)
	var hlod_scene: PackedScene = ResourceLoader.load(hlod_desc.scene_path, "PackedScene", ResourceLoader.CACHE_MODE_REPLACE)
	var hlod_inst: Node = hlod_scene.instantiate()
	assert_true(hlod_inst.get_node_or_null("Cover_Main_L0_0_0_0/FarProxy") != null, "custom proxy instanced under its cover group")
	hlod_inst.free()


func test_visibility_auto_range_helper_pairs() -> void:
	var settings := _settings_3d()
	var root := Node3D.new()
	root.name = "Authoring"
	var marker := WorldPartitionMarker.new()
	marker.position = Vector3(64, 0, 64)
	marker.guid = &"wp_vis"
	var content := Node3D.new()
	content.name = "Content"
	var detail := _mesh_box(10.0)
	detail.name = "Rock"
	content.add_child(detail)
	var proxy := _mesh_box(10.0)
	proxy.name = "Rock_proxy"
	content.add_child(proxy)
	var tree_detail := _mesh_box(8.0)
	tree_detail.name = "Tree"
	content.add_child(tree_detail)
	var tree_proxy := _mesh_box(8.0)
	tree_proxy.name = "Tree_proxy"
	tree_proxy.position = Vector3(20, 0, 0)
	content.add_child(tree_proxy)
	marker.add_child(content)
	root.add_child(marker)
	_pack_to(root, "user://wp_authoring_vis.tscn")
	root.free()
	var plain := _build("user://wp_authoring_vis.tscn", "user://wp_builder_vis_plain", settings, {"force_rebuild": true})
	assert_true(plain["ok"], "%s" % _errors_text(plain))
	assert_eq(plain["visibility_pairs"], 0, "off by default")
	var report := _build("user://wp_authoring_vis.tscn", "user://wp_builder_vis", settings, {"force_rebuild": true, "visibility_auto_range": 100.0})
	assert_true(report["ok"], "%s" % _errors_text(report))
	assert_eq(report["visibility_pairs"], 2)
	var registry: WorldPartitionRegistry = ResourceLoader.load(report["registry_path"], "WorldPartitionRegistry", ResourceLoader.CACHE_MODE_REPLACE)
	var cell: Node = (ResourceLoader.load(registry.cells[0].scene_path, "PackedScene", ResourceLoader.CACHE_MODE_REPLACE) as PackedScene).instantiate()
	var rock: GeometryInstance3D = cell.get_node("Content/Rock")
	var rock_proxy: GeometryInstance3D = cell.get_node("Content/Rock_proxy")
	assert_eq(rock.visibility_range_end, 100.0)
	assert_eq(rock_proxy.visibility_range_begin, 80.0, "hysteresis band begins at 0.8x")
	# Co-located pair: no visibility_parent override (parenting the
	# proxy to the detail would inherit its end range and cull the
	# proxy beyond it — probed windowed in demo_vis).
	assert_eq(rock_proxy.visibility_parent, NodePath())
	var tree_proxy_node: GeometryInstance3D = cell.get_node("Content/Tree_proxy")
	var tree_detail_node: GeometryInstance3D = cell.get_node("Content/Tree")
	assert_eq(tree_proxy_node.get_node(tree_proxy_node.visibility_parent), tree_proxy_node.get_parent(), "offset pair anchors to the common parent")
	assert_eq(tree_detail_node.get_node(tree_detail_node.visibility_parent), tree_detail_node.get_parent(), "offset detail anchors to the common parent")
	cell.free()


func test_builder_writes_layer_hierarchy_filters_and_instances() -> void:
	var settings := _settings_3d()
	var parent := WorldPartitionDataLayer.new()
	parent.id = &"climate"
	parent.load_filter = WorldPartitionDataLayer.FILTER_CLIENT_ONLY
	var child := WorldPartitionDataLayer.new()
	child.id = &"season"
	child.parent = parent
	var root := Node3D.new()
	root.name = "Authoring"
	var marker := _marker_3d(&"wp_layers", Vector3(64, 0, 64), 20.0)
	var layers: Array[WorldPartitionDataLayer] = [child]
	marker.data_layers = layers
	root.add_child(marker)
	_pack_to(root, "user://wp_authoring_layers.tscn")
	root.free()
	var report := _build("user://wp_authoring_layers.tscn", "user://wp_builder_layers", settings)
	assert_true(report["ok"], "%s" % _errors_text(report))
	var registry: WorldPartitionRegistry = ResourceLoader.load(report["registry_path"], "WorldPartitionRegistry", ResourceLoader.CACHE_MODE_REPLACE)
	assert_eq(registry.layer_hierarchy, {&"season": &"climate"}, "hierarchy written: %s" % str(registry.layer_hierarchy))
	assert_eq(registry.layer_filters.get(&"climate"), WorldPartitionDataLayer.FILTER_CLIENT_ONLY)
	assert_eq(registry.layer_instances.get(&"season"), 2, "default initial state Activated")
	assert_eq(registry.cells[0].layer_ids, PackedStringArray(["season"]))


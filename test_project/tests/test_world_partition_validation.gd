extends ExtensionTest
## Phase 4 T4.3 validation-panel helpers: report line formatting,
## missing-GUID repair on a marker tree, stale override cleanup.


func _actions() -> GDScript:
	return load("res://addons/world_partition/validation_actions.gd")


func test_format_report_lines() -> void:
	var actions: GDScript = _actions()
	var lines: Array = actions.format_report_lines({"errors": ["E1 alpha"], "warnings": ["W1 beta"]})
	assert_eq(lines, ["ERROR E1 alpha", "WARN W1 beta"])
	assert_eq(actions.format_report_lines({"errors": [], "warnings": []}), ["No problems found."])


func test_missing_guid_repair_is_deterministic() -> void:
	var actions: GDScript = _actions()
	var root := Node3D.new()
	root.name = "Authoring"
	var missing := WorldPartitionMarker.new()
	missing.name = "MarkerMissing"
	var present := WorldPartitionMarker.new()
	present.name = "MarkerPresent"
	present.guid = &"wp_existing"
	root.add_child(missing)
	root.add_child(present)
	var found: Array = actions.markers_missing_guids(root)
	assert_eq(found.size(), 1)
	assert_eq(found[0], missing)
	assert_eq(actions.assign_missing_guids(root), 1)
	var assigned := String(missing.guid)
	assert_true(assigned.begins_with("wp_"), "assigned GUID shape: %s" % assigned)
	assert_eq(String(present.guid), "wp_existing", "existing GUID untouched")
	assert_eq(actions.assign_missing_guids(root), 0, "second pass assigns nothing")
	missing.guid = &""
	assert_eq(actions.assign_missing_guids(root), 1)
	assert_eq(String(missing.guid), assigned, "same path re-derives the same GUID")
	root.free()


func test_stale_override_cleanup() -> void:
	var actions: GDScript = _actions()
	var dir := "user://wp_val_overrides"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(dir.path_join("overrides")))
	for name in ["cell_Main_L0_1_0_0.tscn", "cell_Main_L0_9_0_0.tscn"]:
		var file := FileAccess.open(dir.path_join("overrides").path_join(name), FileAccess.WRITE)
		file.store_string("stub")
		file = null
	var registry := WorldPartitionRegistry.new()
	var desc := WorldPartitionCellDesc.new()
	desc.key = &"Main:L0:1,0,0"
	var cells: Array[WorldPartitionCellDesc] = [desc]
	registry.cells = cells
	var stale: Array = actions.stale_override_paths(dir, registry)
	assert_eq(stale.size(), 1)
	assert_true(String(stale[0]).ends_with("cell_Main_L0_9_0_0.tscn"))
	var removed: Array = actions.drop_stale_overrides(dir, registry)
	assert_eq(removed.size(), 1)
	assert_false(FileAccess.file_exists(dir.path_join("overrides/cell_Main_L0_9_0_0.tscn")))
	assert_true(FileAccess.file_exists(dir.path_join("overrides/cell_Main_L0_1_0_0.tscn")), "valid override kept")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(dir.path_join("overrides/cell_Main_L0_1_0_0.tscn")))

@tool
extends EditorPlugin
## Minimal Phase 1 editor entry (T1.9), extended in Phase 4 (T4.1):
## a dock with world/output paths, Build Cells and Validate buttons,
## a stats line, the region canvas (top-down cell grid + draggable
## region rect with numeric fields), region preview into an
## internal-mode preview root in the edited scene, and the
## export-validation plugin. HLOD toggles/bookmarks are T4.2.

const RegionCanvas := preload("region_canvas.gd")
const RegionPreview := preload("region_preview.gd")
const ValidationActions := preload("validation_actions.gd")

var _panel: VBoxContainer
var _world_edit: LineEdit
var _out_edit: LineEdit
var _stats_label: Label
var _export_plugin: EditorExportPlugin
var _canvas: Control
var _world_label: Label
var _rect_edits: Array[LineEdit] = []
var _preview_check: CheckBox
var _metas: Array = []
var _is_2d_world := false
var _bookmark_list: ItemList
var _bookmark_name: LineEdit
var _hlod_box: HBoxContainer
var _hlod_checks: Array[CheckBox] = []
var _validation_list: ItemList
var _current_registry: WorldPartitionRegistry = null


func _enter_tree() -> void:
	_panel = VBoxContainer.new()
	var title := Label.new()
	title.text = "World Partition"
	_panel.add_child(title)
	_world_edit = LineEdit.new()
	_world_edit.placeholder_text = "res://worlds/demo3d/demo3d_authoring.tscn"
	_world_edit.text = "res://worlds/demo3d/demo3d_authoring.tscn"
	_panel.add_child(_world_edit)
	_out_edit = LineEdit.new()
	_out_edit.placeholder_text = "Output directory"
	_out_edit.text = "res://worlds/demo3d"
	_panel.add_child(_out_edit)
	var build_button := Button.new()
	build_button.text = "Build Cells"
	build_button.pressed.connect(_on_build_pressed)
	_panel.add_child(build_button)
	var validate_button := Button.new()
	validate_button.text = "Validate World"
	validate_button.pressed.connect(_on_validate_pressed)
	_panel.add_child(validate_button)
	_stats_label = Label.new()
	_stats_label.text = "No build run yet."
	_stats_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_panel.add_child(_stats_label)
	_validation_list = ItemList.new()
	_validation_list.custom_minimum_size = Vector2(280, 80)
	_panel.add_child(_validation_list)
	var repair_row := HBoxContainer.new()
	var repair_guids_button := Button.new()
	repair_guids_button.text = "Repair GUIDs"
	repair_guids_button.pressed.connect(_on_repair_guids_pressed)
	repair_row.add_child(repair_guids_button)
	var drop_overrides_button := Button.new()
	drop_overrides_button.text = "Drop stale overrides"
	drop_overrides_button.pressed.connect(_on_drop_stale_overrides_pressed)
	repair_row.add_child(drop_overrides_button)
	_panel.add_child(repair_row)
	_world_label = Label.new()
	_world_label.text = "No world in the edited scene."
	_world_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	_panel.add_child(_world_label)
	_canvas = RegionCanvas.new()
	_canvas.custom_minimum_size = Vector2(280, 210)
	_canvas.region_changed.connect(_on_region_changed)
	_panel.add_child(_canvas)
	for row in 2:
		var row_box := HBoxContainer.new()
		for col in 2:
			var edit := LineEdit.new()
			edit.placeholder_text = ["Min X", "Min Z/Y", "Max X", "Max Z/Y"][row * 2 + col]
			edit.size_flags_horizontal = Control.SIZE_EXPAND_FILL
			edit.text_submitted.connect(_on_rect_edits_submitted)
			_rect_edits.append(edit)
			row_box.add_child(edit)
		_panel.add_child(row_box)
	_preview_check = CheckBox.new()
	_preview_check.text = "Preview region in scene"
	_preview_check.toggled.connect(func(_pressed: bool) -> void: _apply_preview())
	_panel.add_child(_preview_check)
	var clear_button := Button.new()
	clear_button.text = "Clear Preview"
	clear_button.pressed.connect(_clear_preview_pressed)
	_panel.add_child(clear_button)
	_hlod_box = HBoxContainer.new()
	_panel.add_child(_hlod_box)
	var bookmark_row := HBoxContainer.new()
	_bookmark_name = LineEdit.new()
	_bookmark_name.placeholder_text = "Bookmark name"
	_bookmark_name.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	bookmark_row.add_child(_bookmark_name)
	var capture_button := Button.new()
	capture_button.text = "Capture"
	capture_button.pressed.connect(_capture_bookmark_pressed)
	bookmark_row.add_child(capture_button)
	_panel.add_child(bookmark_row)
	_bookmark_list = ItemList.new()
	_bookmark_list.custom_minimum_size = Vector2(280, 64)
	_bookmark_list.item_activated.connect(func(_index: int) -> void: _restore_selected_bookmark())
	_panel.add_child(_bookmark_list)
	var bookmark_actions := HBoxContainer.new()
	var restore_button := Button.new()
	restore_button.text = "Restore Bookmark"
	restore_button.pressed.connect(_restore_selected_bookmark)
	bookmark_actions.add_child(restore_button)
	var delete_bookmark_button := Button.new()
	delete_bookmark_button.text = "Delete Bookmark"
	delete_bookmark_button.pressed.connect(_delete_selected_bookmark)
	bookmark_actions.add_child(delete_bookmark_button)
	_panel.add_child(bookmark_actions)
	_refresh_bookmark_list()
	add_control_to_dock(DOCK_SLOT_RIGHT_UL, _panel)
	_export_plugin = preload("wp_export_plugin.gd").new()
	add_export_plugin(_export_plugin)
	scene_changed.connect(func(_new_root: Node) -> void: _refresh_world_info())
	call_deferred("_refresh_world_info")


func _exit_tree() -> void:
	_save_persisted_region()
	var edited_root := EditorInterface.get_edited_scene_root()
	if edited_root != null:
		RegionPreview.clear_preview(edited_root)
	if _export_plugin != null:
		remove_export_plugin(_export_plugin)
		_export_plugin = null
	if _panel != null:
		remove_control_from_docks(_panel)
		_panel.queue_free()
		_panel = null


func _builder_options() -> Dictionary:
	var options := {}
	var settings_path := _world_edit.text.get_base_dir().path_join(_world_edit.text.get_file().get_basename() + "_settings.tres")
	if ResourceLoader.exists(settings_path):
		options["settings"] = load(settings_path)
	return options


func _show_report(report: Dictionary) -> void:
	var errors: Array = report.get("errors", [])
	var warnings: Array = report.get("warnings", [])
	_stats_label.text = "ok=%s cells=%s packed=%s skipped=%s errors=%d warnings=%d" % [
		str(report.get("ok", false)), str(report.get("cells", 0)), str(report.get("packed_cells", 0)),
		str(report.get("skipped_cells", 0)), errors.size(), warnings.size(),
	]
	for entry in errors:
		push_error("WorldPartition: " + str(entry))
	for entry in warnings:
		push_warning("WorldPartition: " + str(entry))
	if _validation_list != null:
		_validation_list.clear()
		for line in ValidationActions.format_report_lines(report):
			_validation_list.add_item(line)


func _on_build_pressed() -> void:
	var report: Dictionary = WorldPartitionBuilder.new().build_cells(_world_edit.text, _out_edit.text, _builder_options())
	_show_report(report)


func _on_validate_pressed() -> void:
	var report: Dictionary = WorldPartitionBuilder.new().validate_world(_world_edit.text, _builder_options())
	_show_report(report)


func _find_world(root: Node) -> Node:
	if root == null:
		return null
	var stack: Array[Node] = [root]
	while not stack.is_empty():
		var node: Node = stack.pop_back()
		if node is WorldPartitionWorld or node is WorldPartitionWorld2D:
			return node
		for child in node.get_children():
			stack.push_back(child)
	return null


## Rebuild dock state from the edited scene: find the world, load
## its registry (property -> registry_path -> sibling file), feed
## the canvas + HLOD toggles, restore the persisted region.
func _refresh_world_info() -> void:
	var edited_root := EditorInterface.get_edited_scene_root()
	if edited_root == null:
		_world_label.text = "No scene open."
		_metas = []
		_canvas.set_cells([])
		return
	var world := _find_world(edited_root)
	if world == null:
		_world_label.text = "No World Partition world in this scene."
		_metas = []
		_canvas.set_cells([])
		return
	_is_2d_world = world is WorldPartitionWorld2D
	var registry = world.get("registry")
	if registry == null:
		var registry_path := String(world.get("registry_path"))
		if not registry_path.is_empty() and ResourceLoader.exists(registry_path):
			registry = load(registry_path)
	if registry == null:
		var scene_path: String = edited_root.scene_file_path
		if not scene_path.is_empty():
			var candidate := scene_path.get_base_dir().path_join(scene_path.get_file().get_basename() + "_registry.res")
			if ResourceLoader.exists(candidate):
				registry = load(candidate)
	if registry == null:
		_world_label.text = "%s found, but no registry (build cells first)." % world.name
		_metas = []
		_canvas.set_cells([])
		return
	_current_registry = registry
	_metas = RegionPreview.metas_from_registry(registry, _is_2d_world)
	var bounds := Rect2()
	var first := true
	var hlod_count := 0
	for meta in _metas:
		var rect: Rect2 = meta["rect"]
		bounds = rect if first else bounds.merge(rect)
		first = false
		if meta.get("is_hlod", false):
			hlod_count += 1
	if first:
		bounds = Rect2(0, 0, 512, 512)
	_rebuild_hlod_checks(world)
	_annotate_enabled()
	_canvas.set_world_bounds(bounds.grow(16.0))
	_canvas.set_cells(_metas)
	if _canvas.get_region_rect().size == Vector2.ZERO:
		var persisted := _load_persisted_region(edited_root.scene_file_path)
		_canvas.set_region_rect(persisted if persisted.size.x > 0.0 else bounds)
	_world_label.text = "%s: %d cells (%d HLOD)" % [world.name, _metas.size(), hlod_count]
	if _preview_check.button_pressed:
		_apply_preview()


func _on_region_changed(rect: Rect2) -> void:
	_sync_rect_edits(rect)
	if _preview_check.button_pressed:
		_apply_preview()


func _sync_rect_edits(rect: Rect2) -> void:
	if _rect_edits.size() != 4:
		return
	_rect_edits[0].text = "%.1f" % rect.position.x
	_rect_edits[1].text = "%.1f" % rect.position.y
	_rect_edits[2].text = "%.1f" % (rect.position.x + rect.size.x)
	_rect_edits[3].text = "%.1f" % (rect.position.y + rect.size.y)


func _on_rect_edits_submitted(_text: String) -> void:
	if _rect_edits.size() != 4:
		return
	var values: Array[float] = []
	for edit in _rect_edits:
		if not edit.text.is_valid_float():
			push_warning("WorldPartition: region fields must be numbers.")
			return
		values.append(edit.text.to_float())
	var rect := Rect2(
		minf(values[0], values[2]),
		minf(values[1], values[3]),
		absf(values[2] - values[0]),
		absf(values[3] - values[1])
	)
	_canvas.set_region_rect(rect)


## (Re)build or clear the internal-mode preview root for the
## current rect + HLOD toggles, and persist the rect.
func _apply_preview() -> void:
	var edited_root := EditorInterface.get_edited_scene_root()
	if edited_root == null:
		return
	if not _preview_check.button_pressed:
		RegionPreview.clear_preview(edited_root)
		return
	var rect: Rect2 = _canvas.get_region_rect()
	if rect.size.x <= 0.0 or rect.size.y <= 0.0:
		RegionPreview.clear_preview(edited_root)
		return
	RegionPreview.build_preview(edited_root, _metas, rect, _is_2d_world, _enabled_levels_array())
	_save_persisted_region()


func _clear_preview_pressed() -> void:
	var edited_root := EditorInterface.get_edited_scene_root()
	if edited_root != null:
		RegionPreview.clear_preview(edited_root)


func _rebuild_hlod_checks(world: Node) -> void:
	for child in _hlod_box.get_children():
		_hlod_box.remove_child(child)
		child.queue_free()
	_hlod_checks = []
	var setup_count := 0
	var settings = world.get("settings")
	if settings != null:
		var partitions: Array = settings.get("partitions")
		if not partitions.is_empty() and partitions[0] != null:
			setup_count = (partitions[0].get("hlod_setups") as Array).size()
	if setup_count == 0:
		for meta in _metas:
			if meta.get("is_hlod", false):
				setup_count = maxi(setup_count, int(meta.get("setup_index", 0)) + 1)
	for k in setup_count:
		var check := CheckBox.new()
		check.text = "HLOD%d" % k
		check.button_pressed = true
		check.toggled.connect(func(_pressed: bool) -> void: _on_hlod_toggled())
		_hlod_box.add_child(check)
		_hlod_checks.append(check)


func _enabled_levels_array() -> Array:
	var levels: Array = []
	for i in _hlod_checks.size():
		if _hlod_checks[i].button_pressed:
			levels.append(i)
	return levels


func _annotate_enabled() -> void:
	var enabled := _enabled_levels_array()
	for meta in _metas:
		meta["enabled"] = not meta.get("is_hlod", false) or enabled.is_empty() or enabled.has(meta.get("setup_index", 0))


func _on_hlod_toggled() -> void:
	_annotate_enabled()
	_canvas.set_cells(_metas)
	if _preview_check.button_pressed:
		_apply_preview()


func _bookmarks_dir() -> String:
	return "res://worlds/bookmarks"


func _refresh_bookmark_list() -> void:
	if _bookmark_list == null:
		return
	_bookmark_list.clear()
	for entry in RegionPreview.load_bookmarks(_bookmarks_dir()):
		var index := _bookmark_list.add_item(String(entry["name"]))
		_bookmark_list.set_item_metadata(index, String(entry["path"]))


## Capture rect + camera + enabled HLOD levels as a .tres bookmark.
func _capture_bookmark_pressed() -> void:
	var bookmark_name := _bookmark_name.text.strip_edges()
	if bookmark_name.is_empty():
		bookmark_name = "Bookmark"
	var bookmark := WorldPartitionBookmark.new()
	bookmark.resource_name = bookmark_name
	bookmark.region_rect = _canvas.get_region_rect()
	bookmark.camera_transform = RegionPreview.capture_camera(_is_2d_world)
	var levels := PackedInt32Array()
	for level in _enabled_levels_array():
		levels.append(int(level))
	bookmark.enabled_hlod_levels = levels
	var path := RegionPreview.save_bookmark(bookmark, _bookmarks_dir())
	if path.is_empty():
		push_error("WorldPartition: could not save bookmark '%s'." % bookmark_name)
		return
	_refresh_bookmark_list()
	_stats_label.text = "Bookmark saved: %s" % path


func _selected_bookmark() -> WorldPartitionBookmark:
	var selected := _bookmark_list.get_selected_items()
	if selected.is_empty():
		return null
	var path := String(_bookmark_list.get_item_metadata(selected[0]))
	if path.is_empty():
		return null
	return ResourceLoader.load(path, "WorldPartitionBookmark", ResourceLoader.CACHE_MODE_REPLACE) as WorldPartitionBookmark


## Apply the selected bookmark: canvas rect, HLOD toggles,
## editor camera, then preview if enabled.
func _restore_selected_bookmark() -> void:
	var bookmark := _selected_bookmark()
	if bookmark == null:
		return
	_canvas.set_region_rect(bookmark.region_rect)
	var levels := bookmark.enabled_hlod_levels
	for i in _hlod_checks.size():
		_hlod_checks[i].set_pressed_no_signal(levels.has(i))
	_annotate_enabled()
	_canvas.set_cells(_metas)
	RegionPreview.restore_camera(_is_2d_world, bookmark.camera_transform)
	if _preview_check.button_pressed:
		_apply_preview()


func _delete_selected_bookmark() -> void:
	var selected := _bookmark_list.get_selected_items()
	if selected.is_empty():
		return
	var path := String(_bookmark_list.get_item_metadata(selected[0]))
	if RegionPreview.delete_bookmark(path):
		_refresh_bookmark_list()


func _persist_path() -> String:
	return EditorInterface.get_editor_paths().get_config_dir().path_join("world_partition_region.cfg")


## Persist rect + owning scene path in the editor config dir so
## the region survives editor restarts (per-scene match on load).
func _save_persisted_region() -> void:
	var edited_root := EditorInterface.get_edited_scene_root()
	if edited_root == null:
		return
	var rect: Rect2 = _canvas.get_region_rect()
	if rect.size.x <= 0.0:
		return
	var cfg := ConfigFile.new()
	cfg.set_value("region", "scene", edited_root.scene_file_path)
	cfg.set_value("region", "rect", rect)
	cfg.save(_persist_path())


func _load_persisted_region(scene_path: String) -> Rect2:
	var cfg := ConfigFile.new()
	if cfg.load(_persist_path()) != OK:
		return Rect2()
	if String(cfg.get_value("region", "scene", "")) != scene_path:
		return Rect2()
	return cfg.get_value("region", "rect", Rect2()) as Rect2


## Safe-subset repair (ADR-6): stamp missing GUIDs on the edited
## scene and mark it unsaved — never save silently on the user's behalf.
func _on_repair_guids_pressed() -> void:
	var edited_root := EditorInterface.get_edited_scene_root()
	if edited_root == null:
		_stats_label.text = "Repair GUIDs: no scene open."
		return
	var missing: Array = ValidationActions.markers_missing_guids(edited_root)
	if missing.is_empty():
		_stats_label.text = "Repair GUIDs: no missing GUIDs in the edited scene."
		return
	var assigned: int = ValidationActions.assign_missing_guids(edited_root)
	EditorInterface.mark_scene_as_unsaved()
	_stats_label.text = "Repair GUIDs: assigned %d GUID(s); save the scene (Ctrl+S) to persist." % assigned


## Delete override files whose cell no longer exists in the
## current registry (stale after cells moved/deleted).
func _on_drop_stale_overrides_pressed() -> void:
	if _current_registry == null:
		_stats_label.text = "Drop stale overrides: no registry loaded for the edited scene."
		return
	var removed: Array[String] = ValidationActions.drop_stale_overrides(_out_edit.text, _current_registry)
	_stats_label.text = "Drop stale overrides: removed %d file(s) from %s." % [removed.size(), _out_edit.text]

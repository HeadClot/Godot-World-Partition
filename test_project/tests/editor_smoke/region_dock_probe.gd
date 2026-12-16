@tool
extends Node
## Editor smoke probe (tools/run_editor_smoke.py): the T4.1 region
## dock helpers work inside a real editor — canvas mapping round-
## trips, preview metas derive from the shipped demo registry, and
## the preview root is an internal-mode child that clears cleanly.
## Prints "SMOKE OK", or "SMOKE FAIL: <step>" lines, then quits.

const RUNNER_FLAG := "--godotpp-editor-smoke"

var frame := 0
var failures: Array = []
var _started := false


func _process(_delta: float) -> void:
	if not Engine.is_editor_hint() or not OS.get_cmdline_user_args().has(RUNNER_FLAG):
		set_process(false)
		return
	frame += 1
	if frame != 30 or _started:
		return
	_started = true
	_check_all()


func _check_all() -> void:
	var canvas_script: GDScript = load("res://addons/world_partition/region_canvas.gd")
	if canvas_script == null:
		_fail("region_canvas.gd did not load")
		_finish()
		return
	var canvas: Control = canvas_script.new()
	add_child(canvas)
	canvas.size = Vector2(544, 416)
	canvas.set_world_bounds(Rect2(-256, -256, 512, 512))
	var point := Vector2(37, -123)
	var round_trip: Vector2 = canvas.canvas_to_world(canvas.world_to_canvas(point))
	if not round_trip.is_equal_approx(point):
		_fail("canvas mapping does not round-trip: %s -> %s" % [str(point), str(round_trip)])
	canvas.queue_free()

	var preview_script: GDScript = load("res://addons/world_partition/region_preview.gd")
	var registry: WorldPartitionRegistry = load("res://worlds/demo3d/demo3d_authoring_registry.res")
	if registry == null:
		_fail("demo3d registry did not load")
		_finish()
		return
	var metas: Array = preview_script.metas_from_registry(registry, false)
	if metas.is_empty():
		_fail("no preview metas from the demo registry")
		_finish()
		return
	var rect := Rect2(32, 32, 64, 64)
	var preview_root: Node = preview_script.build_preview(self, metas, rect, false)
	if preview_root == null:
		_fail("build_preview returned null")
	elif preview_root.get_child_count() == 0:
		_fail("preview instantiated no cells for the centre rect")
	var found: Node = preview_script.find_preview_root(self)
	if found == null or found != preview_root:
		_fail("preview root is not findable as an internal child")
	preview_script.clear_preview(self)
	await get_tree().process_frame
	await get_tree().process_frame
	await get_tree().process_frame
	if preview_script.find_preview_root(self) != null:
		_fail("preview root still present after clear_preview")

	# Bookmark round-trip through the shipped helpers (T4.2).
	var bookmark := WorldPartitionBookmark.new()
	bookmark.resource_name = "SmokeMark"
	bookmark.region_rect = Rect2(32, 32, 64, 64)
	bookmark.enabled_hlod_levels = PackedInt32Array([0])
	var saved_path: String = preview_script.save_bookmark(bookmark, "res://worlds/bookmarks")
	if saved_path.is_empty():
		_fail("save_bookmark failed")
	else:
		var listed: Array = preview_script.load_bookmarks("res://worlds/bookmarks")
		var bookmark_found := false
		for entry in listed:
			if String(entry["path"]) == saved_path:
				bookmark_found = true
		if not bookmark_found:
			_fail("saved bookmark not listed by load_bookmarks")
		var loaded := ResourceLoader.load(saved_path, "WorldPartitionBookmark", ResourceLoader.CACHE_MODE_REPLACE) as WorldPartitionBookmark
		if loaded == null or loaded.region_rect != Rect2(32, 32, 64, 64) or loaded.enabled_hlod_levels != PackedInt32Array([0]):
			_fail("bookmark round-trip mismatch: %s" % str(loaded.region_rect if loaded != null else null))
		if not preview_script.delete_bookmark(saved_path):
			_fail("delete_bookmark failed")
		elif FileAccess.file_exists(saved_path):
			_fail("bookmark file still exists after delete")

	# 3D camera capture/restore round-trip (skipped only if the
	# headless editor exposes no viewport camera at all).
	var viewport_3d := EditorInterface.get_editor_viewport_3d(0)
	if viewport_3d != null and viewport_3d.get_camera_3d() != null:
		var known := Transform3D(Basis.from_euler(Vector3(0.2, 0.4, 0.0)), Vector3(123, 45, 678))
		preview_script.restore_camera(false, known)
		await get_tree().process_frame
		await get_tree().process_frame
		var captured: Transform3D = preview_script.capture_camera(false)
		if not captured.origin.is_equal_approx(known.origin):
			_fail("camera round-trip origin mismatch: %s vs %s" % [str(captured.origin), str(known.origin)])

	# Validation panel helpers (T4.3): GUID repair + stale overrides.
	var actions_script: GDScript = load("res://addons/world_partition/validation_actions.gd")
	var lines: Array = actions_script.format_report_lines({"errors": ["E1 demo"], "warnings": []})
	if lines.size() != 1 or String(lines[0]) != "ERROR E1 demo":
		_fail("format_report_lines mismatch: %s" % str(lines))
	var temp_root := Node3D.new()
	temp_root.name = "Authoring"
	var missing_marker := WorldPartitionMarker.new()
	missing_marker.name = "MarkerMissing"
	temp_root.add_child(missing_marker)
	add_child(temp_root)
	if actions_script.markers_missing_guids(temp_root).size() != 1:
		_fail("markers_missing_guids did not find the empty-GUID marker")
	elif actions_script.assign_missing_guids(temp_root) != 1 or String(missing_marker.guid).is_empty():
		_fail("assign_missing_guids did not stamp a GUID")
	temp_root.queue_free()
	await get_tree().process_frame
	await get_tree().process_frame
	_finish()


func _fail(message: String) -> void:
	failures.append(message)


func _finish() -> void:
	if failures.is_empty():
		print("SMOKE OK")
	else:
		for f in failures:
			print("SMOKE FAIL: " + f)
	get_tree().quit()

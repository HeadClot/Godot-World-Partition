extends EditorExportPlugin
## Export gate for World Partition (FR-30 / AC-22): every generated
## registry under res://worlds must be schema-current and have every
## cell scene present. A stale registry or a missing cell fails the
## export with the offending file named.
##
## Godot 4.8 has no abort API here: skip() only skips the current file
## when called from _export_file (class reference), so _export_begin
## cannot stop the export, and push_error alone leaves the CLI exit
## code 0 (all probed with a deleted cell scene: exit stayed 0 and the
## exe was rewritten without the cell). A failed validation therefore
## (1) names every problem with push_error, (2) skips every file in
## _export_file so no broken pack ships, (3) removes the export target
## in _export_end so the platform's embed step fails the export (the
## same named failure in GUI and CLI), and (4) on CLI exports
## (--export-*) asks the editor loop to quit(1) as well.

var _failed := false
var _export_path := ""


func _get_name() -> String:
	return "WorldPartitionExportValidator"


func _export_begin(_features: PackedStringArray, _is_debug: bool, _path: String, _flags: int) -> void:
	var errors := _validation_errors()
	_failed = not errors.is_empty()
	if _failed:
		for entry in errors:
			push_error("WorldPartition export validation failed: " + entry)
		_export_path = _path
		if _is_cli_export():
			(Engine.get_main_loop() as SceneTree).quit(1)


func _export_end() -> void:
	if not _failed:
		return
	# Removing the target here (after packing, before the platform
	# embeds the pack into the template copy) makes the platform's own
	# finish step fail to open it: the only path that surfaces as a
	# failed export in editor and CLI alike (probed: deleting in
	# _export_begin is recreated by prepare_template, and skip() in
	# _export_begin does not stop the export). It also stops a stale
	# good build masquerading as this export's output.
	if FileAccess.file_exists(_export_path):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(_export_path))


func _export_file(_path: String, _type: String, _features: PackedStringArray) -> void:
	if _failed:
		skip()


func _validation_errors() -> Array[String]:
	var errors: Array[String] = []
	for registry_path in _find_registries("res://worlds"):
		var report: Dictionary = WorldPartitionBuilder.validate_registry(registry_path)
		if not bool(report.get("ok", false)):
			for entry in report.get("errors", []):
				errors.append("%s: %s" % [registry_path, str(entry)])
	return errors


func _is_cli_export() -> bool:
	var args := OS.get_cmdline_args()
	return args.has("--export-release") or args.has("--export-debug") or args.has("--export-pack") or args.has("--export-patch")


func _find_registries(dir_path: String) -> Array[String]:
	var found: Array[String] = []
	var dir := DirAccess.open(dir_path)
	if dir == null:
		return found
	dir.list_dir_begin()
	var entry := dir.get_next()
	while entry != "":
		var full := dir_path.path_join(entry)
		if dir.current_is_dir() and entry != "." and entry != "..":
			found.append_array(_find_registries(full))
		elif entry.ends_with("_registry.res"):
			found.append(full)
		entry = dir.get_next()
	dir.list_dir_end()
	return found

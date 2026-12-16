@tool
extends Node
## Editor smoke probe (tools/run_editor_smoke.py): the export validator's
## registry check (addons/world_partition/wp_export_plugin.gd) accepts the
## demo worlds' registries as shipped, and names a stale-schema registry
## planted in this throwaway project copy. _export_begin itself is not
## called: its failure path push_error()s, which this runner counts as a
## bad line; the tamper-export exit code is the gate for that path.
## Prints "SMOKE OK", or "SMOKE FAIL: <step>" lines, then quits the editor.
##
## INERT unless the editor was started by the smoke runner (user argument
## --godotpp-editor-smoke): a developer opening this scene is never touched.

const RUNNER_FLAG := "--godotpp-editor-smoke"

var frame := 0
var failures: Array = []


func _process(_delta: float) -> void:
	if not Engine.is_editor_hint() or not OS.get_cmdline_user_args().has(RUNNER_FLAG):
		set_process(false)
		return
	frame += 1
	if frame != 10:
		return
	var plugin_script: GDScript = load("res://addons/world_partition/wp_export_plugin.gd")
	if plugin_script == null:
		_fail("export plugin script did not load")
		_finish()
		return
	var plugin: EditorExportPlugin = plugin_script.new()
	var good_errors: Array = plugin.call("_validation_errors")
	if not good_errors.is_empty():
		_fail("shipped demo registries must validate, got %s" % str(good_errors))
	if bool(plugin.call("_is_cli_export")):
		_fail("the smoke editor is not a CLI export")
	# Plant a stale-schema registry in the throwaway copy; the validator
	# must name it (schema_version 99, supported is 1).
	var stale := WorldPartitionRegistry.new()
	stale.schema_version = 99
	var stale_path := "res://worlds/wp_smoke_broken_registry.res"
	if ResourceSaver.save(stale, stale_path) != OK:
		_fail("could not plant the stale registry")
	else:
		var bad_errors: Array = plugin.call("_validation_errors")
		var text := str(bad_errors)
		if bad_errors.is_empty() or not text.contains("schema_version 99") or not text.contains("wp_smoke_broken_registry.res"):
			_fail("stale registry must be named with its schema, got %s" % text)
		DirAccess.remove_absolute(ProjectSettings.globalize_path(stale_path))
	# And the shipped registries validate clean again afterwards.
	if not (plugin.call("_validation_errors") as Array).is_empty():
		_fail("demo registries must validate after removing the stale one")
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

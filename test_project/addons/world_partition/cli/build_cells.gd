extends SceneTree
## Headless builder CLI (spec 06 section 6.6):
##   godot --headless --path . --script res://addons/world_partition/cli/build_cells.gd -- \
##       --world res://worlds/demo3d/demo3d_authoring.tscn \
##       --out res://worlds/demo3d --settings res://worlds/demo3d/demo3d_settings.tres \
##       [--fail-on-warning] [--validate-only]
## Exit code 0 = build/validation ok, 1 = errors, 2 = bad arguments.


func _init() -> void:
	var world := ""
	var out := ""
	var settings_path := ""
	var fail_on_warning := false
	var validate_only := false
	var instancing := false
	var args := OS.get_cmdline_user_args()
	var i := 0
	while i < args.size():
		match args[i]:
			"--world":
				i += 1
				if i < args.size():
					world = args[i]
			"--out":
				i += 1
				if i < args.size():
					out = args[i]
			"--settings":
				i += 1
				if i < args.size():
					settings_path = args[i]
			"--fail-on-warning":
				fail_on_warning = true
			"--validate-only":
				validate_only = true
			"--instancing":
				instancing = true
			_:
				printerr("build_cells: unknown argument " + args[i])
				quit(2)
				return
		i += 1
	if world.is_empty() or (out.is_empty() and not validate_only):
		printerr("usage: build_cells --world <tscn> --out <dir> [--settings <tres>] [--fail-on-warning] [--validate-only]")
		quit(2)
		return
	var options := {"fail_on_warning": fail_on_warning}
	if instancing:
		options["transformers"] = PackedStringArray(["instancing"])
	if not settings_path.is_empty():
		options["settings"] = load(settings_path)
	var builder := WorldPartitionBuilder.new()
	var report: Dictionary
	if validate_only:
		report = builder.validate_world(world, options)
	else:
		report = builder.build_cells(world, out, options)
	for entry in report.get("errors", []):
		print("ERROR: " + str(entry))
	for entry in report.get("warnings", []):
		print("WARNING: " + str(entry))
	print("BUILD ok=%s cells=%s packed=%s skipped=%s registry=%s hash=%s" % [
		str(report.get("ok", false)), str(report.get("cells", 0)), str(report.get("packed_cells", 0)),
		str(report.get("skipped_cells", 0)), str(report.get("registry_path", "")), str(report.get("build_hash", "")),
	])
	quit(0 if bool(report.get("ok", false)) else 1)

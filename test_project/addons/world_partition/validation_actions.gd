extends RefCounted
## Validation-panel helpers (T4.3): pure-ish functions over builder
## reports, edited-scene marker trees and override directories.
## The dock (plugin.gd) owns the UI; everything here is testable
## headless (editor smoke + GUT).


## Builder report -> dock list lines (ERROR first, then WARN).
static func format_report_lines(report: Dictionary) -> Array[String]:
	var lines: Array[String] = []
	for entry in report.get("errors", []):
		lines.append("ERROR " + str(entry))
	for entry in report.get("warnings", []):
		lines.append("WARN " + str(entry))
	if lines.is_empty():
		lines.append("No problems found.")
	return lines


## Markers with empty guid under root, in tree order.
static func markers_missing_guids(root: Node) -> Array[Node]:
	var found: Array[Node] = []
	if root == null:
		return found
	var stack: Array[Node] = [root]
	while not stack.is_empty():
		var node: Node = stack.pop_back()
		if (node is WorldPartitionMarker or node is WorldPartitionMarker2D) and String(node.get("guid")).is_empty():
			found.append(node)
		for child in node.get_children():
			stack.push_back(child)
	found.reverse()
	return found


## Absolute-ish node path that also works off-tree (editor repair
## runs in-tree, tests off-tree): ancestor names joined by '/'.
static func _path_string(node: Node) -> String:
	if node.is_inside_tree():
		return String(node.get_path())
	var parts: Array[String] = []
	var current: Node = node
	while current != null:
		parts.push_front(String(current.name))
		current = current.get_parent()
	return "/" + "/".join(parts)


## Stamp missing markers with deterministic wp_<sha256(path)[:24]>
## GUIDs (same scheme family as the builder). Returns the count.
## Callers in the editor must mark the scene unsaved (dock does).
static func assign_missing_guids(root: Node) -> int:
	var assigned := 0
	for marker in markers_missing_guids(root):
		var path_string := _path_string(marker)
		var ctx := HashingContext.new()
		ctx.start(HashingContext.HASH_SHA256)
		ctx.update(path_string.to_utf8_buffer())
		var guid := &"wp_" + ctx.finish().hex_encode().substr(0, 24)
		marker.set("guid", guid)
		assigned += 1
	return assigned


## cell_<part>_L<lvl>_<x>_<y>_<z>.tscn -> "<part>:L<lvl>:<x>,<y>,<z>".
static func cell_key_from_filename(filename: String) -> String:
	# cell_<partition>_L<level>_<x>_<y>_<z>.tscn -> "<partition>:L<level>:<x>,<y>,<z>"
	var stem := filename.get_basename()
	var parts := stem.split("_")
	if parts.size() < 6 or parts[0] != "cell":
		return ""
	return "%s:%s:%s,%s,%s" % [parts[1], parts[2], parts[3], parts[4], parts[5]]


## Override files in output_dir whose cell key is not in the registry.
static func stale_override_paths(output_dir: String, registry: WorldPartitionRegistry) -> Array[String]:
	var stale: Array[String] = []
	if registry == null or output_dir.is_empty():
		return stale
	var valid_keys: Dictionary = {}
	for desc in registry.cells:
		valid_keys[String(desc.key)] = true
	var overrides_dir := output_dir.path_join("overrides")
	var access := DirAccess.open(overrides_dir)
	if access == null:
		return stale
	access.list_dir_begin()
	var entry := access.get_next()
	while entry != "":
		if not access.current_is_dir() and entry.ends_with(".tscn"):
			var key := cell_key_from_filename(entry)
			if not key.is_empty() and not valid_keys.has(key):
				stale.append(overrides_dir.path_join(entry))
		entry = access.get_next()
	access.list_dir_end()
	stale.sort()
	return stale


## Delete stale overrides; returns the removed res paths.
static func drop_stale_overrides(output_dir: String, registry: WorldPartitionRegistry) -> Array[String]:
	var removed: Array[String] = []
	for path in stale_override_paths(output_dir, registry):
		if DirAccess.remove_absolute(ProjectSettings.globalize_path(path)) == OK:
			removed.append(path)
	return removed

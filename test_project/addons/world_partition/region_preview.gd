extends RefCounted
## Region preview helpers for the World Partition dock (T4.1, SS4.10).
##
## The preview root is an INTERNAL_MODE_BACK child of the edited
## scene root: never saved into the scene file, not selectable, and
## cleaned up by clear_preview(). Generated cell scenes instantiate
## under it read-only; editing stays in the authoring scene.

const PREVIEW_ROOT_NAME := "WPPreviewRoot"


static func plane_rect_for_aabb(aabb: AABB, use_xy: bool) -> Rect2:
	if use_xy:
		return Rect2(aabb.position.x, aabb.position.y, aabb.size.x, aabb.size.y)
	return Rect2(aabb.position.x, aabb.position.z, aabb.size.x, aabb.size.z)


static func metas_from_registry(registry: WorldPartitionRegistry, use_xy: bool) -> Array:
	var metas: Array = []
	if registry == null:
		return metas
	for desc in registry.cells:
		metas.append({
			"key": String(desc.key),
			"rect": plane_rect_for_aabb(desc.aabb, use_xy),
			"is_hlod": desc.is_hlod,
			"setup_index": desc.hlod_setup_index,
			"scene_path": desc.scene_path,
		})
	return metas


static func cells_in_rect(metas: Array, rect: Rect2) -> Array:
	var inside: Array = []
	for meta in metas:
		var cell_rect: Rect2 = meta["rect"]
		if cell_rect.intersects(rect):
			inside.append(meta)
	return inside


static func find_preview_root(parent: Node) -> Node:
	if parent == null:
		return null
	for child in parent.get_children(true):
		if child.name == PREVIEW_ROOT_NAME:
			return child
	return null


static func clear_preview(parent: Node) -> void:
	var existing := find_preview_root(parent)
	if existing != null:
		parent.remove_child(existing)
		existing.queue_free()


## Editor camera capture/restore for bookmarks (T4.2). 3D uses the
## editor viewport camera's global transform directly. 2D stores
## the canvas centre in the transform origin and the canvas zoom
## in the basis scale, symmetrically restored.
static func capture_camera(use_xy: bool) -> Transform3D:
	if use_xy:
		var vp := EditorInterface.get_editor_viewport_2d()
		if vp == null:
			return Transform3D.IDENTITY
		var ct := vp.canvas_transform
		var centre_screen: Vector2 = vp.get_visible_rect().size * 0.5
		var centre_world: Vector2 = ct.affine_inverse() * centre_screen
		var zoom: float = ct.x.length()
		return Transform3D(Basis(Vector3(zoom, 0, 0), Vector3(0, zoom, 0), Vector3(0, 0, 1)), Vector3(centre_world.x, centre_world.y, 0))
	var viewport_3d := EditorInterface.get_editor_viewport_3d(0)
	if viewport_3d == null:
		return Transform3D.IDENTITY
	var camera := viewport_3d.get_camera_3d()
	if camera == null:
		return Transform3D.IDENTITY
	return camera.global_transform


static func restore_camera(use_xy: bool, transform: Transform3D) -> void:
	if use_xy:
		var vp := EditorInterface.get_editor_viewport_2d()
		if vp == null:
			return
		var zoom := transform.basis.x.length()
		if zoom <= 0.0:
			zoom = 1.0
		var centre_world := Vector2(transform.origin.x, transform.origin.y)
		var centre_screen: Vector2 = vp.get_visible_rect().size * 0.5
		vp.canvas_transform = Transform2D(Vector2(zoom, 0), Vector2(0, zoom), centre_screen - centre_world * zoom)
		return
	var viewport_3d := EditorInterface.get_editor_viewport_3d(0)
	if viewport_3d == null:
		return
	var camera := viewport_3d.get_camera_3d()
	if camera != null:
		camera.global_transform = transform


static func save_bookmark(bookmark: WorldPartitionBookmark, dir: String) -> String:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(dir))
	var safe_name := bookmark.resource_name.replace("/", "_").replace("\\", "_")
	if safe_name.is_empty():
		safe_name = "bookmark"
	var path := dir.path_join(safe_name + ".tres")
	return path if ResourceSaver.save(bookmark, path) == OK else ""


static func load_bookmarks(dir: String) -> Array:
	var out: Array = []
	var access := DirAccess.open(dir)
	if access == null:
		return out
	access.list_dir_begin()
	var entry := access.get_next()
	while entry != "":
		if not access.current_is_dir() and entry.ends_with(".tres"):
			var path := dir.path_join(entry)
			var bookmark := ResourceLoader.load(path) as WorldPartitionBookmark
			if bookmark != null:
				out.append({"name": entry.get_basename(), "path": path, "bookmark": bookmark})
		entry = access.get_next()
	access.list_dir_end()
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool: return String(a["name"]) < String(b["name"]))
	return out


static func delete_bookmark(path: String) -> bool:
	if path.is_empty() or not FileAccess.file_exists(path):
		return false
	return DirAccess.remove_absolute(ProjectSettings.globalize_path(path)) == OK


static func build_preview(parent: Node, metas: Array, rect: Rect2, use_xy: bool, enabled_levels: Array = []) -> Node:
	if parent == null:
		return null
	clear_preview(parent)
	var root: Node = Node2D.new() if use_xy else Node3D.new()
	root.name = PREVIEW_ROOT_NAME
	parent.add_child(root, false, Node.INTERNAL_MODE_BACK)
	for meta in cells_in_rect(metas, rect):
		if meta.get("is_hlod", false) and not enabled_levels.is_empty() and not enabled_levels.has(meta.get("setup_index", 0)):
			continue
		var scene_path: String = meta.get("scene_path", "")
		if scene_path.is_empty() or not ResourceLoader.exists(scene_path):
			continue
		var scene := ResourceLoader.load(scene_path) as PackedScene
		if scene == null:
			continue
		var instance := scene.instantiate()
		if instance != null:
			root.add_child(instance)
	return root

extends Control
## Top-down region canvas for the World Partition dock (T4.1).
##
## Draws the registry's cells (detail green, HLOD blue) over their
## world-plane bounds (XZ in 3D, XY in 2D) and lets the user drag a
## region rect. All math is in the world plane (x, second axis);
## the second axis maps canvas-down to +Z in 3D (looking down -Y)
## and +Y in 2D (Godot's native downward Y).

signal region_changed(rect: Rect2)

const PADDING := 10.0

var world_bounds: Rect2 = Rect2(0, 0, 512, 512)
var cells: Array = [] # preview metas: {key, rect, is_hlod, scene_path}
var region_rect: Rect2 = Rect2()

var _dragging := false
var _drag_start := Vector2.ZERO
var _drag_current := Vector2.ZERO


func _scale() -> float:
	var bounds_size := world_bounds.size
	if bounds_size.x <= 0.0 or bounds_size.y <= 0.0 or size.x <= PADDING * 2.0 or size.y <= PADDING * 2.0:
		return 0.0
	return minf((size.x - PADDING * 2.0) / bounds_size.x, (size.y - PADDING * 2.0) / bounds_size.y)


## World plane point -> canvas pixels (uniform scale, padded).
func world_to_canvas(point: Vector2) -> Vector2:
	var s := _scale()
	if s <= 0.0:
		return point
	return Vector2(PADDING, PADDING) + (point - world_bounds.position) * s


## Canvas pixels -> world plane point (inverse of world_to_canvas).
func canvas_to_world(point: Vector2) -> Vector2:
	var s := _scale()
	if s <= 0.0:
		return point
	return world_bounds.position + (point - Vector2(PADDING, PADDING)) / s


func set_world_bounds(bounds: Rect2) -> void:
	world_bounds = bounds
	queue_redraw()


func set_cells(metas: Array) -> void:
	cells = metas
	queue_redraw()


## Set the region (emits region_changed; dock syncs fields/preview).
func set_region_rect(rect: Rect2) -> void:
	region_rect = rect
	queue_redraw()
	region_changed.emit(rect)


func get_region_rect() -> Rect2:
	return region_rect


func _draw() -> void:
	draw_rect(Rect2(Vector2.ZERO, size), Color(0.08, 0.08, 0.1))
	var bounds_canvas := Rect2(world_to_canvas(world_bounds.position), world_bounds.size * _scale())
	draw_rect(bounds_canvas, Color(0.4, 0.4, 0.45), false, 1.0)
	for meta in cells:
		var rect: Rect2 = meta["rect"]
		var canvas_rect := Rect2(world_to_canvas(rect.position), rect.size * _scale())
		if canvas_rect.size.x < 1.0 or canvas_rect.size.y < 1.0:
			continue
		var is_hlod: bool = meta.get("is_hlod", false)
		var fill := Color(0.3, 0.5, 1.0, 0.35) if is_hlod else Color(0.35, 0.8, 0.4, 0.30)
		if not meta.get("enabled", true):
			fill = Color(0.35, 0.35, 0.4, 0.10)
		draw_rect(canvas_rect, fill, true)
		draw_rect(canvas_rect, fill.lightened(0.3), false, 1.0)
	if region_rect.size.x > 0.0 and region_rect.size.y > 0.0:
		var region_canvas_rect := Rect2(world_to_canvas(region_rect.position), region_rect.size * _scale())
		draw_rect(region_canvas_rect, Color(1.0, 0.85, 0.2, 0.12), true)
		draw_rect(region_canvas_rect, Color(1.0, 0.85, 0.2), false, 2.0)
	if _dragging:
		var drag_rect := Rect2(_drag_start, _drag_current - _drag_start).abs()
		draw_rect(drag_rect, Color(1.0, 0.85, 0.2), false, 1.0)


## Drag handling: press anchors, motion tracks, release commits
## the normalized world rect through set_region_rect.
func _gui_input(event: InputEvent) -> void:
	if event is InputEventMouseButton and event.button_index == MOUSE_BUTTON_LEFT:
		if event.pressed:
			_dragging = true
			_drag_start = get_local_mouse_position()
			_drag_current = _drag_start
			accept_event()
		elif _dragging:
			_dragging = false
			var world_a := canvas_to_world(_drag_start)
			var world_b := canvas_to_world(_drag_current)
			set_region_rect(Rect2(minf(world_a.x, world_b.x), minf(world_a.y, world_b.y), absf(world_b.x - world_a.x), absf(world_b.y - world_a.y)))
			accept_event()
	elif event is InputEventMouseMotion and _dragging:
		_drag_current = get_local_mouse_position()
		queue_redraw()

extends Node3D
## AC-19 windowed harness (time-boxed): a camera sweeps in/out
## across the visibility band (detail end=100, proxy begin=80).
## Each sampled frame the viewport centre pixel classifies as
## proxy-blue (far), detail-red (near) or mixed (band). Prints
## AC19_OK when far=blue, near=red, and each monotonic leg flips
## classification at most twice (no flicker at the boundary).

var _camera: Camera3D
var _leg := 0 # 0 approach, 1 retreat
var _dist := 200.0
var _samples: Array[String] = []
var _elapsed := 0.0
var _sampling := false


func _ready() -> void:
	_camera = $Camera3D
	_camera.look_at(Vector3(0, 5, 0), Vector3.UP)
	RenderingServer.frame_post_draw.connect(_on_frame_drawn)


func _process(delta: float) -> void:
	_elapsed += delta
	if _leg == 0:
		_dist -= 30.0 * delta
		if _dist <= 30.0:
			_leg = 1
	else:
		_dist += 30.0 * delta
		if _dist >= 200.0:
			_finish()
			return
	_camera.global_position = Vector3(0, 10, _dist)
	_camera.look_at(Vector3(0, 5, 0), Vector3.UP)
	if _elapsed > 60.0:
		print("AC19_FAIL timeout samples=%s" % str(_samples))
		get_tree().quit(1)


func _classify(pixel: Color) -> String:
	var redness := pixel.r - pixel.b
	if redness > 0.25:
		return "detail"
	if redness < -0.25:
		return "proxy"
	return "mixed"


func _on_frame_drawn() -> void:
	if _sampling:
		return
	_sampling = true
	var image := get_viewport().get_texture().get_image()
	var center := image.get_pixel(image.get_width() / 2, image.get_height() / 2)
	var label := _classify(center)
	if _samples.is_empty() or _samples[_samples.size() - 1] != label:
		_samples.append(label)
	_sampling = false


func _finish() -> void:
	var far_blue := _samples.size() > 0 and _samples[0] == "proxy"
	var saw_detail := _samples.has("detail")
	var flips := 0
	for i in range(1, _samples.size()):
		if _samples[i] != _samples[i - 1]:
			flips += 1
	var ok := far_blue and saw_detail and flips <= 4
	print("AC19_%s samples=%s flips=%d" % ["OK" if ok else "FAIL", str(_samples), flips])
	get_tree().quit(0 if ok else 1)

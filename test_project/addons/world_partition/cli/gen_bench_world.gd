extends SceneTree
## Seeded bench-world generator (Phase 3, T3.1 support).
##
##   godot --headless --path . --script res://addons/world_partition/cli/gen_bench_world.gd -- \
##       --out res://worlds/demo_hlod --seed 1234 --cells 8 --props 24 [--cell-size 128]
##
## Writes an authoring scene (<out>/bench_authoring.tscn), its
## settings (<out>/bench_settings.tres, partition "Main" plus HLOD0
## instancing and HLOD1 custom setups) and a custom-HLOD proxy scene
## (<out>/far_proxy.tscn). Prop placement uses a per-cell
## RandomNumberGenerator seeded from (seed, cell); no global randi(),
## so the same arguments always produce the same world.

const CELL_SIZE := 128.0


func _init() -> void:
	var out_dir := ""
	var seed_value := 1
	var cells := 8
	var props_per_cell := 24
	var args := OS.get_cmdline_user_args()
	var i := 0
	while i < args.size():
		match args[i]:
			"--out":
				i += 1
				if i < args.size():
					out_dir = args[i]
			"--seed":
				i += 1
				if i < args.size():
					seed_value = int(args[i])
			"--cells":
				i += 1
				if i < args.size():
					cells = int(args[i])
			"--props":
				i += 1
				if i < args.size():
					props_per_cell = int(args[i])
			_:
				printerr("gen_bench_world: unknown argument " + args[i])
				quit(2)
				return
		i += 1
	if out_dir.is_empty() or cells < 1:
		printerr("usage: gen_bench_world --out <dir> [--seed N] [--cells N] [--props N]")
		quit(2)
		return
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(out_dir))
	var report := generate(out_dir, seed_value, cells, props_per_cell)
	print("GEN_BENCH ok=%s markers=%d props=%d out=%s" % [str(report["ok"]), report["markers"], report["props"], out_dir])
	quit(0 if report["ok"] else 1)


func generate(out_dir: String, seed_value: int, cells: int, props_per_cell: int) -> Dictionary:
	var prop_meshes: Array[Mesh] = []
	for size in [3.0, 6.0]:
		var mesh := BoxMesh.new()
		mesh.size = Vector3(size, size * 1.7, size)
		prop_meshes.append(mesh)
	var ground_mesh := BoxMesh.new()
	ground_mesh.size = Vector3(CELL_SIZE * 0.94, 2.0, CELL_SIZE * 0.94)

	var instancing_layer := WorldPartitionHLODLayer.new()
	instancing_layer.id = &"PropsInst"
	instancing_layer.type = WorldPartitionHLODLayer.TYPE_INSTANCING
	var proxy_scene := _make_far_proxy(out_dir)
	var custom_layer := WorldPartitionHLODLayer.new()
	custom_layer.id = &"FarCustom"
	custom_layer.type = WorldPartitionHLODLayer.TYPE_CUSTOM
	custom_layer.proxy_scene = proxy_scene

	var hlod0 := WorldPartitionHLODSetup.new()
	hlod0.name = &"HLOD0"
	var hlod0_layers: Array[WorldPartitionHLODLayer] = [instancing_layer]
	hlod0.layers = hlod0_layers
	var hlod1 := WorldPartitionHLODSetup.new()
	hlod1.name = &"HLOD1"
	var hlod1_layers: Array[WorldPartitionHLODLayer] = [custom_layer]
	hlod1.layers = hlod1_layers

	var partition := WorldPartitionPartition.new()
	partition.name = &"Main"
	partition.dimension = WorldPartitionPartition.DIM_3D
	partition.cell_size = CELL_SIZE
	partition.loading_range = 256.0
	partition.is_2d = true
	var setups: Array[WorldPartitionHLODSetup] = [hlod0, hlod1]
	partition.hlod_setups = setups

	var settings := WorldPartitionSettings.new()
	var partitions: Array[WorldPartitionPartition] = [partition]
	settings.partitions = partitions
	settings.default_hlod_layer = instancing_layer
	settings.source_poll_interval = 0.05
	settings.unload_dwell_seconds = 0.1
	settings.hlod_warmup_frames = 5
	var settings_path := out_dir.path_join("bench_settings.tres")
	if ResourceSaver.save(settings, settings_path) != OK:
		return {"ok": false, "markers": 0, "props": 0}

	var root := Node3D.new()
	root.name = "BenchWorld"
	var systems := Node.new()
	systems.name = "GameSystems"
	root.add_child(systems)
	var marker_count := 0
	var prop_count := 0
	var half := cells / 2
	for gx in range(-half, cells - half):
		for gz in range(-half, cells - half):
			var rng := RandomNumberGenerator.new()
			rng.seed = seed_value * 1000003 + (gx + 100) * 101 + (gz + 100)
			var centre := Vector3(gx * CELL_SIZE + CELL_SIZE * 0.5, 0, gz * CELL_SIZE + CELL_SIZE * 0.5)
			var marker := WorldPartitionMarker.new()
			marker.name = "Marker_%d_%d" % [gx, gz]
			marker.position = centre
			marker.guid = &"wp_bench_%d_%d" % [gx, gz]
			marker.hlod_layer = instancing_layer
			var content := Node3D.new()
			content.name = "Content"
			var ground := MeshInstance3D.new()
			ground.name = "Ground"
			ground.mesh = ground_mesh
			ground.position = Vector3(0, -1, 0)
			content.add_child(ground)
			for p in props_per_cell:
				var prop := MeshInstance3D.new()
				prop.name = "Prop_%d" % p
				prop.mesh = prop_meshes[rng.randi_range(0, prop_meshes.size() - 1)]
				prop.position = Vector3(rng.randf_range(-48.0, 48.0), 2.0, rng.randf_range(-48.0, 48.0))
				prop.rotation.y = rng.randf_range(0.0, TAU)
				content.add_child(prop)
				prop_count += 1
			marker.add_child(content)
			root.add_child(marker)
			marker_count += 1
	# One custom-proxy marker at the world corner for the far layer.
	var far_marker := WorldPartitionMarker.new()
	far_marker.name = "Marker_Far"
	far_marker.position = Vector3(-half * CELL_SIZE + CELL_SIZE * 0.5, 0, -half * CELL_SIZE + CELL_SIZE * 0.5)
	far_marker.guid = &"wp_bench_far"
	far_marker.hlod_layer = custom_layer
	var far_content := Node3D.new()
	far_content.name = "Content"
	var far_mesh := MeshInstance3D.new()
	far_mesh.name = "FarBlock"
	var far_box := BoxMesh.new()
	far_box.size = Vector3(80, 40, 80)
	far_mesh.mesh = far_box
	far_content.add_child(far_mesh)
	far_marker.add_child(far_content)
	root.add_child(far_marker)
	marker_count += 1

	_own_all(root)
	var scene := PackedScene.new()
	if scene.pack(root) != OK:
		root.free()
		return {"ok": false, "markers": 0, "props": 0}
	var authoring_path := out_dir.path_join("bench_authoring.tscn")
	var saved := ResourceSaver.save(scene, authoring_path) == OK
	root.free()
	return {"ok": saved, "markers": marker_count, "props": prop_count}


func _make_far_proxy(out_dir: String) -> PackedScene:
	var root := Node3D.new()
	root.name = "FarProxy"
	for i in 3:
		var block := MeshInstance3D.new()
		block.name = "Block_%d" % i
		var mesh := BoxMesh.new()
		mesh.size = Vector3(120, 30 + i * 15, 40)
		block.mesh = mesh
		block.position = Vector3(i * 60 - 60, 15, 0)
		root.add_child(block)
	_own_all(root)
	var scene := PackedScene.new()
	scene.pack(root)
	ResourceSaver.save(scene, out_dir.path_join("far_proxy.tscn"))
	root.free()
	return scene


func _own_all(root: Node) -> void:
	var stack: Array[Node] = [root]
	while not stack.is_empty():
		var node: Node = stack.pop_back()
		for child in node.get_children():
			child.owner = root
			stack.push_back(child)

extends ExtensionTest
## WorldPartitionHLODLayer: defaults, every property round trips, and invalid
## id/type/min_extent_filter/editor_loading_behavior values are refused with
## one exact error and keep the old value.


func test_defaults() -> void:
	var it: WorldPartitionHLODLayer = WorldPartitionHLODLayer.new()
	assert_eq(it.id, &"")
	assert_eq(it.type, WorldPartitionHLODLayer.TYPE_NONE)
	assert_eq(WorldPartitionHLODLayer.TYPE_NONE, 0)
	assert_eq(WorldPartitionHLODLayer.TYPE_INSTANCING, 1)
	assert_eq(WorldPartitionHLODLayer.TYPE_CUSTOM, 2)
	assert_true(it.proxy_scene == null)
	assert_true(it.hlod_material_override == null)
	assert_eq(it.min_extent_filter, 0.0)
	assert_eq(it.editor_loading_behavior, WorldPartitionHLODLayer.EDITOR_DEFAULT)
	assert_eq(WorldPartitionHLODLayer.EDITOR_ALWAYS_LOADED, 1)
	assert_eq(WorldPartitionHLODLayer.EDITOR_NEVER_LOADED, 2)


func test_every_property_round_trips() -> void:
	var it: WorldPartitionHLODLayer = WorldPartitionHLODLayer.new()
	var samples := {TYPE_STRING: "text", TYPE_INT: 42, TYPE_FLOAT: 1.5, TYPE_BOOL: true}
	# The generic int sample (42) is out of range for both enums.
	var overrides := {"type": WorldPartitionHLODLayer.TYPE_CUSTOM, "editor_loading_behavior": WorldPartitionHLODLayer.EDITOR_ALWAYS_LOADED}
	var checked := 0
	for prop in ClassDB.class_get_property_list("WorldPartitionHLODLayer", true):
		if not (prop.usage & PROPERTY_USAGE_EDITOR) or not samples.has(prop.type):
			continue
		var value = overrides.get(prop.name, samples[prop.type])
		it.set(prop.name, value)
		assert_eq(it.get(prop.name), value, "%s round trips" % prop.name)
		checked += 1
	assert_gt(checked, 0, "at least one property was checked")


func test_id_round_trips_and_empty_is_refused() -> void:
	var it: WorldPartitionHLODLayer = WorldPartitionHLODLayer.new()
	it.id = &"hlod_far"
	assert_eq(it.id, &"hlod_far")
	it.id = &""
	expect_error_sequence(["WorldPartitionHLODLayer: id must not be empty, keeping the old value."])
	assert_eq(it.id, &"hlod_far", "old value kept")


func test_type_out_of_range_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionHLODLayer = WorldPartitionHLODLayer.new()
	it.type = WorldPartitionHLODLayer.TYPE_INSTANCING
	it.type = 99
	expect_error_sequence(["WorldPartitionHLODLayer: type must be 0 (None), 1 (Instancing) or 2 (Custom), keeping the old value."])
	assert_eq(it.type, WorldPartitionHLODLayer.TYPE_INSTANCING, "old value kept")
	it.type = 3
	expect_error_sequence(["WorldPartitionHLODLayer: type must be 0 (None), 1 (Instancing) or 2 (Custom), keeping the old value."])
	assert_eq(it.type, WorldPartitionHLODLayer.TYPE_INSTANCING, "old value kept")


func test_resource_references_round_trip() -> void:
	var it: WorldPartitionHLODLayer = WorldPartitionHLODLayer.new()
	var scene := PackedScene.new()
	it.proxy_scene = scene
	assert_eq(it.proxy_scene, scene)
	var material := StandardMaterial3D.new()
	it.hlod_material_override = material
	assert_eq(it.hlod_material_override, material)
	it.proxy_scene = null
	it.hlod_material_override = null
	assert_true(it.proxy_scene == null)
	assert_true(it.hlod_material_override == null)


func test_min_extent_filter_must_be_finite_and_non_negative() -> void:
	var it: WorldPartitionHLODLayer = WorldPartitionHLODLayer.new()
	it.min_extent_filter = 2.5
	it.min_extent_filter = -1.0
	expect_error_sequence(["WorldPartitionHLODLayer: min_extent_filter must be a finite number >= 0, keeping the old value."])
	assert_eq(it.min_extent_filter, 2.5, "old value kept")
	it.min_extent_filter = NAN
	expect_error_sequence(["WorldPartitionHLODLayer: min_extent_filter must be a finite number >= 0, keeping the old value."])
	assert_eq(it.min_extent_filter, 2.5, "old value kept")


func test_editor_loading_behavior_out_of_range_is_refused_and_keeps_the_old_value() -> void:
	var it: WorldPartitionHLODLayer = WorldPartitionHLODLayer.new()
	it.editor_loading_behavior = WorldPartitionHLODLayer.EDITOR_NEVER_LOADED
	it.editor_loading_behavior = 3
	expect_error_sequence(["WorldPartitionHLODLayer: editor_loading_behavior must be 0 (Default), 1 (Always Loaded) or 2 (Never Loaded), keeping the old value."])
	assert_eq(it.editor_loading_behavior, WorldPartitionHLODLayer.EDITOR_NEVER_LOADED, "old value kept")

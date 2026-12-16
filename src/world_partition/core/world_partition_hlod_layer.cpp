#include "world_partition/core/world_partition_hlod_layer.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

// Binding pattern used across the resource classes in this file:
// bind every accessor first, then ADD_PROPERTY (order matters or
// ClassDB silently drops the property). Validated setters refuse
// bad values with one exact error and keep the old value; inspector
// hints never offer what setters refuse (AGENTS.md 5.2/5.3).
void WorldPartitionHLODLayer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_id", "id"), &WorldPartitionHLODLayer::set_id);
	ClassDB::bind_method(D_METHOD("get_id"), &WorldPartitionHLODLayer::get_id);
	ClassDB::bind_method(D_METHOD("set_type", "type"), &WorldPartitionHLODLayer::set_type);
	ClassDB::bind_method(D_METHOD("get_type"), &WorldPartitionHLODLayer::get_type);
	ClassDB::bind_method(D_METHOD("set_proxy_scene", "proxy_scene"), &WorldPartitionHLODLayer::set_proxy_scene);
	ClassDB::bind_method(D_METHOD("get_proxy_scene"), &WorldPartitionHLODLayer::get_proxy_scene);
	ClassDB::bind_method(D_METHOD("set_hlod_material_override", "hlod_material_override"), &WorldPartitionHLODLayer::set_hlod_material_override);
	ClassDB::bind_method(D_METHOD("get_hlod_material_override"), &WorldPartitionHLODLayer::get_hlod_material_override);
	ClassDB::bind_method(D_METHOD("set_min_extent_filter", "min_extent_filter"), &WorldPartitionHLODLayer::set_min_extent_filter);
	ClassDB::bind_method(D_METHOD("get_min_extent_filter"), &WorldPartitionHLODLayer::get_min_extent_filter);
	ClassDB::bind_method(D_METHOD("set_editor_loading_behavior", "editor_loading_behavior"), &WorldPartitionHLODLayer::set_editor_loading_behavior);
	ClassDB::bind_method(D_METHOD("get_editor_loading_behavior"), &WorldPartitionHLODLayer::get_editor_loading_behavior);

	// After both binds, or ClassDB drops the property. The hints never offer
	// what the setters refuse.
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "id"), "set_id", "get_id");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "type", PROPERTY_HINT_ENUM, "None,Instancing,Custom,Merged"), "set_type", "get_type");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "proxy_scene", PROPERTY_HINT_RESOURCE_TYPE, "PackedScene"), "set_proxy_scene", "get_proxy_scene");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "hlod_material_override", PROPERTY_HINT_RESOURCE_TYPE, "Material"), "set_hlod_material_override", "get_hlod_material_override");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "min_extent_filter", PROPERTY_HINT_RANGE, "0,1000,0.1,or_greater"), "set_min_extent_filter", "get_min_extent_filter");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "editor_loading_behavior", PROPERTY_HINT_ENUM, "Default,Always Loaded,Never Loaded"), "set_editor_loading_behavior", "get_editor_loading_behavior");

	BIND_ENUM_CONSTANT(TYPE_NONE);
	BIND_ENUM_CONSTANT(TYPE_INSTANCING);
	BIND_ENUM_CONSTANT(TYPE_CUSTOM);
	BIND_ENUM_CONSTANT(TYPE_MERGED);
	BIND_ENUM_CONSTANT(EDITOR_DEFAULT);
	BIND_ENUM_CONSTANT(EDITOR_ALWAYS_LOADED);
	BIND_ENUM_CONSTANT(EDITOR_NEVER_LOADED);
}

VARIANT_ENUM_CAST(WorldPartitionHLODLayer::HLODType);
VARIANT_ENUM_CAST(WorldPartitionHLODLayer::EditorLoadingBehavior);

void WorldPartitionHLODLayer::set_id(const StringName &p_id) {
	if (p_id.is_empty()) {
		UtilityFunctions::push_error("WorldPartitionHLODLayer: id must not be empty, keeping the old value.");
		return;
	}
	id = p_id;
}

StringName WorldPartitionHLODLayer::get_id() const {
	return id;
}

void WorldPartitionHLODLayer::set_type(int p_type) {
	if (p_type != TYPE_NONE && p_type != TYPE_INSTANCING && p_type != TYPE_CUSTOM && p_type != TYPE_MERGED) {
		UtilityFunctions::push_error("WorldPartitionHLODLayer: type must be 0 (None), 1 (Instancing), 2 (Custom) or 3 (Merged), keeping the old value.");
		return;
	}
	type = static_cast<HLODType>(p_type);
}

int WorldPartitionHLODLayer::get_type() const {
	return static_cast<int>(type);
}

void WorldPartitionHLODLayer::set_proxy_scene(Ref<PackedScene> p_proxy_scene) {
	proxy_scene = p_proxy_scene;
}

Ref<PackedScene> WorldPartitionHLODLayer::get_proxy_scene() const {
	return proxy_scene;
}

void WorldPartitionHLODLayer::set_hlod_material_override(Ref<Material> p_hlod_material_override) {
	hlod_material_override = p_hlod_material_override;
}

Ref<Material> WorldPartitionHLODLayer::get_hlod_material_override() const {
	return hlod_material_override;
}

void WorldPartitionHLODLayer::set_min_extent_filter(double p_min_extent_filter) {
	if (!Math::is_finite(p_min_extent_filter) || p_min_extent_filter < 0.0) {
		UtilityFunctions::push_error("WorldPartitionHLODLayer: min_extent_filter must be a finite number >= 0, keeping the old value.");
		return;
	}
	min_extent_filter = p_min_extent_filter;
}

double WorldPartitionHLODLayer::get_min_extent_filter() const {
	return min_extent_filter;
}

void WorldPartitionHLODLayer::set_editor_loading_behavior(int p_editor_loading_behavior) {
	if (p_editor_loading_behavior != EDITOR_DEFAULT && p_editor_loading_behavior != EDITOR_ALWAYS_LOADED && p_editor_loading_behavior != EDITOR_NEVER_LOADED) {
		UtilityFunctions::push_error("WorldPartitionHLODLayer: editor_loading_behavior must be 0 (Default), 1 (Always Loaded) or 2 (Never Loaded), keeping the old value.");
		return;
	}
	editor_loading_behavior = static_cast<EditorLoadingBehavior>(p_editor_loading_behavior);
}

int WorldPartitionHLODLayer::get_editor_loading_behavior() const {
	return static_cast<int>(editor_loading_behavior);
}

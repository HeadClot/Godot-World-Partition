#include "world_partition/3d/world_partition_marker.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

// Binding pattern used across the resource classes in this file:
// bind every accessor first, then ADD_PROPERTY (order matters or
// ClassDB silently drops the property). Validated setters refuse
// bad values with one exact error and keep the old value; inspector
// hints never offer what setters refuse (AGENTS.md 5.2/5.3).
void WorldPartitionMarker::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_guid", "guid"), &WorldPartitionMarker::set_guid);
	ClassDB::bind_method(D_METHOD("get_guid"), &WorldPartitionMarker::get_guid);
	ClassDB::bind_method(D_METHOD("set_spatially_loaded", "spatially_loaded"), &WorldPartitionMarker::set_spatially_loaded);
	ClassDB::bind_method(D_METHOD("get_spatially_loaded"), &WorldPartitionMarker::get_spatially_loaded);
	ClassDB::bind_method(D_METHOD("set_partition_id", "partition_id"), &WorldPartitionMarker::set_partition_id);
	ClassDB::bind_method(D_METHOD("get_partition_id"), &WorldPartitionMarker::get_partition_id);
	ClassDB::bind_method(D_METHOD("set_data_layers", "data_layers"), &WorldPartitionMarker::set_data_layers);
	ClassDB::bind_method(D_METHOD("get_data_layers"), &WorldPartitionMarker::get_data_layers);
	ClassDB::bind_method(D_METHOD("set_hlod_layer", "hlod_layer"), &WorldPartitionMarker::set_hlod_layer);
	ClassDB::bind_method(D_METHOD("get_hlod_layer"), &WorldPartitionMarker::get_hlod_layer);
	ClassDB::bind_method(D_METHOD("set_include_in_hlod", "include_in_hlod"), &WorldPartitionMarker::set_include_in_hlod);
	ClassDB::bind_method(D_METHOD("get_include_in_hlod"), &WorldPartitionMarker::get_include_in_hlod);
	ClassDB::bind_method(D_METHOD("set_bounds_override", "bounds_override"), &WorldPartitionMarker::set_bounds_override);
	ClassDB::bind_method(D_METHOD("get_bounds_override"), &WorldPartitionMarker::get_bounds_override);
	ClassDB::bind_method(D_METHOD("set_is_main_world_only", "is_main_world_only"), &WorldPartitionMarker::set_is_main_world_only);
	ClassDB::bind_method(D_METHOD("get_is_main_world_only"), &WorldPartitionMarker::get_is_main_world_only);

	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "guid"), "set_guid", "get_guid");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "spatially_loaded"), "set_spatially_loaded", "get_spatially_loaded");
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "partition_id"), "set_partition_id", "get_partition_id");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "data_layers", PROPERTY_HINT_ARRAY_TYPE, "WorldPartitionDataLayer"), "set_data_layers", "get_data_layers");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "hlod_layer", PROPERTY_HINT_RESOURCE_TYPE, "WorldPartitionHLODLayer"), "set_hlod_layer", "get_hlod_layer");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "include_in_hlod"), "set_include_in_hlod", "get_include_in_hlod");
	ADD_PROPERTY(PropertyInfo(Variant::AABB, "bounds_override"), "set_bounds_override", "get_bounds_override");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "is_main_world_only"), "set_is_main_world_only", "get_is_main_world_only");
}

void WorldPartitionMarker::set_guid(const StringName &p_guid) {
	guid = p_guid;
}

StringName WorldPartitionMarker::get_guid() const {
	return guid;
}

void WorldPartitionMarker::set_spatially_loaded(bool p_spatially_loaded) {
	spatially_loaded = p_spatially_loaded;
}

bool WorldPartitionMarker::get_spatially_loaded() const {
	return spatially_loaded;
}

void WorldPartitionMarker::set_partition_id(const StringName &p_partition_id) {
	partition_id = p_partition_id;
}

StringName WorldPartitionMarker::get_partition_id() const {
	return partition_id;
}

void WorldPartitionMarker::set_data_layers(const TypedArray<WorldPartitionDataLayer> &p_data_layers) {
	for (int i = 0; i < p_data_layers.size(); i++) {
		Ref<WorldPartitionDataLayer> layer = p_data_layers[i];
		if (!layer.is_valid()) {
			UtilityFunctions::push_error("WorldPartitionMarker: data_layers must not contain null entries, keeping the old value.");
			return;
		}
	}
	data_layers = p_data_layers;
}

TypedArray<WorldPartitionDataLayer> WorldPartitionMarker::get_data_layers() const {
	return data_layers;
}

void WorldPartitionMarker::set_hlod_layer(Ref<WorldPartitionHLODLayer> p_hlod_layer) {
	hlod_layer = p_hlod_layer;
}

Ref<WorldPartitionHLODLayer> WorldPartitionMarker::get_hlod_layer() const {
	return hlod_layer;
}

void WorldPartitionMarker::set_include_in_hlod(bool p_include_in_hlod) {
	include_in_hlod = p_include_in_hlod;
}

bool WorldPartitionMarker::get_include_in_hlod() const {
	return include_in_hlod;
}

void WorldPartitionMarker::set_bounds_override(const AABB &p_bounds_override) {
	bounds_override = p_bounds_override;
}

AABB WorldPartitionMarker::get_bounds_override() const {
	return bounds_override;
}

void WorldPartitionMarker::set_is_main_world_only(bool p_is_main_world_only) {
	is_main_world_only = p_is_main_world_only;
}

bool WorldPartitionMarker::get_is_main_world_only() const {
	return is_main_world_only;
}

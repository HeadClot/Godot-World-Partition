#include "world_partition/core/world_partition_registry.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

// Binding pattern used across the resource classes in this file:
// bind every accessor first, then ADD_PROPERTY (order matters or
// ClassDB silently drops the property). Validated setters refuse
// bad values with one exact error and keep the old value; inspector
// hints never offer what setters refuse (AGENTS.md 5.2/5.3).
void WorldPartitionRegistry::_bind_methods() {
	ClassDB::bind_static_method("WorldPartitionRegistry", D_METHOD("get_current_schema_version"), &WorldPartitionRegistry::get_current_schema_version);
	ClassDB::bind_method(D_METHOD("set_schema_version", "schema_version"), &WorldPartitionRegistry::set_schema_version);
	ClassDB::bind_method(D_METHOD("get_schema_version"), &WorldPartitionRegistry::get_schema_version);
	ClassDB::bind_method(D_METHOD("set_bootstrap_scene_path", "bootstrap_scene_path"), &WorldPartitionRegistry::set_bootstrap_scene_path);
	ClassDB::bind_method(D_METHOD("get_bootstrap_scene_path"), &WorldPartitionRegistry::get_bootstrap_scene_path);
	ClassDB::bind_method(D_METHOD("set_cells", "cells"), &WorldPartitionRegistry::set_cells);
	ClassDB::bind_method(D_METHOD("get_cells"), &WorldPartitionRegistry::get_cells);
	ClassDB::bind_method(D_METHOD("set_layer_instances", "layer_instances"), &WorldPartitionRegistry::set_layer_instances);
	ClassDB::bind_method(D_METHOD("get_layer_instances"), &WorldPartitionRegistry::get_layer_instances);
	ClassDB::bind_method(D_METHOD("set_layer_hierarchy", "layer_hierarchy"), &WorldPartitionRegistry::set_layer_hierarchy);
	ClassDB::bind_method(D_METHOD("get_layer_hierarchy"), &WorldPartitionRegistry::get_layer_hierarchy);
	ClassDB::bind_method(D_METHOD("set_layer_filters", "layer_filters"), &WorldPartitionRegistry::set_layer_filters);
	ClassDB::bind_method(D_METHOD("get_layer_filters"), &WorldPartitionRegistry::get_layer_filters);
	ClassDB::bind_method(D_METHOD("set_world_aabb", "world_aabb"), &WorldPartitionRegistry::set_world_aabb);
	ClassDB::bind_method(D_METHOD("get_world_aabb"), &WorldPartitionRegistry::get_world_aabb);
	ClassDB::bind_method(D_METHOD("set_build_hash", "build_hash"), &WorldPartitionRegistry::set_build_hash);
	ClassDB::bind_method(D_METHOD("get_build_hash"), &WorldPartitionRegistry::get_build_hash);

	// After both binds, or ClassDB drops the property.
	ADD_PROPERTY(PropertyInfo(Variant::INT, "schema_version", PROPERTY_HINT_RANGE, "0,1000000,1,or_greater"), "set_schema_version", "get_schema_version");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "bootstrap_scene_path"), "set_bootstrap_scene_path", "get_bootstrap_scene_path");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "cells", PROPERTY_HINT_ARRAY_TYPE, "WorldPartitionCellDesc"), "set_cells", "get_cells");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "layer_instances"), "set_layer_instances", "get_layer_instances");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "layer_hierarchy"), "set_layer_hierarchy", "get_layer_hierarchy");
	ADD_PROPERTY(PropertyInfo(Variant::DICTIONARY, "layer_filters"), "set_layer_filters", "get_layer_filters");
	ADD_PROPERTY(PropertyInfo(Variant::AABB, "world_aabb"), "set_world_aabb", "get_world_aabb");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "build_hash"), "set_build_hash", "get_build_hash");
}

// Schema 1 since Phase 1; Phase 2/3 added optional fields only
// (layer_hierarchy, layer_filters, CellDesc HLOD fields), so old
// registries still load. Bump only when a field's meaning changes.
int WorldPartitionRegistry::get_current_schema_version() {
	return 1;
}

void WorldPartitionRegistry::set_schema_version(int p_schema_version) {
	if (p_schema_version < 0) {
		UtilityFunctions::push_error("WorldPartitionRegistry: schema_version must be >= 0, keeping the old value.");
		return;
	}
	schema_version = p_schema_version;
}

int WorldPartitionRegistry::get_schema_version() const {
	return schema_version;
}

void WorldPartitionRegistry::set_bootstrap_scene_path(const String &p_bootstrap_scene_path) {
	bootstrap_scene_path = p_bootstrap_scene_path;
}

String WorldPartitionRegistry::get_bootstrap_scene_path() const {
	return bootstrap_scene_path;
}

void WorldPartitionRegistry::set_cells(const TypedArray<WorldPartitionCellDesc> &p_cells) {
	for (int i = 0; i < p_cells.size(); i++) {
		Ref<WorldPartitionCellDesc> cell = p_cells[i];
		if (!cell.is_valid()) {
			UtilityFunctions::push_error("WorldPartitionRegistry: cells must not contain null entries, keeping the old value.");
			return;
		}
	}
	cells = p_cells;
}

TypedArray<WorldPartitionCellDesc> WorldPartitionRegistry::get_cells() const {
	return cells;
}

void WorldPartitionRegistry::set_layer_instances(const Dictionary &p_layer_instances) {
	const Array keys = p_layer_instances.keys();
	for (int64_t i = 0; i < keys.size(); i++) {
		const Variant key = keys[i];
		bool key_ok = false;
		if (key.get_type() == Variant::STRING_NAME) {
			key_ok = !StringName(key).is_empty();
		} else if (key.get_type() == Variant::STRING) {
			key_ok = !String(key).is_empty();
		}
		const Variant value = p_layer_instances[key];
		const int64_t state = value.get_type() == Variant::INT ? int64_t(value) : -1;
		if (!key_ok || state < 0 || state > 2) {
			UtilityFunctions::push_error("WorldPartitionRegistry: layer_instances must map layer ids to states 0 (Unloaded), 1 (Loaded) or 2 (Activated), keeping the old value.");
			return;
		}
	}
	layer_instances = p_layer_instances;
}

Dictionary WorldPartitionRegistry::get_layer_instances() const {
	return layer_instances;
}

void WorldPartitionRegistry::set_layer_hierarchy(const Dictionary &p_hierarchy) {
	const Array keys = p_hierarchy.keys();
	for (int64_t i = 0; i < keys.size(); i++) {
		const Variant key = keys[i];
		const Variant value = p_hierarchy[key];
		const bool key_ok = key.get_type() == Variant::STRING_NAME ? !StringName(key).is_empty() : (key.get_type() == Variant::STRING ? !String(key).is_empty() : false);
		const bool value_ok = value.get_type() == Variant::STRING_NAME ? !StringName(value).is_empty() : (value.get_type() == Variant::STRING ? !String(value).is_empty() : false);
		if (!key_ok || !value_ok || String(key) == String(value)) {
			UtilityFunctions::push_error("WorldPartitionRegistry: layer_hierarchy must map each layer id to a different non-empty parent layer id, keeping the old value.");
			return;
		}
	}
	layer_hierarchy = p_hierarchy;
}

Dictionary WorldPartitionRegistry::get_layer_hierarchy() const {
	return layer_hierarchy;
}

void WorldPartitionRegistry::set_layer_filters(const Dictionary &p_filters) {
	const Array keys = p_filters.keys();
	for (int64_t i = 0; i < keys.size(); i++) {
		const Variant key = keys[i];
		const Variant value = p_filters[key];
		const bool key_ok = key.get_type() == Variant::STRING_NAME ? !StringName(key).is_empty() : (key.get_type() == Variant::STRING ? !String(key).is_empty() : false);
		const int64_t filter = value.get_type() == Variant::INT ? int64_t(value) : -1;
		if (!key_ok || filter < 0 || filter > 2) {
			UtilityFunctions::push_error("WorldPartitionRegistry: layer_filters must map layer ids to filters 0 (Both), 1 (ClientOnly) or 2 (ServerOnly), keeping the old value.");
			return;
		}
	}
	layer_filters = p_filters;
}

Dictionary WorldPartitionRegistry::get_layer_filters() const {
	return layer_filters;
}

void WorldPartitionRegistry::set_world_aabb(const AABB &p_world_aabb) {
	world_aabb = p_world_aabb;
}

AABB WorldPartitionRegistry::get_world_aabb() const {
	return world_aabb;
}

void WorldPartitionRegistry::set_build_hash(const String &p_build_hash) {
	build_hash = p_build_hash;
}

String WorldPartitionRegistry::get_build_hash() const {
	return build_hash;
}

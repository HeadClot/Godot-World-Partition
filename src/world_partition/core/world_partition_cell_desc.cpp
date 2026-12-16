#include "world_partition/core/world_partition_cell_desc.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

// Binding pattern used across the resource classes in this file:
// bind every accessor first, then ADD_PROPERTY (order matters or
// ClassDB silently drops the property). Validated setters refuse
// bad values with one exact error and keep the old value; inspector
// hints never offer what setters refuse (AGENTS.md 5.2/5.3).
void WorldPartitionCellDesc::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_key", "key"), &WorldPartitionCellDesc::set_key);
	ClassDB::bind_method(D_METHOD("get_key"), &WorldPartitionCellDesc::get_key);
	ClassDB::bind_method(D_METHOD("set_partition", "partition"), &WorldPartitionCellDesc::set_partition);
	ClassDB::bind_method(D_METHOD("get_partition"), &WorldPartitionCellDesc::get_partition);
	ClassDB::bind_method(D_METHOD("set_level", "level"), &WorldPartitionCellDesc::set_level);
	ClassDB::bind_method(D_METHOD("get_level"), &WorldPartitionCellDesc::get_level);
	ClassDB::bind_method(D_METHOD("set_coord", "coord"), &WorldPartitionCellDesc::set_coord);
	ClassDB::bind_method(D_METHOD("get_coord"), &WorldPartitionCellDesc::get_coord);
	ClassDB::bind_method(D_METHOD("set_aabb", "aabb"), &WorldPartitionCellDesc::set_aabb);
	ClassDB::bind_method(D_METHOD("get_aabb"), &WorldPartitionCellDesc::get_aabb);
	ClassDB::bind_method(D_METHOD("set_scene_path", "scene_path"), &WorldPartitionCellDesc::set_scene_path);
	ClassDB::bind_method(D_METHOD("get_scene_path"), &WorldPartitionCellDesc::get_scene_path);
	ClassDB::bind_method(D_METHOD("set_hlod_scene_paths", "hlod_scene_paths"), &WorldPartitionCellDesc::set_hlod_scene_paths);
	ClassDB::bind_method(D_METHOD("get_hlod_scene_paths"), &WorldPartitionCellDesc::get_hlod_scene_paths);
	ClassDB::bind_method(D_METHOD("set_layer_ids", "layer_ids"), &WorldPartitionCellDesc::set_layer_ids);
	ClassDB::bind_method(D_METHOD("get_layer_ids"), &WorldPartitionCellDesc::get_layer_ids);
	ClassDB::bind_method(D_METHOD("set_actor_guids", "actor_guids"), &WorldPartitionCellDesc::set_actor_guids);
	ClassDB::bind_method(D_METHOD("get_actor_guids"), &WorldPartitionCellDesc::get_actor_guids);
	ClassDB::bind_method(D_METHOD("set_est_cost", "est_cost"), &WorldPartitionCellDesc::set_est_cost);
	ClassDB::bind_method(D_METHOD("get_est_cost"), &WorldPartitionCellDesc::get_est_cost);
	ClassDB::bind_method(D_METHOD("set_content_hash", "content_hash"), &WorldPartitionCellDesc::set_content_hash);
	ClassDB::bind_method(D_METHOD("get_content_hash"), &WorldPartitionCellDesc::get_content_hash);
	ClassDB::bind_method(D_METHOD("set_is_hlod", "is_hlod"), &WorldPartitionCellDesc::set_is_hlod);
	ClassDB::bind_method(D_METHOD("get_is_hlod"), &WorldPartitionCellDesc::get_is_hlod);
	ClassDB::bind_method(D_METHOD("set_hlod_setup_index", "hlod_setup_index"), &WorldPartitionCellDesc::set_hlod_setup_index);
	ClassDB::bind_method(D_METHOD("get_hlod_setup_index"), &WorldPartitionCellDesc::get_hlod_setup_index);
	ClassDB::bind_method(D_METHOD("set_loading_range", "loading_range"), &WorldPartitionCellDesc::set_loading_range);
	ClassDB::bind_method(D_METHOD("get_loading_range"), &WorldPartitionCellDesc::get_loading_range);

	// After both binds, or ClassDB drops the property.
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "key"), "set_key", "get_key");
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "partition"), "set_partition", "get_partition");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "level", PROPERTY_HINT_RANGE, "0,30,1,or_greater"), "set_level", "get_level");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3I, "coord"), "set_coord", "get_coord");
	ADD_PROPERTY(PropertyInfo(Variant::AABB, "aabb"), "set_aabb", "get_aabb");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "scene_path"), "set_scene_path", "get_scene_path");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "hlod_scene_paths"), "set_hlod_scene_paths", "get_hlod_scene_paths");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "layer_ids"), "set_layer_ids", "get_layer_ids");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "actor_guids"), "set_actor_guids", "get_actor_guids");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "est_cost", PROPERTY_HINT_RANGE, "0,1000000,0.5,or_greater"), "set_est_cost", "get_est_cost");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "content_hash"), "set_content_hash", "get_content_hash");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "is_hlod"), "set_is_hlod", "get_is_hlod");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "hlod_setup_index", PROPERTY_HINT_RANGE, "0,30,1,or_greater"), "set_hlod_setup_index", "get_hlod_setup_index");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "loading_range", PROPERTY_HINT_RANGE, "0,100000,0.5,or_greater"), "set_loading_range", "get_loading_range");
}

void WorldPartitionCellDesc::set_key(const StringName &p_key) {
	key = p_key;
}

StringName WorldPartitionCellDesc::get_key() const {
	return key;
}

void WorldPartitionCellDesc::set_partition(const StringName &p_partition) {
	partition = p_partition;
}

StringName WorldPartitionCellDesc::get_partition() const {
	return partition;
}

void WorldPartitionCellDesc::set_level(int p_level) {
	if (p_level < 0) {
		UtilityFunctions::push_error("WorldPartitionCellDesc: level must be >= 0, keeping the old value.");
		return;
	}
	level = p_level;
}

int WorldPartitionCellDesc::get_level() const {
	return level;
}

void WorldPartitionCellDesc::set_coord(const Vector3i &p_coord) {
	coord = p_coord;
}

Vector3i WorldPartitionCellDesc::get_coord() const {
	return coord;
}

void WorldPartitionCellDesc::set_aabb(const AABB &p_aabb) {
	aabb = p_aabb;
}

AABB WorldPartitionCellDesc::get_aabb() const {
	return aabb;
}

void WorldPartitionCellDesc::set_scene_path(const String &p_scene_path) {
	scene_path = p_scene_path;
}

String WorldPartitionCellDesc::get_scene_path() const {
	return scene_path;
}

void WorldPartitionCellDesc::set_hlod_scene_paths(const PackedStringArray &p_hlod_scene_paths) {
	hlod_scene_paths = p_hlod_scene_paths;
}

PackedStringArray WorldPartitionCellDesc::get_hlod_scene_paths() const {
	return hlod_scene_paths;
}

void WorldPartitionCellDesc::set_layer_ids(const PackedStringArray &p_layer_ids) {
	layer_ids = p_layer_ids;
}

PackedStringArray WorldPartitionCellDesc::get_layer_ids() const {
	return layer_ids;
}

void WorldPartitionCellDesc::set_actor_guids(const PackedStringArray &p_actor_guids) {
	actor_guids = p_actor_guids;
}

PackedStringArray WorldPartitionCellDesc::get_actor_guids() const {
	return actor_guids;
}

void WorldPartitionCellDesc::set_est_cost(double p_est_cost) {
	if (!Math::is_finite(p_est_cost) || p_est_cost < 0.0) {
		UtilityFunctions::push_error("WorldPartitionCellDesc: est_cost must be a finite number >= 0, keeping the old value.");
		return;
	}
	est_cost = p_est_cost;
}

double WorldPartitionCellDesc::get_est_cost() const {
	return est_cost;
}

void WorldPartitionCellDesc::set_content_hash(const String &p_content_hash) {
	content_hash = p_content_hash;
}

String WorldPartitionCellDesc::get_content_hash() const {
	return content_hash;
}

void WorldPartitionCellDesc::set_is_hlod(bool p_is_hlod) {
	is_hlod = p_is_hlod;
}

bool WorldPartitionCellDesc::get_is_hlod() const {
	return is_hlod;
}

void WorldPartitionCellDesc::set_hlod_setup_index(int p_index) {
	if (p_index < 0) {
		UtilityFunctions::push_error("WorldPartitionCellDesc: hlod_setup_index must be >= 0, keeping the old value.");
		return;
	}
	hlod_setup_index = p_index;
}

int WorldPartitionCellDesc::get_hlod_setup_index() const {
	return hlod_setup_index;
}

void WorldPartitionCellDesc::set_loading_range(double p_loading_range) {
	if (!Math::is_finite(p_loading_range) || p_loading_range < 0.0) {
		UtilityFunctions::push_error("WorldPartitionCellDesc: loading_range must be a finite number >= 0, keeping the old value.");
		return;
	}
	loading_range = p_loading_range;
}

double WorldPartitionCellDesc::get_loading_range() const {
	return loading_range;
}

#include "world_partition/core/world_partition_bookmark.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

// Binding pattern used across the resource classes in this file:
// bind every accessor first, then ADD_PROPERTY (order matters or
// ClassDB silently drops the property). Validated setters refuse
// bad values with one exact error and keep the old value; inspector
// hints never offer what setters refuse (AGENTS.md 5.2/5.3).
void WorldPartitionBookmark::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_region_rect", "region_rect"), &WorldPartitionBookmark::set_region_rect);
	ClassDB::bind_method(D_METHOD("get_region_rect"), &WorldPartitionBookmark::get_region_rect);
	ClassDB::bind_method(D_METHOD("set_camera_transform", "camera_transform"), &WorldPartitionBookmark::set_camera_transform);
	ClassDB::bind_method(D_METHOD("get_camera_transform"), &WorldPartitionBookmark::get_camera_transform);
	ClassDB::bind_method(D_METHOD("set_enabled_hlod_levels", "enabled_hlod_levels"), &WorldPartitionBookmark::set_enabled_hlod_levels);
	ClassDB::bind_method(D_METHOD("get_enabled_hlod_levels"), &WorldPartitionBookmark::get_enabled_hlod_levels);

	ADD_PROPERTY(PropertyInfo(Variant::RECT2, "region_rect"), "set_region_rect", "get_region_rect");
	ADD_PROPERTY(PropertyInfo(Variant::TRANSFORM3D, "camera_transform"), "set_camera_transform", "get_camera_transform");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_INT32_ARRAY, "enabled_hlod_levels"), "set_enabled_hlod_levels", "get_enabled_hlod_levels");
}

void WorldPartitionBookmark::set_region_rect(const Rect2 &p_rect) {
	if (!Math::is_finite(static_cast<double>(p_rect.position.x)) || !Math::is_finite(static_cast<double>(p_rect.position.y)) || !Math::is_finite(static_cast<double>(p_rect.size.x)) || !Math::is_finite(static_cast<double>(p_rect.size.y))) {
		UtilityFunctions::push_error("WorldPartitionBookmark: region_rect components must be finite, keeping the old value.");
		return;
	}
	region_rect = p_rect;
}

Rect2 WorldPartitionBookmark::get_region_rect() const {
	return region_rect;
}

void WorldPartitionBookmark::set_camera_transform(const Transform3D &p_transform) {
	camera_transform = p_transform;
}

Transform3D WorldPartitionBookmark::get_camera_transform() const {
	return camera_transform;
}

void WorldPartitionBookmark::set_enabled_hlod_levels(const PackedInt32Array &p_levels) {
	for (int i = 0; i < p_levels.size(); i++) {
		if (p_levels[i] < 0) {
			UtilityFunctions::push_error("WorldPartitionBookmark: enabled_hlod_levels must not contain negative levels, keeping the old value.");
			return;
		}
	}
	enabled_hlod_levels = p_levels;
}

PackedInt32Array WorldPartitionBookmark::get_enabled_hlod_levels() const {
	return enabled_hlod_levels;
}

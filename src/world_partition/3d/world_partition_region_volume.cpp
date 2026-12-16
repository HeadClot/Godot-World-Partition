#include "world_partition/3d/world_partition_region_volume.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

// Binding pattern used across the resource classes in this file:
// bind every accessor first, then ADD_PROPERTY (order matters or
// ClassDB silently drops the property). Validated setters refuse
// bad values with one exact error and keep the old value; inspector
// hints never offer what setters refuse (AGENTS.md 5.2/5.3).
void WorldPartitionRegionVolume::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_region_name", "region_name"), &WorldPartitionRegionVolume::set_region_name);
	ClassDB::bind_method(D_METHOD("get_region_name"), &WorldPartitionRegionVolume::get_region_name);
	ClassDB::bind_method(D_METHOD("set_size", "size"), &WorldPartitionRegionVolume::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &WorldPartitionRegionVolume::get_size);

	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "region_name"), "set_region_name", "get_region_name");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "size"), "set_size", "get_size");
}

void WorldPartitionRegionVolume::set_region_name(const StringName &p_name) {
	region_name = p_name;
}

StringName WorldPartitionRegionVolume::get_region_name() const {
	return region_name;
}

void WorldPartitionRegionVolume::set_size(const Vector3 &p_size) {
	if (!Math::is_finite(static_cast<double>(p_size.x)) || !Math::is_finite(static_cast<double>(p_size.y)) || !Math::is_finite(static_cast<double>(p_size.z)) || p_size.x <= 0.0 || p_size.y <= 0.0 || p_size.z <= 0.0) {
		UtilityFunctions::push_error("WorldPartitionRegionVolume: size components must be finite and > 0, keeping the old value.");
		return;
	}
	size = p_size;
}

Vector3 WorldPartitionRegionVolume::get_size() const {
	return size;
}

#include "world_partition/core/world_partition_partition.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

// Binding pattern used across the resource classes in this file:
// bind every accessor first, then ADD_PROPERTY (order matters or
// ClassDB silently drops the property). Validated setters refuse
// bad values with one exact error and keep the old value; inspector
// hints never offer what setters refuse (AGENTS.md 5.2/5.3).
void WorldPartitionPartition::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_partition_name", "name"), &WorldPartitionPartition::set_partition_name);
	ClassDB::bind_method(D_METHOD("get_partition_name"), &WorldPartitionPartition::get_partition_name);
	ClassDB::bind_method(D_METHOD("set_dimension", "dimension"), &WorldPartitionPartition::set_dimension);
	ClassDB::bind_method(D_METHOD("get_dimension"), &WorldPartitionPartition::get_dimension);
	ClassDB::bind_method(D_METHOD("set_cell_size", "cell_size"), &WorldPartitionPartition::set_cell_size);
	ClassDB::bind_method(D_METHOD("get_cell_size"), &WorldPartitionPartition::get_cell_size);
	ClassDB::bind_method(D_METHOD("set_loading_range", "loading_range"), &WorldPartitionPartition::set_loading_range);
	ClassDB::bind_method(D_METHOD("get_loading_range"), &WorldPartitionPartition::get_loading_range);
	ClassDB::bind_method(D_METHOD("set_is_2d", "is_2d"), &WorldPartitionPartition::set_is_2d);
	ClassDB::bind_method(D_METHOD("get_is_2d"), &WorldPartitionPartition::get_is_2d);
	ClassDB::bind_method(D_METHOD("set_origin", "origin"), &WorldPartitionPartition::set_origin);
	ClassDB::bind_method(D_METHOD("get_origin"), &WorldPartitionPartition::get_origin);
	ClassDB::bind_method(D_METHOD("set_bounds_method", "bounds_method"), &WorldPartitionPartition::set_bounds_method);
	ClassDB::bind_method(D_METHOD("get_bounds_method"), &WorldPartitionPartition::get_bounds_method);
	ClassDB::bind_method(D_METHOD("set_block_on_slow_streaming", "block_on_slow_streaming"), &WorldPartitionPartition::set_block_on_slow_streaming);
	ClassDB::bind_method(D_METHOD("get_block_on_slow_streaming"), &WorldPartitionPartition::get_block_on_slow_streaming);
	ClassDB::bind_method(D_METHOD("set_client_only_visible", "client_only_visible"), &WorldPartitionPartition::set_client_only_visible);
	ClassDB::bind_method(D_METHOD("get_client_only_visible"), &WorldPartitionPartition::get_client_only_visible);
	ClassDB::bind_method(D_METHOD("set_priority", "priority"), &WorldPartitionPartition::set_priority);
	ClassDB::bind_method(D_METHOD("get_priority"), &WorldPartitionPartition::get_priority);
	ClassDB::bind_method(D_METHOD("set_hlod_setups", "hlod_setups"), &WorldPartitionPartition::set_hlod_setups);
	ClassDB::bind_method(D_METHOD("get_hlod_setups"), &WorldPartitionPartition::get_hlod_setups);
	ClassDB::bind_method(D_METHOD("set_debug_color", "debug_color"), &WorldPartitionPartition::set_debug_color);
	ClassDB::bind_method(D_METHOD("get_debug_color"), &WorldPartitionPartition::get_debug_color);
	ClassDB::bind_method(D_METHOD("cell_coord_for_position", "position", "level"), &WorldPartitionPartition::cell_coord_for_position);
	ClassDB::bind_method(D_METHOD("cell_bounds", "coord", "level"), &WorldPartitionPartition::cell_bounds);

	// After both binds, or ClassDB drops the property. The hints never offer
	// what the setters refuse.
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "name"), "set_partition_name", "get_partition_name");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "dimension", PROPERTY_HINT_ENUM, "3D,2D"), "set_dimension", "get_dimension");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cell_size", PROPERTY_HINT_RANGE, "1,8192,0.5,or_greater"), "set_cell_size", "get_cell_size");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "loading_range", PROPERTY_HINT_RANGE, "1,16384,0.5,or_greater"), "set_loading_range", "get_loading_range");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "is_2d"), "set_is_2d", "get_is_2d");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "origin"), "set_origin", "get_origin");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "bounds_method", PROPERTY_HINT_ENUM, "Use Content,Use Cell,Use Intersection"), "set_bounds_method", "get_bounds_method");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "block_on_slow_streaming"), "set_block_on_slow_streaming", "get_block_on_slow_streaming");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "client_only_visible"), "set_client_only_visible", "get_client_only_visible");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "priority"), "set_priority", "get_priority");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "hlod_setups", PROPERTY_HINT_ARRAY_TYPE, "WorldPartitionHLODSetup"), "set_hlod_setups", "get_hlod_setups");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "debug_color"), "set_debug_color", "get_debug_color");

	BIND_ENUM_CONSTANT(DIM_3D);
	BIND_ENUM_CONSTANT(DIM_2D);
	BIND_ENUM_CONSTANT(USE_CONTENT);
	BIND_ENUM_CONSTANT(USE_CELL);
	BIND_ENUM_CONSTANT(USE_INTERSECTION);
}

VARIANT_ENUM_CAST(WorldPartitionPartition::DimensionKind);
VARIANT_ENUM_CAST(WorldPartitionPartition::BoundsMethod);

void WorldPartitionPartition::set_partition_name(const StringName &p_name) {
	if (p_name.is_empty()) {
		UtilityFunctions::push_error("WorldPartitionPartition: name must not be empty, keeping the old value.");
		return;
	}
	name = p_name;
}

StringName WorldPartitionPartition::get_partition_name() const {
	return name;
}

void WorldPartitionPartition::set_dimension(int p_dimension) {
	if (p_dimension != DIM_3D && p_dimension != DIM_2D) {
		UtilityFunctions::push_error("WorldPartitionPartition: dimension must be 0 (3D) or 1 (2D), keeping the old value.");
		return;
	}
	dimension = static_cast<DimensionKind>(p_dimension);
}

int WorldPartitionPartition::get_dimension() const {
	return static_cast<int>(dimension);
}

void WorldPartitionPartition::set_cell_size(double p_cell_size) {
	if (!Math::is_finite(p_cell_size) || p_cell_size <= 0.0) {
		UtilityFunctions::push_error("WorldPartitionPartition: cell_size must be a finite number > 0, keeping the old value.");
		return;
	}
	cell_size = p_cell_size;
}

double WorldPartitionPartition::get_cell_size() const {
	return cell_size;
}

void WorldPartitionPartition::set_loading_range(double p_loading_range) {
	if (!Math::is_finite(p_loading_range) || p_loading_range <= 0.0) {
		UtilityFunctions::push_error("WorldPartitionPartition: loading_range must be a finite number > 0, keeping the old value.");
		return;
	}
	loading_range = p_loading_range;
}

double WorldPartitionPartition::get_loading_range() const {
	return loading_range;
}

void WorldPartitionPartition::set_is_2d(bool p_is_2d) {
	is_2d = p_is_2d;
}

bool WorldPartitionPartition::get_is_2d() const {
	return is_2d;
}

void WorldPartitionPartition::set_origin(const Vector3 &p_origin) {
	origin = p_origin;
}

Vector3 WorldPartitionPartition::get_origin() const {
	return origin;
}

void WorldPartitionPartition::set_bounds_method(int p_bounds_method) {
	if (p_bounds_method != USE_CONTENT && p_bounds_method != USE_CELL && p_bounds_method != USE_INTERSECTION) {
		UtilityFunctions::push_error("WorldPartitionPartition: bounds_method must be 0 (Use Content), 1 (Use Cell) or 2 (Use Intersection), keeping the old value.");
		return;
	}
	bounds_method = static_cast<BoundsMethod>(p_bounds_method);
}

int WorldPartitionPartition::get_bounds_method() const {
	return static_cast<int>(bounds_method);
}

void WorldPartitionPartition::set_block_on_slow_streaming(bool p_block_on_slow_streaming) {
	block_on_slow_streaming = p_block_on_slow_streaming;
}

bool WorldPartitionPartition::get_block_on_slow_streaming() const {
	return block_on_slow_streaming;
}

void WorldPartitionPartition::set_client_only_visible(bool p_client_only_visible) {
	client_only_visible = p_client_only_visible;
}

bool WorldPartitionPartition::get_client_only_visible() const {
	return client_only_visible;
}

void WorldPartitionPartition::set_priority(int p_priority) {
	priority = p_priority;
}

int WorldPartitionPartition::get_priority() const {
	return priority;
}

void WorldPartitionPartition::set_hlod_setups(const TypedArray<WorldPartitionHLODSetup> &p_hlod_setups) {
	for (int i = 0; i < p_hlod_setups.size(); i++) {
		Ref<WorldPartitionHLODSetup> setup = p_hlod_setups[i];
		if (!setup.is_valid()) {
			UtilityFunctions::push_error("WorldPartitionPartition: hlod_setups must not contain null entries, keeping the old value.");
			return;
		}
	}
	hlod_setups = p_hlod_setups;
}

TypedArray<WorldPartitionHLODSetup> WorldPartitionPartition::get_hlod_setups() const {
	return hlod_setups;
}

void WorldPartitionPartition::set_debug_color(const Color &p_debug_color) {
	debug_color = p_debug_color;
}

Color WorldPartitionPartition::get_debug_color() const {
	return debug_color;
}

bool WorldPartitionPartition::grid_cell_size(int p_level, double &r_size) const {
	if (p_level < 0 || p_level > 30) {
		UtilityFunctions::push_error("WorldPartitionPartition: level must be between 0 and 30.");
		return false;
	}
	r_size = cell_size;
	for (int i = 0; i < p_level; i++) {
		r_size *= 2.0;
	}
	return true;
}

// Grid math (T1.2): level L cells are cell_size * 2^L; coords are
// floor((pos-origin)/size) per plane axis. This is the single
// source of truth the builder assignment and scheduler reuse.
Vector3i WorldPartitionPartition::cell_coord_for_position(const Vector3 &p_position, int p_level) const {
	double size = 0.0;
	if (!grid_cell_size(p_level, size)) {
		return Vector3i(0, 0, 0);
	}
	const double s = size;
	if (dimension == DIM_2D) {
		return Vector3i(
				static_cast<int>(Math::floor((p_position.x - origin.x) / s)),
				static_cast<int>(Math::floor((p_position.y - origin.y) / s)),
				0);
	}
	if (is_2d) {
		return Vector3i(
				static_cast<int>(Math::floor((p_position.x - origin.x) / s)),
				0,
				static_cast<int>(Math::floor((p_position.z - origin.z) / s)));
	}
	return Vector3i(
			static_cast<int>(Math::floor((p_position.x - origin.x) / s)),
			static_cast<int>(Math::floor((p_position.y - origin.y) / s)),
			static_cast<int>(Math::floor((p_position.z - origin.z) / s)));
}

AABB WorldPartitionPartition::cell_bounds(const Vector3i &p_coord, int p_level) const {
	double size = 0.0;
	if (!grid_cell_size(p_level, size)) {
		return AABB();
	}
	const real_t s = static_cast<real_t>(size);
	if (dimension == DIM_2D) {
		return AABB(
				Vector3(origin.x + static_cast<real_t>(p_coord.x) * s, origin.y + static_cast<real_t>(p_coord.y) * s, origin.z),
				Vector3(s, s, 0.0));
	}
	if (is_2d) {
		return AABB(
				Vector3(origin.x + static_cast<real_t>(p_coord.x) * s, origin.y - TWO_D_WORLD_HEIGHT * 0.5, origin.z + static_cast<real_t>(p_coord.z) * s),
				Vector3(s, TWO_D_WORLD_HEIGHT, s));
	}
	return AABB(
			Vector3(origin.x + static_cast<real_t>(p_coord.x) * s, origin.y + static_cast<real_t>(p_coord.y) * s, origin.z + static_cast<real_t>(p_coord.z) * s),
			Vector3(s, s, s));
}

#include "world_partition/2d/world_partition_region_volume2d.hpp"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

// Binding pattern used across the resource classes in this file:
// bind every accessor first, then ADD_PROPERTY (order matters or
// ClassDB silently drops the property). Validated setters refuse
// bad values with one exact error and keep the old value; inspector
// hints never offer what setters refuse (AGENTS.md 5.2/5.3).
void WorldPartitionRegionVolume2D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_region_name", "region_name"), &WorldPartitionRegionVolume2D::set_region_name);
	ClassDB::bind_method(D_METHOD("get_region_name"), &WorldPartitionRegionVolume2D::get_region_name);
	ClassDB::bind_method(D_METHOD("set_size", "size"), &WorldPartitionRegionVolume2D::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &WorldPartitionRegionVolume2D::get_size);

	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "region_name"), "set_region_name", "get_region_name");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR2, "size"), "set_size", "get_size");
}

void WorldPartitionRegionVolume2D::set_region_name(const StringName &p_name) {
	region_name = p_name;
}

StringName WorldPartitionRegionVolume2D::get_region_name() const {
	return region_name;
}

void WorldPartitionRegionVolume2D::set_size(const Vector2 &p_size) {
	if (!Math::is_finite(static_cast<double>(p_size.x)) || !Math::is_finite(static_cast<double>(p_size.y)) || p_size.x <= 0.0 || p_size.y <= 0.0) {
		UtilityFunctions::push_error("WorldPartitionRegionVolume2D: size components must be finite and > 0, keeping the old value.");
		return;
	}
	size = p_size;
	queue_redraw();
}

Vector2 WorldPartitionRegionVolume2D::get_size() const {
	return size;
}

// Editor-only visualisation: translucent rect + outline, drawn
// only when the editor hint is on (never in shipped games).
void WorldPartitionRegionVolume2D::_draw() {
	if (!Engine::get_singleton()->is_editor_hint()) {
		return;
	}
	const Rect2 rect(-size * 0.5, size);
	draw_rect(rect, Color(0.25, 0.75, 1.0, 0.25), true);
	draw_rect(rect, Color(0.25, 0.75, 1.0, 0.9), false, 2.0);
}

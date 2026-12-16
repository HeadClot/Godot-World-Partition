#pragma once

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/transform3d.hpp>

using namespace godot;

// An editor bookmark (spec: 06 section 6.5): a named region rect plus
// the editor camera that framed it and the HLOD levels enabled at
// capture time. Editor-only bookkeeping resources, saved as .tres by
// the region dock; never loaded by shipped games.
class WorldPartitionBookmark : public Resource {
	GDCLASS(WorldPartitionBookmark, Resource)

protected:
	static void _bind_methods();

public:
	void set_region_rect(const Rect2 &p_rect);
	Rect2 get_region_rect() const;

	void set_camera_transform(const Transform3D &p_transform);
	Transform3D get_camera_transform() const;

	void set_enabled_hlod_levels(const PackedInt32Array &p_levels);
	PackedInt32Array get_enabled_hlod_levels() const;

private:
	Rect2 region_rect;
	Transform3D camera_transform;
	PackedInt32Array enabled_hlod_levels;
};

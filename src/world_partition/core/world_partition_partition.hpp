#pragma once

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>

#include "world_partition/core/world_partition_hlod_setup.hpp"

using namespace godot;

// One runtime partition: a loose hierarchical grid over the world (spec:
// 06-api-reference.md section 6.5). Level 0 cells are cell_size across;
// each level above doubles it. In 3D with is_2d, cells span the full world
// height at their XZ column; in 2D (DIM_2D) the grid lives in XY and
// cell_size/loading_range are in world units (pixels).
class WorldPartitionPartition : public Resource {
	GDCLASS(WorldPartitionPartition, Resource)

public:
	enum DimensionKind : int {
		DIM_3D = 0,
		DIM_2D = 1,
	};

	enum BoundsMethod : int {
		USE_CONTENT = 0,
		USE_CELL = 1,
		USE_INTERSECTION = 2,
	};

protected:
	static void _bind_methods();

public:
	// Accessors are not set_name/get_name: Resource already binds those
	// (String, for resource_name), and a same-named bind is silently
	// dispatched to the base class instead (probed 2026-12-15).
	void set_partition_name(const StringName &p_name);
	StringName get_partition_name() const;

	void set_dimension(int p_dimension);
	int get_dimension() const;

	// Validated setters refuse with one error and keep the old value;
	// is_2d, origin, the flags, priority and debug_color accept anything.
	void set_cell_size(double p_cell_size);
	double get_cell_size() const;

	void set_loading_range(double p_loading_range);
	double get_loading_range() const;

	void set_is_2d(bool p_is_2d);
	bool get_is_2d() const;

	void set_origin(const Vector3 &p_origin);
	Vector3 get_origin() const;

	void set_bounds_method(int p_bounds_method);
	int get_bounds_method() const;

	void set_block_on_slow_streaming(bool p_block_on_slow_streaming);
	bool get_block_on_slow_streaming() const;

	void set_client_only_visible(bool p_client_only_visible);
	bool get_client_only_visible() const;

	void set_priority(int p_priority);
	int get_priority() const;

	void set_hlod_setups(const TypedArray<WorldPartitionHLODSetup> &p_hlod_setups);
	TypedArray<WorldPartitionHLODSetup> get_hlod_setups() const;

	void set_debug_color(const Color &p_debug_color);
	Color get_debug_color() const;

	// Grid queries (level 0 is cell_size; each level doubles it). An
	// out-of-range level pushes one error and returns a zero/empty result.
	Vector3i cell_coord_for_position(const Vector3 &p_position, int p_level) const;
	AABB cell_bounds(const Vector3i &p_coord, int p_level) const;

private:
	bool grid_cell_size(int p_level, double &r_size) const;

	// Height spanned by a 2D (is_2d) 3D cell, centred on the origin.
	static constexpr real_t TWO_D_WORLD_HEIGHT = 4000000.0;

	StringName name;
	DimensionKind dimension = DIM_3D;
	double cell_size = 128.0;
	double loading_range = 256.0;
	bool is_2d = true;
	Vector3 origin = Vector3(0.0, 0.0, 0.0);
	BoundsMethod bounds_method = USE_CONTENT;
	bool block_on_slow_streaming = false;
	bool client_only_visible = false;
	int priority = 0;
	TypedArray<WorldPartitionHLODSetup> hlod_setups;
	Color debug_color = Color(1.0, 1.0, 1.0);
};

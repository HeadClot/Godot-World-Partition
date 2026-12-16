#pragma once

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include "world_partition/core/world_partition_hlod_layer.hpp"

using namespace godot;

// One ordered HLOD level of a partition (spec: 06-api-reference.md
// section 6.5, 07-hlod-and-optimization.md section 7.2). Setups stream
// coarser grids as they go up the list: a zero cell-size or loading-range
// override derives from the level below (doubling, Unreal HashSet style).
class WorldPartitionHLODSetup : public Resource {
	GDCLASS(WorldPartitionHLODSetup, Resource)

protected:
	static void _bind_methods();

public:
	// name and the two overrides refuse invalid values with one error and
	// keep the old value; layers refuses null entries as a whole, so a
	// half-valid assignment never lands (AGENTS.md section 5.3).
	// Not set_name/get_name: Resource already binds those (String, for
	// resource_name), and a same-named bind is silently dispatched to the
	// base class instead (probed 2026-12-15; see ItemData.hpp).
	void set_setup_name(const StringName &p_name);
	StringName get_setup_name() const;

	void set_layers(const TypedArray<WorldPartitionHLODLayer> &p_layers);
	TypedArray<WorldPartitionHLODLayer> get_layers() const;

	void set_cell_size_override(double p_cell_size_override);
	double get_cell_size_override() const;

	void set_loading_range_override(double p_loading_range_override);
	double get_loading_range_override() const;

	void set_spatially_loaded(bool p_spatially_loaded);
	bool get_spatially_loaded() const;

private:
	StringName name;
	TypedArray<WorldPartitionHLODLayer> layers;
	double cell_size_override = 0.0;
	double loading_range_override = 0.0;
	bool spatially_loaded = true;
};

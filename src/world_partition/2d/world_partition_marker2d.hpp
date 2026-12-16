#pragma once

#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include "world_partition/core/world_partition_data_layer.hpp"
#include "world_partition/core/world_partition_hlod_layer.hpp"

using namespace godot;

// 2D twin of WorldPartitionMarker: wraps one Node2D subtree for the
// builder (spec: 10-2d-design-amendment.md section 10.3).
class WorldPartitionMarker2D : public Node2D {
	GDCLASS(WorldPartitionMarker2D, Node2D)

protected:
	static void _bind_methods();

public:
	void set_guid(const StringName &p_guid);
	StringName get_guid() const;

	void set_spatially_loaded(bool p_spatially_loaded);
	bool get_spatially_loaded() const;

	void set_partition_id(const StringName &p_partition_id);
	StringName get_partition_id() const;

	void set_data_layers(const TypedArray<WorldPartitionDataLayer> &p_data_layers);
	TypedArray<WorldPartitionDataLayer> get_data_layers() const;

	void set_hlod_layer(Ref<WorldPartitionHLODLayer> p_hlod_layer);
	Ref<WorldPartitionHLODLayer> get_hlod_layer() const;

	void set_include_in_hlod(bool p_include_in_hlod);
	bool get_include_in_hlod() const;

	void set_bounds_override(const Rect2 &p_bounds_override);
	Rect2 get_bounds_override() const;

	void set_is_main_world_only(bool p_is_main_world_only);
	bool get_is_main_world_only() const;

private:
	StringName guid;
	bool spatially_loaded = true;
	StringName partition_id = StringName("Main");
	TypedArray<WorldPartitionDataLayer> data_layers;
	Ref<WorldPartitionHLODLayer> hlod_layer;
	bool include_in_hlod = true;
	Rect2 bounds_override;
	bool is_main_world_only = false;
};

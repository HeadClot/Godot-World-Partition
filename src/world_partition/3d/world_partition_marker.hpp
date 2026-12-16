#pragma once

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include "world_partition/core/world_partition_data_layer.hpp"
#include "world_partition/core/world_partition_hlod_layer.hpp"

using namespace godot;

// Authoring-time wrapper for one partitioned subtree (spec:
// 06-api-reference.md section 6.4). The marker's first child subtree is
// the content the builder assigns to a cell; markers never nest and do
// not exist in generated cell scenes (the builder strips them).
class WorldPartitionMarker : public Node3D {
	GDCLASS(WorldPartitionMarker, Node3D)

protected:
	static void _bind_methods();

public:
	// data_layers refuses an array with a null entry as a whole; every
	// other setter accepts anything.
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

	void set_bounds_override(const AABB &p_bounds_override);
	AABB get_bounds_override() const;

	void set_is_main_world_only(bool p_is_main_world_only);
	bool get_is_main_world_only() const;

private:
	StringName guid;
	bool spatially_loaded = true;
	StringName partition_id = StringName("Main");
	TypedArray<WorldPartitionDataLayer> data_layers;
	Ref<WorldPartitionHLODLayer> hlod_layer;
	bool include_in_hlod = true;
	AABB bounds_override;
	bool is_main_world_only = false;
};

#pragma once

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include "world_partition/core/world_partition_cell_desc.hpp"

using namespace godot;

// The generated, builder-written index of one partitioned world (spec:
// 06-api-reference.md section 6.5): the bootstrap scene, every cell with
// the scene to load for it, per-world data-layer instance initial states,
// and the build hash the export check uses to detect a stale registry.
// Treat as read-only at runtime; the builder writes it.
class WorldPartitionRegistry : public Resource {
	GDCLASS(WorldPartitionRegistry, Resource)

protected:
	static void _bind_methods();

public:
	// The schema this build writes and reads. A world refuses to start on
	// any other schema_version instead of streaming garbage.
	static int get_current_schema_version();

	void set_schema_version(int p_schema_version);
	int get_schema_version() const;

	void set_bootstrap_scene_path(const String &p_bootstrap_scene_path);
	String get_bootstrap_scene_path() const;

	// cells refuses an array with a null entry as a whole.
	void set_cells(const TypedArray<WorldPartitionCellDesc> &p_cells);
	TypedArray<WorldPartitionCellDesc> get_cells() const;

	// layer_instances refuses the whole dictionary unless every key is a
	// non-empty layer id and every value a state (0, 1 or 2).
	void set_layer_instances(const Dictionary &p_layer_instances);
	Dictionary get_layer_instances() const;

	// Phase 2 (FR-18/FR-21): layer_id -> parent layer_id (hierarchy-min
	// effective states) and layer_id -> load filter (0 Both, 1
	// ClientOnly, 2 ServerOnly). Optional: registries without them
	// behave as flat layers, so schema_version stays 1.
	void set_layer_hierarchy(const Dictionary &p_hierarchy);
	Dictionary get_layer_hierarchy() const;

	void set_layer_filters(const Dictionary &p_filters);
	Dictionary get_layer_filters() const;

	void set_world_aabb(const AABB &p_world_aabb);
	AABB get_world_aabb() const;

	void set_build_hash(const String &p_build_hash);
	String get_build_hash() const;

private:
	int schema_version = 1;
	String bootstrap_scene_path;
	TypedArray<WorldPartitionCellDesc> cells;
	Dictionary layer_instances;
	Dictionary layer_hierarchy;
	Dictionary layer_filters;
	AABB world_aabb;
	String build_hash;
};

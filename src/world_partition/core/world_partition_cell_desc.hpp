#pragma once

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector3i.hpp>

using namespace godot;

// One cell's entry in a WorldPartitionRegistry (spec: 06-api-reference.md
// section 6.5). Written by the builder; treat as read-only at runtime —
// the setters exist for the builder and for tests. Only level and
// est_cost are validated; the builder owns the rest of the invariants
// (key matches partition/level/coord, scene_path exists).
class WorldPartitionCellDesc : public Resource {
	GDCLASS(WorldPartitionCellDesc, Resource)

protected:
	static void _bind_methods();

public:
	void set_key(const StringName &p_key);
	StringName get_key() const;

	void set_partition(const StringName &p_partition);
	StringName get_partition() const;

	void set_level(int p_level);
	int get_level() const;

	void set_coord(const Vector3i &p_coord);
	Vector3i get_coord() const;

	void set_aabb(const AABB &p_aabb);
	AABB get_aabb() const;

	void set_scene_path(const String &p_scene_path);
	String get_scene_path() const;

	void set_hlod_scene_paths(const PackedStringArray &p_hlod_scene_paths);
	PackedStringArray get_hlod_scene_paths() const;

	void set_layer_ids(const PackedStringArray &p_layer_ids);
	PackedStringArray get_layer_ids() const;

	void set_actor_guids(const PackedStringArray &p_actor_guids);
	PackedStringArray get_actor_guids() const;

	void set_est_cost(double p_est_cost);
	double get_est_cost() const;

	void set_content_hash(const String &p_content_hash);
	String get_content_hash() const;

	// Phase 3 HLOD cells: optional fields (schema_version stays 1).
	// Detail cells leave them at defaults (false / 0 / 0).
	void set_is_hlod(bool p_is_hlod);
	bool get_is_hlod() const;

	void set_hlod_setup_index(int p_index);
	int get_hlod_setup_index() const;

	void set_loading_range(double p_loading_range);
	double get_loading_range() const;

private:
	StringName key;
	StringName partition;
	int level = 0;
	Vector3i coord = Vector3i(0, 0, 0);
	AABB aabb;
	String scene_path;
	PackedStringArray hlod_scene_paths;
	PackedStringArray layer_ids;
	PackedStringArray actor_guids;
	double est_cost = 0.0;
	String content_hash;
	bool is_hlod = false;
	int hlod_setup_index = 0;
	double loading_range = 0.0;
};

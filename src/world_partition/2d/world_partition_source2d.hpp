#pragma once

#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/vector3.hpp>

using namespace godot;

// A streaming source in 2D (spec: 06 section 6.3): a sphere or box
// volume that wants cells loaded/activated around it. Registers itself
// with the nearest ancestor WorldPartitionWorld2D on entering the tree
// and unregisters on exit; the world samples it every poll interval.
class WorldPartitionSource2D : public Node2D {
	GDCLASS(WorldPartitionSource2D, Node2D)

public:
	enum SourceShape : int {
		SHAPE_SPHERE = 0,
		SHAPE_BOX = 1,
	};

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	void set_streaming_enabled(bool p_enabled);
	bool is_streaming_enabled() const;
	void set_enabled(bool p_enabled);
	bool get_enabled() const;

	void set_priority(int p_priority);
	int get_priority() const;

	// 1 = Loaded targets only, 2 = Activated targets (spec WPState).
	void set_target_state(int p_target_state);
	int get_target_state() const;

	void set_shape_kind(int p_shape_kind);
	int get_shape_kind() const;

	void set_radius(double p_radius);
	double get_radius() const;

	void set_box_size(const Vector3 &p_box_size);
	Vector3 get_box_size() const;

	void set_affected_partitions(const PackedStringArray &p_partitions);
	PackedStringArray get_affected_partitions() const;

	void set_include_mode(bool p_include_mode);
	bool get_include_mode() const;

	void set_follow_node_path(const NodePath &p_path);
	NodePath get_follow_node_path() const;

	void set_debug_color(const Color &p_color);
	Color get_debug_color() const;

	void set_block_on_slow_streaming(bool p_block);
	bool get_block_on_slow_streaming() const;

	bool is_streaming_completed();
	Vector3 get_source_position(); // XY plane, z = 0 (scheduler form)
	Vector2 get_source_position_2d(); // script form
	double get_effective_radius(double p_fallback) const;

private:
	bool enabled = true;
	int priority = 0;
	int target_state = 2; // WP_ACTIVATED
	SourceShape shape_kind = SHAPE_SPHERE;
	double radius = 0.0;
	Vector3 box_size = Vector3(0.0, 0.0, 0.0);
	PackedStringArray affected_partitions;
	bool include_mode = true;
	NodePath follow_node_path;
	Color debug_color = Color(0.25, 0.75, 1.0);
	bool block_on_slow_streaming = false;
	uint64_t world_id = 0;
	NodePath cached_follow;
};

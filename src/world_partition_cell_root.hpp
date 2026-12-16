#pragma once

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>

#include <map>

using namespace godot;

// Root of one streamed cell in the 3D runtime tree (spec: 04 section
// 4.6). Generated cell scenes have this node as their root; the
// scheduler instantiates them main-thread inside the frame budget and
// flips them between Loaded (in tree, invisible, not processing, not
// colliding, not navigable) and Activated (authored state restored
// exactly). Authored per-node state is captured once, at
// instantiation, so authored-off content stays off (spec 10 section
// 10.6 capture-restore, adopted for both dimensions).
class WorldPartitionCellRoot : public Node3D {
	GDCLASS(WorldPartitionCellRoot, Node3D)

protected:
	static void _bind_methods();

public:
	void set_cell_key(const StringName &p_key);
	StringName get_cell_key() const;

	void set_partition(const StringName &p_partition);
	StringName get_partition() const;

	void set_level(int p_level);
	int get_level() const;

	void set_actor_guids(const PackedStringArray &p_guids);
	PackedStringArray get_actor_guids() const;

	// Capture every relevant authored flag in the subtree, then flip
	// to Loaded or back to Activated. Main thread only.
	void capture_authored_state();
	void apply_loaded_state();
	void apply_activated_state();

	// Phase 4 per-detail HLOD groups: toggles the Cover_<detail>
	// subtree visibility (scheduler syncs groups as detail cells swap).
	void set_cover_group_visible(const StringName &p_detail_key, bool p_visible);

	// Phase 2 delta interface (FR-32/FR-33): compare the live subtree
	// against the authored snapshot from capture_authored_state().
	bool has_content_changes();
	Dictionary harvest_delta();
	void apply_harvest_delta(const Dictionary &p_delta);
	// Removals-only replay: used when the world's delta_apply callable
	// owns respawning entirely (Phase 2 grill decision, revised).
	void apply_harvest_removals(const Dictionary &p_delta);

private:
	void apply_delta_impl(const Dictionary &p_delta, bool p_skip_respawn);

	StringName cell_key;
	StringName partition;
	int level = 0;
	PackedStringArray actor_guids;
	Dictionary authored;
	std::map<uint64_t, String> authored_paths;
	std::map<String, String> authored_guid_paths; // wp_guid -> relative path
	bool captured = false;
	bool root_authored_visible = true;
	int root_authored_process_mode = 0; // Node.PROCESS_MODE_INHERIT
};

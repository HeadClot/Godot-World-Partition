#pragma once

#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/variant/callable.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/node_path.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector3.hpp>

#include "world_partition/core/wp_streamer_core.hpp"

#include <map>
#include <set>
#include <vector>

using namespace godot;

class WorldPartitionSettings;
class WorldPartitionRegistry;
class WorldPartitionCellRoot2D;

// The 2D World Partition runtime root (spec: 06 section 6.2). Owns the
// settings, the generated registry, the scheduler core, the bootstrap
// content and every live cell root. In the editor (or mode=Authoring)
// it is inert authoring furniture; at runtime it threaded-loads cell
// scenes inside the settings' concurrency cap and frame budget and
// flips them Loaded <-> Activated via the cell roots.
class WorldPartitionWorld2D : public Node2D {
	GDCLASS(WorldPartitionWorld2D, Node2D)

public:
	enum Mode : int {
		MODE_AUTO = 0,
		MODE_AUTHORING = 1,
		MODE_RUNTIME = 2,
	};

	enum CellState : int {
		CELL_UNLOADED = 0,
		CELL_LOADING = 1,
		CELL_LOADED = 2,
		CELL_ACTIVATED = 3,
	};

	enum State : int {
		STATE_UNLOADED = 0,
		STATE_LOADED = 1,
		STATE_ACTIVATED = 2,
	};

protected:
	static void _bind_methods();
	void _notification(int p_what);

public:
	void set_settings(Ref<WorldPartitionSettings> p_settings);
	Ref<WorldPartitionSettings> get_settings() const;

	void set_registry(Ref<WorldPartitionRegistry> p_registry);
	Ref<WorldPartitionRegistry> get_registry() const;

	void set_registry_path(const String &p_path);
	String get_registry_path() const;

	void set_mode(int p_mode);
	int get_mode() const;

	void set_auto_player_source(bool p_enabled);
	bool get_auto_player_source() const;

	void set_follow_node(const NodePath &p_path);
	NodePath get_follow_node() const;

	// Phase 2: runtime role (0 client default, 1 server; FR-21 hooks).
	void set_runtime_role(int p_role);
	int get_runtime_role() const;

	// Phase 2 delta interface (FR-32): optional game hooks.
	void set_delta_gather(const Callable &p_callable);
	Callable get_delta_gather() const;
	void set_delta_apply(const Callable &p_callable);
	Callable get_delta_apply() const;
	Dictionary capture_cell_delta(const StringName &p_key);
	Variant get_cell_delta(const StringName &p_key) const;
	bool apply_cell_delta(const StringName &p_key, const Dictionary &p_delta);
	bool save_deltas_to_file(const String &p_path);
	bool load_deltas_from_file(const String &p_path);

	bool set_data_layer_runtime_state(const StringName &p_layer_id, int p_state);
	int get_data_layer_runtime_state(const StringName &p_layer_id) const;
	int get_data_layer_effective_state(const StringName &p_layer_id) const;

	void force_load_cells_around(const Vector3 &p_position, double p_radius, int p_target_state);
	void pin_cell(const StringName &p_key, bool p_pinned);
	int get_cell_state(const StringName &p_key) const;
	bool is_cell_activated(const StringName &p_key) const;
	PackedStringArray get_activated_cell_keys() const;
	bool is_streaming_completed(const Variant &p_source = Variant());
	Dictionary get_streaming_stats() const;

	// Source registration (C++ internal use by WorldPartitionSource2D).
	void register_source_id(uint64_t p_id);
	void unregister_source_id(uint64_t p_id);
	bool is_source_completed_id(uint64_t p_id);

private:
	void setup_runtime();
	void shutdown_runtime();
	void tick(double p_delta);
	void rebuild_partition_infos();
	std::vector<WPSourceInfo> collect_sources();
	void start_loads();
	void poll_loads(double p_budget_end_ms);
	bool try_instantiate(const StringName &p_key, Ref<PackedScene> p_scene);
	void deactivate_and_maybe_unload(double p_now);
	void update_completion();
	bool desired_satisfied_for(const WPSourceInfo &p_source) const;
	int budget_ms_value() const;
	double budget_for(int p_value, double p_default) const;
	double dwell_seconds() const;
	double poll_interval() const;
	int max_concurrent() const;
	double frame_budget_ms() const;
	void activate_loaded_cells(double p_budget_end_us);
	void sync_hlod_groups();
	void compute_held_sources();
	WorldPartitionCellRoot2D *live_root_for(const std::string &p_key);

	Ref<WorldPartitionSettings> settings;
	Ref<WorldPartitionRegistry> registry;
	String registry_path;
	Mode mode = MODE_AUTO;
	bool auto_player_source = true;
	NodePath follow_node;

	WPStreamerCore core;
	bool runtime_ready = false;
	bool setup_failed = false;
	double scheduler_time = 0.0;
	double poll_accumulator = 0.0;
	double last_frame_ms = 0.0;
	double max_frame_ms_seen = 0.0;
	bool completion_was_complete = true;
	bool completion_announced = false;
	std::map<std::string, double> load_failed_until;
	std::map<std::string, Dictionary> delta_store;
	std::set<std::string> delta_warned;
	std::set<int> held_source_indices;
	std::set<std::string> blocked_partitions_active;
	int runtime_role = 0; // 0 = client (default), 1 = server
	Callable delta_gather;
	Callable delta_apply;
	std::map<std::string, Ref<PackedScene>> loaded_scenes;
	std::map<std::string, uint64_t> cell_root_ids;
	std::vector<uint64_t> source_ids;
};

#pragma once

// Dimension-agnostic streaming scheduler core (spec: 04 section 4.5,
// 4.7 and 10 section 10.3). One scheduler, two dimension shells.
#include <godot_cpp/variant/aabb.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include "world_partition/core/world_partition_cell_desc.hpp"
#include <godot_cpp/variant/packed_string_array.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector3.hpp>
#include <godot_cpp/variant/vector3i.hpp>

#include <map>
#include <string>
#include <vector>

using namespace godot;

// Per-cell scheduler state (spec 06 section 6.1, WorldPartitionCellState).
enum WPCellState : int {
	WP_CELL_UNLOADED = 0,
	WP_CELL_LOADING = 1,
	WP_CELL_LOADED = 2,
	WP_CELL_ACTIVATED = 3,
};

// The Unreal-shaped three-state vocabulary used by sources and data
// layers (spec 06 section 6.1, WorldPartitionState).
enum WPState : int {
	WP_UNLOADED = 0,
	WP_LOADED = 1,
	WP_ACTIVATED = 2,
};

struct WPPartitionInfo {
	StringName name;
	int dimension = 0; // 0 = 3D, 1 = 2D (WorldPartitionPartition::DimensionKind)
	bool is_2d = true;
	double cell_size = 128.0;
	double loading_range = 256.0;
	Vector3 origin = Vector3(0.0, 0.0, 0.0);
	int priority = 0;
	bool client_only_visible = false; // FR-21 hook: absent on server-role worlds
	bool block_on_slow = false; // FR-16: batch activation gating
};

struct WPHLODSetupInfo {
	double cell_size = 0.0;
	double loading_range = 0.0;
};

struct WPSourceInfo {
	Vector3 position = Vector3(0.0, 0.0, 0.0);
	Vector3 box_size = Vector3(0.0, 0.0, 0.0); // is_box only; z ignored in 2D
	bool is_box = false;
	double radius = 0.0; // sphere radius, or box margin; 0 = partition loading_range
	int target_state = WP_ACTIVATED;
	int priority = 0;
	PackedStringArray partitions; // empty = all
	bool include_mode = true;
	bool enabled = true;
	bool block_on_slow = false; // FR-16
};

struct WPCellRecord {
	Ref<WorldPartitionCellDesc> desc;
	StringName key;
	StringName partition;
	int level = 0;
	Vector3i coord = Vector3i(0, 0, 0);
	AABB bounds;
	int state = WP_CELL_UNLOADED;
	int desired_target = WP_UNLOADED;
	double distance = 0.0;
	double score = 0.0;
	double undesired_since = -1.0;
	bool has_desired = false;
	bool block_on_slow = false; // best source (or partition) blocks activation
	int source_index = -1; // index into the last update_desired source list, -1 = pin/none
	bool is_hlod = false; // Phase 3 mirror records (setup_index valid then)
	int hlod_setup_index = 0;
};

// The scheduler core shared by the 3D and 2D worlds (spec 10 section
// 10.3 approach A). It owns cell state, the desired-set diff, priority
// scores, hysteresis and unload dwell timers, pins and the data-layer
// cap. Threaded loads, instantiation and node activation stay in the
// world shells, which call update_desired() and then execute the
// transitions the core reports, inside their frame budget.
class WPStreamerCore {
public:
	void set_cells(const TypedArray<WorldPartitionCellDesc> &p_cells);
	void set_partitions(const std::vector<WPPartitionInfo> &p_partitions);
	void set_logic_operator(int p_logic_operator) { logic_operator = p_logic_operator; }

	// Recompute every cell's desired target from the live sources.
	// p_now is accumulated scheduler time in seconds.
	void update_desired(const std::vector<WPSourceInfo> &p_sources, double p_now);

	int get_cell_state(const StringName &p_key) const;
	// True when EVERY covered detail/lower-HLOD cell of this HLOD
	// record is currently Activated (live state check for same-tick
	// swap ordering, SS7.4; per-detail groups handle partial coverage).
	bool is_covered_by_activated_detail(const StringName &p_key) const;
	// Detail-cell keys geometrically covered by this HLOD record
	// (for per-detail group visibility sync in the world shells).
	std::vector<StringName> covering_detail_keys(const StringName &p_key) const;
	int get_desired_target(const StringName &p_key) const;
	bool has_cell(const StringName &p_key) const;
	void set_cell_state(const StringName &p_key, int p_state);

	// Records that want to load but are not loading yet, best first.
	std::vector<WPCellRecord *> pending_load_order();
	std::vector<WPCellRecord *> mutable_records() { return record_ptrs(); }
	std::vector<const WPCellRecord *> all_records() const {
		std::vector<const WPCellRecord *> out;
		out.reserve(records.size());
		for (const WPCellRecord &rec : records) {
			out.push_back(&rec);
		}
		return out;
	}

	void pin_cell(const StringName &p_key, bool p_pinned, int p_target = WP_ACTIVATED);
	void clear_pins() { pins.clear(); }

	bool set_layer_state(const StringName &p_layer_id, int p_state, int &r_old);
	int get_layer_state(const StringName &p_layer_id) const;
	int get_layer_effective_state(const StringName &p_layer_id) const;
	void set_layer_states(const Dictionary &p_states);
	// Phase 2 data-layer engine (FR-18/FR-21): hierarchy-min effective
	// states (parent map id -> parent id), per-layer load filters
	// (0 Both / 1 ClientOnly / 2 ServerOnly) and this world's runtime
	// role (0 client default, 1 server). Filtered-out layers impose
	// no cap on the other role.
	void set_hlod_setups(const StringName &p_partition, const std::vector<WPHLODSetupInfo> &p_setups);
	void set_layer_hierarchy(const Dictionary &p_hierarchy);
	void set_layer_filters(const Dictionary &p_filters);
	void set_runtime_role(int p_role) { runtime_role = p_role == 1 ? 1 : 0; }
	int get_runtime_role() const { return runtime_role; }

	const WPPartitionInfo *find_partition(const StringName &p_name) const;
	double level_cell_size(const WPPartitionInfo &p_partition, int p_level) const;
	static double distance_to_bounds(const Vector3 &p_position, const AABB &p_bounds, const WPPartitionInfo &p_partition);
	// True when this source's volume (expanded by the partition loading
	// range, or the source radius when set, plus hysteresis) reaches the
	// cell. Box sources test their expanded box against the cell bounds.
	static bool source_reaches(const WPSourceInfo &p_source, const WPCellRecord &p_record, const WPPartitionInfo &p_partition, double p_hysteresis);
	static AABB derive_bounds(const WPPartitionInfo &p_partition, const Vector3i &p_coord, int p_level);

	// Counters the acceptance harness asserts on (AC-8/AC-9). Cell loads
	// are always threaded in the world shells, so sync_cell_loads and
	// threaded_get_violations stay 0 unless a shell regresses.
	int max_concurrent_seen = 0;
	int sync_cell_loads = 0;
	int threaded_get_violations = 0;
	int instantiate_count = 0;
	double total_instantiate_ms = 0.0;

private:
	std::vector<WPCellRecord *> record_ptrs();
	int layer_cap_for(const WPCellRecord &p_record) const;
	bool layer_filter_applies(const std::string &p_layer_id) const;

	std::vector<WPCellRecord> records;
	std::map<std::string, size_t> index_by_key;
	std::vector<WPPartitionInfo> partitions;
	std::map<std::string, int> pins;
	std::map<std::string, int> layer_states;
	std::map<std::string, std::string> layer_parents;
	std::map<std::string, int> layer_filters;
	std::map<std::string, std::vector<WPHLODSetupInfo>> hlod_setups;
	int runtime_role = 0; // 0 = client (single-player default), 1 = server
	int logic_operator = 0; // 0 = Or, 1 = And
};

#pragma once

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/typed_array.hpp>

#include "world_partition/core/world_partition_hlod_layer.hpp"
#include "world_partition/core/world_partition_partition.hpp"

using namespace godot;

// Streaming budgets and world-wide switches for a World Partition world
// (spec: 06-api-reference.md section 6.5).
class WorldPartitionSettings : public Resource {
	GDCLASS(WorldPartitionSettings, Resource)

public:
	// How an actor belonging to several runtime data layers is decided:
	// Or = any layer loaded is enough, And = all of them must be.
	enum LogicOperator : int {
		LOGIC_OR = 0,
		LOGIC_AND = 1,
	};

protected:
	static void _bind_methods();

public:
	// Each setter refuses an out-of-range value with one error and keeps
	// the old value (AGENTS.md section 5.3).
	void set_logic_operator(int p_logic_operator);
	int get_logic_operator() const;

	void set_max_concurrent_loads(int p_max_concurrent_loads);
	int get_max_concurrent_loads() const;

	void set_frame_budget_ms(double p_frame_budget_ms);
	double get_frame_budget_ms() const;

	void set_unload_dwell_seconds(double p_unload_dwell_seconds);
	double get_unload_dwell_seconds() const;

	void set_max_loaded_inactive_cells(int p_max_loaded_inactive_cells);
	int get_max_loaded_inactive_cells() const;

	void set_source_poll_interval(double p_source_poll_interval);
	double get_source_poll_interval() const;

	void set_hlod_warmup_frames(int p_hlod_warmup_frames);
	int get_hlod_warmup_frames() const;

	void set_angle_importance_weight(double p_angle_importance_weight);
	double get_angle_importance_weight() const;

	void set_show_grid_in_editor(bool p_show_grid_in_editor);
	bool get_show_grid_in_editor() const;

	// partitions refuses an array with a null entry as a whole;
	// default_hlod_layer accepts anything including null.
	void set_partitions(const TypedArray<WorldPartitionPartition> &p_partitions);
	TypedArray<WorldPartitionPartition> get_partitions() const;

	void set_default_hlod_layer(Ref<WorldPartitionHLODLayer> p_default_hlod_layer);
	Ref<WorldPartitionHLODLayer> get_default_hlod_layer() const;

private:
	LogicOperator logic_operator = LOGIC_OR;
	int max_concurrent_loads = 4;
	double frame_budget_ms = 4.0;
	double unload_dwell_seconds = 2.0;
	int max_loaded_inactive_cells = 256;
	double source_poll_interval = 0.1;
	int hlod_warmup_frames = 5;
	double angle_importance_weight = 0.25;
	bool show_grid_in_editor = false;
	TypedArray<WorldPartitionPartition> partitions;
	Ref<WorldPartitionHLODLayer> default_hlod_layer;
};

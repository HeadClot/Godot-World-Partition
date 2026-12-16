#include "world_partition/core/world_partition_settings.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

// Binding pattern used across the resource classes in this file:
// bind every accessor first, then ADD_PROPERTY (order matters or
// ClassDB silently drops the property). Validated setters refuse
// bad values with one exact error and keep the old value; inspector
// hints never offer what setters refuse (AGENTS.md 5.2/5.3).
void WorldPartitionSettings::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_logic_operator", "logic_operator"), &WorldPartitionSettings::set_logic_operator);
	ClassDB::bind_method(D_METHOD("get_logic_operator"), &WorldPartitionSettings::get_logic_operator);
	ClassDB::bind_method(D_METHOD("set_max_concurrent_loads", "max_concurrent_loads"), &WorldPartitionSettings::set_max_concurrent_loads);
	ClassDB::bind_method(D_METHOD("get_max_concurrent_loads"), &WorldPartitionSettings::get_max_concurrent_loads);
	ClassDB::bind_method(D_METHOD("set_frame_budget_ms", "frame_budget_ms"), &WorldPartitionSettings::set_frame_budget_ms);
	ClassDB::bind_method(D_METHOD("get_frame_budget_ms"), &WorldPartitionSettings::get_frame_budget_ms);
	ClassDB::bind_method(D_METHOD("set_unload_dwell_seconds", "unload_dwell_seconds"), &WorldPartitionSettings::set_unload_dwell_seconds);
	ClassDB::bind_method(D_METHOD("get_unload_dwell_seconds"), &WorldPartitionSettings::get_unload_dwell_seconds);
	ClassDB::bind_method(D_METHOD("set_max_loaded_inactive_cells", "max_loaded_inactive_cells"), &WorldPartitionSettings::set_max_loaded_inactive_cells);
	ClassDB::bind_method(D_METHOD("get_max_loaded_inactive_cells"), &WorldPartitionSettings::get_max_loaded_inactive_cells);
	ClassDB::bind_method(D_METHOD("set_source_poll_interval", "source_poll_interval"), &WorldPartitionSettings::set_source_poll_interval);
	ClassDB::bind_method(D_METHOD("get_source_poll_interval"), &WorldPartitionSettings::get_source_poll_interval);
	ClassDB::bind_method(D_METHOD("set_hlod_warmup_frames", "hlod_warmup_frames"), &WorldPartitionSettings::set_hlod_warmup_frames);
	ClassDB::bind_method(D_METHOD("get_hlod_warmup_frames"), &WorldPartitionSettings::get_hlod_warmup_frames);
	ClassDB::bind_method(D_METHOD("set_angle_importance_weight", "angle_importance_weight"), &WorldPartitionSettings::set_angle_importance_weight);
	ClassDB::bind_method(D_METHOD("get_angle_importance_weight"), &WorldPartitionSettings::get_angle_importance_weight);
	ClassDB::bind_method(D_METHOD("set_show_grid_in_editor", "show_grid_in_editor"), &WorldPartitionSettings::set_show_grid_in_editor);
	ClassDB::bind_method(D_METHOD("get_show_grid_in_editor"), &WorldPartitionSettings::get_show_grid_in_editor);
	ClassDB::bind_method(D_METHOD("set_partitions", "partitions"), &WorldPartitionSettings::set_partitions);
	ClassDB::bind_method(D_METHOD("get_partitions"), &WorldPartitionSettings::get_partitions);
	ClassDB::bind_method(D_METHOD("set_default_hlod_layer", "default_hlod_layer"), &WorldPartitionSettings::set_default_hlod_layer);
	ClassDB::bind_method(D_METHOD("get_default_hlod_layer"), &WorldPartitionSettings::get_default_hlod_layer);

	// After both binds, or ClassDB drops the property. The hints never offer
	// what the setters refuse.
	ADD_PROPERTY(PropertyInfo(Variant::INT, "logic_operator", PROPERTY_HINT_ENUM, "Or,And"), "set_logic_operator", "get_logic_operator");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "max_concurrent_loads", PROPERTY_HINT_RANGE, "1,64,1,or_greater"), "set_max_concurrent_loads", "get_max_concurrent_loads");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "frame_budget_ms", PROPERTY_HINT_RANGE, "0.1,50,0.1,or_greater"), "set_frame_budget_ms", "get_frame_budget_ms");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "unload_dwell_seconds", PROPERTY_HINT_RANGE, "0,30,0.1,or_greater"), "set_unload_dwell_seconds", "get_unload_dwell_seconds");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "max_loaded_inactive_cells", PROPERTY_HINT_RANGE, "0,1024,1,or_greater"), "set_max_loaded_inactive_cells", "get_max_loaded_inactive_cells");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "source_poll_interval", PROPERTY_HINT_RANGE, "0.01,2,0.01,or_greater"), "set_source_poll_interval", "get_source_poll_interval");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "hlod_warmup_frames", PROPERTY_HINT_RANGE, "0,60,1,or_greater"), "set_hlod_warmup_frames", "get_hlod_warmup_frames");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "angle_importance_weight", PROPERTY_HINT_RANGE, "0,1,0.01"), "set_angle_importance_weight", "get_angle_importance_weight");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "show_grid_in_editor"), "set_show_grid_in_editor", "get_show_grid_in_editor");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "partitions", PROPERTY_HINT_ARRAY_TYPE, "WorldPartitionPartition"), "set_partitions", "get_partitions");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "default_hlod_layer", PROPERTY_HINT_RESOURCE_TYPE, "WorldPartitionHLODLayer"), "set_default_hlod_layer", "get_default_hlod_layer");

	BIND_ENUM_CONSTANT(LOGIC_OR);
	BIND_ENUM_CONSTANT(LOGIC_AND);
}

VARIANT_ENUM_CAST(WorldPartitionSettings::LogicOperator);

void WorldPartitionSettings::set_logic_operator(int p_logic_operator) {
	if (p_logic_operator != LOGIC_OR && p_logic_operator != LOGIC_AND) {
		UtilityFunctions::push_error("WorldPartitionSettings: logic_operator must be 0 (Or) or 1 (And), keeping the old value.");
		return;
	}
	logic_operator = static_cast<LogicOperator>(p_logic_operator);
}

int WorldPartitionSettings::get_logic_operator() const {
	return static_cast<int>(logic_operator);
}

void WorldPartitionSettings::set_max_concurrent_loads(int p_max_concurrent_loads) {
	if (p_max_concurrent_loads < 1) {
		UtilityFunctions::push_error("WorldPartitionSettings: max_concurrent_loads must be >= 1, keeping the old value.");
		return;
	}
	max_concurrent_loads = p_max_concurrent_loads;
}

int WorldPartitionSettings::get_max_concurrent_loads() const {
	return max_concurrent_loads;
}

void WorldPartitionSettings::set_frame_budget_ms(double p_frame_budget_ms) {
	if (!Math::is_finite(p_frame_budget_ms) || p_frame_budget_ms <= 0.0) {
		UtilityFunctions::push_error("WorldPartitionSettings: frame_budget_ms must be a finite number > 0, keeping the old value.");
		return;
	}
	frame_budget_ms = p_frame_budget_ms;
}

double WorldPartitionSettings::get_frame_budget_ms() const {
	return frame_budget_ms;
}

void WorldPartitionSettings::set_unload_dwell_seconds(double p_unload_dwell_seconds) {
	if (!Math::is_finite(p_unload_dwell_seconds) || p_unload_dwell_seconds < 0.0) {
		UtilityFunctions::push_error("WorldPartitionSettings: unload_dwell_seconds must be a finite number >= 0, keeping the old value.");
		return;
	}
	unload_dwell_seconds = p_unload_dwell_seconds;
}

double WorldPartitionSettings::get_unload_dwell_seconds() const {
	return unload_dwell_seconds;
}

void WorldPartitionSettings::set_max_loaded_inactive_cells(int p_max_loaded_inactive_cells) {
	if (p_max_loaded_inactive_cells < 0) {
		UtilityFunctions::push_error("WorldPartitionSettings: max_loaded_inactive_cells must be >= 0, keeping the old value.");
		return;
	}
	max_loaded_inactive_cells = p_max_loaded_inactive_cells;
}

int WorldPartitionSettings::get_max_loaded_inactive_cells() const {
	return max_loaded_inactive_cells;
}

void WorldPartitionSettings::set_source_poll_interval(double p_source_poll_interval) {
	if (!Math::is_finite(p_source_poll_interval) || p_source_poll_interval <= 0.0) {
		UtilityFunctions::push_error("WorldPartitionSettings: source_poll_interval must be a finite number > 0, keeping the old value.");
		return;
	}
	source_poll_interval = p_source_poll_interval;
}

double WorldPartitionSettings::get_source_poll_interval() const {
	return source_poll_interval;
}

void WorldPartitionSettings::set_hlod_warmup_frames(int p_hlod_warmup_frames) {
	if (p_hlod_warmup_frames < 0) {
		UtilityFunctions::push_error("WorldPartitionSettings: hlod_warmup_frames must be >= 0, keeping the old value.");
		return;
	}
	hlod_warmup_frames = p_hlod_warmup_frames;
}

int WorldPartitionSettings::get_hlod_warmup_frames() const {
	return hlod_warmup_frames;
}

void WorldPartitionSettings::set_angle_importance_weight(double p_angle_importance_weight) {
	if (!Math::is_finite(p_angle_importance_weight) || p_angle_importance_weight < 0.0 || p_angle_importance_weight > 1.0) {
		UtilityFunctions::push_error("WorldPartitionSettings: angle_importance_weight must be a finite number between 0 and 1, keeping the old value.");
		return;
	}
	angle_importance_weight = p_angle_importance_weight;
}

double WorldPartitionSettings::get_angle_importance_weight() const {
	return angle_importance_weight;
}

void WorldPartitionSettings::set_show_grid_in_editor(bool p_show_grid_in_editor) {
	show_grid_in_editor = p_show_grid_in_editor;
}

bool WorldPartitionSettings::get_show_grid_in_editor() const {
	return show_grid_in_editor;
}

void WorldPartitionSettings::set_partitions(const TypedArray<WorldPartitionPartition> &p_partitions) {
	for (int i = 0; i < p_partitions.size(); i++) {
		Ref<WorldPartitionPartition> partition = p_partitions[i];
		if (!partition.is_valid()) {
			UtilityFunctions::push_error("WorldPartitionSettings: partitions must not contain null entries, keeping the old value.");
			return;
		}
	}
	partitions = p_partitions;
}

TypedArray<WorldPartitionPartition> WorldPartitionSettings::get_partitions() const {
	return partitions;
}

void WorldPartitionSettings::set_default_hlod_layer(Ref<WorldPartitionHLODLayer> p_default_hlod_layer) {
	default_hlod_layer = p_default_hlod_layer;
}

Ref<WorldPartitionHLODLayer> WorldPartitionSettings::get_default_hlod_layer() const {
	return default_hlod_layer;
}

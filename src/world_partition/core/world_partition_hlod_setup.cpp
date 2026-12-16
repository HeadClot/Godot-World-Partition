#include "world_partition/core/world_partition_hlod_setup.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

// Binding pattern used across the resource classes in this file:
// bind every accessor first, then ADD_PROPERTY (order matters or
// ClassDB silently drops the property). Validated setters refuse
// bad values with one exact error and keep the old value; inspector
// hints never offer what setters refuse (AGENTS.md 5.2/5.3).
void WorldPartitionHLODSetup::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_setup_name", "name"), &WorldPartitionHLODSetup::set_setup_name);
	ClassDB::bind_method(D_METHOD("get_setup_name"), &WorldPartitionHLODSetup::get_setup_name);
	ClassDB::bind_method(D_METHOD("set_layers", "layers"), &WorldPartitionHLODSetup::set_layers);
	ClassDB::bind_method(D_METHOD("get_layers"), &WorldPartitionHLODSetup::get_layers);
	ClassDB::bind_method(D_METHOD("set_cell_size_override", "cell_size_override"), &WorldPartitionHLODSetup::set_cell_size_override);
	ClassDB::bind_method(D_METHOD("get_cell_size_override"), &WorldPartitionHLODSetup::get_cell_size_override);
	ClassDB::bind_method(D_METHOD("set_loading_range_override", "loading_range_override"), &WorldPartitionHLODSetup::set_loading_range_override);
	ClassDB::bind_method(D_METHOD("get_loading_range_override"), &WorldPartitionHLODSetup::get_loading_range_override);
	ClassDB::bind_method(D_METHOD("set_spatially_loaded", "spatially_loaded"), &WorldPartitionHLODSetup::set_spatially_loaded);
	ClassDB::bind_method(D_METHOD("get_spatially_loaded"), &WorldPartitionHLODSetup::get_spatially_loaded);

	// After both binds, or ClassDB drops the property. The hints never offer
	// what the setters refuse.
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "name"), "set_setup_name", "get_setup_name");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "layers", PROPERTY_HINT_ARRAY_TYPE, "WorldPartitionHLODLayer"), "set_layers", "get_layers");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "cell_size_override", PROPERTY_HINT_RANGE, "0,10000,0.1,or_greater"), "set_cell_size_override", "get_cell_size_override");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "loading_range_override", PROPERTY_HINT_RANGE, "0,10000,0.1,or_greater"), "set_loading_range_override", "get_loading_range_override");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "spatially_loaded"), "set_spatially_loaded", "get_spatially_loaded");
}

void WorldPartitionHLODSetup::set_setup_name(const StringName &p_name) {
	if (p_name.is_empty()) {
		UtilityFunctions::push_error("WorldPartitionHLODSetup: name must not be empty, keeping the old value.");
		return;
	}
	name = p_name;
}

StringName WorldPartitionHLODSetup::get_setup_name() const {
	return name;
}

void WorldPartitionHLODSetup::set_layers(const TypedArray<WorldPartitionHLODLayer> &p_layers) {
	for (int i = 0; i < p_layers.size(); i++) {
		Ref<WorldPartitionHLODLayer> layer = p_layers[i];
		if (!layer.is_valid()) {
			UtilityFunctions::push_error("WorldPartitionHLODSetup: layers must not contain null entries, keeping the old value.");
			return;
		}
	}
	layers = p_layers;
}

TypedArray<WorldPartitionHLODLayer> WorldPartitionHLODSetup::get_layers() const {
	return layers;
}

void WorldPartitionHLODSetup::set_cell_size_override(double p_cell_size_override) {
	if (!Math::is_finite(p_cell_size_override) || p_cell_size_override < 0.0) {
		UtilityFunctions::push_error("WorldPartitionHLODSetup: cell_size_override must be a finite number >= 0, keeping the old value.");
		return;
	}
	cell_size_override = p_cell_size_override;
}

double WorldPartitionHLODSetup::get_cell_size_override() const {
	return cell_size_override;
}

void WorldPartitionHLODSetup::set_loading_range_override(double p_loading_range_override) {
	if (!Math::is_finite(p_loading_range_override) || p_loading_range_override < 0.0) {
		UtilityFunctions::push_error("WorldPartitionHLODSetup: loading_range_override must be a finite number >= 0, keeping the old value.");
		return;
	}
	loading_range_override = p_loading_range_override;
}

double WorldPartitionHLODSetup::get_loading_range_override() const {
	return loading_range_override;
}

void WorldPartitionHLODSetup::set_spatially_loaded(bool p_spatially_loaded) {
	spatially_loaded = p_spatially_loaded;
}

bool WorldPartitionHLODSetup::get_spatially_loaded() const {
	return spatially_loaded;
}

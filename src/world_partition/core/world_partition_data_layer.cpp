#include "world_partition/core/world_partition_data_layer.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

// Binding pattern used across the resource classes in this file:
// bind every accessor first, then ADD_PROPERTY (order matters or
// ClassDB silently drops the property). Validated setters refuse
// bad values with one exact error and keep the old value; inspector
// hints never offer what setters refuse (AGENTS.md 5.2/5.3).
void WorldPartitionDataLayer::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_id", "id"), &WorldPartitionDataLayer::set_id);
	ClassDB::bind_method(D_METHOD("get_id"), &WorldPartitionDataLayer::get_id);
	ClassDB::bind_method(D_METHOD("set_display_name", "display_name"), &WorldPartitionDataLayer::set_display_name);
	ClassDB::bind_method(D_METHOD("get_display_name"), &WorldPartitionDataLayer::get_display_name);
	ClassDB::bind_method(D_METHOD("set_kind", "kind"), &WorldPartitionDataLayer::set_kind);
	ClassDB::bind_method(D_METHOD("get_kind"), &WorldPartitionDataLayer::get_kind);
	ClassDB::bind_method(D_METHOD("set_load_filter", "load_filter"), &WorldPartitionDataLayer::set_load_filter);
	ClassDB::bind_method(D_METHOD("get_load_filter"), &WorldPartitionDataLayer::get_load_filter);
	ClassDB::bind_method(D_METHOD("set_debug_color", "debug_color"), &WorldPartitionDataLayer::set_debug_color);
	ClassDB::bind_method(D_METHOD("get_debug_color"), &WorldPartitionDataLayer::get_debug_color);
	ClassDB::bind_method(D_METHOD("set_parent", "parent"), &WorldPartitionDataLayer::set_parent);
	ClassDB::bind_method(D_METHOD("get_parent"), &WorldPartitionDataLayer::get_parent);

	// After both binds, or ClassDB drops the property. The hints never offer
	// what the setters refuse.
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "id"), "set_id", "get_id");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "display_name"), "set_display_name", "get_display_name");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "kind", PROPERTY_HINT_ENUM, "Editor,Runtime"), "set_kind", "get_kind");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "load_filter", PROPERTY_HINT_ENUM, "Both,Client Only,Server Only"), "set_load_filter", "get_load_filter");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "debug_color"), "set_debug_color", "get_debug_color");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "parent", PROPERTY_HINT_RESOURCE_TYPE, "WorldPartitionDataLayer"), "set_parent", "get_parent");

	BIND_ENUM_CONSTANT(KIND_EDITOR);
	BIND_ENUM_CONSTANT(KIND_RUNTIME);
	BIND_ENUM_CONSTANT(FILTER_BOTH);
	BIND_ENUM_CONSTANT(FILTER_CLIENT_ONLY);
	BIND_ENUM_CONSTANT(FILTER_SERVER_ONLY);
}

VARIANT_ENUM_CAST(WorldPartitionDataLayer::Kind);
VARIANT_ENUM_CAST(WorldPartitionDataLayer::LoadFilter);

void WorldPartitionDataLayer::set_id(const StringName &p_id) {
	if (p_id.is_empty()) {
		UtilityFunctions::push_error("WorldPartitionDataLayer: id must not be empty, keeping the old value.");
		return;
	}
	id = p_id;
}

StringName WorldPartitionDataLayer::get_id() const {
	return id;
}

void WorldPartitionDataLayer::set_display_name(const String &p_display_name) {
	display_name = p_display_name;
}

String WorldPartitionDataLayer::get_display_name() const {
	return display_name;
}

void WorldPartitionDataLayer::set_kind(int p_kind) {
	if (p_kind != KIND_EDITOR && p_kind != KIND_RUNTIME) {
		UtilityFunctions::push_error("WorldPartitionDataLayer: kind must be 0 (Editor) or 1 (Runtime), keeping the old value.");
		return;
	}
	kind = static_cast<Kind>(p_kind);
}

int WorldPartitionDataLayer::get_kind() const {
	return static_cast<int>(kind);
}

void WorldPartitionDataLayer::set_load_filter(int p_load_filter) {
	if (p_load_filter != FILTER_BOTH && p_load_filter != FILTER_CLIENT_ONLY && p_load_filter != FILTER_SERVER_ONLY) {
		UtilityFunctions::push_error("WorldPartitionDataLayer: load_filter must be 0 (Both), 1 (Client Only) or 2 (Server Only), keeping the old value.");
		return;
	}
	load_filter = static_cast<LoadFilter>(p_load_filter);
}

int WorldPartitionDataLayer::get_load_filter() const {
	return static_cast<int>(load_filter);
}

void WorldPartitionDataLayer::set_debug_color(const Color &p_debug_color) {
	debug_color = p_debug_color;
}

Color WorldPartitionDataLayer::get_debug_color() const {
	return debug_color;
}

void WorldPartitionDataLayer::set_parent(Ref<WorldPartitionDataLayer> p_parent) {
	if (p_parent.is_valid() && p_parent.ptr() == this) {
		UtilityFunctions::push_error("WorldPartitionDataLayer: parent must not be the layer itself, keeping the old value.");
		return;
	}
	parent = p_parent;
}

Ref<WorldPartitionDataLayer> WorldPartitionDataLayer::get_parent() const {
	return parent;
}

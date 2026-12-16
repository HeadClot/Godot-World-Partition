#pragma once

#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/color.hpp>
#include <godot_cpp/variant/string_name.hpp>

using namespace godot;

// A named content filter layered on top of spatial streaming (spec:
// 06-api-reference.md section 6.5). This Resource is the project-wide
// asset (id, kind, load filter, colour, hierarchy parent); the per-world
// instance state lives in the registry. Hierarchy cycles beyond a direct
// self-parent are a build-time validation, not a setter concern.
class WorldPartitionDataLayer : public Resource {
	GDCLASS(WorldPartitionDataLayer, Resource)

public:
	enum Kind : int {
		KIND_EDITOR = 0,
		KIND_RUNTIME = 1,
	};

	enum LoadFilter : int {
		FILTER_BOTH = 0,
		FILTER_CLIENT_ONLY = 1,
		FILTER_SERVER_ONLY = 2,
	};

protected:
	static void _bind_methods();

public:
	// Each setter refuses an invalid value with one error and keeps the
	// old value (AGENTS.md section 5.3); display_name, debug_color and a
	// null parent accept anything.
	void set_id(const StringName &p_id);
	StringName get_id() const;

	void set_display_name(const String &p_display_name);
	String get_display_name() const;

	void set_kind(int p_kind);
	int get_kind() const;

	void set_load_filter(int p_load_filter);
	int get_load_filter() const;

	void set_debug_color(const Color &p_debug_color);
	Color get_debug_color() const;

	void set_parent(Ref<WorldPartitionDataLayer> p_parent);
	Ref<WorldPartitionDataLayer> get_parent() const;

private:
	StringName id;
	String display_name;
	Kind kind = KIND_RUNTIME;
	LoadFilter load_filter = FILTER_BOTH;
	Color debug_color = Color(1.0, 1.0, 1.0);
	Ref<WorldPartitionDataLayer> parent;
};

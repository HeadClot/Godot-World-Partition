#pragma once

#include <godot_cpp/classes/material.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/resource.hpp>
#include <godot_cpp/variant/string_name.hpp>

using namespace godot;

// How one HLOD layer's proxies are generated at build time (spec:
// 06-api-reference.md section 6.5, 07-hlod-and-optimization.md).
// proxy_scene is only used by TYPE_CUSTOM and hlod_material_override only
// by generated mesh layers; the builder validates those combinations, the
// setters here stay plain.
class WorldPartitionHLODLayer : public Resource {
	GDCLASS(WorldPartitionHLODLayer, Resource)

public:
	enum HLODType : int {
		TYPE_NONE = 0,
		TYPE_INSTANCING = 1,
		TYPE_CUSTOM = 2,
		// FR-34: per-HLOD-cell merged/simplified ArrayMesh proxies
		// (per-material surfaces; runtime shape identical to the
		// other generated types).
		TYPE_MERGED = 3,
	};

	enum EditorLoadingBehavior : int {
		EDITOR_DEFAULT = 0,
		EDITOR_ALWAYS_LOADED = 1,
		EDITOR_NEVER_LOADED = 2,
	};

protected:
	static void _bind_methods();

public:
	// id, type, min_extent_filter and editor_loading_behavior refuse
	// invalid values with one error and keep the old value (AGENTS.md
	// section 5.3); the two resource references accept anything.
	void set_id(const StringName &p_id);
	StringName get_id() const;

	void set_type(int p_type);
	int get_type() const;

	void set_proxy_scene(Ref<PackedScene> p_proxy_scene);
	Ref<PackedScene> get_proxy_scene() const;

	void set_hlod_material_override(Ref<Material> p_hlod_material_override);
	Ref<Material> get_hlod_material_override() const;

	void set_min_extent_filter(double p_min_extent_filter);
	double get_min_extent_filter() const;

	void set_editor_loading_behavior(int p_editor_loading_behavior);
	int get_editor_loading_behavior() const;

private:
	StringName id;
	HLODType type = TYPE_NONE;
	Ref<PackedScene> proxy_scene;
	Ref<Material> hlod_material_override;
	double min_extent_filter = 0.0;
	EditorLoadingBehavior editor_loading_behavior = EDITOR_DEFAULT;
};

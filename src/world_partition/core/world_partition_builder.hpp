#pragma once

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

using namespace godot;

// Turns an authoring scene into generated cell scenes, a bootstrap
// scene and a registry (spec: 05 section 5.2). Works identically from
// the editor plugin, a @tool script and headless CI. Reports are
// Dictionaries: ok, errors, warnings, cells, packed_cells,
// skipped_cells, overrides_kept, guids_added, guids_removed,
// bootstrap_path, registry_path, build_hash. The build only writes
// after validation passes, so a failed build leaves previous outputs
// untouched.
class WorldPartitionBuilder : public RefCounted {
	GDCLASS(WorldPartitionBuilder, RefCounted)

protected:
	static void _bind_methods();

public:
	// Options: settings (WorldPartitionSettings), report_only,
	// force_rebuild, fail_on_warning, assign_missing_guids,
	// max_cell_nodes, transformers (["instancing"]: 3D mesh groups,
	// 2D sprite groups by texture),
	// layer_instances (Dictionary of initial data-layer states).
	Dictionary build_cells(const String &p_world_scene_path, const String &p_output_dir, const Dictionary &p_options);
	Dictionary validate_world(const String &p_world_scene_path, const Dictionary &p_options);
	Dictionary build_hlod(const String &p_world_scene_path, const String &p_output_dir, const Dictionary &p_options);

	// Export gate (FR-30 / AC-22): schema current and every cell
	// scene present. Returns ok/errors/warnings/cells.
	static Dictionary validate_registry(const String &p_registry_path);
};

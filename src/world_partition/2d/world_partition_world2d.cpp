#include "world_partition/2d/world_partition_world2d.hpp"

#include "live_object.hpp"
#include "world_partition/2d/world_partition_cell_root2d.hpp"
#include "world_partition/2d/world_partition_source2d.hpp"
#include "world_partition/core/world_partition_partition.hpp"
#include "world_partition/core/world_partition_registry.hpp"
#include "world_partition/core/world_partition_settings.hpp"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <set>

void WorldPartitionWorld2D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_settings", "settings"), &WorldPartitionWorld2D::set_settings);
	ClassDB::bind_method(D_METHOD("get_settings"), &WorldPartitionWorld2D::get_settings);
	ClassDB::bind_method(D_METHOD("set_registry", "registry"), &WorldPartitionWorld2D::set_registry);
	ClassDB::bind_method(D_METHOD("get_registry"), &WorldPartitionWorld2D::get_registry);
	ClassDB::bind_method(D_METHOD("set_registry_path", "registry_path"), &WorldPartitionWorld2D::set_registry_path);
	ClassDB::bind_method(D_METHOD("get_registry_path"), &WorldPartitionWorld2D::get_registry_path);
	ClassDB::bind_method(D_METHOD("set_mode", "mode"), &WorldPartitionWorld2D::set_mode);
	ClassDB::bind_method(D_METHOD("get_mode"), &WorldPartitionWorld2D::get_mode);
	ClassDB::bind_method(D_METHOD("set_auto_player_source", "auto_player_source"), &WorldPartitionWorld2D::set_auto_player_source);
	ClassDB::bind_method(D_METHOD("get_auto_player_source"), &WorldPartitionWorld2D::get_auto_player_source);
	ClassDB::bind_method(D_METHOD("set_follow_node", "follow_node"), &WorldPartitionWorld2D::set_follow_node);
	ClassDB::bind_method(D_METHOD("get_follow_node"), &WorldPartitionWorld2D::get_follow_node);
	ClassDB::bind_method(D_METHOD("set_runtime_role", "runtime_role"), &WorldPartitionWorld2D::set_runtime_role);
	ClassDB::bind_method(D_METHOD("get_runtime_role"), &WorldPartitionWorld2D::get_runtime_role);
	ClassDB::bind_method(D_METHOD("set_delta_gather", "delta_gather"), &WorldPartitionWorld2D::set_delta_gather);
	ClassDB::bind_method(D_METHOD("get_delta_gather"), &WorldPartitionWorld2D::get_delta_gather);
	ClassDB::bind_method(D_METHOD("set_delta_apply", "delta_apply"), &WorldPartitionWorld2D::set_delta_apply);
	ClassDB::bind_method(D_METHOD("get_delta_apply"), &WorldPartitionWorld2D::get_delta_apply);
	ClassDB::bind_method(D_METHOD("capture_cell_delta", "cell_key"), &WorldPartitionWorld2D::capture_cell_delta);
	ClassDB::bind_method(D_METHOD("get_cell_delta", "cell_key"), &WorldPartitionWorld2D::get_cell_delta);
	ClassDB::bind_method(D_METHOD("apply_cell_delta", "cell_key", "delta"), &WorldPartitionWorld2D::apply_cell_delta);
	ClassDB::bind_method(D_METHOD("save_deltas_to_file", "path"), &WorldPartitionWorld2D::save_deltas_to_file);
	ClassDB::bind_method(D_METHOD("load_deltas_from_file", "path"), &WorldPartitionWorld2D::load_deltas_from_file);

	ClassDB::bind_method(D_METHOD("set_data_layer_runtime_state", "layer_id", "state"), &WorldPartitionWorld2D::set_data_layer_runtime_state);
	ClassDB::bind_method(D_METHOD("get_data_layer_runtime_state", "layer_id"), &WorldPartitionWorld2D::get_data_layer_runtime_state);
	ClassDB::bind_method(D_METHOD("get_data_layer_effective_state", "layer_id"), &WorldPartitionWorld2D::get_data_layer_effective_state);
	ClassDB::bind_method(D_METHOD("force_load_cells_around", "position", "radius", "target_state"), &WorldPartitionWorld2D::force_load_cells_around);
	ClassDB::bind_method(D_METHOD("pin_cell", "cell_key", "pinned"), &WorldPartitionWorld2D::pin_cell);
	ClassDB::bind_method(D_METHOD("get_cell_state", "cell_key"), &WorldPartitionWorld2D::get_cell_state);
	ClassDB::bind_method(D_METHOD("is_cell_activated", "cell_key"), &WorldPartitionWorld2D::is_cell_activated);
	ClassDB::bind_method(D_METHOD("get_activated_cell_keys"), &WorldPartitionWorld2D::get_activated_cell_keys);
	ClassDB::bind_method(D_METHOD("is_streaming_completed", "source"), &WorldPartitionWorld2D::is_streaming_completed);
	ClassDB::bind_method(D_METHOD("get_streaming_stats"), &WorldPartitionWorld2D::get_streaming_stats);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "settings", PROPERTY_HINT_RESOURCE_TYPE, "WorldPartitionSettings"), "set_settings", "get_settings");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "registry", PROPERTY_HINT_RESOURCE_TYPE, "WorldPartitionRegistry"), "set_registry", "get_registry");
	ADD_PROPERTY(PropertyInfo(Variant::STRING, "registry_path"), "set_registry_path", "get_registry_path");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "mode", PROPERTY_HINT_ENUM, "Auto,Authoring,Runtime"), "set_mode", "get_mode");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "auto_player_source"), "set_auto_player_source", "get_auto_player_source");
	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "follow_node"), "set_follow_node", "get_follow_node");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "runtime_role", PROPERTY_HINT_ENUM, "Client,Server"), "set_runtime_role", "get_runtime_role");
	ADD_PROPERTY(PropertyInfo(Variant::CALLABLE, "delta_gather"), "set_delta_gather", "get_delta_gather");
	ADD_PROPERTY(PropertyInfo(Variant::CALLABLE, "delta_apply"), "set_delta_apply", "get_delta_apply");

	ADD_SIGNAL(MethodInfo("cell_loading_started", PropertyInfo(Variant::STRING_NAME, "cell_key")));
	ADD_SIGNAL(MethodInfo("cell_loaded", PropertyInfo(Variant::STRING_NAME, "cell_key")));
	ADD_SIGNAL(MethodInfo("cell_activated", PropertyInfo(Variant::STRING_NAME, "cell_key")));
	ADD_SIGNAL(MethodInfo("cell_deactivated", PropertyInfo(Variant::STRING_NAME, "cell_key")));
	ADD_SIGNAL(MethodInfo("cell_unloaded", PropertyInfo(Variant::STRING_NAME, "cell_key")));
	ADD_SIGNAL(MethodInfo("streaming_error", PropertyInfo(Variant::STRING_NAME, "cell_key"), PropertyInfo(Variant::STRING, "error")));
	ADD_SIGNAL(MethodInfo("all_sources_completed", PropertyInfo(Variant::STRING_NAME, "partition")));
	ADD_SIGNAL(MethodInfo("data_layer_state_changed", PropertyInfo(Variant::STRING_NAME, "layer_id"), PropertyInfo(Variant::INT, "old_state"), PropertyInfo(Variant::INT, "new_state")));
	ADD_SIGNAL(MethodInfo("streaming_blocked", PropertyInfo(Variant::STRING_NAME, "partition")));

	BIND_ENUM_CONSTANT(MODE_AUTO);
	BIND_ENUM_CONSTANT(MODE_AUTHORING);
	BIND_ENUM_CONSTANT(MODE_RUNTIME);
	BIND_ENUM_CONSTANT(CELL_UNLOADED);
	BIND_ENUM_CONSTANT(CELL_LOADING);
	BIND_ENUM_CONSTANT(CELL_LOADED);
	BIND_ENUM_CONSTANT(CELL_ACTIVATED);
	BIND_ENUM_CONSTANT(STATE_UNLOADED);
	BIND_ENUM_CONSTANT(STATE_LOADED);
	BIND_ENUM_CONSTANT(STATE_ACTIVATED);
}

VARIANT_ENUM_CAST(WorldPartitionWorld2D::Mode);
VARIANT_ENUM_CAST(WorldPartitionWorld2D::CellState);
VARIANT_ENUM_CAST(WorldPartitionWorld2D::State);

// Live-updates partition infos + logic operator when changed after
// ready; pre-ready assignments are picked up by setup_runtime.
void WorldPartitionWorld2D::set_settings(Ref<WorldPartitionSettings> p_settings) {
	settings = p_settings;
	if (runtime_ready) {
		rebuild_partition_infos();
		core.set_logic_operator(settings.is_valid() ? settings->get_logic_operator() : 0);
	}
}

Ref<WorldPartitionSettings> WorldPartitionWorld2D::get_settings() const {
	return settings;
}

// Replacing the registry after ready re-runs setup (old roots are
// freed in shutdown): registries are immutable snapshots once streaming.
void WorldPartitionWorld2D::set_registry(Ref<WorldPartitionRegistry> p_registry) {
	registry = p_registry;
	if (runtime_ready) {
		shutdown_runtime();
		setup_runtime();
	}
}

Ref<WorldPartitionRegistry> WorldPartitionWorld2D::get_registry() const {
	return registry;
}

void WorldPartitionWorld2D::set_registry_path(const String &p_path) {
	registry_path = p_path;
}

String WorldPartitionWorld2D::get_registry_path() const {
	return registry_path;
}

void WorldPartitionWorld2D::set_mode(int p_mode) {
	if (p_mode != MODE_AUTO && p_mode != MODE_AUTHORING && p_mode != MODE_RUNTIME) {
		UtilityFunctions::push_error("WorldPartitionWorld2D: mode must be 0 (Auto), 1 (Authoring) or 2 (Runtime), keeping the old value.");
		return;
	}
	mode = static_cast<Mode>(p_mode);
}

int WorldPartitionWorld2D::get_mode() const {
	return static_cast<int>(mode);
}

void WorldPartitionWorld2D::set_auto_player_source(bool p_enabled) {
	auto_player_source = p_enabled;
}

bool WorldPartitionWorld2D::get_auto_player_source() const {
	return auto_player_source;
}

void WorldPartitionWorld2D::set_follow_node(const NodePath &p_path) {
	follow_node = p_path;
}

NodePath WorldPartitionWorld2D::get_follow_node() const {
	return follow_node;
}

int WorldPartitionWorld2D::max_concurrent() const {
	return settings.is_valid() ? settings->get_max_concurrent_loads() : 4;
}

double WorldPartitionWorld2D::frame_budget_ms() const {
	return settings.is_valid() ? settings->get_frame_budget_ms() : 4.0;
}

double WorldPartitionWorld2D::dwell_seconds() const {
	return settings.is_valid() ? settings->get_unload_dwell_seconds() : 2.0;
}

double WorldPartitionWorld2D::poll_interval() const {
	return settings.is_valid() ? settings->get_source_poll_interval() : 0.1;
}

double WorldPartitionWorld2D::budget_for(int p_value, double p_default) const {
	(void)p_value;
	return p_default;
}

int WorldPartitionWorld2D::budget_ms_value() const {
	return max_concurrent();
}

// Settings win; with no settings, partitions are derived from the
// registry's cell partitions with default grids (128/256) so
// hand-built registries still stream. HLOD setup infos resolve the
// doubling rule here, once, instead of per-tick in the core.
void WorldPartitionWorld2D::rebuild_partition_infos() {
	std::vector<WPPartitionInfo> infos;
	if (settings.is_valid()) {
		const TypedArray<WorldPartitionPartition> parts = settings->get_partitions();
		for (int i = 0; i < parts.size(); i++) {
			Ref<WorldPartitionPartition> part = parts[i];
			if (!part.is_valid()) {
				continue;
			}
			WPPartitionInfo info;
			info.name = part->get_partition_name();
			info.dimension = part->get_dimension();
			info.is_2d = part->get_is_2d();
			info.cell_size = part->get_cell_size();
			info.loading_range = part->get_loading_range();
			info.origin = part->get_origin();
			info.priority = part->get_priority();
			info.client_only_visible = part->get_client_only_visible();
			info.block_on_slow = part->get_block_on_slow_streaming();
			infos.push_back(info);
		}
	}
	if (infos.empty() && registry.is_valid()) {
		std::set<std::string> seen;
		const TypedArray<WorldPartitionCellDesc> cells = registry->get_cells();
		for (int i = 0; i < cells.size(); i++) {
			Ref<WorldPartitionCellDesc> desc = cells[i];
			if (!desc.is_valid()) {
				continue;
			}
			const std::string pname = String(desc->get_partition()).utf8().get_data();
			if (seen.count(pname) != 0) {
				continue;
			}
			seen.insert(pname);
			WPPartitionInfo info;
			info.name = desc->get_partition();
			infos.push_back(info);
		}
	}
	core.set_partitions(infos);
	// Phase 3: HLOD setup infos per partition (mirror-pass ranges).
	if (settings.is_valid()) {
		const TypedArray<WorldPartitionPartition> hlod_parts = settings->get_partitions();
		for (int i = 0; i < hlod_parts.size(); i++) {
			Ref<WorldPartitionPartition> part = hlod_parts[i];
			if (!part.is_valid()) {
				continue;
			}
			std::vector<WPHLODSetupInfo> sinfos;
			const TypedArray<WorldPartitionHLODSetup> setups = part->get_hlod_setups();
			for (int k = 0; k < setups.size(); k++) {
				Ref<WorldPartitionHLODSetup> setup = setups[k];
				double mult = 1.0;
				for (int m = 0; m <= k; m++) {
					mult *= 2.0;
				}
				WPHLODSetupInfo info;
				info.cell_size = setup.is_valid() && setup->get_cell_size_override() > 0.0 ? setup->get_cell_size_override() : part->get_cell_size() * mult;
				info.loading_range = setup.is_valid() && setup->get_loading_range_override() > 0.0 ? setup->get_loading_range_override() : part->get_loading_range() * mult;
				sinfos.push_back(info);
			}
			core.set_hlod_setups(part->get_partition_name(), sinfos);
		}
	}
}

// Startup does exactly two synchronous loads (registry, bootstrap
// scene) — cell loads are always threaded. Schema mismatch refuses
// to start: streaming garbage is worse than a loud refusal.
void WorldPartitionWorld2D::setup_runtime() {
	if (runtime_ready || setup_failed) {
		return;
	}
	if (registry.is_null() && !registry_path.is_empty()) {
		ResourceLoader *loader = ResourceLoader::get_singleton();
		Ref<Resource> loaded = loader->load(registry_path, "WorldPartitionRegistry");
		if (loaded.is_valid()) {
			registry = Ref<WorldPartitionRegistry>(loaded);
		}
	}
	if (registry.is_null()) {
		UtilityFunctions::push_error("WorldPartitionWorld2D: no registry assigned, streaming is disabled.");
		setup_failed = true;
		return;
	}
	if (registry->get_schema_version() != WorldPartitionRegistry::get_current_schema_version()) {
		UtilityFunctions::push_error("WorldPartitionWorld2D: registry schema_version " + String::num_int64(registry->get_schema_version()) + " does not match supported schema_version " + String::num_int64(WorldPartitionRegistry::get_current_schema_version()) + ", streaming is disabled.");
		setup_failed = true;
		return;
	}
	core.set_cells(registry->get_cells());
	core.set_layer_states(registry->get_layer_instances());
	core.set_layer_hierarchy(registry->get_layer_hierarchy());
	core.set_layer_filters(registry->get_layer_filters());
	core.set_runtime_role(runtime_role);
	core.set_logic_operator(settings.is_valid() ? settings->get_logic_operator() : 0);
	rebuild_partition_infos();

	const String bootstrap_path = registry->get_bootstrap_scene_path();
	if (!bootstrap_path.is_empty()) {
		ResourceLoader *loader = ResourceLoader::get_singleton();
		if (loader->exists(bootstrap_path, "PackedScene")) {
			Ref<Resource> resource = loader->load(bootstrap_path, "PackedScene");
			Ref<PackedScene> scene(resource);
			if (scene.is_valid() && scene->can_instantiate()) {
				Node *bootstrap = scene->instantiate();
				if (bootstrap != nullptr) {
					bootstrap->set_name("Bootstrap");
					add_child(bootstrap);
				}
			}
		} else {
			UtilityFunctions::push_error("WorldPartitionWorld2D: bootstrap scene is missing: " + bootstrap_path);
		}
	}
	runtime_ready = true;
	completion_was_complete = true;
	completion_announced = false;
	set_process(true);
}

// Remove + free synchronously (not queue_free): deferred frees may
// never run at process quit and leak roots at exit. remove_child
// delivers child exit notifications first, so memdelete is safe.
void WorldPartitionWorld2D::shutdown_runtime() {
	for (const auto &kv : cell_root_ids) {
		Node *node = Object::cast_to<Node>(ObjectDB::get_instance(static_cast<ObjectID>(kv.second)));
		if (node != nullptr) {
			// Remove + free now: queue_free at process quit leaks the
			// roots at exit (deferred deletion may never run).
			if (node->get_parent() == this) {
				remove_child(node);
			}
			memdelete(node);
		}
	}
	cell_root_ids.clear();
	loaded_scenes.clear();
	// Drain threaded loads we abandoned (desire dropped while
	// Loading): fetching a terminal result releases the loader's
	// limbo hold instead of leaking the resource at process exit
	// (observed as suite exit leaks on slower CI runners). Loads
	// still in progress at shutdown settle after any status
	// snapshot, so poll briefly for them first (bounded: a stuck
	// loader must not hang exit).
	if (registry.is_valid()) {
		ResourceLoader *loader = ResourceLoader::get_singleton();
		const TypedArray<WorldPartitionCellDesc> cells = registry->get_cells();
		int waited_ms = 0;
		bool pending = true;
		while (pending && waited_ms < 2000) {
			pending = false;
			for (int i = 0; i < cells.size() && !pending; i++) {
				Ref<WorldPartitionCellDesc> desc = cells[i];
				if (desc.is_valid() && !desc->get_scene_path().is_empty() && loader->load_threaded_get_status(desc->get_scene_path()) == ResourceLoader::THREAD_LOAD_IN_PROGRESS) {
					pending = true;
				}
			}
			if (pending) {
				OS::get_singleton()->delay_usec(1000);
				waited_ms++;
			}
		}
		for (int i = 0; i < cells.size(); i++) {
			Ref<WorldPartitionCellDesc> desc = cells[i];
			if (!desc.is_valid() || desc->get_scene_path().is_empty()) {
				continue;
			}
			const ResourceLoader::ThreadLoadStatus status = loader->load_threaded_get_status(desc->get_scene_path());
			if (status == ResourceLoader::THREAD_LOAD_LOADED || status == ResourceLoader::THREAD_LOAD_FAILED || status == ResourceLoader::THREAD_LOAD_INVALID_RESOURCE) {
				loader->load_threaded_get(desc->get_scene_path());
			}
		}
	}
	runtime_ready = false;
	setup_failed = false;
}

// _notification instead of _ready/_process: a script on this node
// defining _ready/_process would replace the C++ virtual it defines
// (and GDScript cannot call super on it). See AGENTS.md 5.1.
void WorldPartitionWorld2D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_READY: {
			const bool runtime = mode == MODE_RUNTIME || (mode == MODE_AUTO && !Engine::get_singleton()->is_editor_hint());
			if (runtime) {
				setup_runtime();
			} else {
				set_process(false);
			}
			break;
		}
		case NOTIFICATION_PROCESS: {
			if (runtime_ready) {
				tick(get_process_delta_time());
			}
			break;
		}
		case NOTIFICATION_EXIT_TREE: {
			if (runtime_ready) {
				shutdown_runtime();
			}
			break;
		}
	}
}

void WorldPartitionWorld2D::register_source_id(uint64_t p_id) {
	if (std::find(source_ids.begin(), source_ids.end(), p_id) == source_ids.end()) {
		source_ids.push_back(p_id);
	}
}

void WorldPartitionWorld2D::unregister_source_id(uint64_t p_id) {
	source_ids.erase(std::remove(source_ids.begin(), source_ids.end(), p_id), source_ids.end());
}

std::vector<WPSourceInfo> WorldPartitionWorld2D::collect_sources() {
	std::vector<WPSourceInfo> out;
	std::vector<uint64_t> alive;
	for (uint64_t id : source_ids) {
		Object *obj = ObjectDB::get_instance(static_cast<ObjectID>(id));
		WorldPartitionSource2D *source = Object::cast_to<WorldPartitionSource2D>(obj);
		if (source == nullptr) {
			continue;
		}
		alive.push_back(id);
		WPSourceInfo info;
		info.position = source->get_source_position();
		info.radius = source->get_effective_radius(0.0);
		info.target_state = source->get_target_state();
		info.priority = source->get_priority();
		info.partitions = source->get_affected_partitions();
		info.include_mode = source->get_include_mode();
		info.enabled = source->is_streaming_enabled();
		info.block_on_slow = source->get_block_on_slow_streaming();
		out.push_back(info);
	}
	source_ids = alive;
	if (auto_player_source && !follow_node.is_empty()) {
		Node *node = get_node_or_null(follow_node);
		Node2D *node2d = Object::cast_to<Node2D>(node);
		if (node2d != nullptr) {
			WPSourceInfo info;
			info.position = Vector3(node2d->get_global_position().x, node2d->get_global_position().y, 0.0);
			info.target_state = WP_ACTIVATED;
			info.priority = 0;
			info.enabled = true;
			out.push_back(info);
		}
	}
	return out;
}

bool WorldPartitionWorld2D::desired_satisfied_for(const WPSourceInfo &p_source) const {
	WPPartitionInfo fallback;
	for (const WPCellRecord *rec : core.all_records()) {
		fallback.name = rec->partition;
		const WPPartitionInfo *part = core.find_partition(rec->partition);
		if (part == nullptr) {
			part = &fallback;
		}
		const double radius = p_source.radius > 0.0 ? p_source.radius : part->loading_range;
		const double dist = WPStreamerCore::distance_to_bounds(p_source.position, rec->bounds, *part);
		if (dist > radius) {
			continue;
		}
		if (p_source.target_state >= WP_ACTIVATED) {
			if (rec->state != WP_CELL_ACTIVATED) {
				return false;
			}
		} else if (rec->state == WP_CELL_UNLOADED || rec->state == WP_CELL_LOADING) {
			return false;
		}
	}
	return true;
}

bool WorldPartitionWorld2D::is_source_completed_id(uint64_t p_id) {
	Object *obj = ObjectDB::get_instance(static_cast<ObjectID>(p_id));
	WorldPartitionSource2D *source = Object::cast_to<WorldPartitionSource2D>(obj);
	if (source == nullptr) {
		return false;
	}
	WPSourceInfo info;
	info.position = source->get_source_position();
	info.radius = source->get_effective_radius(0.0);
	info.target_state = source->get_target_state();
	info.priority = source->get_priority();
	info.partitions = source->get_affected_partitions();
	info.include_mode = source->get_include_mode();
	info.enabled = source->is_streaming_enabled();
	return desired_satisfied_for(info);
}

// Tick order is load-bearing (see docs/architecture.md): poll-desired,
// abandon undesired loads, start loads, compute block-on-slow holds,
// poll/instantiate, activate (incl. already-Loaded), deactivate/unload
// (rechecks HLOD coverage live), sync HLOD cover groups, completion.
void WorldPartitionWorld2D::tick(double p_delta) {
	const uint64_t frame_start_us = Time::get_singleton()->get_ticks_usec();
	scheduler_time += p_delta;
	poll_accumulator += p_delta;
	if (poll_accumulator >= poll_interval()) {
		poll_accumulator = 0.0;
		core.update_desired(collect_sources(), scheduler_time);
	}
	const uint64_t budget_end_us = frame_start_us + static_cast<uint64_t>(frame_budget_ms() * 1000.0);

	// Abandon loads whose desire went away (no threaded get below).
	for (WPCellRecord *rec : core.mutable_records()) {
		if (rec->state == WP_CELL_LOADING && rec->desired_target == WP_UNLOADED) {
			rec->state = WP_CELL_UNLOADED;
			loaded_scenes.erase(String(rec->key).utf8().get_data());
		}
	}

	start_loads();
	compute_held_sources();
	poll_loads(static_cast<double>(budget_end_us));
	activate_loaded_cells(static_cast<double>(budget_end_us));
	deactivate_and_maybe_unload(scheduler_time);
	sync_hlod_groups();
	update_completion();

	const uint64_t frame_end_us = Time::get_singleton()->get_ticks_usec();
	last_frame_ms = static_cast<double>(frame_end_us - frame_start_us) / 1000.0;
	if (last_frame_ms > max_frame_ms_seen) {
		max_frame_ms_seen = last_frame_ms;
	}
}

// Starts in score order up to the concurrency cap. Missing scenes
// emit streaming_error, clear desire and cool down (5 s in
// load_failed_until) instead of retrying every poll. Loads already
// in progress for the same path are adopted, not re-requested.
void WorldPartitionWorld2D::start_loads() {
	int loading = 0;
	for (const WPCellRecord *rec : core.mutable_records()) {
		if (rec->state == WP_CELL_LOADING) {
			loading++;
		}
	}
	const std::vector<WPCellRecord *> pending = core.pending_load_order();
	ResourceLoader *loader = ResourceLoader::get_singleton();
	for (WPCellRecord *rec : pending) {
		if (loading >= max_concurrent()) {
			break;
		}
		const std::string failed_key = String(rec->key).utf8().get_data();
		const auto failed_it = load_failed_until.find(failed_key);
		if (failed_it != load_failed_until.end() && scheduler_time < failed_it->second) {
			continue;
		}
		const String path = rec->desc.is_valid() ? rec->desc->get_scene_path() : String();
		if (path.is_empty() || !loader->exists(path, "PackedScene")) {
			emit_signal("streaming_error", rec->key, "cell scene is missing: " + path);
			// Park it undesired for a while by pinning the dwell timer:
			// retry only happens after a fresh desire cycle, which the
			// dwell in deactivate_and_maybe_unload cannot do for an
			// Unloaded cell, so mark undesired_since far in the future
			// is wrong; instead drop desire via a one-shot: keep it
			// desired but Unloaded would hot-loop, so clear desire.
			rec->desired_target = WP_UNLOADED;
			rec->has_desired = false;
			rec->undesired_since = scheduler_time;
			load_failed_until[String(rec->key).utf8().get_data()] = scheduler_time + 5.0;
			continue;
		}
		const ResourceLoader::ThreadLoadStatus status = loader->load_threaded_get_status(path);
		if (status == ResourceLoader::THREAD_LOAD_LOADED || status == ResourceLoader::THREAD_LOAD_IN_PROGRESS) {
			rec->state = WP_CELL_LOADING;
			loading++;
			core.max_concurrent_seen = std::max(core.max_concurrent_seen, loading);
			emit_signal("cell_loading_started", rec->key);
			continue;
		}
		const Error err = loader->load_threaded_request(path, "PackedScene");
		if (err != OK) {
			emit_signal("streaming_error", rec->key, "threaded load request failed for: " + path);
			rec->desired_target = WP_UNLOADED;
			rec->has_desired = false;
			rec->undesired_since = scheduler_time;
			load_failed_until[String(rec->key).utf8().get_data()] = scheduler_time + 5.0;
			continue;
		}
		rec->state = WP_CELL_LOADING;
		loading++;
		core.max_concurrent_seen = std::max(core.max_concurrent_seen, loading);
		emit_signal("cell_loading_started", rec->key);
	}
}

// Non-CellRoot scene roots get wrapped in a fresh CellRoot.
// Identity (key/partition/level) is stamped from the descriptor
// when the scene root lacks it. Delta replay happens here: removals
// always, respawn only without delta_apply (callable owns it).
// The root instance id is captured BEFORE any user callable runs.
bool WorldPartitionWorld2D::try_instantiate(const StringName &p_key, Ref<PackedScene> p_scene) {
	const uint64_t start_us = Time::get_singleton()->get_ticks_usec();
	Node *instance = p_scene->instantiate();
	if (instance == nullptr) {
		emit_signal("streaming_error", p_key, "cell scene failed to instantiate.");
		return false;
	}
	WorldPartitionCellRoot2D *root = Object::cast_to<WorldPartitionCellRoot2D>(instance);
	if (root == nullptr) {
		WorldPartitionCellRoot2D *wrapper = memnew(WorldPartitionCellRoot2D);
		wrapper->add_child(instance);
		root = wrapper;
	} else {
		if (root->get_cell_key().is_empty()) {
			root->set_cell_key(p_key);
		}
	}
	// Fill identity from the descriptor when the scene root lacks it.
	for (WPCellRecord *rec : core.mutable_records()) {
		if (rec->key == p_key) {
			if (root->get_partition().is_empty()) {
				root->set_partition(rec->partition);
			}
			if (root->get_level() == 0 && rec->level != 0) {
				root->set_level(rec->level);
			}
			break;
		}
	}
	root->capture_authored_state();
	add_child(root);
	// Capture the id before any user callable (delta_apply) runs:
	// a handler freeing the root must not leave a dangling read here.
	const uint64_t root_instance_id = root->get_instance_id();
	{
		const std::string delta_key = String(p_key).utf8().get_data();
		const auto delta_it = delta_store.find(delta_key);
		if (delta_it != delta_store.end()) {
			if (delta_apply.is_valid()) {
				root->apply_harvest_removals(delta_it->second);
				delta_apply.call(p_key, delta_it->second);
			} else {
				root->apply_harvest_delta(delta_it->second);
			}
		}
	}
	cell_root_ids[String(p_key).utf8().get_data()] = root_instance_id;
	const uint64_t end_us = Time::get_singleton()->get_ticks_usec();
	core.instantiate_count++;
	core.total_instantiate_ms += static_cast<double>(end_us - start_us) / 1000.0;
	return true;
}

// load_threaded_get is legal only in THREAD_LOAD_LOADED state
// (harness counters pin violations at 0). Budget rule: the first
// instantiation of a tick always progresses (a tiny budget must
// not starve the world); later ones wait in loaded_scenes.
// Block-on-slow held sources stay Loaded instead of activating.
void WorldPartitionWorld2D::poll_loads(double p_budget_end_ms) {
	const uint64_t budget_end_us = static_cast<uint64_t>(p_budget_end_ms);
	ResourceLoader *loader = ResourceLoader::get_singleton();
	bool instantiated_this_tick = false;
	std::vector<StringName> loading_keys;
	for (const WPCellRecord *rec : core.mutable_records()) {
		if (rec->state == WP_CELL_LOADING) {
			loading_keys.push_back(rec->key);
		}
	}
	for (const StringName &key : loading_keys) {
		// Handlers run on signals below; re-validate by key each time.
		if (!core.has_cell(key)) {
			continue;
		}
		const int state = core.get_cell_state(key);
		if (state != WP_CELL_LOADING) {
			continue;
		}
		WPCellRecord *rec = nullptr;
		for (WPCellRecord *candidate : core.mutable_records()) {
			if (candidate->key == key) {
				rec = candidate;
				break;
			}
		}
		if (rec == nullptr || !rec->desc.is_valid()) {
			continue;
		}
		const String path = rec->desc->get_scene_path();
		const std::string ks = String(key).utf8().get_data();
		Ref<PackedScene> scene = loaded_scenes.count(ks) != 0 ? loaded_scenes[ks] : Ref<PackedScene>();
		if (!scene.is_valid()) {
			const ResourceLoader::ThreadLoadStatus status = loader->load_threaded_get_status(path);
			if (status == ResourceLoader::THREAD_LOAD_IN_PROGRESS) {
				continue;
			}
			if (status == ResourceLoader::THREAD_LOAD_FAILED || status == ResourceLoader::THREAD_LOAD_INVALID_RESOURCE) {
				rec->state = WP_CELL_UNLOADED;
				rec->desired_target = WP_UNLOADED;
				rec->has_desired = false;
				rec->undesired_since = scheduler_time;
				load_failed_until[String(rec->key).utf8().get_data()] = scheduler_time + 5.0;
				emit_signal("streaming_error", key, "threaded load failed for: " + path);
				continue;
			}
			// Only now is threaded_get legal.
			Ref<Resource> resource = loader->load_threaded_get(path);
			scene = Ref<PackedScene>(resource);
			if (!scene.is_valid()) {
				rec->state = WP_CELL_UNLOADED;
				rec->desired_target = WP_UNLOADED;
				rec->has_desired = false;
				rec->undesired_since = scheduler_time;
				load_failed_until[String(rec->key).utf8().get_data()] = scheduler_time + 5.0;
				emit_signal("streaming_error", key, "threaded load returned no PackedScene for: " + path);
				continue;
			}
			loaded_scenes[ks] = scene;
		}
		const uint64_t now_us = Time::get_singleton()->get_ticks_usec();
		if (now_us > budget_end_us && instantiated_this_tick) {
			// Budget spent: the loaded scene waits in loaded_scenes
			// and instantiates next frame. The first cell of a frame
			// always progresses, so a tiny budget cannot starve.
			continue;
		}
		loaded_scenes.erase(ks);
		if (try_instantiate(key, scene)) {
			instantiated_this_tick = true;
			core.set_cell_state(key, WP_CELL_LOADED);
			emit_signal("cell_loaded", key);
			// Re-validate: a signal handler may have freed this world.
			if (!core.has_cell(key)) {
				continue;
			}
			bool activation_held = false;
			for (const WPCellRecord *held_rec : core.all_records()) {
				if (held_rec->key == key && held_rec->block_on_slow && held_rec->source_index >= 0 && held_source_indices.count(held_rec->source_index) != 0) {
					activation_held = true;
					break;
				}
			}
			if (core.get_desired_target(key) >= WP_ACTIVATED && !activation_held) {
				const auto it = cell_root_ids.find(ks);
				if (it != cell_root_ids.end()) {
					Object *obj = ObjectDB::get_instance(static_cast<ObjectID>(it->second));
					WorldPartitionCellRoot2D *root = Object::cast_to<WorldPartitionCellRoot2D>(obj);
					if (root != nullptr) {
						root->apply_activated_state();
					}
				}
				core.set_cell_state(key, WP_CELL_ACTIVATED);
				emit_signal("cell_activated", key);
			} else {
				const auto it = cell_root_ids.find(ks);
				if (it != cell_root_ids.end()) {
					Object *obj = ObjectDB::get_instance(static_cast<ObjectID>(it->second));
					WorldPartitionCellRoot2D *root = Object::cast_to<WorldPartitionCellRoot2D>(obj);
					if (root != nullptr) {
						root->apply_loaded_state();
					}
				}
			}
		} else {
			core.set_cell_state(key, WP_CELL_UNLOADED);
		}
	}
}

// Runs after activation in the tick (swap order). HLOD cells
// recheck covered-detail state live so a detail that activated in
// poll_loads this tick replaces its HLOD in the same tick.
// Unload requires dwell expiry AND no uncaptured runtime changes:
// delta_gather auto-captures, otherwise one warning and the cell
// is held Loaded (FR-33 refusal).
void WorldPartitionWorld2D::deactivate_and_maybe_unload(double p_now) {
	std::vector<StringName> keys;
	for (const WPCellRecord *rec : core.mutable_records()) {
		keys.push_back(rec->key);
	}
	for (const StringName &key : keys) {
		if (!core.has_cell(key)) {
			continue;
		}
		WPCellRecord *rec = nullptr;
		for (WPCellRecord *candidate : core.mutable_records()) {
			if (candidate->key == key) {
				rec = candidate;
				break;
			}
		}
		if (rec == nullptr) {
			continue;
		}
		const std::string ks = String(key).utf8().get_data();
		if (rec->state == WP_CELL_ACTIVATED && (rec->desired_target < WP_ACTIVATED || (rec->is_hlod && core.is_covered_by_activated_detail(key)))) {
			const auto it = cell_root_ids.find(ks);
			if (it != cell_root_ids.end()) {
				Object *obj = ObjectDB::get_instance(static_cast<ObjectID>(it->second));
				WorldPartitionCellRoot2D *root = Object::cast_to<WorldPartitionCellRoot2D>(obj);
				if (root != nullptr) {
					root->apply_loaded_state();
				}
			}
			core.set_cell_state(key, WP_CELL_LOADED);
			emit_signal("cell_deactivated", key);
			if (!core.has_cell(key)) {
				continue;
			}
		}
		// Re-fetch after the signal.
		rec = nullptr;
		for (WPCellRecord *candidate : core.mutable_records()) {
			if (candidate->key == key) {
				rec = candidate;
				break;
			}
		}
		if (rec != nullptr && rec->state == WP_CELL_LOADED && rec->desired_target == WP_UNLOADED) {
			const double since = rec->undesired_since < 0.0 ? p_now : rec->undesired_since;
			WorldPartitionCellRoot2D *delta_root = live_root_for(ks);
			if (delta_root != nullptr && delta_root->has_content_changes() && delta_store.count(ks) == 0) {
				if (delta_gather.is_valid()) {
					capture_cell_delta(key);
				} else {
					if (delta_warned.insert(ks).second) {
						UtilityFunctions::push_warning("WorldPartitionWorld2D: cell " + String(key) + " has runtime changes that are not captured; unload refused until capture_cell_delta() is called or a delta_gather callable is set.");
					}
					continue;
				}
			}
			if (p_now - since >= dwell_seconds()) {
				const auto it = cell_root_ids.find(ks);
				if (it != cell_root_ids.end()) {
					Object *obj = ObjectDB::get_instance(static_cast<ObjectID>(it->second));
					if (obj != nullptr) {
						Node *node = Object::cast_to<Node>(obj);
						if (node != nullptr) {
							node->queue_free();
						}
					}
					cell_root_ids.erase(it);
				}
				core.set_cell_state(key, WP_CELL_UNLOADED);
				emit_signal("cell_unloaded", key);
			}
		}
	}
}

// Edge-triggered: fires once per partition on the
// incomplete->complete transition. Starts complete so a world that
// begins complete never emits at startup.
void WorldPartitionWorld2D::update_completion() {
	bool complete = true;
	bool any_desired = false;
	std::set<std::string> partitions_seen;
	for (const WPCellRecord *rec : core.mutable_records()) {
		partitions_seen.insert(String(rec->partition).utf8().get_data());
		if (rec->desired_target == WP_UNLOADED) {
			continue;
		}
		any_desired = true;
		if (rec->state == WP_CELL_LOADING || rec->state == WP_CELL_UNLOADED) {
			complete = false;
		} else if (rec->desired_target >= WP_ACTIVATED && rec->state != WP_CELL_ACTIVATED) {
			complete = false;
		}
	}
	// Edge-triggered, but a cache-hit load can land ACTIVATED in the
	// very first tick (desired set and activation in one tick), so an
	// incomplete state may never be observed: also announce the first
	// complete observation that has a desired set. Empty-desire worlds
	// stay silent (the any_desired gate), as before.
	if (complete && any_desired && (!completion_was_complete || !completion_announced)) {
		for (const std::string &pname : partitions_seen) {
			emit_signal("all_sources_completed", StringName(pname.c_str()));
		}
		if (partitions_seen.empty()) {
			emit_signal("all_sources_completed", StringName("Main"));
		}
		completion_announced = true;
	}
	if (!complete) {
		completion_announced = false;
	}
	completion_was_complete = complete;
}

// Only actual changes return true and emit the signal. Desire is
// recomputed immediately so hierarchy/operator effects are framed
// this tick; the cell flips themselves happen in the tick passes
// (activate/deactivate), never inside this setter.
bool WorldPartitionWorld2D::set_data_layer_runtime_state(const StringName &p_layer_id, int p_state) {
	if (p_state < STATE_UNLOADED || p_state > STATE_ACTIVATED) {
		UtilityFunctions::push_error("WorldPartitionWorld2D: data layer state must be 0 (Unloaded), 1 (Loaded) or 2 (Activated), keeping the old value.");
		return false;
	}
	int old_state = 0;
	const bool changed = core.set_layer_state(p_layer_id, p_state, old_state);
	if (changed) {
		emit_signal("data_layer_state_changed", p_layer_id, old_state, p_state);
		// Recompute desire under the new cap on the next poll; an
		// immediate recompute keeps tests deterministic.
		core.update_desired(collect_sources(), scheduler_time);
	}
	return changed;
}

int WorldPartitionWorld2D::get_data_layer_runtime_state(const StringName &p_layer_id) const {
	return const_cast<WPStreamerCore &>(core).get_layer_state(p_layer_id);
}

int WorldPartitionWorld2D::get_data_layer_effective_state(const StringName &p_layer_id) const {
	return const_cast<WPStreamerCore &>(core).get_layer_effective_state(p_layer_id);
}

void WorldPartitionWorld2D::force_load_cells_around(const Vector3 &p_position, double p_radius, int p_target_state) {
	if (!Math::is_finite(p_radius) || p_radius < 0.0) {
		UtilityFunctions::push_error("WorldPartitionWorld2D: radius must be a finite number >= 0.");
		return;
	}
	const int target = p_target_state < STATE_LOADED ? STATE_LOADED : (p_target_state > STATE_ACTIVATED ? STATE_ACTIVATED : p_target_state);
	for (WPCellRecord *rec : core.mutable_records()) {
		const WPPartitionInfo *part = core.find_partition(rec->partition);
		WPPartitionInfo fallback;
		fallback.name = rec->partition;
		if (part == nullptr) {
			part = &fallback;
		}
		if (WPStreamerCore::distance_to_bounds(p_position, rec->bounds, *part) <= p_radius) {
			core.pin_cell(rec->key, true, target);
		}
	}
	core.update_desired(collect_sources(), scheduler_time);
}

void WorldPartitionWorld2D::pin_cell(const StringName &p_key, bool p_pinned) {
	core.pin_cell(p_key, p_pinned, WP_ACTIVATED);
	core.update_desired(collect_sources(), scheduler_time);
}

int WorldPartitionWorld2D::get_cell_state(const StringName &p_key) const {
	return core.get_cell_state(p_key);
}

bool WorldPartitionWorld2D::is_cell_activated(const StringName &p_key) const {
	return core.get_cell_state(p_key) == WP_CELL_ACTIVATED;
}

PackedStringArray WorldPartitionWorld2D::get_activated_cell_keys() const {
	PackedStringArray out;
	for (const WPCellRecord *rec : core.all_records()) {
		if (rec->state == WP_CELL_ACTIVATED) {
			out.append(String(rec->key));
		}
	}
	const PackedStringArray sorted = out;
	return sorted;
}

// The source argument is a Variant on purpose: a typed Node*
// bound parameter would dereference freed script references
// before our code runs (AGENTS 5.3). Resolve by instance id via
// live_object; freed/wrong-type values refuse loudly once.
bool WorldPartitionWorld2D::is_streaming_completed(const Variant &p_source) {
	if (p_source.get_type() == Variant::NIL) {
		// All sources: complete when nothing desired is pending.
		for (const WPCellRecord *rec : core.mutable_records()) {
			if (rec->desired_target == WP_UNLOADED) {
				continue;
			}
			if (rec->state == WP_CELL_LOADING || rec->state == WP_CELL_UNLOADED) {
				return false;
			}
			if (rec->desired_target >= WP_ACTIVATED && rec->state != WP_CELL_ACTIVATED) {
				return false;
			}
		}
		return true;
	}
	WorldPartitionSource2D *source = live_object<WorldPartitionSource2D>(p_source);
	if (source == nullptr) {
		UtilityFunctions::push_error("WorldPartitionWorld2D: is_streaming_completed source must be a live WorldPartitionSource2D.");
		return false;
	}
	WPSourceInfo info;
	info.position = source->get_source_position();
	info.radius = source->get_effective_radius(0.0);
	info.target_state = source->get_target_state();
	info.priority = source->get_priority();
	info.partitions = source->get_affected_partitions();
	info.include_mode = source->get_include_mode();
	info.enabled = source->is_streaming_enabled();
	return desired_satisfied_for(info);
}

// The stats dictionary is an acceptance contract (AC-8/9):
// sync_cell_loads/threaded_get_violations must stay 0 and
// max_concurrent_seen is the cap watermark.
Dictionary WorldPartitionWorld2D::get_streaming_stats() const {
	Dictionary stats;
	int unloaded = 0;
	int loading = 0;
	int loaded = 0;
	int activated = 0;
	std::set<std::string> parts;
	for (const WPCellRecord *rec : core.all_records()) {
		parts.insert(String(rec->partition).utf8().get_data());
		switch (rec->state) {
			case WP_CELL_LOADING:
				loading++;
				break;
			case WP_CELL_LOADED:
				loaded++;
				break;
			case WP_CELL_ACTIVATED:
				activated++;
				break;
			default:
				unloaded++;
				break;
		}
	}
	PackedStringArray partition_names;
	for (const std::string &pname : parts) {
		partition_names.append(String(pname.c_str()));
	}
	stats["unloaded"] = unloaded;
	stats["loading"] = loading;
	stats["loaded"] = loaded;
	stats["activated"] = activated;
	stats["pending_loads"] = loading;
	stats["partitions"] = partition_names;
	stats["active_sources"] = static_cast<int>(const_cast<WorldPartitionWorld2D *>(this)->collect_sources().size());
	stats["max_concurrent_loads"] = max_concurrent();
	stats["max_concurrent_seen"] = core.max_concurrent_seen;
	stats["sync_cell_loads"] = core.sync_cell_loads;
	stats["threaded_get_violations"] = core.threaded_get_violations;
	stats["instantiate_count"] = core.instantiate_count;
	stats["total_instantiate_ms"] = core.total_instantiate_ms;
	stats["last_frame_ms"] = last_frame_ms;
	stats["max_frame_ms"] = max_frame_ms_seen;
	stats["frame_budget_ms"] = frame_budget_ms();
	stats["cells_total"] = static_cast<int>(core.all_records().size());
	stats["runtime_role"] = runtime_role;
	stats["captured_deltas"] = static_cast<int>(delta_store.size());
	return stats;
}

// ---- Phase 2: runtime role, delta interface, block-on-slow ----

void WorldPartitionWorld2D::set_runtime_role(int p_role) {
	{
		if (p_role != 0 && p_role != 1) {
			{
				UtilityFunctions::push_error("WorldPartitionWorld2D: runtime_role must be 0 (Client) or 1 (Server), keeping the old value.");
				return;
			}
		}
		runtime_role = p_role;
		if (runtime_ready) {
			{
				core.set_runtime_role(runtime_role);
				core.update_desired(collect_sources(), scheduler_time);
			}
		}
	}
}

int WorldPartitionWorld2D::get_runtime_role() const {
	{
		return runtime_role;
	}
}

void WorldPartitionWorld2D::set_delta_gather(const Callable &p_callable) {
	{
		delta_gather = p_callable;
	}
}

Callable WorldPartitionWorld2D::get_delta_gather() const {
	{
		return delta_gather;
	}
}

void WorldPartitionWorld2D::set_delta_apply(const Callable &p_callable) {
	{
		delta_apply = p_callable;
	}
}

Callable WorldPartitionWorld2D::get_delta_apply() const {
	{
		return delta_apply;
	}
}

WorldPartitionCellRoot2D *WorldPartitionWorld2D::live_root_for(const std::string &p_key) {
	{
		const auto it = cell_root_ids.find(p_key);
		if (it == cell_root_ids.end()) {
			{
				return nullptr;
			}
		}
		Object *obj = ObjectDB::get_instance(static_cast<ObjectID>(it->second));
		return Object::cast_to<WorldPartitionCellRoot2D>(obj);
	}
}

// A block-on-slow source is held while ANY of its desired cells
// is Unloaded/Loading. streaming_blocked fires once per hold
// engagement per partition (loading screens show/hide on it).
void WorldPartitionWorld2D::compute_held_sources() {
	{
		held_source_indices.clear();
		for (const WPCellRecord *rec : core.all_records()) {
			{
				if (rec->block_on_slow && rec->source_index >= 0 && rec->desired_target >= WP_LOADED && (rec->state == WP_CELL_UNLOADED || rec->state == WP_CELL_LOADING)) {
					{
						held_source_indices.insert(rec->source_index);
					}
				}
			}
		}
		std::set<std::string> now_blocked;
		for (const WPCellRecord *rec : core.all_records()) {
			{
				if (rec->block_on_slow && rec->source_index >= 0 && held_source_indices.count(rec->source_index) != 0) {
					{
						now_blocked.insert(String(rec->partition).utf8().get_data());
					}
				}
			}
		}
		for (const std::string &pname : now_blocked) {
			{
				if (blocked_partitions_active.count(pname) == 0) {
					{
						emit_signal("streaming_blocked", StringName(pname.c_str()));
					}
				}
			}
		}
		blocked_partitions_active = now_blocked;
	}
}

// Catches Loaded->Activated transitions poll_loads cannot see:
// target raised after instantiation (source target_state change,
// layer release). Same block-on-slow gate and budget rule.
void WorldPartitionWorld2D::activate_loaded_cells(double p_budget_end_us) {
	{
		const uint64_t budget_end_us = static_cast<uint64_t>(p_budget_end_us);
		bool progressed = false;
		std::vector<StringName> keys;
		for (const WPCellRecord *rec : core.all_records()) {
			{
				keys.push_back(rec->key);
			}
		}
		for (const StringName &key : keys) {
			{
				if (!core.has_cell(key) || core.get_cell_state(key) != WP_CELL_LOADED || core.get_desired_target(key) < WP_ACTIVATED) {
					{
						continue;
					}
				}
				const WPCellRecord *found = nullptr;
				for (const WPCellRecord *candidate : core.all_records()) {
					{
						if (candidate->key == key) {
							{
								found = candidate;
								break;
							}
						}
					}
				}
				if (found != nullptr && found->block_on_slow && found->source_index >= 0 && held_source_indices.count(found->source_index) != 0) {
					{
						continue;
					}
				}
				if (progressed && Time::get_singleton()->get_ticks_usec() > budget_end_us) {
					{
						break;
					}
				}
				WorldPartitionCellRoot2D *root = live_root_for(String(key).utf8().get_data());
				if (root != nullptr) {
					{
						root->apply_activated_state();
					}
				}
				core.set_cell_state(key, WP_CELL_ACTIVATED);
				progressed = true;
				emit_signal("cell_activated", key);
			}
		}
	}
}

// delta_gather replaces the default harvest entirely; a
// non-Dictionary return stores nothing so the unload refusal
// stays armed. Clearing the warned-set re-arms the one warning.
Dictionary WorldPartitionWorld2D::capture_cell_delta(const StringName &p_key) {
	{
		const std::string ks = String(p_key).utf8().get_data();
		Dictionary result;
		if (delta_gather.is_valid()) {
			{
				Variant returned = delta_gather.call(p_key);
				if (returned.get_type() != Variant::DICTIONARY) {
					{
						UtilityFunctions::push_error("WorldPartitionWorld2D: delta_gather must return a Dictionary, nothing stored.");
						return Dictionary();
					}
				}
				result = Dictionary(returned);
			}
		} else {
			{
				WorldPartitionCellRoot2D *root = live_root_for(ks);
				if (root == nullptr) {
					{
						return Dictionary();
					}
				}
				result = root->harvest_delta();
			}
		}
		delta_store[ks] = result;
		delta_warned.erase(ks);
		return result;
	}
}

Variant WorldPartitionWorld2D::get_cell_delta(const StringName &p_key) const {
	{
		const auto it = delta_store.find(String(p_key).utf8().get_data());
		if (it == delta_store.end()) {
			{
				return Variant();
			}
		}
		return Variant(it->second);
	}
}

// Stores first, then applies to the live root if present.
// With delta_apply set, replay is removals-only and the callable
// owns respawning; without it, bare respawns may warn per node.
bool WorldPartitionWorld2D::apply_cell_delta(const StringName &p_key, const Dictionary &p_delta) {
	{
		if (!core.has_cell(p_key)) {
			{
				UtilityFunctions::push_error("WorldPartitionWorld2D: apply_cell_delta for unknown cell " + String(p_key) + ".");
				return false;
			}
		}
		const std::string ks = String(p_key).utf8().get_data();
		delta_store[ks] = p_delta;
		WorldPartitionCellRoot2D *root = live_root_for(ks);
		if (root != nullptr) {
			{
				if (delta_apply.is_valid()) {
					root->apply_harvest_removals(p_delta);
					delta_apply.call(p_key, p_delta);
				} else {
					root->apply_harvest_delta(p_delta);
				}
			}
		}
		return true;
	}
}

// Whole-store binary Variant via store_var: sized by changes,
// not world size. Per-cell files remain the game's choice (FR-32).
bool WorldPartitionWorld2D::save_deltas_to_file(const String &p_path) {
	{
		Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::WRITE);
		if (!file.is_valid()) {
			{
				UtilityFunctions::push_error("WorldPartitionWorld2D: cannot open delta file for writing: " + p_path);
				return false;
			}
		}
		Dictionary out;
		for (const auto &kv : delta_store) {
			{
				out[String(kv.first.c_str())] = kv.second;
			}
		}
		return file->store_var(out);
	}
}

bool WorldPartitionWorld2D::load_deltas_from_file(const String &p_path) {
	{
		Ref<FileAccess> file = FileAccess::open(p_path, FileAccess::READ);
		if (!file.is_valid()) {
			{
				UtilityFunctions::push_error("WorldPartitionWorld2D: cannot open delta file for reading: " + p_path);
				return false;
			}
		}
		Variant loaded = file->get_var();
		if (loaded.get_type() != Variant::DICTIONARY) {
			{
				UtilityFunctions::push_error("WorldPartitionWorld2D: delta file does not contain a Dictionary: " + p_path);
				return false;
			}
		}
		const Dictionary dict = Dictionary(loaded);
		delta_store.clear();
		const Array keys = dict.keys();
		for (int i = 0; i < keys.size(); i++) {
			{
				const StringName id = keys[i];
				delta_store[String(id).utf8().get_data()] = Dictionary(dict.get(id, Dictionary()));
			}
		}
		return true;
	}
}

// Per-detail cover groups hide exactly while their detail cell
// is Activated. Runs after activation+deactivation so sampled
// frames never show both or neither for a sub-region.
void WorldPartitionWorld2D::sync_hlod_groups() {
	{
		for (const WPCellRecord *rec : core.all_records()) {
			{
				if (!rec->is_hlod) {
					{
						continue;
					}
				}
				WorldPartitionCellRoot2D *root = live_root_for(String(rec->key).utf8().get_data());
				if (root == nullptr) {
					{
						continue;
					}
				}
				for (const StringName &detail_key : core.covering_detail_keys(rec->key)) {
					{
						const bool covered_active = core.get_cell_state(detail_key) == WP_CELL_ACTIVATED;
						root->set_cover_group_visible(detail_key, !covered_active);
					}
				}
			}
		}
	}
}

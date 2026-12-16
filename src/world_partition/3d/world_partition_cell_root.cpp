#include "world_partition/3d/world_partition_cell_root.hpp"

#include <godot_cpp/classes/area3d.hpp>
#include <godot_cpp/classes/class_db_singleton.hpp>
#include <godot_cpp/classes/collision_object3d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/navigation_region3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <functional>
#include <set>

#include "live_object.hpp"

void WorldPartitionCellRoot::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_cell_key", "cell_key"), &WorldPartitionCellRoot::set_cell_key);
	ClassDB::bind_method(D_METHOD("get_cell_key"), &WorldPartitionCellRoot::get_cell_key);
	ClassDB::bind_method(D_METHOD("set_partition", "partition"), &WorldPartitionCellRoot::set_partition);
	ClassDB::bind_method(D_METHOD("get_partition"), &WorldPartitionCellRoot::get_partition);
	ClassDB::bind_method(D_METHOD("set_level", "level"), &WorldPartitionCellRoot::set_level);
	ClassDB::bind_method(D_METHOD("get_level"), &WorldPartitionCellRoot::get_level);
	ClassDB::bind_method(D_METHOD("set_actor_guids", "actor_guids"), &WorldPartitionCellRoot::set_actor_guids);
	ClassDB::bind_method(D_METHOD("get_actor_guids"), &WorldPartitionCellRoot::get_actor_guids);
	ClassDB::bind_method(D_METHOD("capture_authored_state"), &WorldPartitionCellRoot::capture_authored_state);
	ClassDB::bind_method(D_METHOD("apply_loaded_state"), &WorldPartitionCellRoot::apply_loaded_state);
	ClassDB::bind_method(D_METHOD("apply_activated_state"), &WorldPartitionCellRoot::apply_activated_state);
	ClassDB::bind_method(D_METHOD("set_cover_group_visible", "detail_key", "visible"), &WorldPartitionCellRoot::set_cover_group_visible);
	ClassDB::bind_method(D_METHOD("has_content_changes"), &WorldPartitionCellRoot::has_content_changes);
	ClassDB::bind_method(D_METHOD("harvest_delta"), &WorldPartitionCellRoot::harvest_delta);
	ClassDB::bind_method(D_METHOD("apply_harvest_delta", "delta"), &WorldPartitionCellRoot::apply_harvest_delta);
	ClassDB::bind_method(D_METHOD("apply_harvest_removals", "delta"), &WorldPartitionCellRoot::apply_harvest_removals);

	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "cell_key"), "set_cell_key", "get_cell_key");
	ADD_PROPERTY(PropertyInfo(Variant::STRING_NAME, "partition"), "set_partition", "get_partition");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "level", PROPERTY_HINT_RANGE, "0,30,1,or_greater"), "set_level", "get_level");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "actor_guids"), "set_actor_guids", "get_actor_guids");
}

void WorldPartitionCellRoot::set_cell_key(const StringName &p_key) {
	cell_key = p_key;
}

StringName WorldPartitionCellRoot::get_cell_key() const {
	return cell_key;
}

void WorldPartitionCellRoot::set_partition(const StringName &p_partition) {
	partition = p_partition;
}

StringName WorldPartitionCellRoot::get_partition() const {
	return partition;
}

void WorldPartitionCellRoot::set_level(int p_level) {
	if (p_level < 0) {
		UtilityFunctions::push_error("WorldPartitionCellRoot: level must be >= 0, keeping the old value.");
		return;
	}
	level = p_level;
}

int WorldPartitionCellRoot::get_level() const {
	return level;
}

void WorldPartitionCellRoot::set_actor_guids(const PackedStringArray &p_guids) {
	actor_guids = p_guids;
}

PackedStringArray WorldPartitionCellRoot::get_actor_guids() const {
	return actor_guids;
}

static void collect_paths(Node *p_node, const String &p_prefix, std::map<uint64_t, String> &p_out, const std::set<String> *p_skip_paths, std::map<String, String> *p_out_guids, const std::set<String> *p_skip_guids) {
	const TypedArray<Node> children = p_node->get_children();
	for (int i = 0; i < children.size(); i++) {
		Node *child = live_object<Node>(children[i]);
		if (child == nullptr) {
			continue;
		}
		const String child_name = String(child->get_name());
		const String child_path = p_prefix.is_empty() ? child_name : p_prefix + String("/") + child_name;
		if (p_skip_paths == nullptr || p_skip_paths->count(child_path) == 0) {
			p_out[child->get_instance_id()] = child_path;
		}
		if (p_out_guids != nullptr && child->has_meta("wp_guid")) {
			const String guid = String(child->get_meta("wp_guid"));
			if (!guid.is_empty() && (p_skip_guids == nullptr || p_skip_guids->count(guid) == 0)) {
				(*p_out_guids)[guid] = child_path;
			}
		}
		collect_paths(child, child_path, p_out, p_skip_paths, p_out_guids, p_skip_guids);
	}
}

static void walk_nodes(Node *p_root, const std::function<void(Node *)> &p_fn) {
	p_fn(p_root);
	const TypedArray<Node> children = p_root->get_children();
	for (int i = 0; i < children.size(); i++) {
		Node *child = live_object<Node>(children[i]);
		if (child != nullptr) {
			walk_nodes(child, p_fn);
		}
	}
}

// Snapshot everything activation must restore: typed flags per
// node id, every descendant's relative path, and wp_guid -> path
// for stamped content roots (the delta baseline).
void WorldPartitionCellRoot::capture_authored_state() {
	authored.clear();
	authored_paths.clear();
	authored_guid_paths.clear();
	collect_paths(this, String(), authored_paths, nullptr, &authored_guid_paths, nullptr);
	root_authored_visible = is_visible();
	root_authored_process_mode = static_cast<int>(get_process_mode());
	walk_nodes(this, [this](Node *node) {
		Dictionary entry;
		bool relevant = false;
		if (CollisionShape3D *shape = Object::cast_to<CollisionShape3D>(node)) {
			entry["disabled"] = shape->is_disabled();
			relevant = true;
		}
		if (Area3D *area = Object::cast_to<Area3D>(node)) {
			entry["monitoring"] = area->is_monitoring();
			entry["monitorable"] = area->is_monitorable();
			relevant = true;
		}
		if (NavigationRegion3D *nav = Object::cast_to<NavigationRegion3D>(node)) {
			entry["nav_enabled"] = nav->is_enabled();
			relevant = true;
		}
		if (relevant) {
			authored[static_cast<int64_t>(node->get_instance_id())] = entry;
		}
	});
	captured = true;
}

// Loaded = invisible + process-disabled root, shapes/areas
// deferred off, navigation off (2D also: every TileMapLayer off,
// which stops its collision/navigation/rendering in one switch).
void WorldPartitionCellRoot::apply_loaded_state() {
	if (!captured) {
		capture_authored_state();
	}
	set_visible(false);
	set_process_mode(Node::PROCESS_MODE_DISABLED);
	const Array keys = authored.keys();
	for (int i = 0; i < keys.size(); i++) {
		const ObjectID id = static_cast<ObjectID>(static_cast<int64_t>(keys[i]));
		Node *node = Object::cast_to<Node>(ObjectDB::get_instance(id));
		if (node == nullptr) {
			continue;
		}
		if (CollisionShape3D *shape = Object::cast_to<CollisionShape3D>(node)) {
			shape->set_deferred("disabled", true);
		}
		if (Area3D *area = Object::cast_to<Area3D>(node)) {
			area->set_deferred("monitoring", false);
			area->set_deferred("monitorable", false);
		}
		if (NavigationRegion3D *nav = Object::cast_to<NavigationRegion3D>(node)) {
			nav->set_enabled(false);
		}
	}
}

// Restores captured authored values exactly (deferred writes
// for shapes/areas land on the next physics frame). Authored-off
// content stays off — capture is what makes this safe both ways.
void WorldPartitionCellRoot::apply_activated_state() {
	if (!captured) {
		capture_authored_state();
	}
	const Array keys = authored.keys();
	for (int i = 0; i < keys.size(); i++) {
		const ObjectID id = static_cast<ObjectID>(static_cast<int64_t>(keys[i]));
		Node *node = Object::cast_to<Node>(ObjectDB::get_instance(id));
		if (node == nullptr) {
			continue;
		}
		const Dictionary entry = authored[static_cast<int64_t>(keys[i])];
		if (CollisionShape3D *shape = Object::cast_to<CollisionShape3D>(node)) {
			shape->set_deferred("disabled", static_cast<bool>(entry.get("disabled", false)));
		}
		if (Area3D *area = Object::cast_to<Area3D>(node)) {
			area->set_deferred("monitoring", static_cast<bool>(entry.get("monitoring", true)));
			area->set_deferred("monitorable", static_cast<bool>(entry.get("monitorable", true)));
		}
		if (NavigationRegion3D *nav = Object::cast_to<NavigationRegion3D>(node)) {
			nav->set_enabled(static_cast<bool>(entry.get("nav_enabled", true)));
		}
	}
	set_process_mode(static_cast<Node::ProcessMode>(root_authored_process_mode));
	set_visible(root_authored_visible);
}

// Change detection is id-based against the snapshot: spawned =
// live ids the snapshot never saw; removed = snapshot ids gone.
bool WorldPartitionCellRoot::has_content_changes() {
	if (!captured) {
		return false;
	}
	std::map<uint64_t, String> current;
	collect_paths(this, String(), current, nullptr, nullptr, nullptr);
	for (const auto &kv : current) {
		if (authored_paths.count(kv.first) == 0) {
			return true; // runtime-spawned descendant
		}
	}
	for (const auto &kv : authored_paths) {
		if (current.count(kv.first) == 0) {
			return true; // authored descendant destroyed/reparented out
		}
	}
	return false;
}

// Delta payload: removed_guids (whole stamped actors, their
// path entries suppressed), removed paths for the rest, and the
// spawned list with class/has_script/local transform. Sorted
// output keeps saves deterministic.
Dictionary WorldPartitionCellRoot::harvest_delta() {
	Dictionary delta;
	delta["captured"] = true;
	PackedStringArray removed;
	PackedStringArray removed_guids;
	Array spawned;
	if (captured) {
		std::map<uint64_t, String> current;
		std::map<String, String> current_guids;
		collect_paths(this, String(), current, nullptr, &current_guids, nullptr);
		std::set<String> removed_root_paths;
		for (const auto &kv : authored_guid_paths) {
			if (current_guids.count(kv.first) == 0) {
				removed_guids.append(kv.first);
				removed_root_paths.insert(kv.second);
			}
		}
		for (const auto &kv : authored_paths) {
			if (current.count(kv.first) == 0) {
				bool covered_by_guid = false;
				for (const String &root_path : removed_root_paths) {
					if (kv.second == root_path || kv.second.begins_with(root_path + String("/"))) {
						covered_by_guid = true;
						break;
					}
				}
				if (!covered_by_guid) {
					removed.append(kv.second);
				}
			}
		}
		for (const auto &kv : current) {
			if (authored_paths.count(kv.first) != 0) {
				continue;
			}
			Node *node = Object::cast_to<Node>(ObjectDB::get_instance(static_cast<ObjectID>(kv.first)));
			if (node == nullptr) {
				continue;
			}
			Dictionary entry;
			entry["path"] = kv.second;
			entry["class"] = String(node->get_class());
			entry["has_script"] = node->get_script().get_type() != Variant::NIL;
			entry["pos"] = Vector3(0, 0, 0);
			entry["rot"] = Vector3(0, 0, 0);
			entry["scale"] = Vector3(1, 1, 1);
			if (Node3D *node3d = Object::cast_to<Node3D>(node)) {
				entry["pos"] = node3d->get_position();
				entry["rot"] = node3d->get_rotation();
				entry["scale"] = node3d->get_scale();
			}
			spawned.append(entry);
		}
	}
	removed.sort();
	removed_guids.sort();
	delta["removed"] = removed;
	delta["removed_guids"] = removed_guids;
	delta["spawned"] = spawned;
	return delta;
}

void WorldPartitionCellRoot::apply_harvest_delta(const Dictionary &p_delta) {
	apply_delta_impl(p_delta, false);
}

void WorldPartitionCellRoot::apply_harvest_removals(const Dictionary &p_delta) {
	apply_delta_impl(p_delta, true);
}

// GUID removals free whole subtrees first, then path removals,
// then respawns (skipped when the world's delta_apply owns them).
// The snapshot is rebuilt excluding removed paths/GUIDs still
// queued for free, so has_content_changes stays false afterwards.
void WorldPartitionCellRoot::apply_delta_impl(const Dictionary &p_delta, bool p_skip_respawn) {
	const Array guid_variant = p_delta.get("removed_guids", Array());
	std::set<String> removed_guid_set;
	for (int i = 0; i < guid_variant.size(); i++) {
		const String guid = guid_variant[i];
		if (guid.is_empty()) {
			continue;
		}
		removed_guid_set.insert(guid);
		Node *found = nullptr;
		walk_nodes(this, [&](Node *node) {
			if (found == nullptr && node != this && node->has_meta("wp_guid") && String(node->get_meta("wp_guid")) == guid) {
				found = node;
			}
		});
		if (found != nullptr) {
			found->queue_free();
		}
	}
	const Array removed_variant = p_delta.get("removed", Array());
	std::set<String> removed_paths;
	for (int i = 0; i < removed_variant.size(); i++) {
		const String path = removed_variant[i];
		removed_paths.insert(path);
		Node *node = get_node_or_null(NodePath(path));
		if (node != nullptr) {
			node->queue_free();
		}
	}
	const Array spawned_variant = p_delta.get("spawned", Array());
	for (int i = 0; !p_skip_respawn && i < spawned_variant.size(); i++) {
		const Dictionary entry = spawned_variant[i];
		const String path = entry.get("path", String());
		if (path.is_empty()) {
			continue;
		}
		String parent_path = path;
		String node_name = path;
		const int slash = path.rfind("/");
		if (slash >= 0) {
			parent_path = path.substr(0, slash);
			node_name = path.substr(slash + 1);
		} else {
			parent_path = String();
		}
		Node *parent = parent_path.is_empty() ? this : get_node_or_null(NodePath(parent_path));
		if (parent == nullptr) {
			continue;
		}
		const String cls = entry.get("class", String("Node3D"));
		const bool scripted = static_cast<bool>(entry.get("has_script", false));
		const bool plain_class = cls == String("Node") || cls == String("Node3D") || cls == String("CanvasItem");
		if (scripted || !plain_class) {
			UtilityFunctions::push_warning("WorldPartitionCellRoot: respawned '" + path + "' as bare " + cls + " without its script or runtime state; set delta_apply on the world for full-fidelity reconstruction.");
		}
		Node *node = nullptr;
		Variant created = ClassDBSingleton::get_singleton()->instantiate(StringName(cls));
		if (created.get_type() == Variant::OBJECT) {
			Object *obj = live_object(created);
			node = Object::cast_to<Node>(obj);
			if (node == nullptr && obj != nullptr) {
				memdelete(obj);
			}
		}
		if (node == nullptr) {
			node = memnew(Node3D);
		}
		node->set_name(node_name);
		if (Node3D *node3d = Object::cast_to<Node3D>(node)) {
			node3d->set_position(entry.get("pos", Vector3(0, 0, 0)));
			node3d->set_rotation(entry.get("rot", Vector3(0, 0, 0)));
			node3d->set_scale(entry.get("scale", Vector3(1, 1, 1)));
		}
		parent->add_child(node);
	}
	// The applied state becomes the new baseline: respawned nodes are
	// authored from now on, removed paths stay excluded until the
	// queued frees land.
	authored_paths.clear();
	authored_guid_paths.clear();
	collect_paths(this, String(), authored_paths, &removed_paths, &authored_guid_paths, &removed_guid_set);
	captured = true;
}

void WorldPartitionCellRoot::set_cover_group_visible(const StringName &p_detail_key, bool p_visible) {
	String group_name = String("Cover_") + String(p_detail_key).replace(":", "_").replace(",", "_");
	Node *group = get_node_or_null(NodePath(group_name));
	if (group != nullptr) {
		group->set("visible", p_visible);
	}
}

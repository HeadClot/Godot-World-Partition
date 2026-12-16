#include "world_partition/3d/world_partition_source.hpp"

#include "world_partition/3d/world_partition_world.hpp"

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

void WorldPartitionSource::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_streaming_enabled", "enabled"), &WorldPartitionSource::set_streaming_enabled);
	ClassDB::bind_method(D_METHOD("is_streaming_enabled"), &WorldPartitionSource::is_streaming_enabled);
	ClassDB::bind_method(D_METHOD("set_enabled", "enabled"), &WorldPartitionSource::set_enabled);
	ClassDB::bind_method(D_METHOD("get_enabled"), &WorldPartitionSource::get_enabled);
	ClassDB::bind_method(D_METHOD("set_priority", "priority"), &WorldPartitionSource::set_priority);
	ClassDB::bind_method(D_METHOD("get_priority"), &WorldPartitionSource::get_priority);
	ClassDB::bind_method(D_METHOD("set_target_state", "target_state"), &WorldPartitionSource::set_target_state);
	ClassDB::bind_method(D_METHOD("get_target_state"), &WorldPartitionSource::get_target_state);
	ClassDB::bind_method(D_METHOD("set_shape_kind", "shape_kind"), &WorldPartitionSource::set_shape_kind);
	ClassDB::bind_method(D_METHOD("get_shape_kind"), &WorldPartitionSource::get_shape_kind);
	ClassDB::bind_method(D_METHOD("set_radius", "radius"), &WorldPartitionSource::set_radius);
	ClassDB::bind_method(D_METHOD("get_radius"), &WorldPartitionSource::get_radius);
	ClassDB::bind_method(D_METHOD("set_box_size", "box_size"), &WorldPartitionSource::set_box_size);
	ClassDB::bind_method(D_METHOD("get_box_size"), &WorldPartitionSource::get_box_size);
	ClassDB::bind_method(D_METHOD("set_affected_partitions", "affected_partitions"), &WorldPartitionSource::set_affected_partitions);
	ClassDB::bind_method(D_METHOD("get_affected_partitions"), &WorldPartitionSource::get_affected_partitions);
	ClassDB::bind_method(D_METHOD("set_include_mode", "include_mode"), &WorldPartitionSource::set_include_mode);
	ClassDB::bind_method(D_METHOD("get_include_mode"), &WorldPartitionSource::get_include_mode);
	ClassDB::bind_method(D_METHOD("set_follow_node_path", "follow_node_path"), &WorldPartitionSource::set_follow_node_path);
	ClassDB::bind_method(D_METHOD("get_follow_node_path"), &WorldPartitionSource::get_follow_node_path);
	ClassDB::bind_method(D_METHOD("set_debug_color", "debug_color"), &WorldPartitionSource::set_debug_color);
	ClassDB::bind_method(D_METHOD("get_debug_color"), &WorldPartitionSource::get_debug_color);
	ClassDB::bind_method(D_METHOD("set_block_on_slow_streaming", "block_on_slow_streaming"), &WorldPartitionSource::set_block_on_slow_streaming);
	ClassDB::bind_method(D_METHOD("get_block_on_slow_streaming"), &WorldPartitionSource::get_block_on_slow_streaming);
	ClassDB::bind_method(D_METHOD("is_streaming_completed"), &WorldPartitionSource::is_streaming_completed);
	ClassDB::bind_method(D_METHOD("get_source_position"), &WorldPartitionSource::get_source_position);

	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "enabled"), "set_enabled", "get_enabled");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "priority"), "set_priority", "get_priority");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "target_state", PROPERTY_HINT_ENUM, "Unloaded,Loaded,Activated"), "set_target_state", "get_target_state");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "shape_kind", PROPERTY_HINT_ENUM, "Sphere,Box"), "set_shape_kind", "get_shape_kind");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "radius", PROPERTY_HINT_RANGE, "0,100000,0.5,or_greater"), "set_radius", "get_radius");
	ADD_PROPERTY(PropertyInfo(Variant::VECTOR3, "box_size"), "set_box_size", "get_box_size");
	ADD_PROPERTY(PropertyInfo(Variant::PACKED_STRING_ARRAY, "affected_partitions"), "set_affected_partitions", "get_affected_partitions");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "include_mode"), "set_include_mode", "get_include_mode");
	ADD_PROPERTY(PropertyInfo(Variant::NODE_PATH, "follow_node_path"), "set_follow_node_path", "get_follow_node_path");
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "debug_color"), "set_debug_color", "get_debug_color");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "block_on_slow_streaming"), "set_block_on_slow_streaming", "get_block_on_slow_streaming");

	BIND_ENUM_CONSTANT(SHAPE_SPHERE);
	BIND_ENUM_CONSTANT(SHAPE_BOX);
}

VARIANT_ENUM_CAST(WorldPartitionSource::SourceShape);

static WorldPartitionWorld *find_world(Node *p_node) {
	Node *current = p_node;
	while (current != nullptr) {
		if (WorldPartitionWorld *world = Object::cast_to<WorldPartitionWorld>(current)) {
			return world;
		}
		current = current->get_parent();
	}
	return nullptr;
}

void WorldPartitionSource::_notification(int p_what) {
	if (p_what == NOTIFICATION_ENTER_TREE) {
		WorldPartitionWorld *world = find_world(this);
		if (world != nullptr) {
			world_id = world->get_instance_id();
			world->register_source_id(world_id == 0 ? 0 : get_instance_id());
		}
	} else if (p_what == NOTIFICATION_EXIT_TREE) {
		if (world_id != 0) {
			Object *obj = ObjectDB::get_instance(static_cast<ObjectID>(world_id));
			WorldPartitionWorld *world = Object::cast_to<WorldPartitionWorld>(obj);
			if (world != nullptr) {
				world->unregister_source_id(get_instance_id());
			}
			world_id = 0;
		}
	}
}

void WorldPartitionSource::set_streaming_enabled(bool p_enabled) {
	enabled = p_enabled;
}

bool WorldPartitionSource::is_streaming_enabled() const {
	return enabled;
}

void WorldPartitionSource::set_enabled(bool p_enabled) {
	enabled = p_enabled;
}

bool WorldPartitionSource::get_enabled() const {
	return enabled;
}

void WorldPartitionSource::set_priority(int p_priority) {
	priority = p_priority;
}

int WorldPartitionSource::get_priority() const {
	return priority;
}

void WorldPartitionSource::set_target_state(int p_target_state) {
	if (p_target_state < 1 || p_target_state > 2) {
		UtilityFunctions::push_error("WorldPartitionSource: target_state must be 1 (Loaded) or 2 (Activated), keeping the old value.");
		return;
	}
	target_state = p_target_state;
}

int WorldPartitionSource::get_target_state() const {
	return target_state;
}

void WorldPartitionSource::set_shape_kind(int p_shape_kind) {
	if (p_shape_kind != SHAPE_SPHERE && p_shape_kind != SHAPE_BOX) {
		UtilityFunctions::push_error("WorldPartitionSource: shape_kind must be 0 (Sphere) or 1 (Box), keeping the old value.");
		return;
	}
	shape_kind = static_cast<SourceShape>(p_shape_kind);
}

int WorldPartitionSource::get_shape_kind() const {
	return static_cast<int>(shape_kind);
}

void WorldPartitionSource::set_radius(double p_radius) {
	if (!Math::is_finite(p_radius) || p_radius < 0.0) {
		UtilityFunctions::push_error("WorldPartitionSource: radius must be a finite number >= 0, keeping the old value.");
		return;
	}
	radius = p_radius;
}

double WorldPartitionSource::get_radius() const {
	return radius;
}

void WorldPartitionSource::set_box_size(const Vector3 &p_box_size) {
	if (!Math::is_finite(static_cast<double>(p_box_size.x)) || !Math::is_finite(static_cast<double>(p_box_size.y)) || !Math::is_finite(static_cast<double>(p_box_size.z)) || p_box_size.x < 0.0 || p_box_size.y < 0.0 || p_box_size.z < 0.0) {
		UtilityFunctions::push_error("WorldPartitionSource: box_size components must be finite and >= 0, keeping the old value.");
		return;
	}
	box_size = p_box_size;
}

Vector3 WorldPartitionSource::get_box_size() const {
	return box_size;
}

void WorldPartitionSource::set_affected_partitions(const PackedStringArray &p_partitions) {
	affected_partitions = p_partitions;
}

PackedStringArray WorldPartitionSource::get_affected_partitions() const {
	return affected_partitions;
}

void WorldPartitionSource::set_include_mode(bool p_include_mode) {
	include_mode = p_include_mode;
}

bool WorldPartitionSource::get_include_mode() const {
	return include_mode;
}

void WorldPartitionSource::set_follow_node_path(const NodePath &p_path) {
	follow_node_path = p_path;
}

NodePath WorldPartitionSource::get_follow_node_path() const {
	return follow_node_path;
}

void WorldPartitionSource::set_debug_color(const Color &p_color) {
	debug_color = p_color;
}

Color WorldPartitionSource::get_debug_color() const {
	return debug_color;
}

void WorldPartitionSource::set_block_on_slow_streaming(bool p_block) {
	block_on_slow_streaming = p_block;
}

bool WorldPartitionSource::get_block_on_slow_streaming() const {
	return block_on_slow_streaming;
}

// Follow-node sampling: a freed/unresolvable path falls back to
// this node's own global position (get_node_or_null is silent).
Vector3 WorldPartitionSource::get_source_position() {
	if (!follow_node_path.is_empty()) {
		Node *node = get_node_or_null(follow_node_path);
		Node3D *node3d = Object::cast_to<Node3D>(node);
		if (node3d != nullptr) {
			return node3d->get_global_position();
		}
	}
	return get_global_position();
}

// Sphere: explicit radius or the caller's fallback (partition
// range, applied by the core). Box: half the diagonal, so box
// sources cover their corners conservatively.
double WorldPartitionSource::get_effective_radius(double p_fallback) const {
	if (shape_kind == SHAPE_BOX) {
		const double length = static_cast<double>(box_size.length());
		return length > 0.0 ? length * 0.5 : p_fallback;
	}
	return radius > 0.0 ? radius : p_fallback;
}

bool WorldPartitionSource::is_streaming_completed() {
	if (world_id == 0) {
		return true;
	}
	Object *obj = ObjectDB::get_instance(static_cast<ObjectID>(world_id));
	WorldPartitionWorld *world = Object::cast_to<WorldPartitionWorld>(obj);
	if (world == nullptr) {
		return true;
	}
	return world->is_source_completed_id(get_instance_id());
}

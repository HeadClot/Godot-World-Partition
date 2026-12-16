#include "world_partition/core/world_partition_builder.hpp"

#include "live_object.hpp"
#include "third_party/meshoptimizer/meshoptimizer.h"
#include "world_partition/2d/world_partition_cell_root2d.hpp"
#include "world_partition/2d/world_partition_marker2d.hpp"
#include "world_partition/2d/world_partition_region_volume2d.hpp"
#include "world_partition/2d/world_partition_world2d.hpp"
#include "world_partition/3d/world_partition_cell_root.hpp"
#include "world_partition/3d/world_partition_marker.hpp"
#include "world_partition/3d/world_partition_region_volume.hpp"
#include "world_partition/3d/world_partition_world.hpp"
#include "world_partition/core/world_partition_data_layer.hpp"
#include "world_partition/core/world_partition_partition.hpp"
#include "world_partition/core/world_partition_registry.hpp"
#include "world_partition/core/world_partition_settings.hpp"

#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/base_material3d.hpp>
#include <godot_cpp/classes/box_shape3d.hpp>
#include <godot_cpp/classes/canvas_item.hpp>
#include <godot_cpp/classes/capsule_shape2d.hpp>
#include <godot_cpp/classes/capsule_shape3d.hpp>
#include <godot_cpp/classes/circle_shape2d.hpp>
#include <godot_cpp/classes/collision_object2d.hpp>
#include <godot_cpp/classes/collision_object3d.hpp>
#include <godot_cpp/classes/collision_shape2d.hpp>
#include <godot_cpp/classes/collision_shape3d.hpp>
#include <godot_cpp/classes/cylinder_shape3d.hpp>
#include <godot_cpp/classes/dir_access.hpp>
#include <godot_cpp/classes/file_access.hpp>
#include <godot_cpp/classes/geometry_instance3d.hpp>
#include <godot_cpp/classes/hashing_context.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance2d.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/navigation_region2d.hpp>
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/polygon2d.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/rectangle_shape2d.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/resource_saver.hpp>
#include <godot_cpp/classes/sphere_shape3d.hpp>
#include <godot_cpp/classes/sprite2d.hpp>
#include <godot_cpp/classes/surface_tool.hpp>
#include <godot_cpp/classes/texture2d.hpp>
#include <godot_cpp/classes/tile_map_layer.hpp>
#include <godot_cpp/classes/visual_instance3d.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/math.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <set>

void WorldPartitionBuilder::_bind_methods() {
	ClassDB::bind_method(D_METHOD("build_cells", "world_scene_path", "output_dir", "options"), &WorldPartitionBuilder::build_cells);
	ClassDB::bind_method(D_METHOD("validate_world", "world_scene_path", "options"), &WorldPartitionBuilder::validate_world);
	ClassDB::bind_method(D_METHOD("build_hlod", "world_scene_path", "output_dir", "options"), &WorldPartitionBuilder::build_hlod);
	ClassDB::bind_static_method("WorldPartitionBuilder", D_METHOD("validate_registry", "registry_path"), &WorldPartitionBuilder::validate_registry);
}

namespace {

struct MarkerInfo {
	Node *node = nullptr;
	Node *content = nullptr;
	StringName guid;
	StringName partition_id;
	bool spatially_loaded = true;
	bool main_only = false;
	bool is_2d_marker = false;
	StringName hlod_layer_id;
	bool include_in_hlod = true;
	PackedStringArray layer_ids;
	AABB bounds3;
	Rect2 bounds2;
	bool has_bounds = false;
	bool bounds_fallback_point = false;
	StringName key;
	StringName partition_name;
	int level = 0;
	Vector3i coord = Vector3i(0, 0, 0);
	String content_hash;
	int node_count = 0;
};

struct CellGroup {
	StringName key;
	StringName partition_name;
	int level = 0;
	Vector3i coord = Vector3i(0, 0, 0);
	std::vector<MarkerInfo *> markers;
	AABB bounds3;
	Rect2 bounds2;
	bool bounds_init = false;
	String content_hash;
	String filename;
	String scene_path;
	bool is_override = false;
};

struct Ctx {
	PackedStringArray errors;
	PackedStringArray warnings;
	bool is_2d = false;
	bool report_only = false;
	bool force_rebuild = false;
	bool fail_on_warning = false;
	bool want_instancing = false;
	double visibility_auto_range = 0.0;
	int hlod_cells = 0;
	String hlod_stats_path;
	int vis_pairs = 0;
	bool assign_missing_guids = false;
	int max_cell_nodes = 10000;
	String world_path;
	String output_dir;
	Ref<WorldPartitionSettings> settings;
	std::map<uint64_t, Transform3D> acc3;
	std::map<uint64_t, Transform2D> acc2;
	std::vector<std::unique_ptr<MarkerInfo>> markers;
	std::map<std::string, Ref<WorldPartitionDataLayer>> layers_by_id;
};

StringName str_name(const String &p_s) {
	return StringName(p_s);
}

// SHA-256 hex for GUIDs, content hashes and the registry build
// hash. Determinism is a hard requirement (AC-4): no timestamps,
// no RNG anywhere in generated output.
String sha256_hex(const String &p_text) {
	Ref<HashingContext> ctx;
	ctx.instantiate();
	if (ctx->start(HashingContext::HASH_SHA256) != OK) {
		return "hash-error";
	}
	ctx->update(p_text.to_utf8_buffer());
	return String(ctx->finish().hex_encode());
}

bool opt_bool(const Dictionary &p_options, const String &p_key, bool p_default) {
	return static_cast<bool>(p_options.get(p_key, p_default));
}

String join_path(const String &p_dir, const String &p_file) {
	if (p_dir.ends_with("/")) {
		return p_dir + p_file;
	}
	return p_dir + String("/") + p_file;
}

void ensure_dir(const String &p_path) {
	const String absolute = ProjectSettings::get_singleton()->globalize_path(p_path);
	DirAccess::make_dir_recursive_absolute(absolute);
}

// PackedScene only stores nodes owned by the pack root, so every
// duplicated subtree gets its owner reset to the pack root.
void set_owners_recursive(Node *p_node, Node *p_owner) {
	p_node->set_owner(p_owner);
	const TypedArray<Node> children = p_node->get_children();
	for (int i = 0; i < children.size(); i++) {
		Node *child = live_object<Node>(children[i]);
		if (child != nullptr) {
			set_owners_recursive(child, p_owner);
		}
	}
}

// Subtree node count feeding est_cost and the W3 budget warning.
int count_nodes_recursive(Node *p_node) {
	int count = 1;
	const TypedArray<Node> children = p_node->get_children();
	for (int i = 0; i < children.size(); i++) {
		Node *child = live_object<Node>(children[i]);
		if (child != nullptr) {
			count += count_nodes_recursive(child);
		}
	}
	return count;
}

void walk_all(Node *p_node, const std::function<void(Node *)> &p_fn) {
	p_fn(p_node);
	const TypedArray<Node> children = p_node->get_children();
	for (int i = 0; i < children.size(); i++) {
		Node *child = live_object<Node>(children[i]);
		if (child != nullptr) {
			walk_all(child, p_fn);
		}
	}
}

// Accumulated transforms relative to the authoring root, computed
// off-tree from local transforms (global_transform is meaningless
// off-tree). These maps key every later bounds/transform decision.
void build_acc3(Node *p_node, const Transform3D &p_parent, Ctx &p_ctx) {
	Transform3D acc = p_parent;
	if (Node3D *node3d = Object::cast_to<Node3D>(p_node)) {
		acc = p_parent * node3d->get_transform();
	}
	p_ctx.acc3[p_node->get_instance_id()] = acc;
	const TypedArray<Node> children = p_node->get_children();
	for (int i = 0; i < children.size(); i++) {
		Node *child = live_object<Node>(children[i]);
		if (child != nullptr) {
			build_acc3(child, acc, p_ctx);
		}
	}
}

void build_acc2(Node *p_node, const Transform2D &p_parent, Ctx &p_ctx) {
	Transform2D acc = p_parent;
	if (Node2D *node2d = Object::cast_to<Node2D>(p_node)) {
		acc = p_parent * node2d->get_transform();
	}
	p_ctx.acc2[p_node->get_instance_id()] = acc;
	const TypedArray<Node> children = p_node->get_children();
	for (int i = 0; i < children.size(); i++) {
		Node *child = live_object<Node>(children[i]);
		if (child != nullptr) {
			build_acc2(child, acc, p_ctx);
		}
	}
}

// Corner-transform + merge: rotation-safe without relying on
// AABB transform semantics for scaled/rotated nodes.
AABB transform_aabb(const Transform3D &p_xform, const AABB &p_aabb) {
	Vector3 lo = p_aabb.position;
	Vector3 hi = p_aabb.position + p_aabb.size;
	bool first = true;
	AABB out;
	for (int i = 0; i < 8; i++) {
		const Vector3 corner((i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z);
		const Vector3 moved = p_xform.xform(corner);
		if (first) {
			out = AABB(moved, Vector3(0, 0, 0));
			first = false;
		} else {
			out = out.merge(AABB(moved, Vector3(0, 0, 0)));
		}
	}
	return out;
}

Rect2 transform_rect(const Transform2D &p_xform, const Rect2 &p_rect) {
	const Vector2 corners[4] = {
		p_rect.position,
		p_rect.position + Vector2(p_rect.size.x, 0),
		p_rect.position + Vector2(0, p_rect.size.y),
		p_rect.position + p_rect.size,
	};
	Rect2 out(p_xform.xform(corners[0]), Vector2(0, 0));
	for (int i = 1; i < 4; i++) {
		out = out.merge(Rect2(p_xform.xform(corners[i]), Vector2(0, 0)));
	}
	return out;
}

Ref<WorldPartitionPartition> find_partition(Ctx &p_ctx, const StringName &p_name) {
	const TypedArray<WorldPartitionPartition> parts = p_ctx.settings->get_partitions();
	for (int i = 0; i < parts.size(); i++) {
		Ref<WorldPartitionPartition> part = parts[i];
		if (part.is_valid() && part->get_partition_name() == p_name) {
			return part;
		}
	}
	return Ref<WorldPartitionPartition>();
}

bool is_marker_node(Node *p_node) {
	return Object::cast_to<WorldPartitionMarker>(p_node) != nullptr || Object::cast_to<WorldPartitionMarker2D>(p_node) != nullptr;
}

bool is_region_node(Node *p_node) {
	return Object::cast_to<WorldPartitionRegionVolume>(p_node) != nullptr || Object::cast_to<WorldPartitionRegionVolume2D>(p_node) != nullptr;
}

Node *owner_marker_of(Node *p_node, Node *p_root) {
	Node *current = p_node;
	while (current != nullptr && current != p_root) {
		if (is_marker_node(current)) {
			return current;
		}
		current = current->get_parent();
	}
	return nullptr;
}

PackedStringArray sorted_strings(PackedStringArray p_values) {
	p_values.sort();
	return p_values;
}

String cell_filename(const StringName &p_partition, int p_level, const Vector3i &p_coord) {
	return "cell_" + String(p_partition) + "_L" + String::num_int64(p_level) + "_" + String::num_int64(p_coord.x) + "_" + String::num_int64(p_coord.y) + "_" + String::num_int64(p_coord.z) + ".tscn";
}

String cover_group_name(const String &p_detail_key) {
	return "Cover_" + p_detail_key.replace(":", "_").replace(",", "_");
}

String make_key(const StringName &p_partition, int p_level, const Vector3i &p_coord) {
	return String(p_partition) + ":L" + String::num_int64(p_level) + ":" + String::num_int64(p_coord.x) + "," + String::num_int64(p_coord.y) + "," + String::num_int64(p_coord.z);
}

Dictionary make_report(Ctx &p_ctx, bool p_ok, const String &p_registry_path, const String &p_bootstrap_path, const String &p_build_hash, int p_cells, int p_packed, int p_skipped, int p_overrides, const PackedStringArray &p_added, const PackedStringArray &p_removed) {
	Dictionary report;
	report["ok"] = p_ok;
	report["errors"] = p_ctx.errors;
	report["warnings"] = p_ctx.warnings;
	report["cells"] = p_cells;
	report["packed_cells"] = p_packed;
	report["skipped_cells"] = p_skipped;
	report["overrides_kept"] = p_overrides;
	report["guids_added"] = p_added;
	report["guids_removed"] = p_removed;
	report["bootstrap_path"] = p_bootstrap_path;
	report["registry_path"] = p_registry_path;
	report["build_hash"] = p_build_hash;
	report["hlod_cells"] = p_ctx.hlod_cells;
	report["hlod_stats_path"] = p_ctx.hlod_stats_path;
	report["visibility_pairs"] = p_ctx.vis_pairs;
	return report;
}

// Bounds priority: bounds_override (transformed by the marker's
// accumulated transform), else union of VisualInstance3D AABBs and
// collision-shape extents, else the content origin as a point.
// Results live in authoring-root space.
void compute_bounds_3d(Ctx &p_ctx, MarkerInfo &p_marker) {
	if (WorldPartitionMarker *marker = Object::cast_to<WorldPartitionMarker>(p_marker.node)) {
		const AABB override_aabb = marker->get_bounds_override();
		if (override_aabb.size.x > 0.0 || override_aabb.size.y > 0.0 || override_aabb.size.z > 0.0) {
			const Transform3D acc = p_ctx.acc3[p_marker.node->get_instance_id()];
			p_marker.bounds3 = transform_aabb(acc, override_aabb);
			p_marker.has_bounds = true;
			return;
		}
	}
	bool found = false;
	AABB union_aabb;
	walk_all(p_marker.content, [&](Node *node) {
		const Transform3D acc = p_ctx.acc3[node->get_instance_id()];
		if (VisualInstance3D *visual = Object::cast_to<VisualInstance3D>(node)) {
			const AABB moved = transform_aabb(acc, visual->get_aabb());
			union_aabb = found ? union_aabb.merge(moved) : moved;
			found = true;
		}
		if (CollisionShape3D *shape_node = Object::cast_to<CollisionShape3D>(node)) {
			Ref<Shape3D> shape = shape_node->get_shape();
			Vector3 extents;
			bool have = false;
			if (BoxShape3D *box = Object::cast_to<BoxShape3D>(shape.ptr()); box != nullptr) {
				extents = box->get_size() * 0.5;
				have = true;
			} else if (SphereShape3D *sphere = Object::cast_to<SphereShape3D>(shape.ptr()); sphere != nullptr) {
				const real_t r = sphere->get_radius();
				extents = Vector3(r, r, r);
				have = true;
			} else if (CylinderShape3D *cylinder = Object::cast_to<CylinderShape3D>(shape.ptr()); cylinder != nullptr) {
				extents = Vector3(cylinder->get_radius(), cylinder->get_height() * 0.5, cylinder->get_radius());
				have = true;
			} else if (CapsuleShape3D *capsule = Object::cast_to<CapsuleShape3D>(shape.ptr()); capsule != nullptr) {
				extents = Vector3(capsule->get_radius(), capsule->get_height() * 0.5, capsule->get_radius());
				have = true;
			}
			if (have) {
				const AABB local(-extents, extents * 2.0);
				const AABB moved = transform_aabb(acc, local);
				union_aabb = found ? union_aabb.merge(moved) : moved;
				found = true;
			}
		}
	});
	if (found) {
		p_marker.bounds3 = union_aabb;
		p_marker.has_bounds = true;
	} else {
		const Vector3 origin = p_ctx.acc3[p_marker.content->get_instance_id()].origin;
		p_marker.bounds3 = AABB(origin, Vector3(0, 0, 0));
		p_marker.has_bounds = true;
		p_marker.bounds_fallback_point = true;
	}
}

// Bounds priority per SS10.4: override, TileMapLayer used-rect
// corners via map_to_local, sprite rects, Polygon2D points,
// NavigationRegion2D bounds, shape rects; point fallback warns
// W-2D1. E-2D1 fires when a layer's used rect leaves the int16
// tile-coordinate range (content would corrupt, not just spill).
void compute_bounds_2d(Ctx &p_ctx, MarkerInfo &p_marker) {
	if (WorldPartitionMarker2D *marker = Object::cast_to<WorldPartitionMarker2D>(p_marker.node)) {
		const Rect2 override_rect = marker->get_bounds_override();
		if (override_rect.size.x > 0.0 || override_rect.size.y > 0.0) {
			const Transform2D acc = p_ctx.acc2[p_marker.node->get_instance_id()];
			p_marker.bounds2 = transform_rect(acc, override_rect);
			p_marker.has_bounds = true;
			return;
		}
	}
	bool found = false;
	Rect2 union_rect;
	auto add_rect = [&](const Rect2 &p_rect) {
		union_rect = found ? union_rect.merge(p_rect) : p_rect;
		found = true;
	};
	walk_all(p_marker.content, [&](Node *node) {
		const Transform2D acc = p_ctx.acc2[node->get_instance_id()];
		if (TileMapLayer *tilemap = Object::cast_to<TileMapLayer>(node)) {
			const Rect2i used = tilemap->get_used_rect();
			const int x0 = used.position.x;
			const int y0 = used.position.y;
			const int x1 = used.position.x + used.size.x;
			const int y1 = used.position.y + used.size.y;
			if (x0 < -32768 || y0 < -32768 || x1 > 32767 || y1 > 32767) {
				p_ctx.errors.append("E-2D1: TileMapLayer in marker " + String(p_marker.guid) + " uses tile coordinates outside int16 range (" + String::num_int64(x0) + "," + String::num_int64(y0) + ")-(" + String::num_int64(x1) + "," + String::num_int64(y1) + ").");
			}
			if (used.size.x > 0 && used.size.y > 0) {
				const Vector2 corners[4] = {
					tilemap->map_to_local(Vector2i(x0, y0)),
					tilemap->map_to_local(Vector2i(x1, y0)),
					tilemap->map_to_local(Vector2i(x0, y1)),
					tilemap->map_to_local(Vector2i(x1, y1)),
				};
				Rect2 local_rect(acc.xform(corners[0]), Vector2(0, 0));
				for (int i = 1; i < 4; i++) {
					local_rect = local_rect.merge(Rect2(acc.xform(corners[i]), Vector2(0, 0)));
				}
				add_rect(local_rect);
			}
		}
		if (Sprite2D *sprite = Object::cast_to<Sprite2D>(node)) {
			add_rect(transform_rect(acc, sprite->get_rect()));
		}
		if (Polygon2D *polygon = Object::cast_to<Polygon2D>(node)) {
			const PackedVector2Array points = polygon->get_polygon();
			for (int i = 0; i < points.size(); i++) {
				add_rect(Rect2(acc.xform(points[i]), Vector2(0, 0)));
			}
		}
		if (NavigationRegion2D *nav = Object::cast_to<NavigationRegion2D>(node)) {
			add_rect(transform_rect(acc, nav->get_bounds()));
		}
		if (CollisionShape2D *shape_node = Object::cast_to<CollisionShape2D>(node)) {
			Ref<Shape2D> shape = shape_node->get_shape();
			Vector2 extents;
			bool have = false;
			if (RectangleShape2D *rect_shape = Object::cast_to<RectangleShape2D>(shape.ptr()); rect_shape != nullptr) {
				extents = rect_shape->get_size() * 0.5;
				have = true;
			} else if (CircleShape2D *circle = Object::cast_to<CircleShape2D>(shape.ptr()); circle != nullptr) {
				extents = Vector2(circle->get_radius(), circle->get_radius());
				have = true;
			} else if (CapsuleShape2D *capsule = Object::cast_to<CapsuleShape2D>(shape.ptr()); capsule != nullptr) {
				extents = Vector2(capsule->get_radius(), capsule->get_height() * 0.5);
				have = true;
			}
			if (have) {
				add_rect(transform_rect(acc, Rect2(-extents, extents * 2.0)));
			}
		}
	});
	if (found) {
		p_marker.bounds2 = union_rect;
		p_marker.has_bounds = true;
	} else {
		const Vector2 origin = p_ctx.acc2[p_marker.content->get_instance_id()].get_origin();
		p_marker.bounds2 = Rect2(origin, Vector2(0, 0));
		p_marker.has_bounds = true;
		p_marker.bounds_fallback_point = true;
		p_ctx.warnings.append("W-2D1: marker " + String(p_marker.guid) + " has no measurable 2D bounds; using its content origin as a point (content may spill across cells).");
	}
}

// Deterministic content fingerprint input: node names + local
// transforms in tree order. Any authored change flips the hash.
String describe_subtree(Node *p_node) {
	String out;
	walk_all(p_node, [&](Node *node) {
		out += String(node->get_name()) + ";";
		if (Node3D *node3d = Object::cast_to<Node3D>(node)) {
			const Vector3 pos = node3d->get_transform().origin;
			out += String::num(pos.x) + "," + String::num(pos.y) + "," + String::num(pos.z) + ";";
		}
		if (Node2D *node2d = Object::cast_to<Node2D>(node)) {
			const Vector2 pos = node2d->get_transform().get_origin();
			out += String::num(pos.x) + "," + String::num(pos.y) + ";";
		}
	});
	return out;
}

// ---- ISM cell transformer (FR-10, Phase 3 T3.5) ----

struct MeshGroup {
	Ref<Mesh> mesh;
	Ref<BaseMaterial3D> material;
	std::vector<Transform3D> transforms;
};

// Grouping identity for meshes/materials: saved resource path when
// available, instance id for in-memory resources (tests, probes).
String resource_key(const Ref<Resource> &p_res) {
	if (!p_res.is_valid()) {
		return "@null";
	}
	const String path = p_res->get_path();
	if (!path.is_empty()) {
		return path;
	}
	return "@" + String::num_uint64(p_res->get_instance_id());
}

Transform3D acc_relative_to(Node *p_root, Node *p_node);

// '..' segments to the common ancestor, then down by name.
// Used for visibility_parent anchoring between separate nodes.
String relative_node_path(Node *p_from, Node *p_to) {
	std::vector<Node *> from_chain;
	for (Node *cur = p_from; cur != nullptr; cur = cur->get_parent()) {
		from_chain.push_back(cur);
	}
	std::vector<Node *> to_chain;
	for (Node *cur = p_to; cur != nullptr; cur = cur->get_parent()) {
		to_chain.push_back(cur);
	}
	size_t common = 0;
	while (common < from_chain.size() && common < to_chain.size() && from_chain[from_chain.size() - 1 - common] == to_chain[to_chain.size() - 1 - common]) {
		common++;
	}
	String path;
	const size_t ups = from_chain.size() - common;
	for (size_t i = 0; i < ups; i++) {
		if (!path.is_empty()) {
			path += String("/");
		}
		path += String("..");
	}
	for (size_t j = to_chain.size() - common; j-- > 0;) {
		if (!path.is_empty()) {
			path += String("/");
		}
		path += String(to_chain[j]->get_name());
	}
	return path;
}

// T3.6 visibility-range auto-config (opt-in): pairs a "<name>_proxy"
// GeometryInstance3D with its same-parent "<name>" detail node.
// Pairs same-parent <name> / <name>_proxy GeometryInstance3D
// siblings: detail ends at R, proxy begins at 0.8R (hysteresis
// band). Co-located pairs get NO visibility_parent (it would
// inherit the detail's end range and cull the proxy — probed
// windowed in worlds/demo_vis); offset pairs anchor both nodes
// to their common parent instead.
void apply_visibility_helper(Node *p_cell_root, double p_range, Ctx &p_ctx) {
	std::vector<GeometryInstance3D *> proxies;
	walk_all(p_cell_root, [&](Node *node) {
		if (GeometryInstance3D *gi = Object::cast_to<GeometryInstance3D>(node)) {
			if (String(gi->get_name()).ends_with("_proxy")) {
				proxies.push_back(gi);
			}
		}
	});
	for (GeometryInstance3D *proxy : proxies) {
		const String proxy_name = String(proxy->get_name());
		const String base = proxy_name.substr(0, proxy_name.length() - String("_proxy").length());
		Node *parent = proxy->get_parent();
		if (parent == nullptr) {
			continue;
		}
		Node *detail_node = parent->get_node_or_null(NodePath(base));
		GeometryInstance3D *detail = Object::cast_to<GeometryInstance3D>(detail_node);
		if (detail == nullptr) {
			continue;
		}
		detail->set_visibility_range_end(p_range);
		proxy->set_visibility_range_begin(p_range * 0.8);
		// visibility_parent makes a node inherit the referenced
		// node's range limits (probed windowed: proxy parented to
		// the detail vanished beyond the detail's end range). Only
		// anchor offset pairs to their common parent (unrestricted
		// ranges); co-located pairs measure from their own origins.
		const Vector3 proxy_origin = acc_relative_to(p_cell_root, proxy).origin;
		const Vector3 detail_origin = acc_relative_to(p_cell_root, detail).origin;
		if ((proxy_origin - detail_origin).length() > 0.01) {
			detail->set_visibility_parent(NodePath(relative_node_path(detail, parent)));
			proxy->set_visibility_parent(NodePath(relative_node_path(proxy, parent)));
		}
		p_ctx.vis_pairs++;
	}
}

bool subtree_has_mesh(Node *p_node) {
	bool found = false;
	walk_all(p_node, [&](Node *node) {
		if (MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(node)) {
			if (mi->get_mesh().is_valid()) {
				found = true;
			}
		}
	});
	return found;
}

// Whole-subtree disqualification: script, collision, live signal
// connections or a wp_guid stamp anywhere inside excludes the
// root AND blocks descent (a mesh inside a collision body must
// stay with its body).
bool subtree_disqualified_for_instancing(Node *p_node) {
	bool bad = false;
	walk_all(p_node, [&](Node *node) {
		if (node->get_script().get_type() != Variant::NIL) {
			bad = true;
		}
		if (Object::cast_to<CollisionObject3D>(node) != nullptr) {
			bad = true;
		}
		if (node->has_meta("wp_guid")) {
			bad = true;
		}
		const TypedArray<Dictionary> sigs = node->get_signal_list();
		for (int s = 0; s < sigs.size() && !bad; s++) {
			const Dictionary sig_dict = sigs[s];
			const StringName signal_name = sig_dict.get("name", StringName(""));
			if (!signal_name.is_empty() && !node->get_signal_connection_list(signal_name).is_empty()) {
				bad = true;
			}
		}
	});
	return bad;
}

bool subtree_eligible_for_instancing(Node *p_node) {
	bool ok = true;
	bool has_mesh = false;
	walk_all(p_node, [&](Node *node) {
		if (node->get_script().get_type() != Variant::NIL) {
			ok = false;
		}
		if (Object::cast_to<CollisionObject3D>(node) != nullptr) {
			ok = false;
		}
		if (node->has_meta("wp_guid")) {
			ok = false;
		}
		const TypedArray<Dictionary> sigs = node->get_signal_list();
		for (int s = 0; s < sigs.size() && ok; s++) {
			const Dictionary sig_dict = sigs[s];
			const StringName signal_name = sig_dict.get("name", StringName(""));
			if (!signal_name.is_empty() && !node->get_signal_connection_list(signal_name).is_empty()) {
				ok = false;
			}
		}
		if (MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(node)) {
			if (mi->get_mesh().is_valid()) {
				has_mesh = true;
			}
		}
	});
	return ok && has_mesh;
}

// Accumulates cell-root-relative transforms into (mesh, material)
// groups. Accumulation includes the mesh node's own transform.
void collect_mesh_instances(Node *p_node, const Transform3D &p_parent_acc, std::map<std::string, MeshGroup> &p_groups) {
	Transform3D acc = p_parent_acc;
	if (Node3D *node3d = Object::cast_to<Node3D>(p_node)) {
		acc = p_parent_acc * node3d->get_transform();
	}
	if (MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(p_node)) {
		Ref<Mesh> mesh = mi->get_mesh();
		if (mesh.is_valid()) {
			Ref<BaseMaterial3D> mat = mi->get_material_override();
			const std::string key = String(resource_key(mesh) + "|" + resource_key(Ref<Resource>(mat))).utf8().get_data();
			MeshGroup &group = p_groups[key];
			group.mesh = mesh;
			group.material = mat;
			group.transforms.push_back(acc);
		}
	}
	const TypedArray<Node> children = p_node->get_children();
	for (int i = 0; i < children.size(); i++) {
		Node *child = live_object<Node>(children[i]);
		if (child != nullptr) {
			collect_mesh_instances(child, acc, p_groups);
		}
	}
}

// Builds one MultiMeshInstance3D from a group. Transforms are
// written twice on purpose: set_instance_transform for the live
// RenderingServer path, and set_buffer (probed layout) so packed
// scenes keep the data when built headless (dummy RS drops the
// former — see the comment at the buffer block).
MultiMeshInstance3D *create_multimesh_instance(const MeshGroup &p_group, const String &p_name) {
	Ref<MultiMesh> multimesh;
	multimesh.instantiate();
	multimesh->set_transform_format(MultiMesh::TRANSFORM_3D);
	multimesh->set_mesh(p_group.mesh);
	multimesh->set_instance_count(static_cast<int32_t>(p_group.transforms.size()));
	for (size_t i = 0; i < p_group.transforms.size(); i++) {
		multimesh->set_instance_transform(static_cast<int32_t>(i), p_group.transforms[i]);
	}
	// Headless (dummy RenderingServer) set_instance_transform is a
	// no-op that never populates the CPU buffer, so a packed scene
	// would lose every transform when built headless (the CLI
	// builder path). set_buffer with the probed layout
	// [bx.x, by.x, bz.x, ox, bx.y, by.y, bz.y, oy, bx.z, by.z, bz.z, oz]
	// per instance guarantees the packed data round-trips anywhere.
	{
		PackedFloat32Array buffer;
		for (const Transform3D &t : p_group.transforms) {
			buffer.append(t.basis.rows[0].x);
			buffer.append(t.basis.rows[1].x);
			buffer.append(t.basis.rows[2].x);
			buffer.append(t.origin.x);
			buffer.append(t.basis.rows[0].y);
			buffer.append(t.basis.rows[1].y);
			buffer.append(t.basis.rows[2].y);
			buffer.append(t.origin.y);
			buffer.append(t.basis.rows[0].z);
			buffer.append(t.basis.rows[1].z);
			buffer.append(t.basis.rows[2].z);
			buffer.append(t.origin.z);
		}
		multimesh->set_buffer(buffer);
	}
	MultiMeshInstance3D *mmi = memnew(MultiMeshInstance3D);
	mmi->set_name(p_name);
	mmi->set_multimesh(multimesh);
	if (p_group.material.is_valid()) {
		mmi->set_material_override(p_group.material);
	}
	return mmi;
}

// Product of local transforms from just below p_root down to
// p_node (inclusive), root-first. Identity when p_node == p_root.
Transform3D acc_relative_to(Node *p_root, Node *p_node) {
	std::vector<Node *> chain;
	for (Node *cur = p_node; cur != nullptr && cur != p_root; cur = cur->get_parent()) {
		chain.push_back(cur);
	}
	Transform3D acc;
	for (size_t i = chain.size(); i-- > 0;) {
		if (Node3D *node3d = Object::cast_to<Node3D>(chain[i])) {
			acc = acc * node3d->get_transform();
		}
	}
	return acc;
}

// Replaces eligible mesh subtrees below the cell's content roots with
// per-(mesh, material) MultiMeshInstance3D nodes. Returns the number
// of mesh-bearing subtrees excluded (script/collision/signals/GUID).
// FR-10: maximal eligible subtrees below content roots collapse
// into WPInstanced_* MultiMesh nodes. Transforms are collected
// BEFORE any removal so offsets stay exact; content roots
// themselves are never candidates (GUID-stamped actors stay whole).
int apply_instancing_transformer(Node *p_cell_root, const String &p_cell_key, Ctx &p_ctx) {
	std::vector<Node *> eligible_roots;
	int excluded = 0;
	std::function<void(Node *)> find_candidates = [&](Node *node) {
		const TypedArray<Node> children = node->get_children();
		for (int i = 0; i < children.size(); i++) {
			Node *child = live_object<Node>(children[i]);
			if (child == nullptr) {
				continue;
			}
			if (subtree_eligible_for_instancing(child)) {
				eligible_roots.push_back(child);
			} else if (subtree_disqualified_for_instancing(child)) {
				// Script/collision/signal/GUID subtree: excluded whole,
				// never descended into (its meshes stay put with it).
				if (subtree_has_mesh(child)) {
					excluded++;
				}
			} else {
				find_candidates(child);
			}
		}
	};
	const TypedArray<Node> direct = p_cell_root->get_children();
	for (int i = 0; i < direct.size(); i++) {
		Node *child = live_object<Node>(direct[i]);
		if (child != nullptr) {
			find_candidates(child);
		}
	}
	if (eligible_roots.empty()) {
		return excluded;
	}
	std::map<std::string, MeshGroup> groups;
	for (Node *root_node : eligible_roots) {
		Node *parent = root_node->get_parent();
		const Transform3D parent_acc = parent != nullptr ? acc_relative_to(p_cell_root, parent) : Transform3D();
		collect_mesh_instances(root_node, parent_acc, groups);
	}
	for (Node *root_node : eligible_roots) {
		Node *parent = root_node->get_parent();
		if (parent != nullptr) {
			parent->remove_child(root_node);
		}
		memdelete(root_node);
	}
	for (const auto &kv : groups) {
		MultiMeshInstance3D *mmi = create_multimesh_instance(kv.second, "WPInstanced_" + sha256_hex(String(kv.first.c_str())).substr(0, 8));
		p_cell_root->add_child(mmi);
		mmi->set_owner(p_cell_root);
	}
	if (excluded > 0) {
		p_ctx.warnings.append("W4: " + String::num_int64(excluded) + " mesh subtrees excluded from the instancing transformer in cell " + p_cell_key + " (script, collision or signals).");
	}
	return excluded;
}

// ---- 2D ISM cell transformer (FR-10 2D depth) ----
// Mirrors the 3D transformer: maximal eligible subtrees below content
// roots collapse into WPInstanced_* MultiMeshInstance2D nodes grouped
// by texture. Transforms and colors are collected BEFORE any removal
// so offsets stay exact. Buffer layout probed (2D depth spike):
// 8 floats per instance [x.x, y.x, 0, origin.x, x.y, y.y, 0,
// origin.y], plus a trailing RGBA quadruple when any instance in the
// group is tinted. set_buffer (not the instance setters) carries the
// data so packed scenes round-trip from headless builds.
struct SpriteGroup {
	Ref<Texture2D> texture;
	std::vector<Transform2D> transforms;
	std::vector<Color> colors;
	bool any_color = false;
};

bool color_is_white(const Color &p_color) {
	return p_color.r == 1.0 && p_color.g == 1.0 && p_color.b == 1.0 && p_color.a == 1.0;
}

// Per-sprite representability in a MultiMeshInstance2D: the node draws
// one whole texture, so frame/region cropping, explicit texture
// filtering, invisibility and non-white ancestor modulate (which
// would not survive reparenting under the cell root) are all
// ineligible. The sprite's own modulate folds into the per-instance
// color instead. p_cell_root bounds the ancestor walk (exclusive).
bool sprite_eligible_for_instancing(Sprite2D *p_sprite, Node *p_cell_root) {
	Ref<Texture2D> texture = p_sprite->get_texture();
	if (!texture.is_valid()) {
		return false;
	}
	if (p_sprite->get_hframes() != 1 || p_sprite->get_vframes() != 1) {
		return false;
	}
	if (p_sprite->get_frame() != 0 || p_sprite->get_frame_coords() != Vector2i(0, 0)) {
		return false;
	}
	if (p_sprite->is_region_enabled()) {
		// Only a full-texture region is representable (whole texture
		// is drawn per instance; there is no per-instance rect).
		const Vector2 size = texture->get_size();
		if (!p_sprite->get_region_rect().is_equal_approx(Rect2(0.0, 0.0, size.x, size.y))) {
			return false;
		}
	}
	for (Node *cur = p_sprite; cur != nullptr && cur != p_cell_root; cur = cur->get_parent()) {
		CanvasItem *item = Object::cast_to<CanvasItem>(cur);
		if (item == nullptr) {
			continue;
		}
		if (!item->is_visible()) {
			return false;
		}
		if (item->get_texture_filter() != CanvasItem::TEXTURE_FILTER_PARENT_NODE) {
			return false;
		}
		if (item->get_texture_repeat() != CanvasItem::TEXTURE_REPEAT_PARENT_NODE) {
			return false;
		}
		if (cur != p_sprite && (!color_is_white(item->get_modulate()) || !color_is_white(item->get_self_modulate()))) {
			return false;
		}
	}
	return true;
}

bool subtree_has_sprite(Node *p_node) {
	bool found = false;
	walk_all(p_node, [&](Node *node) {
		if (Sprite2D *sprite = Object::cast_to<Sprite2D>(node)) {
			if (sprite->get_texture().is_valid()) {
				found = true;
			}
		}
	});
	return found;
}

// Whole-subtree disqualification, the 2D twin of the 3D predicate:
// script, collision, live signal connections or a wp_guid stamp
// anywhere inside excludes the root AND blocks descent.
bool subtree_disqualified_for_instancing_2d(Node *p_node) {
	bool bad = false;
	walk_all(p_node, [&](Node *node) {
		if (node->get_script().get_type() != Variant::NIL) {
			bad = true;
		}
		if (Object::cast_to<CollisionObject2D>(node) != nullptr) {
			bad = true;
		}
		if (node->has_meta("wp_guid")) {
			bad = true;
		}
		const TypedArray<Dictionary> sigs = node->get_signal_list();
		for (int s = 0; s < sigs.size() && !bad; s++) {
			const Dictionary sig_dict = sigs[s];
			const StringName signal_name = sig_dict.get("name", StringName(""));
			if (!signal_name.is_empty() && !node->get_signal_connection_list(signal_name).is_empty()) {
				bad = true;
			}
		}
	});
	return bad;
}

// Eligible only when nothing disqualifies AND every textured sprite
// inside is representable (an ineligible sprite would be destroyed
// with its subtree, so it must block eligibility and be descended
// into individually instead).
bool subtree_eligible_for_instancing_2d(Node *p_node, Node *p_cell_root) {
	bool ok = true;
	bool has_sprite = false;
	walk_all(p_node, [&](Node *node) {
		if (node->get_script().get_type() != Variant::NIL) {
			ok = false;
		}
		if (Object::cast_to<CollisionObject2D>(node) != nullptr) {
			ok = false;
		}
		if (node->has_meta("wp_guid")) {
			ok = false;
		}
		const TypedArray<Dictionary> sigs = node->get_signal_list();
		for (int s = 0; s < sigs.size() && ok; s++) {
			const Dictionary sig_dict = sigs[s];
			const StringName signal_name = sig_dict.get("name", StringName(""));
			if (!signal_name.is_empty() && !node->get_signal_connection_list(signal_name).is_empty()) {
				ok = false;
			}
		}
		if (Sprite2D *sprite = Object::cast_to<Sprite2D>(node)) {
			if (sprite->get_texture().is_valid()) {
				if (!sprite_eligible_for_instancing(sprite, p_cell_root)) {
					ok = false;
				} else {
					has_sprite = true;
				}
			}
		}
	});
	return ok && has_sprite;
}

// Accumulates cell-root-relative transforms into (texture) groups.
// The instance transform includes the sprite's draw offset: centred
// sprites shift by -size/2, flips mirror about the quad (folded into
// the basis, with the origin shifted by the texture size).
// The sprite's local draw transform relative to its own node:
// texture pixel (0, 0) lands at this origin. Centring shifts by
// -size/2; flips mirror within the quad (basis -1, origin shifted by
// the texture size on the flipped axis).
Transform2D sprite_draw_transform(Sprite2D *p_sprite, const Vector2 &p_tex_size) {
	const double fx = p_sprite->is_flipped_h() ? -1.0 : 1.0;
	const double fy = p_sprite->is_flipped_v() ? -1.0 : 1.0;
	Vector2 shift = p_sprite->get_offset();
	if (p_sprite->is_centered()) {
		shift += Vector2(-p_tex_size.x * 0.5, -p_tex_size.y * 0.5);
	}
	if (p_sprite->is_flipped_h()) {
		shift.x += p_tex_size.x;
	}
	if (p_sprite->is_flipped_v()) {
		shift.y += p_tex_size.y;
	}
	return Transform2D(Vector2(fx, 0.0), Vector2(0.0, fy), shift);
}

// Effective per-instance color: the sprite's own modulate folded
// with its self-modulate (ancestors must be white; see eligibility).
Color sprite_instance_color(Sprite2D *p_sprite) {
	const Color modulate = p_sprite->get_modulate();
	const Color self_modulate = p_sprite->get_self_modulate();
	return Color(modulate.r * self_modulate.r, modulate.g * self_modulate.g, modulate.b * self_modulate.b, modulate.a * self_modulate.a);
}

void collect_sprite_instances(Node *p_node, const Transform2D &p_parent_acc, Node *p_cell_root, std::map<std::string, SpriteGroup> &p_groups) {
	Transform2D acc = p_parent_acc;
	if (Node2D *node2d = Object::cast_to<Node2D>(p_node)) {
		acc = p_parent_acc * node2d->get_transform();
	}
	if (Sprite2D *sprite = Object::cast_to<Sprite2D>(p_node)) {
		Ref<Texture2D> texture = sprite->get_texture();
		if (texture.is_valid() && sprite_eligible_for_instancing(sprite, p_cell_root)) {
			const Transform2D draw = sprite_draw_transform(sprite, texture->get_size());
			const std::string key = String(resource_key(Ref<Resource>(texture))).utf8().get_data();
			SpriteGroup &group = p_groups[key];
			group.texture = texture;
			group.transforms.push_back(acc * draw);
			const Color color = sprite_instance_color(sprite);
			group.colors.push_back(color);
			if (!color_is_white(color)) {
				group.any_color = true;
			}
		}
	}
	const TypedArray<Node> children = p_node->get_children();
	for (int i = 0; i < children.size(); i++) {
		Node *child = live_object<Node>(children[i]);
		if (child != nullptr) {
			collect_sprite_instances(child, acc, p_cell_root, p_groups);
		}
	}
}

// Product of local transforms from just below p_root down to
// p_node (inclusive), root-first. The 2D twin of acc_relative_to.
Transform2D acc_relative_to_2d(Node *p_root, Node *p_node) {
	std::vector<Node *> chain;
	for (Node *cur = p_node; cur != nullptr && cur != p_root; cur = cur->get_parent()) {
		chain.push_back(cur);
	}
	Transform2D acc;
	for (size_t i = chain.size(); i-- > 0;) {
		if (Node2D *node2d = Object::cast_to<Node2D>(chain[i])) {
			acc = acc * node2d->get_transform();
		}
	}
	return acc;
}

// Builds one MultiMeshInstance2D from a group. Transforms and colors
// are written twice on purpose: the instance setters for the live
// RenderingServer path, and set_buffer (probed layout) so packed
// scenes keep the data when built headless, exactly as in 3D.
MultiMeshInstance2D *create_multimesh_instance_2d(const SpriteGroup &p_group, const String &p_name) {
	Ref<MultiMesh> multimesh;
	multimesh.instantiate();
	multimesh->set_transform_format(MultiMesh::TRANSFORM_2D);
	if (p_group.any_color) {
		multimesh->set_use_colors(true);
	}
	multimesh->set_instance_count(static_cast<int32_t>(p_group.transforms.size()));
	for (size_t i = 0; i < p_group.transforms.size(); i++) {
		multimesh->set_instance_transform_2d(static_cast<int32_t>(i), p_group.transforms[i]);
		if (p_group.any_color) {
			multimesh->set_instance_color(static_cast<int32_t>(i), p_group.colors[i]);
		}
	}
	{
		PackedFloat32Array buffer;
		for (size_t i = 0; i < p_group.transforms.size(); i++) {
			const Transform2D &t = p_group.transforms[i];
			buffer.append(static_cast<float>(t.columns[0].x));
			buffer.append(static_cast<float>(t.columns[1].x));
			buffer.append(0.0f);
			buffer.append(static_cast<float>(t.columns[2].x));
			buffer.append(static_cast<float>(t.columns[0].y));
			buffer.append(static_cast<float>(t.columns[1].y));
			buffer.append(0.0f);
			buffer.append(static_cast<float>(t.columns[2].y));
			if (p_group.any_color) {
				const Color &c = p_group.colors[i];
				buffer.append(static_cast<float>(c.r));
				buffer.append(static_cast<float>(c.g));
				buffer.append(static_cast<float>(c.b));
				buffer.append(static_cast<float>(c.a));
			}
		}
		multimesh->set_buffer(buffer);
	}
	MultiMeshInstance2D *mmi = memnew(MultiMeshInstance2D);
	mmi->set_name(p_name);
	mmi->set_multimesh(multimesh);
	mmi->set_texture(p_group.texture);
	return mmi;
}

// 2D twin of apply_instancing_transformer.
int apply_instancing_transformer_2d(Node *p_cell_root, const String &p_cell_key, Ctx &p_ctx) {
	std::vector<Node *> eligible_roots;
	int excluded = 0;
	std::function<void(Node *)> find_candidates = [&](Node *node) {
		const TypedArray<Node> children = node->get_children();
		for (int i = 0; i < children.size(); i++) {
			Node *child = live_object<Node>(children[i]);
			if (child == nullptr) {
				continue;
			}
			if (subtree_eligible_for_instancing_2d(child, p_cell_root)) {
				eligible_roots.push_back(child);
			} else if (subtree_disqualified_for_instancing_2d(child)) {
				// Script/collision/signal/GUID subtree: excluded whole,
				// never descended into (its sprites stay put with it).
				if (subtree_has_sprite(child)) {
					excluded++;
				}
			} else {
				find_candidates(child);
			}
		}
	};
	const TypedArray<Node> direct = p_cell_root->get_children();
	for (int i = 0; i < direct.size(); i++) {
		Node *child = live_object<Node>(direct[i]);
		if (child != nullptr) {
			find_candidates(child);
		}
	}
	if (eligible_roots.empty()) {
		return excluded;
	}
	std::map<std::string, SpriteGroup> groups;
	for (Node *root_node : eligible_roots) {
		Node *parent = root_node->get_parent();
		const Transform2D parent_acc = parent != nullptr ? acc_relative_to_2d(p_cell_root, parent) : Transform2D();
		collect_sprite_instances(root_node, parent_acc, p_cell_root, groups);
	}
	for (Node *root_node : eligible_roots) {
		Node *parent = root_node->get_parent();
		if (parent != nullptr) {
			parent->remove_child(root_node);
		}
		memdelete(root_node);
	}
	for (const auto &kv : groups) {
		MultiMeshInstance2D *mmi = create_multimesh_instance_2d(kv.second, "WPInstanced_" + sha256_hex(String(kv.first.c_str())).substr(0, 8));
		p_cell_root->add_child(mmi);
		mmi->set_owner(p_cell_root);
	}
	if (excluded > 0) {
		p_ctx.warnings.append("W4: " + String::num_int64(excluded) + " sprite subtrees excluded from the instancing transformer in cell " + p_cell_key + " (script, collision or signals).");
	}
	return excluded;
}

// ---- Merged HLOD generation (FR-34, merge+simplify slice) ----
// Per (detail cell, material) groups accumulate world-space soup via
// SurfaceTool::append_from; the soup is simplified with vendored
// meshoptimizer and the referenced vertices gathered (first-use
// order, every attribute stream remapped together). The single baked
// atlas material is a later slice; surfaces keep their source
// materials (or the layer's hlod_material_override). Arrays are
// built once per group after collection so the stats CSV stays
// complete even when the incremental hash gate skips repacking.
struct MergedGroup {
	Ref<Material> material;
	Ref<SurfaceTool> tool;
	Array arrays;
	int64_t verts_in = 0;
	int64_t tris_in = 0;
	int64_t verts_out = 0;
	int64_t tris_out = 0;
};

const double MERGED_SIMPLIFY_RATIO = 0.5;
const float MERGED_SIMPLIFY_ERROR = 0.01f; // metres

PackedVector3Array gather_vec3_array(const PackedVector3Array &p_src, const std::vector<int> &p_order) {
	PackedVector3Array out;
	out.resize(static_cast<int64_t>(p_order.size()));
	Vector3 *w = out.ptrw();
	const Vector3 *r = p_src.ptr();
	for (size_t i = 0; i < p_order.size(); i++) {
		w[i] = r[p_order[i]];
	}
	return out;
}

PackedVector2Array gather_vec2_array(const PackedVector2Array &p_src, const std::vector<int> &p_order) {
	PackedVector2Array out;
	out.resize(static_cast<int64_t>(p_order.size()));
	Vector2 *w = out.ptrw();
	const Vector2 *r = p_src.ptr();
	for (size_t i = 0; i < p_order.size(); i++) {
		w[i] = r[p_order[i]];
	}
	return out;
}

PackedColorArray gather_color_array(const PackedColorArray &p_src, const std::vector<int> &p_order) {
	PackedColorArray out;
	out.resize(static_cast<int64_t>(p_order.size()));
	Color *w = out.ptrw();
	const Color *r = p_src.ptr();
	for (size_t i = 0; i < p_order.size(); i++) {
		w[i] = r[p_order[i]];
	}
	return out;
}

PackedFloat32Array gather_tangent_array(const PackedFloat32Array &p_src, const std::vector<int> &p_order) {
	PackedFloat32Array out;
	if (p_src.size() < static_cast<int64_t>(p_order.size()) * 4) {
		return out;
	}
	out.resize(static_cast<int64_t>(p_order.size()) * 4);
	float *w = out.ptrw();
	const float *r = p_src.ptr();
	for (size_t i = 0; i < p_order.size(); i++) {
		const float *src4 = r + static_cast<size_t>(p_order[i]) * 4;
		float *dst4 = w + i * 4;
		dst4[0] = src4[0];
		dst4[1] = src4[1];
		dst4[2] = src4[2];
		dst4[3] = src4[3];
	}
	return out;
}

// Commits the group's soup, simplifies it, and stores the gathered
// arrays plus in/out counts on the group. Falls back to the
// unsimplified soup if meshoptimizer returns nothing usable.
void build_merged_arrays(MergedGroup &p_group) {
	p_group.arrays.clear();
	p_group.arrays.resize(Mesh::ARRAY_MAX);
	p_group.verts_in = 0;
	p_group.tris_in = 0;
	p_group.verts_out = 0;
	p_group.tris_out = 0;
	if (p_group.tool.is_null()) {
		return;
	}
	Ref<ArrayMesh> tool_mesh = p_group.tool->commit();
	if (!tool_mesh.is_valid() || tool_mesh->get_surface_count() == 0) {
		return;
	}
	const Array src = tool_mesh->surface_get_arrays(0);
	const PackedVector3Array verts = src[Mesh::ARRAY_VERTEX];
	p_group.verts_in = verts.size();
	if (p_group.verts_in == 0) {
		return;
	}
	// Input indices: SurfaceTool commits indexed meshes (probed:
	// 24 verts / 36 indices per box); sequential only as a fallback
	// for a surface without an index buffer.
	std::vector<unsigned int> indices;
	if (src[Mesh::ARRAY_INDEX].get_type() == Variant::PACKED_INT32_ARRAY) {
		const PackedInt32Array src_indices = src[Mesh::ARRAY_INDEX];
		indices.resize(static_cast<size_t>(src_indices.size()));
		const int32_t *iptr = src_indices.ptr();
		for (size_t i = 0; i < indices.size(); i++) {
			indices[i] = static_cast<unsigned int>(iptr[i]);
		}
	} else if (src[Mesh::ARRAY_INDEX].get_type() == Variant::PACKED_INT64_ARRAY) {
		const PackedInt64Array src_indices = src[Mesh::ARRAY_INDEX];
		indices.resize(static_cast<size_t>(src_indices.size()));
		const int64_t *iptr = src_indices.ptr();
		for (size_t i = 0; i < indices.size(); i++) {
			indices[i] = static_cast<unsigned int>(iptr[i]);
		}
	} else {
		indices.resize(static_cast<size_t>(p_group.verts_in));
		for (size_t i = 0; i < indices.size(); i++) {
			indices[i] = static_cast<unsigned int>(i);
		}
	}
	p_group.tris_in = static_cast<int64_t>(indices.size()) / 3;
	std::vector<float> positions(static_cast<size_t>(p_group.verts_in) * 3);
	const Vector3 *vptr = verts.ptr();
	for (int64_t i = 0; i < p_group.verts_in; i++) {
		positions[static_cast<size_t>(i) * 3 + 0] = static_cast<float>(vptr[i].x);
		positions[static_cast<size_t>(i) * 3 + 1] = static_cast<float>(vptr[i].y);
		positions[static_cast<size_t>(i) * 3 + 2] = static_cast<float>(vptr[i].z);
	}
	std::vector<unsigned int> simplified(indices.size());
	const size_t target = static_cast<size_t>(indices.size() * MERGED_SIMPLIFY_RATIO);
	float result_error = 0.0f;
	size_t out_count = meshopt_simplify(simplified.data(), indices.data(), indices.size(), positions.data(), static_cast<size_t>(p_group.verts_in), sizeof(float) * 3, target > 3 ? target : 3, MERGED_SIMPLIFY_ERROR, 0, &result_error);
	if (out_count == 0 || out_count > indices.size()) {
		simplified = indices;
		out_count = indices.size();
	}
	// Gather referenced vertices (first-use order) and remap the
	// simplified indices onto them; every attribute stream follows
	// the same order.
	std::vector<int> remap(static_cast<size_t>(p_group.verts_in), -1);
	std::vector<int> order;
	order.reserve(out_count);
	PackedInt32Array new_indices;
	new_indices.resize(static_cast<int64_t>(out_count));
	int32_t *new_ptr = new_indices.ptrw();
	for (size_t i = 0; i < out_count; i++) {
		const unsigned int v = simplified[i];
		if (remap[v] < 0) {
			remap[v] = static_cast<int>(order.size());
			order.push_back(static_cast<int>(v));
		}
		new_ptr[i] = remap[v];
	}
	p_group.arrays[Mesh::ARRAY_VERTEX] = gather_vec3_array(verts, order);
	p_group.arrays[Mesh::ARRAY_INDEX] = new_indices;
	if (src[Mesh::ARRAY_NORMAL].get_type() == Variant::PACKED_VECTOR3_ARRAY) {
		const PackedVector3Array normals = src[Mesh::ARRAY_NORMAL];
		if (normals.size() == p_group.verts_in) {
			p_group.arrays[Mesh::ARRAY_NORMAL] = gather_vec3_array(normals, order);
		}
	}
	if (src[Mesh::ARRAY_TANGENT].get_type() == Variant::PACKED_FLOAT32_ARRAY) {
		const PackedFloat32Array tangents = src[Mesh::ARRAY_TANGENT];
		p_group.arrays[Mesh::ARRAY_TANGENT] = gather_tangent_array(tangents, order);
	}
	if (src[Mesh::ARRAY_COLOR].get_type() == Variant::PACKED_COLOR_ARRAY) {
		const PackedColorArray colors = src[Mesh::ARRAY_COLOR];
		if (colors.size() == p_group.verts_in) {
			p_group.arrays[Mesh::ARRAY_COLOR] = gather_color_array(colors, order);
		}
	}
	if (src[Mesh::ARRAY_TEX_UV].get_type() == Variant::PACKED_VECTOR2_ARRAY) {
		const PackedVector2Array uvs = src[Mesh::ARRAY_TEX_UV];
		if (uvs.size() == p_group.verts_in) {
			p_group.arrays[Mesh::ARRAY_TEX_UV] = gather_vec2_array(uvs, order);
		}
	}
	if (src[Mesh::ARRAY_TEX_UV2].get_type() == Variant::PACKED_VECTOR2_ARRAY) {
		const PackedVector2Array uvs2 = src[Mesh::ARRAY_TEX_UV2];
		if (uvs2.size() == p_group.verts_in) {
			p_group.arrays[Mesh::ARRAY_TEX_UV2] = gather_vec2_array(uvs2, order);
		}
	}
	p_group.verts_out = static_cast<int64_t>(order.size());
	p_group.tris_out = static_cast<int64_t>(out_count) / 3;
}

} // namespace

// The export gate (FR-30): schema current, unique keys, every
// cell scene present in the project. Errors name files. Used by
// the CLI exit codes, the editor export plugin and the suites.
Dictionary WorldPartitionBuilder::validate_registry(const String &p_registry_path) {
	Dictionary report;
	PackedStringArray errors;
	PackedStringArray warnings;
	ResourceLoader *loader = ResourceLoader::get_singleton();
	Ref<Resource> resource;
	if (loader->exists(p_registry_path, "WorldPartitionRegistry")) {
		resource = loader->load(p_registry_path, "WorldPartitionRegistry", ResourceLoader::CACHE_MODE_REPLACE);
	}
	Ref<WorldPartitionRegistry> registry(resource);
	if (!registry.is_valid()) {
		errors.append("E3: registry does not exist or cannot be loaded: " + p_registry_path);
		report["ok"] = false;
		report["errors"] = errors;
		report["warnings"] = warnings;
		report["cells"] = 0;
		return report;
	}
	if (registry->get_schema_version() != WorldPartitionRegistry::get_current_schema_version()) {
		errors.append("E3: registry schema_version " + String::num_int64(registry->get_schema_version()) + " is not supported schema_version " + String::num_int64(WorldPartitionRegistry::get_current_schema_version()) + ": " + p_registry_path);
	}
	const TypedArray<WorldPartitionCellDesc> cells = registry->get_cells();
	std::set<std::string> seen_keys;
	for (int i = 0; i < cells.size(); i++) {
		Ref<WorldPartitionCellDesc> desc = cells[i];
		if (!desc.is_valid()) {
			errors.append("E3: registry contains a null cell entry: " + p_registry_path);
			continue;
		}
		const std::string key = String(desc->get_key()).utf8().get_data();
		if (seen_keys.count(key) != 0) {
			errors.append("E3: registry contains duplicate cell key " + String(desc->get_key()) + ": " + p_registry_path);
		}
		seen_keys.insert(key);
		const String scene_path = desc->get_scene_path();
		if (scene_path.is_empty() || !loader->exists(scene_path, "PackedScene")) {
			errors.append("E3: cell scene is missing for " + String(desc->get_key()) + ": " + scene_path);
		}
	}
	report["ok"] = errors.is_empty();
	report["errors"] = errors;
	report["warnings"] = warnings;
	report["cells"] = cells.size();
	return report;
}

// The single pipeline behind build_cells / validate_world /
// build_hlod. Phases: settings resolution -> inventory (markers,
// GUIDs, layer definitions + cycle guards) -> cross-cell E1 scan ->
// bounds + loose-grid assignment (+W1/W3) -> grouping -> override
// validation -> [write phase only] dir creation, bootstrap pack,
// detail cell packs (transformer + visibility helper applied in
// memory before pack), HLOD generation, registry write.
// Validation errors abort before anything is written; report_only
// stops after assignment. The authoring instance is off-tree
// throughout and freed on every return path.
static Dictionary run_build(const String &p_world_path, const String &p_output_dir, const Dictionary &p_options, bool p_write) {
	Ctx ctx;
	ctx.world_path = p_world_path;
	ctx.output_dir = p_output_dir;
	ctx.report_only = !p_write || opt_bool(p_options, "report_only", false);
	ctx.force_rebuild = opt_bool(p_options, "force_rebuild", false);
	ctx.fail_on_warning = opt_bool(p_options, "fail_on_warning", false);
	ctx.assign_missing_guids = opt_bool(p_options, "assign_missing_guids", false);
	ctx.max_cell_nodes = static_cast<int>(p_options.get("max_cell_nodes", 10000));
	ctx.visibility_auto_range = static_cast<double>(p_options.get("visibility_auto_range", 0.0));

	const Variant transformers_variant = p_options.get("transformers", Variant());
	if (transformers_variant.get_type() == Variant::PACKED_STRING_ARRAY) {
		const PackedStringArray transformers = transformers_variant;
		for (int i = 0; i < transformers.size(); i++) {
			if (transformers[i] == "instancing") {
				ctx.want_instancing = true;
			} else {
				ctx.warnings.append("W4: unknown transformer '" + transformers[i] + "' was not applied.");
			}
		}
	}

	ResourceLoader *loader = ResourceLoader::get_singleton();
	Ref<PackedScene> authoring_scene;
	if (loader->exists(p_world_path, "PackedScene")) {
		authoring_scene = Ref<PackedScene>(loader->load(p_world_path, "PackedScene", ResourceLoader::CACHE_MODE_REPLACE));
	}
	if (!authoring_scene.is_valid() || !authoring_scene->can_instantiate()) {
		ctx.errors.append("E3: authoring scene does not exist or cannot be instantiated: " + p_world_path);
		return make_report(ctx, false, "", "", "", 0, 0, 0, 0, PackedStringArray(), PackedStringArray());
	}
	Node *root_inst = authoring_scene->instantiate();
	if (root_inst == nullptr) {
		ctx.errors.append("E3: authoring scene failed to instantiate: " + p_world_path);
		return make_report(ctx, false, "", "", "", 0, 0, 0, 0, PackedStringArray(), PackedStringArray());
	}
	ctx.is_2d = Object::cast_to<Node2D>(root_inst) != nullptr;

	// Settings: option wins, then the world's own settings property,
	// then a default single-partition settings resource.
	{
		const Variant settings_variant = p_options.get("settings", Variant());
		if (settings_variant.get_type() == Variant::OBJECT) {
			ctx.settings = Ref<WorldPartitionSettings>(Object::cast_to<WorldPartitionSettings>(live_object(settings_variant)));
		}
	}
	if (!ctx.settings.is_valid()) {
		WorldPartitionWorld *world3 = Object::cast_to<WorldPartitionWorld>(root_inst);
		WorldPartitionWorld2D *world2 = Object::cast_to<WorldPartitionWorld2D>(root_inst);
		if (world3 != nullptr) {
			ctx.settings = world3->get_settings();
		} else if (world2 != nullptr) {
			ctx.settings = world2->get_settings();
		}
	}
	if (!ctx.settings.is_valid()) {
		ctx.settings.instantiate();
		Ref<WorldPartitionPartition> part;
		part.instantiate();
		part->set_partition_name(StringName("Main"));
		if (ctx.is_2d) {
			part->set_dimension(WorldPartitionPartition::DIM_2D);
			part->set_cell_size(1024.0);
			part->set_loading_range(2048.0);
		}
		TypedArray<WorldPartitionPartition> parts;
		parts.push_back(part);
		ctx.settings->set_partitions(parts);
	}
	if (ctx.settings->get_partitions().is_empty()) {
		ctx.errors.append("E2: settings for " + p_world_path + " declare no partitions.");
		memdelete(root_inst);
		return make_report(ctx, false, "", "", "", 0, 0, 0, 0, PackedStringArray(), PackedStringArray());
	}

	if (ctx.is_2d) {
		build_acc2(root_inst, Transform2D(), ctx);
	} else {
		build_acc3(root_inst, Transform3D(), ctx);
	}

	// Inventory: markers with GUID/partition validation, nested and
	// empty marker detection, and layer-definition registration
	// (parent chains walked once here so hierarchy/filters/cycles
	// are settled before any cell work happens).
	// Inventory markers.
	std::map<std::string, String> guid_paths;
	std::function<void(Node *, const String &, bool)> collect = [&](Node *node, const String &p_prefix, bool p_inside_marker) {
		const String path = p_prefix + String("/") + String(node->get_name());
		const bool marker_here = is_marker_node(node);
		if (marker_here) {
			if (p_inside_marker) {
				ctx.errors.append("E2: nested marker at " + path + ".");
			}
			auto info = std::make_unique<MarkerInfo>();
			info->node = node;
			info->is_2d_marker = Object::cast_to<WorldPartitionMarker2D>(node) != nullptr;
			if (info->is_2d_marker) {
				WorldPartitionMarker2D *marker = Object::cast_to<WorldPartitionMarker2D>(node);
				info->guid = marker->get_guid();
				info->partition_id = marker->get_partition_id();
				info->spatially_loaded = marker->get_spatially_loaded();
				info->main_only = marker->get_is_main_world_only();
				info->hlod_layer_id = marker->get_hlod_layer().is_valid() ? marker->get_hlod_layer()->get_id() : StringName();
				info->include_in_hlod = marker->get_include_in_hlod();
				const TypedArray<WorldPartitionDataLayer> layers = marker->get_data_layers();
				for (int i = 0; i < layers.size(); i++) {
					Ref<WorldPartitionDataLayer> layer = layers[i];
					if (layer.is_valid() && !layer->get_id().is_empty()) {
						info->layer_ids.append(String(layer->get_id()));
						Ref<WorldPartitionDataLayer> cursor = layer;
						std::set<std::string> chain_seen;
						while (cursor.is_valid() && !cursor->get_id().is_empty()) {
							const std::string lid = String(cursor->get_id()).utf8().get_data();
							if (chain_seen.count(lid) != 0) {
								ctx.errors.append("E2: data layer hierarchy cycle involving '" + String(cursor->get_id()) + "'.");
								break;
							}
							chain_seen.insert(lid);
							const auto existing = ctx.layers_by_id.find(lid);
							if (existing == ctx.layers_by_id.end()) {
								ctx.layers_by_id[lid] = cursor;
							} else {
								const String existing_parent = existing->second->get_parent().is_valid() ? String(existing->second->get_parent()->get_id()) : String();
								const String new_parent = cursor->get_parent().is_valid() ? String(cursor->get_parent()->get_id()) : String();
								if (existing_parent != new_parent || existing->second->get_load_filter() != cursor->get_load_filter()) {
									ctx.errors.append("E2: conflicting definitions for data layer '" + String(cursor->get_id()) + "' (parent or load filter differ between markers).");
								}
							}
							cursor = cursor->get_parent();
						}
					}
				}
			} else {
				WorldPartitionMarker *marker = Object::cast_to<WorldPartitionMarker>(node);
				info->guid = marker->get_guid();
				info->partition_id = marker->get_partition_id();
				info->spatially_loaded = marker->get_spatially_loaded();
				info->main_only = marker->get_is_main_world_only();
				info->hlod_layer_id = marker->get_hlod_layer().is_valid() ? marker->get_hlod_layer()->get_id() : StringName();
				info->include_in_hlod = marker->get_include_in_hlod();
				const TypedArray<WorldPartitionDataLayer> layers = marker->get_data_layers();
				for (int i = 0; i < layers.size(); i++) {
					Ref<WorldPartitionDataLayer> layer = layers[i];
					if (layer.is_valid() && !layer->get_id().is_empty()) {
						info->layer_ids.append(String(layer->get_id()));
						Ref<WorldPartitionDataLayer> cursor = layer;
						std::set<std::string> chain_seen;
						while (cursor.is_valid() && !cursor->get_id().is_empty()) {
							const std::string lid = String(cursor->get_id()).utf8().get_data();
							if (chain_seen.count(lid) != 0) {
								ctx.errors.append("E2: data layer hierarchy cycle involving '" + String(cursor->get_id()) + "'.");
								break;
							}
							chain_seen.insert(lid);
							const auto existing = ctx.layers_by_id.find(lid);
							if (existing == ctx.layers_by_id.end()) {
								ctx.layers_by_id[lid] = cursor;
							} else {
								const String existing_parent = existing->second->get_parent().is_valid() ? String(existing->second->get_parent()->get_id()) : String();
								const String new_parent = cursor->get_parent().is_valid() ? String(cursor->get_parent()->get_id()) : String();
								if (existing_parent != new_parent || existing->second->get_load_filter() != cursor->get_load_filter()) {
									ctx.errors.append("E2: conflicting definitions for data layer '" + String(cursor->get_id()) + "' (parent or load filter differ between markers).");
								}
							}
							cursor = cursor->get_parent();
						}
					}
				}
			}
			info->content = node->get_child_count() > 0 ? node->get_child(0) : nullptr;
			if (info->content == nullptr) {
				ctx.errors.append("E2: marker at " + path + " has no content child.");
			}
			if (info->guid.is_empty()) {
				if (ctx.assign_missing_guids) {
					const String generated = String("wp_") + sha256_hex(p_world_path + String("|") + path).substr(0, 24);
					info->guid = StringName(generated);
					if (info->is_2d_marker) {
						Object::cast_to<WorldPartitionMarker2D>(node)->set_guid(info->guid);
					} else {
						Object::cast_to<WorldPartitionMarker>(node)->set_guid(info->guid);
					}
				} else {
					ctx.errors.append("E2: marker at " + path + " has no GUID (set assign_missing_guids to generate one).");
				}
			}
			if (!info->guid.is_empty()) {
				const std::string guid_str = String(info->guid).utf8().get_data();
				const auto existing = guid_paths.find(guid_str);
				if (existing != guid_paths.end()) {
					ctx.errors.append("E2: duplicate marker GUID " + String(info->guid) + " at " + path + " and " + existing->second + ".");
				} else {
					guid_paths[guid_str] = path;
				}
			}
			Ref<WorldPartitionPartition> part = find_partition(ctx, info->partition_id);
			if (!part.is_valid()) {
				ctx.errors.append("E2: marker " + String(info->guid) + " at " + path + " names unknown partition '" + String(info->partition_id) + "'.");
			} else {
				const int want_dim = info->is_2d_marker ? WorldPartitionPartition::DIM_2D : WorldPartitionPartition::DIM_3D;
				if (part->get_dimension() != want_dim) {
					ctx.errors.append("E2: marker " + String(info->guid) + " at " + path + " has the wrong dimension for partition '" + String(info->partition_id) + "'.");
				}
			}
			ctx.markers.push_back(std::move(info));
		}
		const TypedArray<Node> children = node->get_children();
		for (int i = 0; i < children.size(); i++) {
			Node *child = live_object<Node>(children[i]);
			if (child != nullptr) {
				collect(child, path, p_inside_marker || marker_here);
			}
		}
	};
	collect(root_inst, "", false);

	// Data-layer definitions (Phase 2): hierarchy + filters + cycle check.
	Dictionary layer_hierarchy;
	Dictionary layer_filters;
	for (const auto &kv : ctx.layers_by_id) {
		Ref<WorldPartitionDataLayer> layer = kv.second;
		layer_filters[StringName(kv.first.c_str())] = layer->get_load_filter();
		Ref<WorldPartitionDataLayer> parent = layer->get_parent();
		if (parent.is_valid()) {
			if (parent->get_id().is_empty()) {
				ctx.errors.append("E2: data layer '" + String(layer->get_id()) + "' has a parent without an id.");
			} else if (String(parent->get_id()) != String(layer->get_id())) {
				layer_hierarchy[StringName(kv.first.c_str())] = parent->get_id();
			}
		}
		std::set<std::string> visited;
		Ref<WorldPartitionDataLayer> cursor = layer;
		while (cursor.is_valid() && !cursor->get_id().is_empty()) {
			const std::string cid = String(cursor->get_id()).utf8().get_data();
			if (visited.count(cid) != 0) {
				ctx.errors.append("E2: data layer hierarchy cycle involving '" + StringName(kv.first.c_str()) + "'.");
				break;
			}
			visited.insert(cid);
			cursor = cursor->get_parent();
		}
	}

	// E1 scan: signal connections crossing an ownership boundary
	// (cell<->cell, cell<->bootstrap) would break when scenes split.
	// Cross-cell references (E1).
	{
		std::map<Node *, std::string> owner_by_content;
		for (const auto &info : ctx.markers) {
			if (info->content != nullptr) {
				owner_by_content[info->content] = String(info->guid).utf8().get_data();
			}
		}
		auto owner_of = [&](Node *p_node) -> std::string {
			Node *current = p_node;
			while (current != nullptr && current != root_inst) {
				const auto it = owner_by_content.find(current);
				if (it != owner_by_content.end()) {
					return it->second;
				}
				current = current->get_parent();
			}
			return "bootstrap";
		};
		walk_all(root_inst, [&](Node *node) {
			const TypedArray<Dictionary> signals = node->get_signal_list();
			const std::string source_owner = owner_of(node);
			for (int s = 0; s < signals.size(); s++) {
				const Dictionary signal_dict = signals[s];
				const StringName signal_name = signal_dict.get("name", StringName(""));
				if (signal_name.is_empty()) {
					continue;
				}
				const TypedArray<Dictionary> connections = node->get_signal_connection_list(signal_name);
				for (int c = 0; c < connections.size(); c++) {
					const Dictionary connection_dict = connections[c];
					const Callable callable = connection_dict.get("callable", Callable());
					Object *target_obj = callable.get_object();
					Node *target_node = Object::cast_to<Node>(target_obj);
					if (target_node == nullptr) {
						continue;
					}
					const std::string target_owner = owner_of(target_node);
					if (target_owner != source_owner) {
						ctx.errors.append("E1: signal '" + String(signal_name) + "' from " + String(node->get_name()) + " (" + String(source_owner.c_str()) + ") reaches " + String(target_node->get_name()) + " (" + String(target_owner.c_str()) + ") across a cell boundary.");
					}
				}
			}
		});
	}

	// Bounds + assignment: level = lowest grid fitting the largest
	// bounds dimension; cell = centre rule; W1 spill and W3 size
	// warnings collected here, errors still abort later phases.
	// Bounds, assignment, warnings.
	for (auto &info_ptr : ctx.markers) {
		MarkerInfo &info = *info_ptr;
		if (info.content == nullptr) {
			continue;
		}
		info.node_count = count_nodes_recursive(info.content);
		Ref<WorldPartitionPartition> part = find_partition(ctx, info.partition_id);
		if (!part.is_valid()) {
			continue;
		}
		if (ctx.is_2d) {
			compute_bounds_2d(ctx, info);
			const double largest = std::max(info.bounds2.size.x, info.bounds2.size.y);
			int level = 0;
			double size = part->get_cell_size();
			while (size < largest && level < 10) {
				size *= 2.0;
				level++;
			}
			const Vector2 centre = info.bounds2.get_center();
			info.level = level;
			info.coord = part->cell_coord_for_position(Vector3(centre.x, centre.y, 0.0), level);
			const AABB cell3d = part->cell_bounds(info.coord, level);
			const double cell_size = size;
			const double overflow_x = std::max(0.0, static_cast<double>(cell3d.position.x - info.bounds2.position.x));
			const double overflow_x2 = std::max(0.0, static_cast<double>((info.bounds2.position.x + info.bounds2.size.x) - (cell3d.position.x + cell3d.size.x)));
			const double overflow_y = std::max(0.0, static_cast<double>(cell3d.position.y - info.bounds2.position.y));
			const double overflow_y2 = std::max(0.0, static_cast<double>((info.bounds2.position.y + info.bounds2.size.y) - (cell3d.position.y + cell3d.size.y)));
			const double worst = std::max(std::max(overflow_x, overflow_x2), std::max(overflow_y, overflow_y2));
			if (worst > cell_size * 0.25) {
				ctx.warnings.append("W1: marker " + String(info.guid) + " spills " + String::num(worst) + " past its cell (more than 1/4 of " + String::num(cell_size) + ").");
			}
		} else {
			compute_bounds_3d(ctx, info);
			double largest = std::max(info.bounds3.size.x, info.bounds3.size.z);
			if (!part->get_is_2d()) {
				largest = std::max(largest, static_cast<double>(info.bounds3.size.y));
			}
			int level = 0;
			double size = part->get_cell_size();
			while (size < largest && level < 10) {
				size *= 2.0;
				level++;
			}
			const Vector3 centre = info.bounds3.get_center();
			info.level = level;
			info.coord = part->cell_coord_for_position(centre, level);
			const AABB cell_bounds = part->cell_bounds(info.coord, level);
			double worst = 0.0;
			if (part->get_is_2d()) {
				worst = std::max(std::max(static_cast<double>(cell_bounds.position.x - info.bounds3.position.x), static_cast<double>((info.bounds3.position.x + info.bounds3.size.x) - (cell_bounds.position.x + cell_bounds.size.x))), std::max(static_cast<double>(cell_bounds.position.z - info.bounds3.position.z), static_cast<double>((info.bounds3.position.z + info.bounds3.size.z) - (cell_bounds.position.z + cell_bounds.size.z))));
			} else {
				worst = std::max(std::max(static_cast<double>(cell_bounds.position.x - info.bounds3.position.x), static_cast<double>((info.bounds3.position.x + info.bounds3.size.x) - (cell_bounds.position.x + cell_bounds.size.x))), std::max(std::max(static_cast<double>(cell_bounds.position.y - info.bounds3.position.y), static_cast<double>((info.bounds3.position.y + info.bounds3.size.y) - (cell_bounds.position.y + cell_bounds.size.y))), std::max(static_cast<double>(cell_bounds.position.z - info.bounds3.position.z), static_cast<double>((info.bounds3.position.z + info.bounds3.size.z) - (cell_bounds.position.z + cell_bounds.size.z)))));
			}
			if (worst > size * 0.25) {
				ctx.warnings.append("W1: marker " + String(info.guid) + " spills " + String::num(worst) + " past its cell (more than 1/4 of " + String::num(size) + ").");
			}
		}
		info.key = StringName(make_key(info.partition_id, info.level, info.coord));
		info.content_hash = sha256_hex(String(info.guid) + "|" + describe_subtree(info.content));
		if (info.node_count > ctx.max_cell_nodes) {
			ctx.warnings.append("W3: marker " + String(info.guid) + " subtree has " + String::num_int64(info.node_count) + " nodes, over the cell budget of " + String::num_int64(ctx.max_cell_nodes) + ".");
		}
	}

	// Grouping: spatially-loaded markers bucket by cell key;
	// always-loaded markers go to bootstrap; main-world-only drop.
	// Group spatially-loaded markers into cells.
	std::map<std::string, CellGroup> groups;
	std::vector<MarkerInfo *> bootstrap_markers;
	for (auto &info_ptr : ctx.markers) {
		MarkerInfo &info = *info_ptr;
		if (info.main_only) {
			continue;
		}
		if (!info.spatially_loaded) {
			bootstrap_markers.push_back(&info);
			continue;
		}
		if (info.content == nullptr || !find_partition(ctx, info.partition_id).is_valid()) {
			continue;
		}
		const std::string ks = String(info.key).utf8().get_data();
		CellGroup &group = groups[ks];
		if (group.markers.empty()) {
			group.key = info.key;
			group.partition_name = info.partition_id;
			group.level = info.level;
			group.coord = info.coord;
			group.bounds3 = info.bounds3;
			group.bounds2 = info.bounds2;
			group.bounds_init = true;
		} else {
			if (ctx.is_2d) {
				group.bounds2 = group.bounds2.merge(info.bounds2);
			} else {
				group.bounds3 = group.bounds3.merge(info.bounds3);
			}
		}
		group.markers.push_back(&info);
	}
	for (auto &kv : groups) {
		CellGroup &group = kv.second;
		std::vector<std::string> guids;
		String hash_input;
		for (MarkerInfo *info : group.markers) {
			guids.push_back(String(info->guid).utf8().get_data());
			hash_input += String(info->guid) + "|" + info->content_hash + ";";
		}
		std::sort(guids.begin(), guids.end());
		// Build options change generated output, so they belong in the
		// incremental hash: toggling the transformer or visibility
		// helper must repack even when authored content is unchanged.
		hash_input += String(ctx.want_instancing ? "|instancing" : "|plain") + "|" + String::num(ctx.visibility_auto_range);
		group.content_hash = sha256_hex(hash_input);
		group.filename = cell_filename(group.partition_name, group.level, group.coord);
	}

	const String world_base = p_world_path.get_file().get_basename();
	const String registry_filename = world_base + String("_registry.res");
	const String registry_path = ctx.output_dir.is_empty() ? String() : join_path(ctx.output_dir, registry_filename);
	const String bootstrap_path = ctx.output_dir.is_empty() ? String() : join_path(ctx.output_dir, "bootstrap.tscn");

	// Previous registry: GUID diff + incremental hashes.
	std::map<std::string, String> previous_hash_by_key;
	std::set<std::string> previous_guids;
	if (!registry_path.is_empty() && loader->exists(registry_path, "WorldPartitionRegistry")) {
		Ref<WorldPartitionRegistry> previous(loader->load(registry_path, "WorldPartitionRegistry", ResourceLoader::CACHE_MODE_REPLACE));
		if (previous.is_valid()) {
			const TypedArray<WorldPartitionCellDesc> old_cells = previous->get_cells();
			for (int i = 0; i < old_cells.size(); i++) {
				Ref<WorldPartitionCellDesc> old = old_cells[i];
				if (!old.is_valid()) {
					continue;
				}
				previous_hash_by_key[String(old->get_key()).utf8().get_data()] = old->get_content_hash();
				const PackedStringArray old_guids = old->get_actor_guids();
				for (int g = 0; g < old_guids.size(); g++) {
					previous_guids.insert(String(old_guids[g]).utf8().get_data());
				}
			}
		}
	}
	std::set<std::string> current_guids;
	for (const auto &info_ptr : ctx.markers) {
		if (!info_ptr->guid.is_empty()) {
			current_guids.insert(String(info_ptr->guid).utf8().get_data());
		}
	}
	PackedStringArray guids_added;
	PackedStringArray guids_removed;
	for (const std::string &guid : current_guids) {
		if (previous_guids.count(guid) == 0) {
			guids_added.append(String(guid.c_str()));
		}
	}
	for (const std::string &guid : previous_guids) {
		if (current_guids.count(guid) == 0) {
			guids_removed.append(String(guid.c_str()));
		}
	}

	// Overrides are validated up front (key + GUID set must match
	// the computed cell) so a bad override aborts with nothing
	// written, exactly like other validation errors.
	// FR-9 overrides are validated before anything is written.
	if (!ctx.output_dir.is_empty()) {
		for (auto &kv : groups) {
			CellGroup &group = kv.second;
			const String override_path = join_path(ctx.output_dir, "overrides/" + group.filename);
			if (!loader->exists(override_path, "PackedScene")) {
				continue;
			}
			Ref<PackedScene> override_scene(loader->load(override_path, "PackedScene", ResourceLoader::CACHE_MODE_REPLACE));
			Node *instance = override_scene.is_valid() ? override_scene->instantiate() : nullptr;
			if (instance == nullptr) {
				ctx.errors.append("E3: override cell scene cannot be instantiated: " + override_path);
				continue;
			}
			bool shape_ok = false;
			PackedStringArray got_guids;
			if (ctx.is_2d) {
				if (WorldPartitionCellRoot2D *cell_root = Object::cast_to<WorldPartitionCellRoot2D>(instance)) {
					shape_ok = cell_root->get_cell_key() == group.key;
					got_guids = cell_root->get_actor_guids();
				}
			} else {
				if (WorldPartitionCellRoot *cell_root = Object::cast_to<WorldPartitionCellRoot>(instance)) {
					shape_ok = cell_root->get_cell_key() == group.key;
					got_guids = cell_root->get_actor_guids();
				}
			}
			std::set<std::string> want;
			for (MarkerInfo *info : group.markers) {
				want.insert(String(info->guid).utf8().get_data());
			}
			std::set<std::string> got;
			for (int i = 0; i < got_guids.size(); i++) {
				got.insert(String(got_guids[i]).utf8().get_data());
			}
			if (!shape_ok || want != got) {
				ctx.errors.append("E3: override cell scene " + override_path + " does not match cell " + String(group.key) + " (key or actor GUIDs differ).");
			} else {
				group.is_override = true;
				group.scene_path = override_path;
			}
			memdelete(instance);
		}
	}

	const bool validation_failed = !ctx.errors.is_empty();
	if (ctx.report_only || validation_failed) {
		const bool ok = !validation_failed && (!ctx.fail_on_warning || ctx.warnings.is_empty());
		memdelete(root_inst);
		return make_report(ctx, ok, registry_path, bootstrap_path, "", static_cast<int>(groups.size()), 0, 0, 0, guids_added, guids_removed);
	}

	// ---- Write phase -------------------------------------------------
	ensure_dir(ctx.output_dir);
	ensure_dir(join_path(ctx.output_dir, "cells"));

	auto duplicate_with_acc = [&](Node *p_source) -> Node * {
		Node *dup = p_source->duplicate();
		if (dup == nullptr) {
			return nullptr;
		}
		if (ctx.is_2d) {
			if (Node2D *node2d = Object::cast_to<Node2D>(dup)) {
				node2d->set_transform(ctx.acc2[p_source->get_instance_id()]);
			}
		} else {
			if (Node3D *node3d = Object::cast_to<Node3D>(dup)) {
				node3d->set_transform(ctx.acc3[p_source->get_instance_id()]);
			}
		}
		return dup;
	};

	auto pack_and_save = [&](Node *p_pack_root, const String &p_path) -> bool {
		Ref<PackedScene> packed;
		packed.instantiate();
		if (packed->pack(p_pack_root) != OK) {
			ctx.errors.append("E3: PackedScene.pack() failed for " + p_path + ".");
			return false;
		}
		Node *check = packed->instantiate();
		if (check == nullptr) {
			ctx.errors.append("E3: generated scene fails re-instantiation: " + p_path + ".");
			return false;
		}
		memdelete(check);
		if (ResourceSaver::get_singleton()->save(packed, p_path) != OK) {
			ctx.errors.append("E3: ResourceSaver failed for " + p_path + ".");
			return false;
		}
		return true;
	};

	// Write phase: bootstrap packs unmarked direct children plus
	// content of spatially_loaded=false markers, transforms kept
	// relative to the authoring root.
	// Bootstrap scene.
	{
		Node *bootstrap_root = ctx.is_2d ? static_cast<Node *>(memnew(Node2D)) : static_cast<Node *>(memnew(Node3D));
		bootstrap_root->set_name("Bootstrap");
		const TypedArray<Node> children = root_inst->get_children();
		for (int i = 0; i < children.size(); i++) {
			Node *child = live_object<Node>(children[i]);
			if (child == nullptr || is_region_node(child)) {
				continue;
			}
			if (is_marker_node(child)) {
				MarkerInfo *found = nullptr;
				for (auto &info_ptr : ctx.markers) {
					if (info_ptr->node == child) {
						found = info_ptr.get();
						break;
					}
				}
				if (found == nullptr || found->main_only || found->spatially_loaded || found->content == nullptr) {
					continue;
				}
				Node *dup = duplicate_with_acc(found->content);
				if (dup != nullptr) {
					dup->set_meta("wp_guid", String(found->guid));
					bootstrap_root->add_child(dup);
					set_owners_recursive(dup, bootstrap_root);
				}
				continue;
			}
			Node *dup = duplicate_with_acc(child);
			if (dup != nullptr) {
				bootstrap_root->add_child(dup);
				set_owners_recursive(dup, bootstrap_root);
			}
		}
		(void)bootstrap_markers;
		pack_and_save(bootstrap_root, bootstrap_path);
		memdelete(bootstrap_root);
	}

	int packed_count = 0;
	int skipped_count = 0;
	int override_count = 0;
	TypedArray<WorldPartitionCellDesc> cell_descs;
	String hash_material;
	AABB world_aabb;
	bool world_aabb_init = false;
	for (auto &kv : groups) {
		CellGroup &group = kv.second;
		Ref<WorldPartitionCellDesc> desc;
		desc.instantiate();
		desc->set_key(group.key);
		desc->set_partition(group.partition_name);
		desc->set_level(group.level);
		desc->set_coord(group.coord);
		if (ctx.is_2d) {
			desc->set_aabb(AABB(Vector3(group.bounds2.position.x, group.bounds2.position.y, 0.0), Vector3(group.bounds2.size.x, group.bounds2.size.y, 0.0)));
			world_aabb = world_aabb_init ? world_aabb.merge(AABB(Vector3(group.bounds2.position.x, group.bounds2.position.y, 0.0), Vector3(group.bounds2.size.x, group.bounds2.size.y, 0.0))) : AABB(Vector3(group.bounds2.position.x, group.bounds2.position.y, 0.0), Vector3(group.bounds2.size.x, group.bounds2.size.y, 0.0));
		} else {
			desc->set_aabb(group.bounds3);
			world_aabb = world_aabb_init ? world_aabb.merge(group.bounds3) : group.bounds3;
		}
		world_aabb_init = true;
		PackedStringArray guids;
		std::set<std::string> layer_set;
		int total_nodes = 0;
		for (MarkerInfo *info : group.markers) {
			guids.append(String(info->guid));
			total_nodes += info->node_count;
			for (int li = 0; li < info->layer_ids.size(); li++) {
				layer_set.insert(String(info->layer_ids[li]).utf8().get_data());
			}
		}
		guids = sorted_strings(guids);
		desc->set_actor_guids(guids);
		PackedStringArray layer_ids;
		for (const std::string &lid : layer_set) {
			layer_ids.append(String(lid.c_str()));
		}
		desc->set_layer_ids(layer_ids);
		desc->set_est_cost(static_cast<double>(total_nodes));
		desc->set_content_hash(group.content_hash);
		hash_material += String(group.key) + "=" + group.content_hash + ";";

		if (group.is_override) {
			override_count++;
			skipped_count++;
			desc->set_scene_path(group.scene_path);
			cell_descs.push_back(desc);
			continue;
		}
		const String cell_path = join_path(ctx.output_dir, "cells/" + group.filename);
		const auto prev_it = previous_hash_by_key.find(kv.first);
		const bool unchanged = !ctx.force_rebuild && prev_it != previous_hash_by_key.end() && prev_it->second == group.content_hash && loader->exists(cell_path, "PackedScene");
		if (unchanged) {
			skipped_count++;
			desc->set_scene_path(cell_path);
			cell_descs.push_back(desc);
			continue;
		}
		Node *cell_root = nullptr;
		if (ctx.is_2d) {
			WorldPartitionCellRoot2D *root2d = memnew(WorldPartitionCellRoot2D);
			root2d->set_cell_key(group.key);
			root2d->set_partition(group.partition_name);
			root2d->set_level(group.level);
			root2d->set_actor_guids(guids);
			cell_root = root2d;
		} else {
			WorldPartitionCellRoot *root3d = memnew(WorldPartitionCellRoot);
			root3d->set_cell_key(group.key);
			root3d->set_partition(group.partition_name);
			root3d->set_level(group.level);
			root3d->set_actor_guids(guids);
			cell_root = root3d;
		}
		cell_root->set_name("CellRoot");
		for (MarkerInfo *info : group.markers) {
			Node *dup = duplicate_with_acc(info->content);
			if (dup != nullptr) {
				dup->set_meta("wp_guid", String(info->guid));
				cell_root->add_child(dup);
				set_owners_recursive(dup, cell_root);
			}
		}
		if (ctx.want_instancing) {
			if (ctx.is_2d) {
				apply_instancing_transformer_2d(cell_root, String(group.key), ctx);
			} else {
				apply_instancing_transformer(cell_root, String(group.key), ctx);
			}
		}
		if (ctx.visibility_auto_range > 0.0) {
			apply_visibility_helper(cell_root, ctx.visibility_auto_range, ctx);
		}
		if (pack_and_save(cell_root, cell_path)) {
			packed_count++;
		}
		memdelete(cell_root);
		desc->set_scene_path(cell_path);
		cell_descs.push_back(desc);
	}

	// HLOD generation: per setup, eligible actors (include_in_hlod,
	// matching layer id) contribute instanced meshes (grouped by
	// covering detail cell for Cover_<detail> subgroups) or custom
	// proxy instances at their anchors. Detail descriptors get
	// per-setup hlod_scene_paths afterwards.
	// ---- HLOD generation (Phase 3, T3.1-T3.4) ----
	{
		ensure_dir(join_path(ctx.output_dir, "hlod"));
		struct HLODGroup {
			StringName key;
			StringName partition_name;
			int setup_index = 0;
			Vector3i coord = Vector3i(0, 0, 0);
			double setup_cell_size = 0.0;
			double setup_range = 0.0;
			std::map<std::string, MeshGroup> mesh_groups;
			std::map<std::string, std::map<std::string, MeshGroup>> mesh_groups_by_detail;
			std::map<std::string, SpriteGroup> sprite_groups;
			std::map<std::string, std::map<std::string, SpriteGroup>> sprite_groups_by_detail;
			std::map<std::string, std::map<std::string, MergedGroup>> merged_groups_by_detail;
			Ref<Material> hlod_material_override;
			std::map<StringName, std::vector<MarkerInfo *>> actors_by_detail;
			std::vector<MarkerInfo *> actors;
			Ref<PackedScene> custom_proxy;
			StringName layer_id;
			int instance_count = 0;
			String scene_path;
			String hash_material;
		};
		std::map<std::string, HLODGroup> hlod_groups;
		auto hlod_coord_for = [](Ref<WorldPartitionPartition> part, const Vector3 &centre, double size) -> Vector3i {
			const Vector3 origin = part->get_origin();
			if (part->get_dimension() == WorldPartitionPartition::DIM_2D) {
				return Vector3i(static_cast<int>(Math::floor((centre.x - origin.x) / size)), static_cast<int>(Math::floor((centre.y - origin.y) / size)), 0);
			}
			if (part->get_is_2d()) {
				return Vector3i(static_cast<int>(Math::floor((centre.x - origin.x) / size)), 0, static_cast<int>(Math::floor((centre.z - origin.z) / size)));
			}
			return Vector3i(static_cast<int>(Math::floor((centre.x - origin.x) / size)), static_cast<int>(Math::floor((centre.y - origin.y) / size)), static_cast<int>(Math::floor((centre.z - origin.z) / size)));
		};
		auto hlod_bounds_for = [](Ref<WorldPartitionPartition> part, const Vector3i &coord, double size) -> AABB {
			const Vector3 origin = part->get_origin();
			const real_t s = static_cast<real_t>(size);
			if (part->get_dimension() == WorldPartitionPartition::DIM_2D) {
				return AABB(Vector3(origin.x + static_cast<real_t>(coord.x) * s, origin.y + static_cast<real_t>(coord.y) * s, origin.z), Vector3(s, s, 0.0));
			}
			if (part->get_is_2d()) {
				return AABB(Vector3(origin.x + static_cast<real_t>(coord.x) * s, origin.y - 2000000.0, origin.z + static_cast<real_t>(coord.z) * s), Vector3(s, 4000000.0, s));
			}
			return AABB(Vector3(origin.x + static_cast<real_t>(coord.x) * s, origin.y + static_cast<real_t>(coord.y) * s, origin.z + static_cast<real_t>(coord.z) * s), Vector3(s, s, s));
		};
		auto hlod_key_for = [](const StringName &partition_name, int setup_index, const Vector3i &coord) -> String {
			return String(partition_name) + ":HLOD" + String::num_int64(setup_index) + ":" + String::num_int64(coord.x) + "," + String::num_int64(coord.y) + "," + String::num_int64(coord.z);
		};
		auto actor_in_group = [](const HLODGroup &group, const StringName &guid) -> bool {
			for (MarkerInfo *actor : group.actors) {
				if (actor->guid == guid) {
					return true;
				}
			}
			return false;
		};

		const TypedArray<WorldPartitionPartition> all_parts = ctx.settings->get_partitions();
		for (int pi = 0; pi < all_parts.size(); pi++) {
			Ref<WorldPartitionPartition> part = all_parts[pi];
			if (!part.is_valid()) {
				continue;
			}
			const TypedArray<WorldPartitionHLODSetup> setups = part->get_hlod_setups();
			for (int k = 0; k < setups.size(); k++) {
				Ref<WorldPartitionHLODSetup> setup = setups[k];
				if (!setup.is_valid()) {
					continue;
				}
				double multiplier = 1.0;
				for (int m = 0; m <= k; m++) {
					multiplier *= 2.0;
				}
				const double setup_cell_size = setup->get_cell_size_override() > 0.0 ? setup->get_cell_size_override() : part->get_cell_size() * multiplier;
				const double setup_range = setup->get_loading_range_override() > 0.0 ? setup->get_loading_range_override() : part->get_loading_range() * multiplier;
				const TypedArray<WorldPartitionHLODLayer> layers = setup->get_layers();
				for (int li = 0; li < layers.size(); li++) {
					Ref<WorldPartitionHLODLayer> layer = layers[li];
					if (!layer.is_valid() || layer->get_type() == WorldPartitionHLODLayer::TYPE_NONE) {
						continue;
					}
					const bool is_instancing = layer->get_type() == WorldPartitionHLODLayer::TYPE_INSTANCING;
					const bool is_merged = layer->get_type() == WorldPartitionHLODLayer::TYPE_MERGED;
					if (is_merged && ctx.is_2d) {
						ctx.warnings.append("W4: merged HLOD layers are 3D-only; layer '" + String(layer->get_id()) + "' skipped in a 2D world.");
						continue;
					}
					if (!is_instancing && !is_merged && !layer->get_proxy_scene().is_valid()) {
						ctx.warnings.append("W4: custom HLOD layer '" + String(layer->get_id()) + "' has no proxy scene; skipped.");
						continue;
					}
					for (auto &info_ptr : ctx.markers) {
						MarkerInfo &info = *info_ptr;
						if (info.main_only || !info.spatially_loaded || !info.include_in_hlod || info.content == nullptr) {
							continue;
						}
						if (info.partition_id != part->get_partition_name() || info.hlod_layer_id.is_empty() || info.hlod_layer_id != layer->get_id()) {
							continue;
						}
						std::function<void(Node *)> collect_actor_meshes = [&](Node *node) {
							const TypedArray<Node> children = node->get_children();
							for (int ci = 0; ci < children.size(); ci++) {
								Node *child = live_object<Node>(children[ci]);
								if (child == nullptr || subtree_disqualified_for_instancing(child)) {
									continue;
								}
								walk_all(child, [&](Node *mn) {
									MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(mn);
									if (mi == nullptr || !mi->get_mesh().is_valid()) {
										return;
									}
									const auto acc_it = ctx.acc3.find(mn->get_instance_id());
									const Transform3D acc = acc_it == ctx.acc3.end() ? Transform3D() : acc_it->second;
									const AABB moved = transform_aabb(acc, mi->get_aabb());
									const double largest = std::max(moved.size.x, std::max(moved.size.y, moved.size.z));
									if (layer->get_min_extent_filter() > 0.0 && largest < layer->get_min_extent_filter()) {
										return;
									}
									const Vector3 centre = moved.get_center();
									const Vector3i coord = hlod_coord_for(part, centre, setup_cell_size);
									const std::string gkey = hlod_key_for(part->get_partition_name(), k, coord).utf8().get_data();
									HLODGroup &group = hlod_groups[gkey];
									if (group.actors.empty() && group.instance_count == 0 && group.layer_id.is_empty()) {
										group.key = StringName(gkey.c_str());
										group.partition_name = part->get_partition_name();
										group.setup_index = k;
										group.coord = coord;
										group.setup_cell_size = setup_cell_size;
										group.setup_range = setup_range;
										group.layer_id = layer->get_id();
									}
									Ref<BaseMaterial3D> mat = mi->get_material_override();
									const std::string mkey = String(resource_key(mi->get_mesh()) + "|" + resource_key(Ref<Resource>(mat))).utf8().get_data();
									MeshGroup &mg = group.mesh_groups[mkey];
									mg.mesh = mi->get_mesh();
									mg.material = mat;
									mg.transforms.push_back(acc);
									const Vector3i detail_coord = hlod_coord_for(part, centre, part->get_cell_size());
									const String detail_key = make_key(part->get_partition_name(), 0, detail_coord);
									MeshGroup &dmg = group.mesh_groups_by_detail[detail_key.utf8().get_data()][mkey];
									dmg.mesh = mi->get_mesh();
									dmg.material = mat;
									dmg.transforms.push_back(acc);
									auto &detail_actors = group.actors_by_detail[StringName(detail_key)];
									bool actor_seen = false;
									for (MarkerInfo *seen_actor : detail_actors) {
										if (seen_actor == &info) {
											actor_seen = true;
											break;
										}
									}
									if (!actor_seen) {
										detail_actors.push_back(&info);
									}
									group.instance_count++;
									group.hash_material += String::num(acc.origin.x) + "," + String::num(acc.origin.y) + "," + String::num(acc.origin.z) + ";";
									if (!actor_in_group(group, info.guid)) {
										group.actors.push_back(&info);
									}
								});
							}
						};
						// Merged twin: eligible mesh instances append their
						// surfaces (world-space) into per-(detail, material)
						// SurfaceTools; simplification runs after collection.
						std::function<void(Node *)> collect_actor_merged = [&](Node *node) {
							const TypedArray<Node> children = node->get_children();
							for (int ci = 0; ci < children.size(); ci++) {
								Node *child = live_object<Node>(children[ci]);
								if (child == nullptr || subtree_disqualified_for_instancing(child)) {
									continue;
								}
								walk_all(child, [&](Node *mn) {
									MeshInstance3D *mi = Object::cast_to<MeshInstance3D>(mn);
									if (mi == nullptr || !mi->get_mesh().is_valid()) {
										return;
									}
									const auto acc_it = ctx.acc3.find(mn->get_instance_id());
									const Transform3D acc = acc_it == ctx.acc3.end() ? Transform3D() : acc_it->second;
									const AABB moved = transform_aabb(acc, mi->get_aabb());
									const double largest = std::max(moved.size.x, std::max(moved.size.y, moved.size.z));
									if (layer->get_min_extent_filter() > 0.0 && largest < layer->get_min_extent_filter()) {
										return;
									}
									const Vector3 centre = moved.get_center();
									const Vector3i coord = hlod_coord_for(part, centre, setup_cell_size);
									const std::string gkey = hlod_key_for(part->get_partition_name(), k, coord).utf8().get_data();
									HLODGroup &group = hlod_groups[gkey];
									if (group.actors.empty() && group.instance_count == 0 && group.layer_id.is_empty()) {
										group.key = StringName(gkey.c_str());
										group.partition_name = part->get_partition_name();
										group.setup_index = k;
										group.coord = coord;
										group.setup_cell_size = setup_cell_size;
										group.setup_range = setup_range;
										group.layer_id = layer->get_id();
										group.hlod_material_override = layer->get_hlod_material_override();
									}
									const Vector3i detail_coord = hlod_coord_for(part, centre, part->get_cell_size());
									const String detail_key = make_key(part->get_partition_name(), 0, detail_coord);
									Ref<Mesh> mesh = mi->get_mesh();
									for (int si = 0; si < mesh->get_surface_count(); si++) {
										Ref<Material> mat = mi->get_material_override();
										if (!mat.is_valid()) {
											mat = mesh->surface_get_material(si);
										}
										const std::string mkey = String(resource_key(Ref<Resource>(mat))).utf8().get_data();
										MergedGroup &mg = group.merged_groups_by_detail[detail_key.utf8().get_data()][mkey];
										if (mg.tool.is_null()) {
											mg.tool.instantiate();
											mg.material = mat;
										}
										mg.tool->append_from(mesh, si, acc);
									}
									auto &detail_actors = group.actors_by_detail[StringName(detail_key)];
									bool actor_seen = false;
									for (MarkerInfo *seen_actor : detail_actors) {
										if (seen_actor == &info) {
											actor_seen = true;
											break;
										}
									}
									if (!actor_seen) {
										detail_actors.push_back(&info);
									}
									group.instance_count++;
									group.hash_material += String::num(acc.origin.x) + "," + String::num(acc.origin.y) + "," + String::num(acc.origin.z) + ";";
									if (!actor_in_group(group, info.guid)) {
										group.actors.push_back(&info);
									}
								});
							}
						};
						// 2D twin of collect_actor_meshes: eligible sprites
						// contribute world-space instances (ctx.acc2) to the
						// flat and per-detail sprite groups.
						std::function<void(Node *)> collect_actor_sprites = [&](Node *node) {
							const TypedArray<Node> children = node->get_children();
							for (int ci = 0; ci < children.size(); ci++) {
								Node *child = live_object<Node>(children[ci]);
								if (child == nullptr || subtree_disqualified_for_instancing_2d(child)) {
									continue;
								}
								walk_all(child, [&](Node *sn) {
									Sprite2D *sprite = Object::cast_to<Sprite2D>(sn);
									if (sprite == nullptr || !sprite->get_texture().is_valid()) {
										return;
									}
									if (!sprite_eligible_for_instancing(sprite, info.content)) {
										return;
									}
									const auto acc_it = ctx.acc2.find(sn->get_instance_id());
									const Transform2D acc = acc_it == ctx.acc2.end() ? Transform2D() : acc_it->second;
									// Moved rect (drawn quad in world space) for
									// the extent filter and covering cells.
									const Rect2 local_rect = sprite->get_rect();
									Vector2 min_corner = acc.basis_xform(local_rect.position) + acc.columns[2];
									Vector2 max_corner = min_corner;
									const Vector2 corners[3] = { local_rect.position + Vector2(local_rect.size.x, 0.0), local_rect.position + Vector2(0.0, local_rect.size.y), local_rect.position + local_rect.size };
									for (const Vector2 &corner : corners) {
										const Vector2 moved_corner = acc.basis_xform(corner) + acc.columns[2];
										min_corner.x = std::min(min_corner.x, moved_corner.x);
										min_corner.y = std::min(min_corner.y, moved_corner.y);
										max_corner.x = std::max(max_corner.x, moved_corner.x);
										max_corner.y = std::max(max_corner.y, moved_corner.y);
									}
									const Vector2 moved_size = max_corner - min_corner;
									const double largest = std::max(moved_size.x, moved_size.y);
									if (layer->get_min_extent_filter() > 0.0 && largest < layer->get_min_extent_filter()) {
										return;
									}
									const Vector2 centre2 = (min_corner + max_corner) * 0.5;
									const Vector3 centre(centre2.x, centre2.y, 0.0);
									const Vector3i coord = hlod_coord_for(part, centre, setup_cell_size);
									const std::string gkey = hlod_key_for(part->get_partition_name(), k, coord).utf8().get_data();
									HLODGroup &group = hlod_groups[gkey];
									if (group.actors.empty() && group.instance_count == 0 && group.layer_id.is_empty()) {
										group.key = StringName(gkey.c_str());
										group.partition_name = part->get_partition_name();
										group.setup_index = k;
										group.coord = coord;
										group.setup_cell_size = setup_cell_size;
										group.setup_range = setup_range;
										group.layer_id = layer->get_id();
									}
									Ref<Texture2D> texture = sprite->get_texture();
									const Transform2D inst = acc * sprite_draw_transform(sprite, texture->get_size());
									const Color color = sprite_instance_color(sprite);
									const std::string skey = String(resource_key(Ref<Resource>(texture))).utf8().get_data();
									SpriteGroup &sg = group.sprite_groups[skey];
									sg.texture = texture;
									sg.transforms.push_back(inst);
									sg.colors.push_back(color);
									if (!color_is_white(color)) {
										sg.any_color = true;
									}
									const Vector3i detail_coord = hlod_coord_for(part, centre, part->get_cell_size());
									const String detail_key = make_key(part->get_partition_name(), 0, detail_coord);
									SpriteGroup &dsg = group.sprite_groups_by_detail[detail_key.utf8().get_data()][skey];
									dsg.texture = texture;
									dsg.transforms.push_back(inst);
									dsg.colors.push_back(color);
									if (!color_is_white(color)) {
										dsg.any_color = true;
									}
									auto &detail_actors = group.actors_by_detail[StringName(detail_key)];
									bool actor_seen = false;
									for (MarkerInfo *seen_actor : detail_actors) {
										if (seen_actor == &info) {
											actor_seen = true;
											break;
										}
									}
									if (!actor_seen) {
										detail_actors.push_back(&info);
									}
									group.instance_count++;
									group.hash_material += String::num(inst.columns[2].x) + "," + String::num(inst.columns[2].y) + ";";
									if (!actor_in_group(group, info.guid)) {
										group.actors.push_back(&info);
									}
								});
							}
						};
						if (is_merged) {
							collect_actor_merged(info.content);
						} else if (is_instancing && ctx.is_2d) {
							collect_actor_sprites(info.content);
						} else if (is_instancing) {
							collect_actor_meshes(info.content);
						} else {
							const Vector3 centre = ctx.is_2d ? Vector3(info.bounds2.get_center().x, info.bounds2.get_center().y, 0.0) : info.bounds3.get_center();
							const Vector3i coord = hlod_coord_for(part, centre, setup_cell_size);
							const std::string gkey = hlod_key_for(part->get_partition_name(), k, coord).utf8().get_data();
							HLODGroup &group = hlod_groups[gkey];
							if (group.actors.empty() && group.custom_proxy.is_null()) {
								group.key = StringName(gkey.c_str());
								group.partition_name = part->get_partition_name();
								group.setup_index = k;
								group.coord = coord;
								group.setup_cell_size = setup_cell_size;
								group.setup_range = setup_range;
								group.layer_id = layer->get_id();
								group.custom_proxy = layer->get_proxy_scene();
							}
							if (!actor_in_group(group, info.guid)) {
								group.actors.push_back(&info);
							}
							{
								auto &detail_actors = group.actors_by_detail[info.key];
								bool actor_seen = false;
								for (MarkerInfo *seen_actor : detail_actors) {
									if (seen_actor == &info) {
										actor_seen = true;
										break;
									}
								}
								if (!actor_seen) {
									detail_actors.push_back(&info);
								}
							}
							group.instance_count++;
						}
					}
				}
			}
		}

		// Merged groups: simplify once per group now (arrays cached
		// for packing) and record stats rows, so the CSV stays
		// complete even for cells the hash gate skips repacking.
		struct MergedStatsRow {
			String hlod_key;
			String detail_key;
			String material_key;
			int64_t verts_in = 0;
			int64_t tris_in = 0;
			int64_t verts_out = 0;
			int64_t tris_out = 0;
		};
		std::vector<MergedStatsRow> merged_stats;
		for (auto &kv : hlod_groups) {
			HLODGroup &group = kv.second;
			for (auto &dkv : group.merged_groups_by_detail) {
				for (auto &mgkv : dkv.second) {
					build_merged_arrays(mgkv.second);
					MergedStatsRow row;
					row.hlod_key = group.key;
					row.detail_key = String(dkv.first.c_str());
					row.material_key = String(mgkv.first.c_str());
					row.verts_in = mgkv.second.verts_in;
					row.tris_in = mgkv.second.tris_in;
					row.verts_out = mgkv.second.verts_out;
					row.tris_out = mgkv.second.tris_out;
					merged_stats.push_back(row);
				}
			}
		}

		const size_t detail_count = cell_descs.size();
		for (auto &kv : hlod_groups) {
			HLODGroup &group = kv.second;
			if (group.actors.empty()) {
				continue;
			}
			PackedStringArray guids;
			std::set<std::string> guid_set;
			std::set<std::string> layer_set;
			for (MarkerInfo *actor : group.actors) {
				guid_set.insert(String(actor->guid).utf8().get_data());
				for (int li = 0; li < actor->layer_ids.size(); li++) {
					layer_set.insert(String(actor->layer_ids[li]).utf8().get_data());
				}
			}
			if (!group.layer_id.is_empty()) {
				layer_set.insert(String(group.layer_id).utf8().get_data());
			}
			for (const std::string &g : guid_set) {
				guids.append(String(g.c_str()));
			}
			const String filename = "hlod" + String::num_int64(group.setup_index) + "_" + String(group.partition_name) + "_L" + String::num_int64(group.setup_index + 1) + "_" + String::num_int64(group.coord.x) + "_" + String::num_int64(group.coord.y) + "_" + String::num_int64(group.coord.z) + ".tscn";
			group.scene_path = join_path(ctx.output_dir, "hlod/" + filename);
			const String content_hash = sha256_hex(String(kv.first.c_str()) + "|" + group.hash_material);
			const auto prev_it = previous_hash_by_key.find(kv.first);
			const bool unchanged = !ctx.force_rebuild && prev_it != previous_hash_by_key.end() && prev_it->second == content_hash && loader->exists(group.scene_path, "PackedScene");
			ctx.hlod_cells++;
			hash_material += String(group.key) + "=" + content_hash + ";";
			if (!unchanged) {
				Node *hlod_root = nullptr;
				if (ctx.is_2d) {
					WorldPartitionCellRoot2D *root2d = memnew(WorldPartitionCellRoot2D);
					root2d->set_cell_key(group.key);
					root2d->set_partition(group.partition_name);
					root2d->set_level(group.setup_index + 1);
					root2d->set_actor_guids(guids);
					hlod_root = root2d;
				} else {
					WorldPartitionCellRoot *root3d = memnew(WorldPartitionCellRoot);
					root3d->set_cell_key(group.key);
					root3d->set_partition(group.partition_name);
					root3d->set_level(group.setup_index + 1);
					root3d->set_actor_guids(guids);
					hlod_root = root3d;
				}
				hlod_root->set_name("CellRoot");
				auto make_cover_node = [&](const String &detail_key) -> Node * {
					Node *gnode = ctx.is_2d ? static_cast<Node *>(memnew(Node2D)) : static_cast<Node *>(memnew(Node3D));
					gnode->set_name(cover_group_name(detail_key));
					hlod_root->add_child(gnode);
					gnode->set_owner(hlod_root);
					return gnode;
				};
				// Per-detail groups (Phase 4 stabilization): the
				// scheduler hides each Cover_<detail> subtree while
				// that detail cell is Activated, so staggered approach
				// never both-shows and never gaps per sub-region.
				if (!group.mesh_groups_by_detail.empty()) {
					for (const auto &dkv : group.mesh_groups_by_detail) {
						Node *gnode = make_cover_node(String(dkv.first.c_str()));
						for (const auto &mgkv : dkv.second) {
							MultiMeshInstance3D *mmi = create_multimesh_instance(mgkv.second, "WPInstanced_" + sha256_hex(String(mgkv.first.c_str())).substr(0, 8));
							gnode->add_child(mmi);
							mmi->set_owner(hlod_root);
						}
					}
				} else if (!group.sprite_groups_by_detail.empty()) {
					for (const auto &dkv : group.sprite_groups_by_detail) {
						Node *gnode = make_cover_node(String(dkv.first.c_str()));
						for (const auto &sgkv : dkv.second) {
							MultiMeshInstance2D *mmi = create_multimesh_instance_2d(sgkv.second, "WPInstanced_" + sha256_hex(String(sgkv.first.c_str())).substr(0, 8));
							gnode->add_child(mmi);
							mmi->set_owner(hlod_root);
						}
					}
				} else if (!group.merged_groups_by_detail.empty()) {
					for (const auto &dkv : group.merged_groups_by_detail) {
						Node *gnode = make_cover_node(String(dkv.first.c_str()));
						Ref<ArrayMesh> merged_mesh;
						merged_mesh.instantiate();
						for (const auto &mgkv : dkv.second) {
							const PackedVector3Array mverts = mgkv.second.arrays[Mesh::ARRAY_VERTEX];
							if (mverts.is_empty()) {
								continue;
							}
							const int surf = merged_mesh->get_surface_count();
							merged_mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, mgkv.second.arrays);
							Ref<Material> smat = group.hlod_material_override.is_valid() ? group.hlod_material_override : mgkv.second.material;
							if (smat.is_valid()) {
								merged_mesh->surface_set_material(surf, smat);
							}
						}
						if (merged_mesh->get_surface_count() > 0) {
							MeshInstance3D *merged_node = memnew(MeshInstance3D);
							merged_node->set_name("WPMerged_" + sha256_hex(String(dkv.first.c_str())).substr(0, 8));
							merged_node->set_mesh(merged_mesh);
							gnode->add_child(merged_node);
							merged_node->set_owner(hlod_root);
						}
					}
				} else if (!group.sprite_groups.empty()) {
					for (const auto &sgkv : group.sprite_groups) {
						MultiMeshInstance2D *mmi = create_multimesh_instance_2d(sgkv.second, "WPInstanced_" + sha256_hex(String(sgkv.first.c_str())).substr(0, 8));
						hlod_root->add_child(mmi);
						mmi->set_owner(hlod_root);
					}
				} else {
					for (const auto &mgkv : group.mesh_groups) {
						MultiMeshInstance3D *mmi = create_multimesh_instance(mgkv.second, "WPInstanced_" + sha256_hex(String(mgkv.first.c_str())).substr(0, 8));
						hlod_root->add_child(mmi);
						mmi->set_owner(hlod_root);
					}
				}
				if (group.custom_proxy.is_valid()) {
					auto add_proxy = [&](Node *parent_node, MarkerInfo *actor) {
						Node *proxy_inst = group.custom_proxy->instantiate();
						if (proxy_inst == nullptr) {
							return;
						}
						if (ctx.is_2d) {
							if (Node2D *node2d = Object::cast_to<Node2D>(proxy_inst)) {
								node2d->set_transform(ctx.acc2[actor->content->get_instance_id()]);
							}
						} else {
							if (Node3D *node3d = Object::cast_to<Node3D>(proxy_inst)) {
								node3d->set_transform(ctx.acc3[actor->content->get_instance_id()]);
							}
						}
						proxy_inst->set_meta("wp_guid", String(actor->guid));
						// Keep the nested instance's internal ownership:
						// re-owning its children breaks the instance on
						// pack and leaks them on delete (probed). Only
						// the instance root is owned by hlod_root.
						parent_node->add_child(proxy_inst);
						proxy_inst->set_owner(hlod_root);
					};
					if (!group.actors_by_detail.empty()) {
						for (const auto &dkv : group.actors_by_detail) {
							Node *gnode = make_cover_node(String(dkv.first));
							for (MarkerInfo *actor : dkv.second) {
								add_proxy(gnode, actor);
							}
						}
					} else {
						for (MarkerInfo *actor : group.actors) {
							add_proxy(hlod_root, actor);
						}
					}
				}
				pack_and_save(hlod_root, group.scene_path);
				memdelete(hlod_root);
			}
			Ref<WorldPartitionCellDesc> desc;
			desc.instantiate();
			desc->set_key(group.key);
			desc->set_partition(group.partition_name);
			desc->set_level(group.setup_index + 1);
			desc->set_coord(group.coord);
			Ref<WorldPartitionPartition> desc_part = find_partition(ctx, group.partition_name);
			desc->set_aabb(desc_part.is_valid() ? hlod_bounds_for(desc_part, group.coord, group.setup_cell_size) : AABB());
			desc->set_scene_path(group.scene_path);
			desc->set_actor_guids(guids);
			PackedStringArray layer_ids;
			for (const std::string &lid : layer_set) {
				layer_ids.append(String(lid.c_str()));
			}
			desc->set_layer_ids(layer_ids);
			desc->set_est_cost(static_cast<double>(group.instance_count));
			desc->set_content_hash(content_hash);
			desc->set_is_hlod(true);
			desc->set_hlod_setup_index(group.setup_index);
			desc->set_loading_range(group.setup_range);
			cell_descs.push_back(desc);
		}
		if (!merged_stats.empty()) {
			const String stats_path = join_path(ctx.output_dir, "hlod_stats.csv");
			Ref<FileAccess> file = FileAccess::open(stats_path, FileAccess::WRITE);
			if (file.is_valid()) {
				auto csv_field = [](const String &p_s) -> String {
					return "\"" + p_s.replace("\"", "\"\"") + "\"";
				};
				file->store_line("hlod_key,detail_key,material,verts_in,tris_in,verts_out,tris_out");
				for (const MergedStatsRow &row : merged_stats) {
					file->store_line(csv_field(row.hlod_key) + "," + csv_field(row.detail_key) + "," + csv_field(row.material_key) + "," + String::num_int64(row.verts_in) + "," + String::num_int64(row.tris_in) + "," + String::num_int64(row.verts_out) + "," + String::num_int64(row.tris_out));
				}
				ctx.hlod_stats_path = stats_path;
			} else {
				ctx.warnings.append("W4: could not write HLOD stats CSV to '" + stats_path + "'.");
			}
		}

		// Detail cells point at the HLOD scene covering them, per setup.
		for (size_t di = 0; di < detail_count; di++) {
			Ref<WorldPartitionCellDesc> desc = cell_descs[static_cast<int>(di)];
			if (!desc.is_valid()) {
				continue;
			}
			Ref<WorldPartitionPartition> part = find_partition(ctx, desc->get_partition());
			if (!part.is_valid()) {
				continue;
			}
			const TypedArray<WorldPartitionHLODSetup> setups = part->get_hlod_setups();
			if (setups.is_empty()) {
				continue;
			}
			PackedStringArray paths;
			const Vector3 centre = desc->get_aabb().get_center();
			for (int k = 0; k < setups.size(); k++) {
				double multiplier = 1.0;
				for (int m = 0; m <= k; m++) {
					multiplier *= 2.0;
				}
				Ref<WorldPartitionHLODSetup> setup = setups[k];
				const double setup_cell_size = setup.is_valid() && setup->get_cell_size_override() > 0.0 ? setup->get_cell_size_override() : part->get_cell_size() * multiplier;
				const Vector3i coord = hlod_coord_for(part, centre, setup_cell_size);
				const std::string gkey = hlod_key_for(part->get_partition_name(), k, coord).utf8().get_data();
				const auto git = hlod_groups.find(gkey);
				paths.append(git == hlod_groups.end() ? String() : git->second.scene_path);
			}
			desc->set_hlod_scene_paths(paths);
		}
	}

	Ref<WorldPartitionRegistry> registry;
	registry.instantiate();
	registry->set_schema_version(WorldPartitionRegistry::get_current_schema_version());
	registry->set_bootstrap_scene_path(bootstrap_path);
	registry->set_cells(cell_descs);
	{
		Dictionary instances;
		Dictionary overrides;
		if (p_options.has("layer_instances")) {
			const Variant layers_variant = p_options.get("layer_instances", Variant());
			if (layers_variant.get_type() == Variant::DICTIONARY) {
				overrides = Dictionary(layers_variant);
			}
		}
		for (const auto &kv : ctx.layers_by_id) {
			const StringName lid(kv.first.c_str());
			instances[lid] = static_cast<int>(overrides.get(lid, 2));
		}
		const Array override_keys = overrides.keys();
		for (int64_t oi = 0; oi < override_keys.size(); oi++) {
			const StringName oid = override_keys[oi];
			if (!instances.has(oid)) {
				instances[oid] = overrides.get(oid, 2);
			}
		}
		registry->set_layer_instances(instances);
		registry->set_layer_hierarchy(layer_hierarchy);
		registry->set_layer_filters(layer_filters);
	}
	registry->set_world_aabb(world_aabb);
	const String build_hash = sha256_hex(hash_material);
	registry->set_build_hash(build_hash);
	if (ResourceSaver::get_singleton()->save(registry, registry_path) != OK) {
		ctx.errors.append("E3: ResourceSaver failed for registry " + registry_path + ".");
	}

	memdelete(root_inst);
	const bool ok = ctx.errors.is_empty() && (!ctx.fail_on_warning || ctx.warnings.is_empty());
	return make_report(ctx, ok, registry_path, bootstrap_path, build_hash, static_cast<int>(groups.size()), packed_count, skipped_count, override_count, guids_added, guids_removed);
}

Dictionary WorldPartitionBuilder::build_cells(const String &p_world_scene_path, const String &p_output_dir, const Dictionary &p_options) {
	return run_build(p_world_scene_path, p_output_dir, p_options, true);
}

Dictionary WorldPartitionBuilder::validate_world(const String &p_world_scene_path, const Dictionary &p_options) {
	String output_dir;
	if (p_options.has("output_dir")) {
		output_dir = String(p_options.get("output_dir", ""));
	}
	return run_build(p_world_scene_path, output_dir, p_options, false);
}

Dictionary WorldPartitionBuilder::build_hlod(const String &p_world_scene_path, const String &p_output_dir, const Dictionary &p_options) {
	// Phase 3: build_hlod runs the full pipeline (detail + HLOD scenes
	// when the partition declares setups); hlod_cells counts the
	// generated HLOD cells in the report.
	return run_build(p_world_scene_path, p_output_dir, p_options, true);
}

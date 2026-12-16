#include "world_partition/core/wp_streamer_core.hpp"

#include <algorithm>
#include <cmath>

static std::string key_str(const StringName &p_key) {
	return String(p_key).utf8().get_data();
}

// Index descriptors by key (first wins on duplicates: the builder
// guarantees uniqueness, hand-made registries may not). Empty-AABB
// bounds are derived in set_partitions once grid info exists.
void WPStreamerCore::set_cells(const TypedArray<WorldPartitionCellDesc> &p_cells) {
	records.clear();
	index_by_key.clear();
	for (int i = 0; i < p_cells.size(); i++) {
		Ref<WorldPartitionCellDesc> desc = p_cells[i];
		if (!desc.is_valid()) {
			continue;
		}
		WPCellRecord rec;
		rec.desc = desc;
		rec.key = desc->get_key();
		rec.partition = desc->get_partition();
		rec.level = desc->get_level();
		rec.is_hlod = desc->get_is_hlod();
		rec.hlod_setup_index = desc->get_hlod_setup_index();
		rec.coord = desc->get_coord();
		rec.bounds = desc->get_aabb();
		const std::string ks = key_str(rec.key);
		if (index_by_key.count(ks) != 0) {
			continue;
		}
		index_by_key[ks] = records.size();
		records.push_back(rec);
	}
}

// Mirror-pass inputs: per-partition setup cell sizes/ranges, already
// resolved by the world from partition hlod_setups (doubling rule).
void WPStreamerCore::set_hlod_setups(const StringName &p_partition, const std::vector<WPHLODSetupInfo> &p_setups) {
	hlod_setups[key_str(p_partition)] = p_setups;
}

// Stores grid infos and backfills empty descriptor AABBs from the
// partition grid (builder registries always carry content bounds;
// hand-built test registries often leave aabb empty).
void WPStreamerCore::set_partitions(const std::vector<WPPartitionInfo> &p_partitions) {
	partitions = p_partitions;
	// A descriptor with an empty AABB (hand-made registries in tests)
	// derives its bounds from its partition's grid.
	for (WPCellRecord &rec : records) {
		if (rec.bounds.size.x == 0.0 && rec.bounds.size.y == 0.0 && rec.bounds.size.z == 0.0) {
			const WPPartitionInfo *part = find_partition(rec.partition);
			if (part != nullptr) {
				rec.bounds = derive_bounds(*part, rec.coord, rec.level);
			}
		}
	}
}

const WPPartitionInfo *WPStreamerCore::find_partition(const StringName &p_name) const {
	for (const WPPartitionInfo &part : partitions) {
		if (part.name == p_name) {
			return &part;
		}
	}
	return nullptr;
}

// Level 0 is cell_size; each level doubles. Level is clamped to
// [0, 30] so exponential size growth can never overflow.
double WPStreamerCore::level_cell_size(const WPPartitionInfo &p_partition, int p_level) const {
	double size = p_partition.cell_size;
	const int clamped = p_level < 0 ? 0 : (p_level > 30 ? 30 : p_level);
	for (int i = 0; i < clamped; i++) {
		size *= 2.0;
	}
	return size;
}

// Plane-aware distance to an AABB: DIM_2D tests XY, 3D is_2d tests
// XZ, volume partitions test XYZ. Zero when inside on tested axes.
// This is the exact metric the hysteresis thresholds compare against.
double WPStreamerCore::distance_to_bounds(const Vector3 &p_position, const AABB &p_bounds, const WPPartitionInfo &p_partition) {
	const Vector3 lo = p_bounds.position;
	const Vector3 hi = p_bounds.position + p_bounds.size;
	double dx = 0.0;
	double dy = 0.0;
	double dz = 0.0;
	if (p_partition.dimension == 1) { // DIM_2D: grid in XY
		dx = p_position.x < lo.x ? static_cast<double>(lo.x - p_position.x) : (p_position.x > hi.x ? static_cast<double>(p_position.x - hi.x) : 0.0);
		dy = p_position.y < lo.y ? static_cast<double>(lo.y - p_position.y) : (p_position.y > hi.y ? static_cast<double>(p_position.y - hi.y) : 0.0);
		return std::sqrt(dx * dx + dy * dy);
	}
	if (p_partition.is_2d) { // 3D world, 2D cells: XZ only
		dx = p_position.x < lo.x ? static_cast<double>(lo.x - p_position.x) : (p_position.x > hi.x ? static_cast<double>(p_position.x - hi.x) : 0.0);
		dz = p_position.z < lo.z ? static_cast<double>(lo.z - p_position.z) : (p_position.z > hi.z ? static_cast<double>(p_position.z - hi.z) : 0.0);
		return std::sqrt(dx * dx + dz * dz);
	}
	dx = p_position.x < lo.x ? static_cast<double>(lo.x - p_position.x) : (p_position.x > hi.x ? static_cast<double>(p_position.x - hi.x) : 0.0);
	dy = p_position.y < lo.y ? static_cast<double>(lo.y - p_position.y) : (p_position.y > hi.y ? static_cast<double>(p_position.y - hi.y) : 0.0);
	dz = p_position.z < lo.z ? static_cast<double>(lo.z - p_position.z) : (p_position.z > hi.z ? static_cast<double>(p_position.z - hi.z) : 0.0);
	return std::sqrt(dx * dx + dy * dy + dz * dz);
}

AABB WPStreamerCore::derive_bounds(const WPPartitionInfo &p_partition, const Vector3i &p_coord, int p_level) {
	double size = p_partition.cell_size;
	const int clamped = p_level < 0 ? 0 : (p_level > 30 ? 30 : p_level);
	for (int i = 0; i < clamped; i++) {
		size *= 2.0;
	}
	const real_t s = static_cast<real_t>(size);
	const Vector3 &o = p_partition.origin;
	if (p_partition.dimension == 1) {
		return AABB(Vector3(o.x + static_cast<real_t>(p_coord.x) * s, o.y + static_cast<real_t>(p_coord.y) * s, o.z), Vector3(s, s, 0.0));
	}
	if (p_partition.is_2d) {
		const real_t height = 4000000.0;
		return AABB(Vector3(o.x + static_cast<real_t>(p_coord.x) * s, o.y - height * 0.5, o.z + static_cast<real_t>(p_coord.z) * s), Vector3(s, height, s));
	}
	return AABB(Vector3(o.x + static_cast<real_t>(p_coord.x) * s, o.y + static_cast<real_t>(p_coord.y) * s, o.z + static_cast<real_t>(p_coord.z) * s), Vector3(s, s, s));
}

// FR-21: a filtered layer imposes no cap on the other role.
// Unknown layers default to Both (applies everywhere).
bool WPStreamerCore::layer_filter_applies(const std::string &p_layer_id) const {
	const auto it = layer_filters.find(p_layer_id);
	if (it == layer_filters.end()) {
		return true; // Both (default)
	}
	if (it->second == 1) { // ClientOnly
		return runtime_role == 0;
	}
	if (it->second == 2) { // ServerOnly
		return runtime_role == 1;
	}
	return true;
}

// Effective cap for one cell: OR takes the max over applicable
// layers, AND the min. If EVERY layer is filtered out for this role
// the cell is uncapped (Activated), not blocked.
int WPStreamerCore::layer_cap_for(const WPCellRecord &p_record) const {
	if (!p_record.desc.is_valid()) {
		return WP_ACTIVATED;
	}
	const PackedStringArray ids = p_record.desc->get_layer_ids();
	if (ids.is_empty()) {
		return WP_ACTIVATED;
	}
	int cap = (logic_operator == 1) ? WP_ACTIVATED : WP_UNLOADED;
	bool any_applicable = false;
	for (int i = 0; i < ids.size(); i++) {
		if (!layer_filter_applies(key_str(StringName(ids[i])))) {
			continue; // FR-21: state not applied on the other role
		}
		any_applicable = true;
		const int state = get_layer_effective_state(StringName(ids[i]));
		if (logic_operator == 1) { // AND: every layer must allow it
			cap = state < cap ? state : cap;
		} else { // OR: any layer allows it
			cap = state > cap ? state : cap;
		}
	}
	return any_applicable ? cap : WP_ACTIVATED;
}

// Sphere sources test distance-to-bounds against margin+hysteresis;
// box sources test their expanded box against the cell bounds
// (margin = explicit radius, else the partition/setup range passed in).
bool WPStreamerCore::source_reaches(const WPSourceInfo &p_source, const WPCellRecord &p_record, const WPPartitionInfo &p_partition, double p_hysteresis) {
	const double margin = p_source.radius > 0.0 ? p_source.radius : p_partition.loading_range;
	if (p_source.is_box) {
		const AABB box(p_source.position - p_source.box_size * 0.5, p_source.box_size);
		return box.grow(static_cast<real_t>(margin + p_hysteresis)).intersects(p_record.bounds);
	}
	const double dist = distance_to_bounds(p_source.position, p_record.bounds, p_partition);
	return dist <= margin + p_hysteresis;
}

// The scheduler heart. Two passes, order matters:
//  1. Detail pass: hysteresis keeps wanted cells wanted until the
//     source leaves range by an extra quarter cell, so oscillating
//     on a boundary cannot flap activation. The best source (priority,
//     then distance) owns the target; pins override sources (but not
//     the server/client-only partition filter above them).
//  2. HLOD mirror pass: uses detail desires/state from pass 1 plus
//     live detail state. Warm-up: HLOD holds Loaded while covered
//     detail is ready-and-wanted; it activates in-range otherwise,
//     including the fly-away takeover tick (worlds run the activate
//     pass before the deactivate pass, so no neither-frame renders).
void WPStreamerCore::update_desired(const std::vector<WPSourceInfo> &p_sources, double p_now) {
	for (WPCellRecord &rec : records) {
		if (rec.is_hlod) {
			continue; // handled by the mirror pass below
		}
		WPPartitionInfo fallback;
		fallback.name = rec.partition;
		const WPPartitionInfo *part = find_partition(rec.partition);
		if (part == nullptr) {
			part = &fallback;
		}
		const double level_size = level_cell_size(*part, rec.level);
		const double hysteresis = level_size * 0.25;

		if (runtime_role == 1 && part->client_only_visible) {
			// FR-21 hook: client-only partitions are absent on a
			// server-role world, pins included.
			rec.desired_target = WP_UNLOADED;
			rec.has_desired = false;
			rec.block_on_slow = false;
			rec.source_index = -1;
			if (rec.undesired_since < 0.0) {
				rec.undesired_since = p_now;
			}
			continue;
		}

		int best_target = WP_UNLOADED;
		int best_priority = 0;
		double best_distance = 0.0;
		bool found = false;
		bool best_block = false;
		int best_source_index = -1;

		for (size_t source_i = 0; source_i < p_sources.size(); source_i++) {
			const WPSourceInfo &src = p_sources[source_i];
			if (!src.enabled) {
				continue;
			}
			if (!src.partitions.is_empty()) {
				bool listed = false;
				for (int i = 0; i < src.partitions.size(); i++) {
					if (StringName(src.partitions[i]) == rec.partition) {
						listed = true;
						break;
					}
				}
				if (src.include_mode && !listed) {
					continue;
				}
				if (!src.include_mode && listed) {
					continue;
				}
			}
			const double dist = distance_to_bounds(src.position, rec.bounds, *part);
			const double hyst = rec.has_desired ? hysteresis : 0.0;
			if (source_reaches(src, rec, *part, hyst)) {
				const int target = src.target_state < WP_LOADED ? WP_LOADED : (src.target_state > WP_ACTIVATED ? WP_ACTIVATED : src.target_state);
				if (!found || src.priority > best_priority || (src.priority == best_priority && dist < best_distance)) {
					found = true;
					best_target = target;
					best_priority = src.priority;
					best_distance = dist;
					best_block = src.block_on_slow || part->block_on_slow;
					best_source_index = static_cast<int>(source_i);
				}
			}
		}

		const auto pin_it = pins.find(key_str(rec.key));
		if (pin_it != pins.end()) {
			best_target = pin_it->second;
			found = true;
			best_block = part->block_on_slow;
			best_source_index = -1;
			if (!rec.has_desired) {
				best_distance = 0.0;
			}
		}

		if (found) {
			const int cap = layer_cap_for(rec);
			best_target = best_target < cap ? best_target : cap;
			rec.desired_target = best_target;
			rec.distance = best_distance;
			// Layer streaming priority (Phase 2): cells whose layers
			// fully allow activation load ahead of capped cells.
			rec.score = static_cast<double>(best_priority) * 1000000.0 + static_cast<double>(part->priority) * 1000.0 + static_cast<double>(cap) * 500.0 - best_distance;
			rec.block_on_slow = best_block;
			rec.source_index = best_source_index;
			rec.undesired_since = -1.0;
			rec.has_desired = best_target > WP_UNLOADED;
		} else {
			rec.desired_target = WP_UNLOADED;
			rec.has_desired = false;
			rec.block_on_slow = false;
			rec.source_index = -1;
			if (rec.undesired_since < 0.0) {
				rec.undesired_since = p_now;
			}
		}
	}

	// Phase 3 HLOD mirror pass (spec 7.2/7.4): detail desires above are
	// final. An HLOD cell warms up to Loaded while covered detail cells
	// are wanted, and activates only when no covered detail cell is
	// wanted at Loaded-or-Activated and a source is in setup range.
	for (WPCellRecord &rec : records) {
		if (!rec.is_hlod) {
			continue;
		}
		WPPartitionInfo fallback;
		fallback.name = rec.partition;
		const WPPartitionInfo *part = find_partition(rec.partition);
		if (part == nullptr) {
			part = &fallback;
		}
		auto mark_undesired = [&]() {
			rec.desired_target = WP_UNLOADED;
			rec.has_desired = false;
			rec.block_on_slow = false;
			rec.source_index = -1;
			if (rec.undesired_since < 0.0) {
				rec.undesired_since = p_now;
			}
		};
		if (runtime_role == 1 && part->client_only_visible) {
			mark_undesired();
			continue;
		}
		const auto setups_it = hlod_setups.find(key_str(rec.partition));
		if (setups_it == hlod_setups.end() || rec.hlod_setup_index < 0 || rec.hlod_setup_index >= static_cast<int>(setups_it->second.size())) {
			mark_undesired();
			continue;
		}
		const WPHLODSetupInfo &setup = setups_it->second[rec.hlod_setup_index];
		// Swap rule (SS7.4) with per-detail groups (Phase 4
		// stabilization): the HLOD CELL yields only when EVERY
		// covered detail/lower cell is Activated; partial coverage
		// is handled by hiding individual per-detail proxy groups
		// inside the HLOD scene (world sync_hlod_groups), so both
		// "never both" and "never neither" hold during staggered
		// approach (probed holes in both directions before groups).
		bool any_overlap = false;
		bool all_activated = true;
		bool any_wanted = false;
		for (const WPCellRecord &other : records) {
			if ((other.is_hlod && other.hlod_setup_index >= rec.hlod_setup_index) || other.partition != rec.partition) {
				continue;
			}
			bool overlaps = false;
			if (part->dimension == 1) {
				overlaps = other.bounds.position.x < rec.bounds.position.x + rec.bounds.size.x && rec.bounds.position.x < other.bounds.position.x + other.bounds.size.x && other.bounds.position.y < rec.bounds.position.y + rec.bounds.size.y && rec.bounds.position.y < other.bounds.position.y + other.bounds.size.y;
			} else if (part->is_2d) {
				overlaps = other.bounds.position.x < rec.bounds.position.x + rec.bounds.size.x && rec.bounds.position.x < other.bounds.position.x + other.bounds.size.x && other.bounds.position.z < rec.bounds.position.z + rec.bounds.size.z && rec.bounds.position.z < other.bounds.position.z + other.bounds.size.z;
			} else {
				overlaps = other.bounds.intersects(rec.bounds);
			}
			if (!overlaps) {
				continue;
			}
			any_overlap = true;
			if (other.state != WP_CELL_ACTIVATED) {
				all_activated = false;
			}
			if (other.desired_target >= WP_LOADED) {
				any_wanted = true;
			}
		}
		const bool covered_all_activated = any_overlap && all_activated;
		bool in_range = false;
		int best_priority = 0;
		double best_distance = 0.0;
		int best_index = -1;
		WPPartitionInfo range_part = *part;
		range_part.loading_range = setup.loading_range;
		const double hysteresis = setup.cell_size * 0.25;
		for (size_t source_i = 0; source_i < p_sources.size(); source_i++) {
			const WPSourceInfo &src = p_sources[source_i];
			if (!src.enabled) {
				continue;
			}
			if (!src.partitions.is_empty()) {
				bool listed = false;
				for (int pi = 0; pi < src.partitions.size(); pi++) {
					if (StringName(src.partitions[pi]) == rec.partition) {
						listed = true;
						break;
					}
				}
				if (src.include_mode && !listed) {
					continue;
				}
				if (!src.include_mode && listed) {
					continue;
				}
			}
			if (source_reaches(src, rec, range_part, rec.has_desired ? hysteresis : 0.0)) {
				const double dist = distance_to_bounds(src.position, rec.bounds, *part);
				if (!in_range || src.priority > best_priority || (src.priority == best_priority && dist < best_distance)) {
					in_range = true;
					best_priority = src.priority;
					best_distance = dist;
					best_index = static_cast<int>(source_i);
				}
			}
		}
		int target = WP_UNLOADED;
		int source_index = -1;
		const auto pin_it = pins.find(key_str(rec.key));
		if (pin_it != pins.end()) {
			target = pin_it->second;
		} else if (covered_all_activated && any_wanted) {
			// Every covered cell is actually visible: HLOD only
			// warm-holds Loaded (invisible).
			target = WP_LOADED;
		} else if (in_range) {
			// Includes fly-away takeover (covered detail unwanted)
			// and staggered approach (per-detail groups hide the
			// already-activated portions inside this cell).
			target = WP_ACTIVATED;
			source_index = best_index;
		} else if (covered_all_activated || any_wanted) {
			target = WP_LOADED;
		}
		if (target > WP_UNLOADED) {
			const int cap = layer_cap_for(rec);
			target = target < cap ? target : cap;
			rec.desired_target = target;
			rec.distance = best_distance;
			rec.score = static_cast<double>(best_priority) * 1000000.0 + static_cast<double>(part->priority) * 1000.0 + static_cast<double>(cap) * 500.0 - best_distance;
			rec.block_on_slow = false;
			rec.source_index = source_index;
			rec.undesired_since = -1.0;
			rec.has_desired = target > WP_UNLOADED;
		} else {
			mark_undesired();
		}
	}
}

int WPStreamerCore::get_cell_state(const StringName &p_key) const {
	const auto it = index_by_key.find(key_str(p_key));
	if (it == index_by_key.end()) {
		return WP_CELL_UNLOADED;
	}
	return records[it->second].state;
}

// Live-state recheck for the world's deactivate pass: desired
// snapshots from tick start go stale mid-tick (a detail can finish
// loading and activate inside poll_loads). True only when EVERY
// covered detail/lower cell is Activated right now.
bool WPStreamerCore::is_covered_by_activated_detail(const StringName &p_key) const {
	const auto it = index_by_key.find(key_str(p_key));
	if (it == index_by_key.end()) {
		return false;
	}
	const WPCellRecord &rec = records[it->second];
	if (!rec.is_hlod) {
		return false;
	}
	WPPartitionInfo fallback;
	fallback.name = rec.partition;
	const WPPartitionInfo *part = find_partition(rec.partition);
	if (part == nullptr) {
		part = &fallback;
	}
	bool any_overlap = false;
	for (const WPCellRecord &other : records) {
		if ((other.is_hlod && other.hlod_setup_index >= rec.hlod_setup_index) || other.partition != rec.partition) {
			continue;
		}
		bool overlaps = false;
		if (part->dimension == 1) {
			overlaps = other.bounds.position.x < rec.bounds.position.x + rec.bounds.size.x && rec.bounds.position.x < other.bounds.position.x + other.bounds.size.x && other.bounds.position.y < rec.bounds.position.y + rec.bounds.size.y && rec.bounds.position.y < other.bounds.position.y + other.bounds.size.y;
		} else if (part->is_2d) {
			overlaps = other.bounds.position.x < rec.bounds.position.x + rec.bounds.size.x && rec.bounds.position.x < other.bounds.position.x + other.bounds.size.x && other.bounds.position.z < rec.bounds.position.z + rec.bounds.size.z && rec.bounds.position.z < other.bounds.position.z + other.bounds.size.z;
		} else {
			overlaps = other.bounds.intersects(rec.bounds);
		}
		if (!overlaps) {
			continue;
		}
		any_overlap = true;
		if (other.state != WP_CELL_ACTIVATED) {
			return false; // not fully covered yet: HLOD cell stays
		}
	}
	return any_overlap;
}

// Geometric coverage list (detail records only) driving per-detail
// cover-group visibility sync in the world shells.
std::vector<StringName> WPStreamerCore::covering_detail_keys(const StringName &p_key) const {
	std::vector<StringName> out;
	const auto it = index_by_key.find(key_str(p_key));
	if (it == index_by_key.end()) {
		return out;
	}
	const WPCellRecord &rec = records[it->second];
	if (!rec.is_hlod) {
		return out;
	}
	WPPartitionInfo fallback;
	fallback.name = rec.partition;
	const WPPartitionInfo *part = find_partition(rec.partition);
	if (part == nullptr) {
		part = &fallback;
	}
	for (const WPCellRecord &other : records) {
		if (other.is_hlod || other.partition != rec.partition) {
			continue;
		}
		bool overlaps = false;
		if (part->dimension == 1) {
			overlaps = other.bounds.position.x < rec.bounds.position.x + rec.bounds.size.x && rec.bounds.position.x < other.bounds.position.x + other.bounds.size.x && other.bounds.position.y < rec.bounds.position.y + rec.bounds.size.y && rec.bounds.position.y < other.bounds.position.y + other.bounds.size.y;
		} else if (part->is_2d) {
			overlaps = other.bounds.position.x < rec.bounds.position.x + rec.bounds.size.x && rec.bounds.position.x < other.bounds.position.x + other.bounds.size.x && other.bounds.position.z < rec.bounds.position.z + rec.bounds.size.z && rec.bounds.position.z < other.bounds.position.z + other.bounds.size.z;
		} else {
			overlaps = other.bounds.intersects(rec.bounds);
		}
		if (overlaps) {
			out.push_back(other.key);
		}
	}
	return out;
}

int WPStreamerCore::get_desired_target(const StringName &p_key) const {
	const auto it = index_by_key.find(key_str(p_key));
	if (it == index_by_key.end()) {
		return WP_UNLOADED;
	}
	return records[it->second].desired_target;
}

bool WPStreamerCore::has_cell(const StringName &p_key) const {
	return index_by_key.count(key_str(p_key)) != 0;
}

void WPStreamerCore::set_cell_state(const StringName &p_key, int p_state) {
	const auto it = index_by_key.find(key_str(p_key));
	if (it != index_by_key.end()) {
		records[it->second].state = p_state;
	}
}

std::vector<WPCellRecord *> WPStreamerCore::record_ptrs() {
	std::vector<WPCellRecord *> out;
	out.reserve(records.size());
	for (WPCellRecord &rec : records) {
		out.push_back(&rec);
	}
	return out;
}

std::vector<WPCellRecord *> WPStreamerCore::pending_load_order() {
	std::vector<WPCellRecord *> out;
	for (WPCellRecord &rec : records) {
		if (rec.state == WP_CELL_UNLOADED && rec.desired_target > WP_UNLOADED) {
			out.push_back(&rec);
		}
	}
	std::sort(out.begin(), out.end(), [](const WPCellRecord *a, const WPCellRecord *b) { return a->score > b->score; });
	return out;
}

// Unknown keys are ignored: they can never match a record and
// would only grow the pin map (world pins are validated elsewhere).
void WPStreamerCore::pin_cell(const StringName &p_key, bool p_pinned, int p_target) {
	if (!has_cell(p_key)) {
		return; // unknown keys never match a record; don't grow the pin map
	}
	if (p_pinned) {
		pins[key_str(p_key)] = p_target < WP_LOADED ? WP_LOADED : (p_target > WP_ACTIVATED ? WP_ACTIVATED : p_target);
	} else {
		pins.erase(key_str(p_key));
	}
}

// Returns whether the value changed. Unset layers read as
// Activated, so a first set to Activated is a no-op (no spurious
// data_layer_state_changed signal).
bool WPStreamerCore::set_layer_state(const StringName &p_layer_id, int p_state, int &r_old) {
	const std::string ks = key_str(p_layer_id);
	const auto it = layer_states.find(ks);
	r_old = it == layer_states.end() ? WP_ACTIVATED : it->second;
	layer_states[ks] = p_state;
	return r_old != p_state;
}

int WPStreamerCore::get_layer_state(const StringName &p_layer_id) const {
	const auto it = layer_states.find(key_str(p_layer_id));
	return it == layer_states.end() ? WP_ACTIVATED : it->second;
}

// Hierarchy-min (FR-18): minimum runtime state along the parent
// chain. Cycles stop at the first repeat (builder rejects authored
// cycles; hand registries can still carry them safely).
int WPStreamerCore::get_layer_effective_state(const StringName &p_layer_id) const {
	// Hierarchy-min (FR-18): the minimum runtime state along the
	// parent chain. Cycles (builder-rejected, but hand-made registries
	// can carry them) stop at the first repeat instead of looping.
	int effective = get_layer_state(p_layer_id);
	std::map<std::string, bool> visited;
	std::string current = key_str(p_layer_id);
	visited[current] = true;
	while (true) {
		const auto it = layer_parents.find(current);
		if (it == layer_parents.end()) {
			break;
		}
		if (visited.count(it->second) != 0) {
			break;
		}
		visited[it->second] = true;
		const int parent_state = get_layer_state(StringName(it->second.c_str()));
		if (parent_state < effective) {
			effective = parent_state;
		}
		current = it->second;
	}
	return effective;
}

// Defensive copies: empty ids and self-parents are dropped here
// even though the registry setter validates (hand-built dicts).
void WPStreamerCore::set_layer_hierarchy(const Dictionary &p_hierarchy) {
	layer_parents.clear();
	const Array keys = p_hierarchy.keys();
	for (int i = 0; i < keys.size(); i++) {
		const StringName id = keys[i];
		const String parent = p_hierarchy.get(id, String());
		if (id.is_empty() || parent.is_empty() || String(id) == parent) {
			continue;
		}
		layer_parents[key_str(id)] = parent.utf8().get_data();
	}
}

// Filters are stored as ints 0 Both / 1 ClientOnly / 2 ServerOnly;
// out-of-range values are dropped (treated as Both).
void WPStreamerCore::set_layer_filters(const Dictionary &p_filters) {
	layer_filters.clear();
	const Array keys = p_filters.keys();
	for (int i = 0; i < keys.size(); i++) {
		const StringName id = keys[i];
		const int filter = static_cast<int>(p_filters.get(id, 0));
		if (!id.is_empty() && filter >= 0 && filter <= 2) {
			layer_filters[key_str(id)] = filter;
		}
	}
}

void WPStreamerCore::set_layer_states(const Dictionary &p_states) {
	layer_states.clear();
	const Array keys = p_states.keys();
	for (int i = 0; i < keys.size(); i++) {
		const StringName id = keys[i];
		const int state = static_cast<int>(p_states.get(id, WP_ACTIVATED));
		if (state >= WP_UNLOADED && state <= WP_ACTIVATED) {
			layer_states[key_str(id)] = state;
		}
	}
}

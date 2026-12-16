#pragma once

#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector3.hpp>

using namespace godot;

// Editor-only named region box in a 3D authoring scene (spec: 06
// section 6.5, 05 section 5.1 step 3). The builder strips these nodes;
// they never ship in generated cells or bootstrap scenes.
class WorldPartitionRegionVolume : public Node3D {
	GDCLASS(WorldPartitionRegionVolume, Node3D)

protected:
	static void _bind_methods();

public:
	void set_region_name(const StringName &p_name);
	StringName get_region_name() const;

	void set_size(const Vector3 &p_size);
	Vector3 get_size() const;

private:
	StringName region_name;
	Vector3 size = Vector3(128.0, 32.0, 128.0);
};

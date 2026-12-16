#pragma once

#include <godot_cpp/classes/node2d.hpp>
#include <godot_cpp/variant/string_name.hpp>
#include <godot_cpp/variant/vector2.hpp>

using namespace godot;

// Editor-only named region rect in a 2D authoring scene (spec: 10
// section 10.2). Drawn in the editor as a translucent rect; the
// builder strips these nodes from generated outputs.
class WorldPartitionRegionVolume2D : public Node2D {
	GDCLASS(WorldPartitionRegionVolume2D, Node2D)

protected:
	static void _bind_methods();

public:
	void _draw();
	void set_region_name(const StringName &p_name);
	StringName get_region_name() const;

	void set_size(const Vector2 &p_size);
	Vector2 get_size() const;

private:
	StringName region_name;
	Vector2 size = Vector2(1024.0, 1024.0);
};

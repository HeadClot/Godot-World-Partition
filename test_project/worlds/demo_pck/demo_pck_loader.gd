extends Node
## PCK/zip patch loader (T4.4 pattern): an autoload whose _init()
## mounts user://demo_patch.zip with replace=true BEFORE any scene
## (and therefore before the world threads its cell loads), so the
## patched cell scene at the same res:// path wins. Missing pack is
## a silent no-op — shipped games without a patch run unpatched.

const PACK_PATH := "user://demo_patch.zip"


func _init() -> void:
	if FileAccess.file_exists(PACK_PATH):
		if ProjectSettings.load_resource_pack(PACK_PATH, true):
			print("PCK_PATCH_LOADED")
		else:
			push_warning("demo_pck_loader: failed to load patch pack " + PACK_PATH)

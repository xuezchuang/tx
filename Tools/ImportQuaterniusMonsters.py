import os

import unreal


PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCE_ROOT = os.path.join(
    PROJECT_DIR,
    "SourceArt",
    "ThirdParty",
    "QuaterniusAnimatedMonsters",
    "Source",
    "Animated Monster Pack by @Quaternius",
    "FBX",
)
DESTINATION_ROOT = "/Game/GameClient/Monsters/Quaternius"
MONSTER_NAMES = ("Skeleton", "Slime", "Dragon", "Bat")


def build_import_options():
    options = unreal.FbxImportUI()
    options.set_editor_property("automated_import_should_detect_type", False)
    options.set_editor_property(
        "mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH
    )
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_animations", True)
    options.set_editor_property("import_materials", True)
    options.set_editor_property("import_textures", True)
    options.set_editor_property("create_physics_asset", True)

    skeletal_data = options.get_editor_property("skeletal_mesh_import_data")
    skeletal_data.set_editor_property("convert_scene", True)
    skeletal_data.set_editor_property("convert_scene_unit", True)
    skeletal_data.set_editor_property("import_uniform_scale", 1.0)
    skeletal_data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_COMPUTE_NORMALS)

    animation_data = options.get_editor_property("anim_sequence_import_data")
    animation_data.set_editor_property("convert_scene", True)
    animation_data.set_editor_property("convert_scene_unit", True)
    animation_data.set_editor_property("import_custom_attribute", True)
    return options


def import_monsters():
    missing_files = [
        os.path.join(SOURCE_ROOT, f"{name}.fbx")
        for name in MONSTER_NAMES
        if not os.path.isfile(os.path.join(SOURCE_ROOT, f"{name}.fbx"))
    ]
    if missing_files:
        for filename in missing_files:
            unreal.log_error(f"[RPG] Missing Quaternius monster source: {filename}")
        return

    tasks = []
    for name in MONSTER_NAMES:
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", os.path.join(SOURCE_ROOT, f"{name}.fbx"))
        task.set_editor_property("destination_path", f"{DESTINATION_ROOT}/{name}")
        task.set_editor_property("destination_name", f"SK_{name}")
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", True)
        task.set_editor_property("options", build_import_options())
        tasks.append(task)

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

    imported_count = 0
    for name in MONSTER_NAMES:
        destination = f"{DESTINATION_ROOT}/{name}"
        assets = unreal.EditorAssetLibrary.list_assets(destination, recursive=True)
        if not assets:
            unreal.log_error(f"[RPG] No assets imported for {name}: {destination}")
            continue
        imported_count += len(assets)
        unreal.log(f"[RPG] Imported {name} assets ({len(assets)}):")
        for asset_path in assets:
            asset = unreal.load_asset(asset_path)
            unreal.log(f"  {asset_path} [{asset.get_class().get_name() if asset else 'missing'}]")
        unreal.EditorAssetLibrary.save_directory(destination, only_if_is_dirty=False, recursive=True)

    unreal.log(f"[RPG] Quaternius monster import complete: {imported_count} assets")


import_monsters()

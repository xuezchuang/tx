import os

import unreal


PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCE_DIR = os.path.join(PROJECT_DIR, "SourceArt", "UI", "HUD", "UnitStatus")
DESTINATION_PATH = "/Game/GameClient/UI/HUD/UnitStatus"
REIMPORT_EXISTING = "-ReimportUnitStatusTextures" in unreal.SystemLibrary.get_command_line()
ASSETS = (
    ("T_UI_UnitPortraitFrame", "", DESTINATION_PATH),
    ("T_UI_DefaultUnitPortrait", "", DESTINATION_PATH),
)


def configure_texture(texture, asset_name):
    properties = (
        ("srgb", True),
        ("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI),
        ("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON),
        ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS),
        ("never_stream", True),
        ("address_x", unreal.TextureAddress.TA_CLAMP),
        ("address_y", unreal.TextureAddress.TA_CLAMP),
    )
    for property_name, value in properties:
        try:
            texture.set_editor_property(property_name, value)
        except Exception as error:
            unreal.log_warning(
                f"[RPG] Could not set {property_name} on {asset_name}: {error}"
            )


def import_unit_status_hud():
    for asset_name, source_subdir, destination_path in ASSETS:
        source_file = os.path.join(SOURCE_DIR, source_subdir, f"{asset_name}.png")
        if not os.path.isfile(source_file):
            unreal.log_error(f"[RPG] HUD source is missing: {source_file}")
            continue

        asset_path = f"{destination_path}/{asset_name}"
        if (unreal.EditorAssetLibrary.does_asset_exist(asset_path)
                and not REIMPORT_EXISTING):
            unreal.log(f"[RPG] Keeping existing HUD texture: {asset_path}")
            continue

        task = unreal.AssetImportTask()
        task.filename = source_file
        task.destination_path = destination_path
        task.destination_name = asset_name
        task.automated = True
        task.replace_existing = True
        task.save = True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

        texture = unreal.load_asset(asset_path)
        if not texture:
            unreal.log_error(f"[RPG] Failed to load imported HUD texture: {asset_path}")
            continue
        configure_texture(texture, asset_name)
        if not unreal.EditorAssetLibrary.save_loaded_asset(
                texture, only_if_is_dirty=False):
            raise RuntimeError(
                f"Could not save {asset_path}; close assets/editor before reimporting")
        unreal.log(
            f"[RPG] Unit HUD texture ready: {asset_path} "
            f"({texture.blueprint_get_size_x()}x{texture.blueprint_get_size_y()})"
        )


import_unit_status_hud()

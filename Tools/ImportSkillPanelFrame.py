import os

import unreal


PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCE_FILE = os.path.join(
    PROJECT_DIR,
    "SourceArt",
    "UI",
    "Skills",
    "Yijian",
    "SkillPanel",
    "T_UI_YijianSkillPanelFrame.png",
)
DESTINATION_PATH = "/Game/GameClient/UI/Skills"
ASSET_NAME = "T_UI_YijianSkillPanelFrame"


def set_texture_property(texture, property_name, value):
    try:
        texture.set_editor_property(property_name, value)
    except Exception as error:
        unreal.log_warning(
            f"[RPG] Could not set {property_name} on {ASSET_NAME}: {error}"
        )


def import_skill_panel_frame():
    if not os.path.isfile(SOURCE_FILE):
        unreal.log_error(f"[RPG] Skill panel source is missing: {SOURCE_FILE}")
        return

    task = unreal.AssetImportTask()
    task.filename = SOURCE_FILE
    task.destination_path = DESTINATION_PATH
    task.destination_name = ASSET_NAME
    task.automated = True
    task.replace_existing = True
    task.save = True

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    asset_path = f"{DESTINATION_PATH}/{ASSET_NAME}"
    texture = unreal.load_asset(asset_path)
    if not texture:
        unreal.log_error(f"[RPG] Failed to load imported skill panel: {asset_path}")
        return

    set_texture_property(texture, "srgb", True)
    set_texture_property(texture, "lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    set_texture_property(
        texture,
        "compression_settings",
        unreal.TextureCompressionSettings.TC_EDITOR_ICON,
    )
    set_texture_property(
        texture,
        "mip_gen_settings",
        unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    )
    set_texture_property(texture, "never_stream", True)
    set_texture_property(texture, "address_x", unreal.TextureAddress.TA_CLAMP)
    set_texture_property(texture, "address_y", unreal.TextureAddress.TA_CLAMP)

    unreal.EditorAssetLibrary.save_loaded_asset(texture, only_if_is_dirty=False)
    unreal.log(
        f"[RPG] Skill panel texture ready: {asset_path} "
        f"({texture.blueprint_get_size_x()}x{texture.blueprint_get_size_y()})"
    )


import_skill_panel_frame()

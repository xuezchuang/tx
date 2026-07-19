import os

import unreal


PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCE_DIR = os.path.join(
    PROJECT_DIR,
    "SourceArt",
    "UI",
    "Skills",
    "Yijian",
    "SkillPanel",
    "Components",
)
DESTINATION_PATH = "/Game/GameClient/UI/Skills/Textures"
TEXTURES = (
    ("T_UI_SkillWindowFrame.png", "T_UI_SkillWindowFrame", 1024),
    ("T_UI_SkillPanelBorder.png", "T_UI_SkillPanelBorder", 1024),
    ("T_UI_SkillSlotFrame.png", "T_UI_SkillSlotFrame", 256),
    ("T_UI_SkillLockedPreview.png", "T_UI_SkillLockedPreview", 1024),
    ("T_UI_SkillLock.png", "T_UI_SkillLock", 256),
)


def set_texture_property(texture, asset_name, property_name, value):
    try:
        texture.set_editor_property(property_name, value)
    except Exception as error:
        raise RuntimeError(
            f"Could not set {property_name} on {asset_name}: {error}"
        )


def import_component_textures():
    missing = [
        filename
        for filename, _, _ in TEXTURES
        if not os.path.isfile(os.path.join(SOURCE_DIR, filename))
    ]
    if missing:
        raise RuntimeError(f"Missing skill panel component textures: {missing}")

    tasks = []
    for filename, asset_name, _ in TEXTURES:
        task = unreal.AssetImportTask()
        task.filename = os.path.join(SOURCE_DIR, filename)
        task.destination_path = DESTINATION_PATH
        task.destination_name = asset_name
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

    for _, asset_name, max_texture_size in TEXTURES:
        asset_path = f"{DESTINATION_PATH}/{asset_name}"
        texture = unreal.EditorAssetLibrary.load_asset(asset_path)
        if not texture:
            raise RuntimeError(f"Failed to import skill UI texture: {asset_path}")

        properties = {
            "srgb": True,
            "lod_group": unreal.TextureGroup.TEXTUREGROUP_UI,
            "compression_settings": unreal.TextureCompressionSettings.TC_EDITOR_ICON,
            "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
            "never_stream": True,
            "address_x": unreal.TextureAddress.TA_CLAMP,
            "address_y": unreal.TextureAddress.TA_CLAMP,
            "max_texture_size": max_texture_size,
        }
        for property_name, value in properties.items():
            set_texture_property(texture, asset_name, property_name, value)

        if not unreal.EditorAssetLibrary.save_loaded_asset(
            texture, only_if_is_dirty=False
        ):
            raise RuntimeError(f"Could not save skill UI texture: {asset_path}")
        unreal.log(
            f"[RPG] Skill UI texture ready: {asset_path} "
            f"({texture.blueprint_get_size_x()}x{texture.blueprint_get_size_y()})"
        )


import_component_textures()

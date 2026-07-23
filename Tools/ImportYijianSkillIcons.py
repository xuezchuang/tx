import os

import unreal


PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())

ICON_IMPORTS = [
    (
        "SourceArt/UI/Skills/Yijian/TianhuiYunwujian/Icons/01_XuanYan.png",
        "/Game/GameClient/UI/Skills/Textures/TianhuiYunwujian/Icons",
        "T_Skill_Tianhui_XuanYan",
    ),
    (
        "SourceArt/UI/Skills/Yijian/TianhuiYunwujian/Icons/02_ShiYu.png",
        "/Game/GameClient/UI/Skills/Textures/TianhuiYunwujian/Icons",
        "T_Skill_Tianhui_TingYu",
    ),
    (
        "SourceArt/UI/Skills/Yijian/TianhuiYunwujian/Icons/03_LiuFeng.png",
        "/Game/GameClient/UI/Skills/Textures/TianhuiYunwujian/Icons",
        "T_Skill_Tianhui_LiuFeng",
    ),
    (
        "SourceArt/UI/Skills/Yijian/TianhuiYunwujian/Icons/04_GuiYuan.png",
        "/Game/GameClient/UI/Skills/Textures/TianhuiYunwujian/Icons",
        "T_Skill_Tianhui_GuiYuan",
    ),
    (
        "SourceArt/UI/Skills/Yijian/TianhuiYunwujian/Icons/05_HuanXin.png",
        "/Game/GameClient/UI/Skills/Textures/TianhuiYunwujian/Icons",
        "T_Skill_Tianhui_HuanXin",
    ),
    (
        "SourceArt/UI/Skills/Yijian/TianhuiYunwujian/Icons/06_BingJie.png",
        "/Game/GameClient/UI/Skills/Textures/TianhuiYunwujian/Icons",
        "T_Skill_Tianhui_BingJie",
    ),
    (
        "SourceArt/UI/Skills/Yijian/TianhuiYunwujian/Icons/07_TianHuiYunWuJian.png",
        "/Game/GameClient/UI/Skills/Textures/TianhuiYunwujian/Icons",
        "T_Skill_Tianhui_TianHuiYunWuJian",
    ),
    (
        "SourceArt/UI/Skills/Yijian/Yujianshu/Icons/07_YuJianShu.png",
        "/Game/GameClient/UI/Skills/Textures/Yujianshu/Icons",
        "T_Skill_Yujianshu_YuJianShu",
    ),
]


def source_path(relative_path):
    return os.path.normpath(os.path.join(PROJECT_DIR, *relative_path.split("/")))


def configure_ui_texture(texture, asset_path):
    properties = {
        "srgb": True,
        "lod_group": unreal.TextureGroup.TEXTUREGROUP_UI,
        "compression_settings": unreal.TextureCompressionSettings.TC_EDITOR_ICON,
        "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        "never_stream": True,
        "address_x": unreal.TextureAddress.TA_CLAMP,
        "address_y": unreal.TextureAddress.TA_CLAMP,
    }
    for property_name, value in properties.items():
        texture.set_editor_property(property_name, value)
    if not unreal.EditorAssetLibrary.save_loaded_asset(texture):
        raise RuntimeError(f"Failed to save imported texture: {asset_path}")


def import_icons():
    missing_sources = [
        source_path(relative_path)
        for relative_path, _, _ in ICON_IMPORTS
        if not os.path.isfile(source_path(relative_path))
    ]
    if missing_sources:
        raise RuntimeError("Missing source icons: " + ", ".join(missing_sources))

    tasks = []
    for relative_path, destination_path, destination_name in ICON_IMPORTS:
        task = unreal.AssetImportTask()
        task.filename = source_path(relative_path)
        task.destination_path = destination_path
        task.destination_name = destination_name
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)

    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

    failures = []
    for _, destination_path, destination_name in ICON_IMPORTS:
        asset_path = f"{destination_path}/{destination_name}"
        texture = unreal.load_asset(asset_path)
        if not isinstance(texture, unreal.Texture2D):
            failures.append(asset_path)
            continue
        configure_ui_texture(texture, asset_path)
        unreal.log(f"[YijianSkills] Imported UI texture: {asset_path}")

    if failures:
        raise RuntimeError("Failed to import textures: " + ", ".join(failures))


import_icons()

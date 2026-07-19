import unreal
import os


PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
PROJECT_ICON_IMPORTS = [
    (os.path.join(PROJECT_DIR, "photo", "1-1-1.png"), "T_Skill_SanyangTrueFire"),
    (os.path.join(PROJECT_DIR, "photo", "奕剑", "2-1.png"), "T_Skill_DaoshengFire"),
    (os.path.join(PROJECT_DIR, "photo", "1-3-1.png"), "T_Skill_XianxinSwordArt"),
    (os.path.join(PROJECT_DIR, "photo", "tianhui_xuanyan.png"), "T_Skill_Tianhui_Xuanyan"),
    (os.path.join(PROJECT_DIR, "photo", "tianhui_tingyu.png"), "T_Skill_Tianhui_Tingyu"),
    (os.path.join(PROJECT_DIR, "photo", "tianhui_liufeng.png"), "T_Skill_Tianhui_Liufeng"),
    (os.path.join(PROJECT_DIR, "photo", "tianhui_guiyuan.png"), "T_Skill_Tianhui_Guiyuan"),
    (os.path.join(PROJECT_DIR, "photo", "tianhui_huanxin.png"), "T_Skill_Tianhui_Huanxin"),
    (os.path.join(PROJECT_DIR, "photo", "tianhui_bingjie.png"), "T_Skill_Tianhui_Bingjie"),
    (os.path.join(PROJECT_DIR, "photo", "tianhui_passive.png"), "T_Skill_Tianhui_Passive"),
    (os.path.join(PROJECT_DIR, "photo", "tianhui_cloud_sword.png"), "T_Skill_TianhuiCloudSword"),
    (os.path.join(PROJECT_DIR, "photo", "奕剑", "2-2.png"), "T_Skill_ShangshanWater"),
    (os.path.join(PROJECT_DIR, "photo", "奕剑", "2-3.png"), "T_Skill_YouguiWuwu"),
    (os.path.join(PROJECT_DIR, "photo", "奕剑", "2-4.png"), "T_Skill_QuzeQuan"),
    (os.path.join(PROJECT_DIR, "photo", "奕剑", "2-5.png"), "T_Skill_ShenZizai"),
    (os.path.join(PROJECT_DIR, "photo", "奕剑", "2-6.png"), "T_Skill_GuanQimiao"),
    (os.path.join(PROJECT_DIR, "photo", "奕剑", "2-7.png"), "T_Skill_YujianArt"),
]

DESTINATION_PATH = "/Game/Placeholder/SkillIcons"
PROJECT_UI_IMPORTS = [
    (
        os.path.join(
            PROJECT_DIR,
            "SourceArt",
            "UI",
            "Skills",
            "Yijian",
            "SkillPanel",
            "T_UI_YijianSkillPanelFrame.png",
        ),
        "/Game/GameClient/UI/Skills",
        "T_UI_YijianSkillPanelFrame",
    ),
]


def import_skill_icons():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    tasks = []

    for filename, destination_name in PROJECT_ICON_IMPORTS:
        task = unreal.AssetImportTask()
        task.filename = filename
        task.destination_path = DESTINATION_PATH
        task.destination_name = destination_name
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)

    asset_tools.import_asset_tasks(tasks)

    for _, destination_name in PROJECT_ICON_IMPORTS:
        asset_path = f"{DESTINATION_PATH}/{destination_name}"
        texture = unreal.load_asset(asset_path)
        if texture:
            texture.set_editor_property("sRGB", True)
            try:
                texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
            except Exception:
                pass
            unreal.EditorAssetLibrary.save_loaded_asset(texture)
            unreal.log(f"[RPG] Imported skill icon: {asset_path}")
        else:
            unreal.log_error(f"[RPG] Failed to load imported skill icon: {asset_path}")

    ui_tasks = []
    for filename, destination_path, destination_name in PROJECT_UI_IMPORTS:
        task = unreal.AssetImportTask()
        task.filename = filename
        task.destination_path = destination_path
        task.destination_name = destination_name
        task.automated = True
        task.replace_existing = True
        task.save = True
        ui_tasks.append(task)

    asset_tools.import_asset_tasks(ui_tasks)

    for _, destination_path, destination_name in PROJECT_UI_IMPORTS:
        asset_path = f"{destination_path}/{destination_name}"
        texture = unreal.load_asset(asset_path)
        if texture:
            ui_properties = {
                "srgb": True,
                "lod_group": unreal.TextureGroup.TEXTUREGROUP_UI,
                "compression_settings": unreal.TextureCompressionSettings.TC_EDITOR_ICON,
                "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                "never_stream": True,
                "address_x": unreal.TextureAddress.TA_CLAMP,
                "address_y": unreal.TextureAddress.TA_CLAMP,
            }
            for property_name, value in ui_properties.items():
                try:
                    texture.set_editor_property(property_name, value)
                except Exception as error:
                    unreal.log_warning(
                        f"[RPG] Could not set {property_name} on "
                        f"{asset_path}: {error}"
                    )
            unreal.EditorAssetLibrary.save_loaded_asset(texture)
            unreal.log(f"[RPG] Imported UI texture: {asset_path}")
        else:
            unreal.log_error(f"[RPG] Failed to load imported UI texture: {asset_path}")


import_skill_icons()

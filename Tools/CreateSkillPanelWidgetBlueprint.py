import unreal


DESTINATION_PATH = "/Game/UI"
ASSET_NAME = "WBP_SkillPanel"
PARENT_CLASS_PATH = "/Script/GameClient.SkillPanelWidget"


def create_skill_panel_widget_blueprint():
    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    editor_asset_library = unreal.EditorAssetLibrary

    if not editor_asset_library.does_directory_exist(DESTINATION_PATH):
        editor_asset_library.make_directory(DESTINATION_PATH)

    asset_path = f"{DESTINATION_PATH}/{ASSET_NAME}"
    if editor_asset_library.does_asset_exist(asset_path):
        unreal.log(f"[RPG] Skill panel widget blueprint already exists: {asset_path}")
        blueprint = unreal.load_asset(asset_path)
    else:
        parent_class = unreal.load_class(None, PARENT_CLASS_PATH)
        if not parent_class:
            unreal.log_error(f"[RPG] Failed to load parent class: {PARENT_CLASS_PATH}")
            return

        factory = unreal.WidgetBlueprintFactory()
        factory.set_editor_property("parent_class", parent_class)
        blueprint = asset_tools.create_asset(ASSET_NAME, DESTINATION_PATH, unreal.WidgetBlueprint, factory)
        if not blueprint:
            unreal.log_error(f"[RPG] Failed to create widget blueprint: {asset_path}")
            return

    unreal.EditorAssetLibrary.save_loaded_asset(blueprint)
    unreal.log(f"[RPG] Skill panel widget blueprint ready: {asset_path}")


create_skill_panel_widget_blueprint()

import unreal


FOLDER = "/Game/GameClient/UI/HUD/UnitStatus"
TOOL = unreal.UMGToolSet.get_default_object()


def invoke(target, function_name, *args):
    return target.call_method(function_name, args=args)


def adjust_portrait(asset_name, inset, size):
    asset_path = f"{FOLDER}/{asset_name}"
    blueprint = unreal.EditorAssetLibrary.load_asset(asset_path)
    if not blueprint:
        raise RuntimeError(f"Missing Widget Blueprint: {asset_path}")

    widget_info = {
        str(info.widget_name): info
        for info in invoke(TOOL, "GetWidgets", blueprint).widgets
    }
    portrait = widget_info.get("PortraitImage")
    if not portrait or not portrait.slot:
        raise RuntimeError(f"{asset_name} has no CanvasSlot for PortraitImage")

    invoke(portrait.slot, "SetPosition", unreal.Vector2D(inset, inset))
    invoke(portrait.slot, "SetSize", unreal.Vector2D(size, size))

    if not invoke(TOOL, "CompileWidgetBlueprint", blueprint):
        raise RuntimeError(f"Widget Blueprint compile failed: {asset_name}")
    if not unreal.EditorAssetLibrary.save_loaded_asset(
            blueprint, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save Widget Blueprint: {asset_name}")

    unreal.log(
        f"[RPG] Adjusted {asset_name}.PortraitImage: "
        f"position=({inset}, {inset}), size=({size}, {size})")


adjust_portrait("WBP_PlayerStatusFrame", 8.0, 80.0)
adjust_portrait("WBP_TargetStatusFrame", 6.0, 58.0)

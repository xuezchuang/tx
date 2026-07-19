import unreal


FOLDER = "/Game/GameClient/UI/HUD/UnitStatus"
TOOL = unreal.UMGToolSet.get_default_object()
WHITE_TEXTURE = unreal.load_asset(
    "/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")


def invoke(target, function_name, *args):
    return target.call_method(function_name, args=args)


def vector_matches(value, expected_x, expected_y, tolerance=0.01):
    return (abs(value.x - expected_x) <= tolerance
            and abs(value.y - expected_y) <= tolerance)


def verify_blueprint(asset_name, is_player):
    blueprint = unreal.EditorAssetLibrary.load_asset(f"{FOLDER}/{asset_name}")
    if not blueprint:
        raise RuntimeError(f"Missing Widget Blueprint: {asset_name}")

    tree = invoke(TOOL, "GetWidgets", blueprint)
    widgets = {str(info.widget_name): info.widget for info in tree.widgets}
    required = {
        "UnitStatusRoot", "UnitStatusFrame", "PortraitImage", "PortraitFrameImage",
        "NameText", "LevelBadge", "LevelText", "HealthValueText",
        "HealthBar", "HealthBarWell", "ManaBar", "ManaBarWell",
        "StaminaBar", "StaminaBarWell",
    }
    missing = sorted(required.difference(widgets))
    if missing:
        raise RuntimeError(f"{asset_name} is missing widgets: {missing}")
    if "PanelBackground" in widgets:
        raise RuntimeError(f"{asset_name} still contains PanelBackground")
    sword_frames = sorted(name for name in widgets if name.endswith("BarFrame"))
    if sword_frames:
        raise RuntimeError(f"{asset_name} still contains sword frames: {sword_frames}")

    portrait_info = next(
        info for info in tree.widgets if str(info.widget_name) == "PortraitImage")
    expected_inset = 8.0 if is_player else 6.0
    expected_size = 80.0 if is_player else 58.0
    portrait_position = invoke(portrait_info.slot, "GetPosition")
    portrait_size = invoke(portrait_info.slot, "GetSize")
    if not vector_matches(portrait_position, expected_inset, expected_inset):
        raise RuntimeError(
            f"{asset_name}.PortraitImage has unexpected position: "
            f"{portrait_position}")
    if not vector_matches(portrait_size, expected_size, expected_size):
        raise RuntimeError(
            f"{asset_name}.PortraitImage has unexpected size: {portrait_size}")

    for bar_name in ("HealthBar", "ManaBar", "StaminaBar"):
        bar = widgets[bar_name]
        style = bar.get_editor_property("widget_style")
        if style.fill_image.resource_object != WHITE_TEXTURE:
            raise RuntimeError(f"{asset_name}.{bar_name} must use WhiteSquareTexture")
        if style.fill_image.draw_as != unreal.SlateBrushDrawType.ROUNDED_BOX:
            raise RuntimeError(f"{asset_name}.{bar_name} must use a rounded fill")
        if bar.get_editor_property(
                "bar_fill_style") != unreal.ProgressBarFillStyle.MASK:
            raise RuntimeError(f"{asset_name}.{bar_name} must use masked fill")

    status_icons = [f"StatusIcon{index}" for index in range(6)]
    if is_player:
        for icon_name in status_icons:
            if icon_name not in widgets:
                raise RuntimeError(f"{asset_name} is missing {icon_name}")
            if widgets[icon_name].get_editor_property(
                    "visibility") != unreal.SlateVisibility.COLLAPSED:
                raise RuntimeError(f"{asset_name}.{icon_name} must start collapsed")
    elif any(icon_name in widgets for icon_name in status_icons):
        raise RuntimeError(f"{asset_name} must not contain target status placeholders")

    if not invoke(TOOL, "CompileWidgetBlueprint", blueprint):
        raise RuntimeError(f"Widget Blueprint compile failed: {asset_name}")
    if not unreal.EditorAssetLibrary.save_loaded_asset(
            blueprint, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save verified Widget Blueprint: {asset_name}")
    unreal.log(
        f"[RPG] Verified {asset_name}: {len(widgets)} widgets, "
        "rounded texture-free bars, no sword frames")


verify_blueprint("WBP_PlayerStatusFrame", True)
verify_blueprint("WBP_TargetStatusFrame", False)

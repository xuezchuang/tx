import unreal


FOLDER = "/Game/GameClient/UI/HUD/UnitStatus"
TOOL = unreal.UMGToolSet.get_default_object()
WHITE_TEXTURE = unreal.load_asset(
    "/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture")


def invoke(target, function_name, *args):
    return target.call_method(function_name, args=args)


def add_widget(blueprint, widget_class, name, parent=None):
    info = invoke(TOOL, "AddWidget", blueprint, widget_class, name, parent, -1)
    if not info or not info.widget:
        raise RuntimeError(f"Could not create widget {name}")
    return info


def set_canvas_slot(slot, x, y, width, height, anchor_x=0.0, anchor_y=0.0,
                    align_x=0.0, align_y=0.0, z=0):
    invoke(slot, "SetAnchors", unreal.Anchors(
        minimum=unreal.Vector2D(anchor_x, anchor_y),
        maximum=unreal.Vector2D(anchor_x, anchor_y)))
    invoke(slot, "SetAlignment", unreal.Vector2D(align_x, align_y))
    invoke(slot, "SetPosition", unreal.Vector2D(x, y))
    invoke(slot, "SetSize", unreal.Vector2D(width, height))
    invoke(slot, "SetZOrder", z)


def set_text_style(widget, size, color, justification=unreal.TextJustify.LEFT):
    font = widget.get_editor_property("font")
    font.size = size
    widget.set_editor_property("font", font)
    widget.set_editor_property(
        "color_and_opacity", unreal.SlateColor(specified_color=color))
    widget.set_editor_property("shadow_offset", unreal.Vector2D(1.0, 1.0))
    widget.set_editor_property(
        "shadow_color_and_opacity", unreal.LinearColor(0.0, 0.0, 0.0, 0.9))
    widget.set_editor_property("justification", justification)


def make_brush(texture=None, tint=None, draw_as=unreal.SlateBrushDrawType.BOX):
    return unreal.SlateBrush(
        draw_as=draw_as,
        margin=unreal.Margin(0.0),
        tint_color=unreal.SlateColor(
            specified_color=tint or unreal.LinearColor(1.0, 1.0, 1.0, 1.0)),
        resource_object=texture,
    )


def style_rounded_border(border, color, outline_color, outline_width):
    background = border.get_editor_property("background")
    background.draw_as = unreal.SlateBrushDrawType.ROUNDED_BOX
    background.resource_object = None
    outline = background.outline_settings
    outline.width = outline_width
    outline.color = unreal.SlateColor(specified_color=outline_color)
    background.outline_settings = outline
    border.set_editor_property("background", background)
    border.set_editor_property("brush_color", color)
    border.set_editor_property("padding", unreal.Margin(0.0))


def add_bar(blueprint, frame, name, x, y, width, height, fill_color,
            visible=True):
    well = add_widget(blueprint, unreal.Border.static_class(), f"{name}Well", frame)
    style_rounded_border(
        well.widget,
        unreal.LinearColor(0.012, 0.018, 0.026, 0.98),
        unreal.LinearColor(0.30, 0.36, 0.43, 0.90),
        1.2 if height < 16.0 else 1.5)
    set_canvas_slot(well.slot, x, y, width, height, z=2)

    bar = add_widget(blueprint, unreal.ProgressBar.static_class(), name, frame)
    bar.widget.set_editor_property("percent", 1.0)
    style = bar.widget.get_editor_property("widget_style")
    style.background_image = make_brush(
        tint=unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
    style.fill_image = make_brush(
        WHITE_TEXTURE, draw_as=unreal.SlateBrushDrawType.ROUNDED_BOX)
    style.marquee_image = style.fill_image
    bar.widget.set_editor_property("widget_style", style)
    bar.widget.set_editor_property("fill_color_and_opacity", fill_color)
    bar.widget.set_editor_property("bar_fill_style", unreal.ProgressBarFillStyle.MASK)
    bar.widget.set_editor_property("border_padding", unreal.Vector2D(1.5, 1.5))
    set_canvas_slot(bar.slot, x, y, width, height, z=3)

    if not visible:
        well.widget.set_editor_property("visibility", unreal.SlateVisibility.COLLAPSED)
        bar.widget.set_editor_property("visibility", unreal.SlateVisibility.COLLAPSED)
    return bar


def make_blueprint(asset_name, is_player):
    asset_path = f"{FOLDER}/{asset_name}"
    existing = (unreal.EditorAssetLibrary.load_asset(asset_path)
                if unreal.EditorAssetLibrary.does_asset_exist(asset_path) else None)
    if existing:
        tree = invoke(TOOL, "GetWidgets", existing)
        unreal.log_warning(
            f"[RPG] {asset_path} already exists; keeping Designer edits "
            f"({len(tree.widgets)} widgets).")
        return

    blueprint = invoke(
        TOOL, "CreateWidgetBlueprint", FOLDER, asset_name,
        unreal.UnitStatusWidget.static_class())
    if not blueprint:
        raise RuntimeError(f"Could not create {asset_name}")

    if is_player:
        width, height = 378.0, 116.0
        portrait_size, portrait_inset = 96.0, 8.0
        frame_x, frame_y = 18.0, 18.0
    else:
        width, height = 308.0, 76.0
        portrait_size, portrait_inset = 70.0, 6.0
        frame_x, frame_y = -18.0, 42.0

    root = add_widget(blueprint, unreal.CanvasPanel.static_class(), "UnitStatusRoot").widget
    frame_info = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "UnitStatusFrame", root)
    frame = frame_info.widget
    set_canvas_slot(
        frame_info.slot, frame_x, frame_y, width, height,
        0.0 if is_player else 1.0, 0.0,
        0.0 if is_player else 1.0, 0.0)

    portrait = add_widget(blueprint, unreal.Image.static_class(), "PortraitImage", frame)
    invoke(portrait.widget, "SetBrushFromTexture",
           unreal.load_asset(f"{FOLDER}/T_UI_DefaultUnitPortrait"), True)
    set_canvas_slot(
        portrait.slot, portrait_inset, portrait_inset,
        portrait_size - portrait_inset * 2.0,
        portrait_size - portrait_inset * 2.0, z=2)

    portrait_frame = add_widget(
        blueprint, unreal.Image.static_class(), "PortraitFrameImage", frame)
    invoke(portrait_frame.widget, "SetBrushFromTexture",
           unreal.load_asset(f"{FOLDER}/T_UI_UnitPortraitFrame"), True)
    set_canvas_slot(portrait_frame.slot, 0.0, 0.0, portrait_size, portrait_size, z=5)

    name = add_widget(blueprint, unreal.TextBlock.static_class(), "NameText", frame)
    name.widget.set_editor_property("text", "Player" if is_player else "Target")
    set_text_style(
        name.widget, 12 if is_player else 10,
        unreal.LinearColor(0.92, 0.96, 1.0, 1.0))
    set_canvas_slot(
        name.slot, 84.0 if is_player else 60.0, 3.0 if is_player else 0.0,
        210.0 if is_player else 180.0, 20.0 if is_player else 17.0, z=5)

    badge = add_widget(blueprint, unreal.Border.static_class(), "LevelBadge", frame)
    style_rounded_border(
        badge.widget,
        unreal.LinearColor(0.015, 0.022, 0.032, 0.94),
        unreal.LinearColor(0.52, 0.62, 0.70, 0.95), 1.0)
    set_canvas_slot(
        badge.slot, 66.0 if is_player else 47.0, 76.0 if is_player else 54.0,
        35.0 if is_player else 29.0, 17.0 if is_player else 15.0, z=6)

    level = add_widget(blueprint, unreal.TextBlock.static_class(), "LevelText", frame)
    level.widget.set_editor_property("text", "Lv.1")
    set_text_style(
        level.widget, 8 if is_player else 7,
        unreal.LinearColor(0.76, 0.90, 0.98, 1.0), unreal.TextJustify.CENTER)
    set_canvas_slot(
        level.slot, 66.0 if is_player else 47.0, 77.0 if is_player else 55.0,
        35.0 if is_player else 29.0, 15.0 if is_player else 13.0, z=7)

    colors = {
        "HealthBar": unreal.LinearColor(0.92, 0.045, 0.075, 1.0),
        "ManaBar": unreal.LinearColor(0.015, 0.56, 0.86, 1.0),
        "StaminaBar": unreal.LinearColor(0.52, 0.82, 0.86, 1.0),
    }
    bar_specs = (
        ("HealthBar", 76.0 if is_player else 54.0, 27.0 if is_player else 20.0,
         292.0 if is_player else 246.0, 20.0 if is_player else 16.0, True),
        ("ManaBar", 76.0 if is_player else 54.0, 54.0 if is_player else 43.0,
         255.0 if is_player else 210.0, 14.0 if is_player else 10.0, True),
        ("StaminaBar", 76.0 if is_player else 54.0, 74.0 if is_player else 59.0,
         185.0 if is_player else 150.0, 10.0 if is_player else 8.0, is_player),
    )
    for bar_name, x, y, bar_width, bar_height, visible in bar_specs:
        add_bar(
            blueprint, frame, bar_name, x, y, bar_width, bar_height,
            colors[bar_name], visible)

    health_value = add_widget(
        blueprint, unreal.TextBlock.static_class(), "HealthValueText", frame)
    health_value.widget.set_editor_property("text", "100 / 100")
    set_text_style(
        health_value.widget, 8 if is_player else 7,
        unreal.LinearColor(1.0, 1.0, 1.0, 0.95), unreal.TextJustify.CENTER)
    set_canvas_slot(
        health_value.slot, 76.0 if is_player else 54.0, 28.0 if is_player else 21.0,
        292.0 if is_player else 246.0, 18.0 if is_player else 14.0, z=4)

    if is_player:
        for index in range(6):
            icon = add_widget(
                blueprint, unreal.Border.static_class(), f"StatusIcon{index}", frame)
            style_rounded_border(
                icon.widget,
                unreal.LinearColor(0.025, 0.055, 0.075, 0.94),
                unreal.LinearColor(0.18, 0.42, 0.54, 0.90), 1.0)
            icon.widget.set_editor_property("padding", unreal.Margin(1.0))
            set_canvas_slot(
                icon.slot, 76.0 + index * 22.0, 92.0, 18.0, 18.0, z=5)
            icon_text = add_widget(
                blueprint, unreal.TextBlock.static_class(),
                f"StatusIconText{index}", icon.widget)
            icon_text.widget.set_editor_property("text", "")
            set_text_style(
                icon_text.widget, 7,
                unreal.LinearColor(0.80, 0.95, 1.0, 1.0), unreal.TextJustify.CENTER)
            icon.widget.set_editor_property("visibility", unreal.SlateVisibility.COLLAPSED)

    widget_map = {
        str(info.widget_name): info.widget
        for info in invoke(TOOL, "GetWidgets", blueprint).widgets
    }
    for required_name in (
        "PortraitFrameImage", "NameText", "LevelText", "HealthValueText",
        "HealthBar", "ManaBar", "StaminaBar"):
        invoke(TOOL, "ToggleWidgetAsVariable",
               blueprint, widget_map[required_name], True)

    if not invoke(TOOL, "CompileWidgetBlueprint", blueprint):
        raise RuntimeError(f"Widget Blueprint compile failed: {asset_name}")
    if not unreal.EditorAssetLibrary.save_loaded_asset(
            blueprint, only_if_is_dirty=False):
        raise RuntimeError(f"Could not save {asset_name}")
    unreal.log(f"[RPG] Created texture-free resource bars: {asset_path}")


make_blueprint("WBP_PlayerStatusFrame", True)
make_blueprint("WBP_TargetStatusFrame", False)

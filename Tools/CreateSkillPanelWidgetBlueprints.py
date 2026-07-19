import unreal


WIDGET_FOLDER = "/Game/GameClient/UI/Skills/Widgets"
TEXTURE_FOLDER = "/Game/GameClient/UI/Skills/Textures"
TOOL = unreal.UMGToolSet.get_default_object()
GENERATED_ASSET_NAMES = (
    "WBP_DialogSideTabItem",
    "WBP_DialogSideNav",
    "WBP_SkillEntry",
    "WBP_SkillList",
    "WBP_SkillPanel_Composed",
)
CREATED_ASSET_PATHS = []


def invoke(target, function_name, *args):
    return target.call_method(function_name, args=args)


def load_texture(name):
    texture = unreal.load_asset(f"{TEXTURE_FOLDER}/{name}")
    if not texture:
        raise RuntimeError(f"Missing skill UI texture: {name}")
    return texture


def create_blueprint(asset_name, parent_class):
    asset_path = f"{WIDGET_FOLDER}/{asset_name}"
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        raise RuntimeError(
            f"Refusing to overwrite existing generated Widget Blueprint: {asset_path}"
        )
    blueprint = invoke(
        TOOL, "CreateWidgetBlueprint", WIDGET_FOLDER, asset_name, parent_class
    )
    if not blueprint:
        raise RuntimeError(f"Could not create Widget Blueprint: {asset_path}")
    CREATED_ASSET_PATHS.append(asset_path)
    return blueprint


def preflight_generated_assets():
    existing = [
        f"{WIDGET_FOLDER}/{asset_name}"
        for asset_name in GENERATED_ASSET_NAMES
        if unreal.EditorAssetLibrary.does_asset_exist(
            f"{WIDGET_FOLDER}/{asset_name}"
        )
    ]
    if existing:
        if "-RPGRebuildSkillWidgets" in unreal.SystemLibrary.get_command_line():
            failed = [
                asset_path for asset_path in reversed(existing)
                if not unreal.EditorAssetLibrary.delete_asset(asset_path)
            ]
            if failed:
                raise RuntimeError(
                    f"Could not replace generated Widget Blueprints: {failed}"
                )
            return
        raise RuntimeError(
            "Refusing to start because generated Widget Blueprints already exist: "
            f"{existing}"
        )


def cleanup_created_assets():
    for asset_path in reversed(CREATED_ASSET_PATHS):
        if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
            if not unreal.EditorAssetLibrary.delete_asset(asset_path):
                unreal.log_error(
                    f"[RPG] Could not clean up partial generated asset: {asset_path}"
                )


def add_widget(blueprint, widget_class, name, parent=None):
    info = invoke(TOOL, "AddWidget", blueprint, widget_class, name, parent, -1)
    if not info or not info.widget:
        raise RuntimeError(f"Could not create widget {name}")
    return info


def set_canvas_slot(
    slot,
    x,
    y,
    width,
    height,
    anchor_x=0.0,
    anchor_y=0.0,
    align_x=0.0,
    align_y=0.0,
    z=0,
):
    invoke(
        slot,
        "SetAnchors",
        unreal.Anchors(
            minimum=unreal.Vector2D(anchor_x, anchor_y),
            maximum=unreal.Vector2D(anchor_x, anchor_y),
        ),
    )
    invoke(slot, "SetAlignment", unreal.Vector2D(align_x, align_y))
    invoke(slot, "SetPosition", unreal.Vector2D(x, y))
    invoke(slot, "SetSize", unreal.Vector2D(width, height))
    invoke(slot, "SetZOrder", z)


def set_text_style(
    widget,
    size,
    color,
    justification=unreal.TextJustify.LEFT,
    auto_wrap=False,
):
    font = widget.get_editor_property("font")
    font.size = size
    widget.set_editor_property("font", font)
    widget.set_editor_property(
        "color_and_opacity", unreal.SlateColor(specified_color=color)
    )
    widget.set_editor_property("shadow_offset", unreal.Vector2D(1.0, 1.0))
    widget.set_editor_property(
        "shadow_color_and_opacity", unreal.LinearColor(0.0, 0.0, 0.0, 0.90)
    )
    widget.set_editor_property("justification", justification)
    widget.set_editor_property("auto_wrap_text", auto_wrap)


def make_brush(texture=None, tint=None, draw_as=unreal.SlateBrushDrawType.IMAGE,
               margin=0.0, uv_region=None):
    brush = unreal.SlateBrush(
        draw_as=draw_as,
        margin=unreal.Margin(margin),
        tint_color=unreal.SlateColor(
            specified_color=tint or unreal.LinearColor(1.0, 1.0, 1.0, 1.0)
        ),
        resource_object=texture,
    )
    if uv_region:
        min_x, min_y, max_x, max_y = uv_region
        brush.set_editor_property(
            "uv_region",
            unreal.Box2D(
                min=unreal.Vector2D(min_x, min_y),
                max=unreal.Vector2D(max_x, max_y),
                is_valid=True,
            ),
        )
    return brush


def style_border(border, fill, outline=None, outline_width=1.0):
    background = border.get_editor_property("background")
    background.draw_as = unreal.SlateBrushDrawType.ROUNDED_BOX
    background.resource_object = None
    if outline:
        settings = background.outline_settings
        settings.width = outline_width
        settings.color = unreal.SlateColor(specified_color=outline)
        background.outline_settings = settings
    border.set_editor_property("background", background)
    border.set_editor_property("brush_color", fill)
    border.set_editor_property("padding", unreal.Margin(0.0))


def set_as_variable(blueprint, *widgets):
    required_names = {widget.get_name() for widget in widgets}
    widget_map = {
        str(info.widget_name): info.widget
        for info in invoke(TOOL, "GetWidgets", blueprint).widgets
    }
    missing = sorted(required_names.difference(widget_map))
    if missing:
        raise RuntimeError(f"Could not expose missing widgets: {missing}")
    for widget_name in required_names:
        invoke(
            TOOL,
            "ToggleWidgetAsVariable",
            blueprint,
            widget_map[widget_name],
            True,
        )


def compile_save(blueprint, asset_name):
    if not invoke(TOOL, "CompileWidgetBlueprint", blueprint):
        raise RuntimeError(f"Widget Blueprint compile failed: {asset_name}")
    if not unreal.EditorAssetLibrary.save_loaded_asset(
        blueprint, only_if_is_dirty=False
    ):
        raise RuntimeError(f"Could not save Widget Blueprint: {asset_name}")
    unreal.log(f"[RPG] Created composed skill widget: {asset_name}")


def load_generated_class(asset_name):
    generated_class = unreal.load_class(
        None, f"{WIDGET_FOLDER}/{asset_name}.{asset_name}_C"
    )
    if not generated_class:
        raise RuntimeError(f"Could not load generated class for {asset_name}")
    return generated_class


def create_icon_slot():
    asset_name = "WBP_SkillIconSlot"
    blueprint = create_blueprint(
        asset_name, unreal.SkillIconSlotWidget.static_class()
    )
    root = add_widget(
        blueprint, unreal.ScaleBox.static_class(), "SkillIconSlotRoot"
    ).widget
    design_size = add_widget(
        blueprint, unreal.SizeBox.static_class(), "SkillIconDesignSize", root
    ).widget
    invoke(design_size, "SetWidthOverride", 64.0)
    invoke(design_size, "SetHeightOverride", 64.0)
    canvas = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "SkillIconCanvas", design_size
    ).widget

    icon = add_widget(blueprint, unreal.Image.static_class(), "IconImage", canvas)
    icon.widget.set_editor_property(
        "brush", make_brush(tint=unreal.LinearColor(0.08, 0.12, 0.14, 1.0))
    )
    set_canvas_slot(icon.slot, 7.0, 7.0, 50.0, 50.0, z=1)

    overlay = add_widget(
        blueprint, unreal.Border.static_class(), "StateOverlay", canvas
    )
    style_border(overlay.widget, unreal.LinearColor(0.0, 0.0, 0.0, 0.0))
    overlay.widget.set_editor_property(
        "visibility", unreal.SlateVisibility.HIT_TEST_INVISIBLE
    )
    set_canvas_slot(overlay.slot, 7.0, 7.0, 50.0, 50.0, z=2)

    frame = add_widget(blueprint, unreal.Image.static_class(), "FrameImage", canvas)
    invoke(frame.widget, "SetBrushFromTexture", load_texture("T_UI_SkillSlotFrame"), True)
    frame.widget.set_editor_property(
        "visibility", unreal.SlateVisibility.HIT_TEST_INVISIBLE
    )
    set_canvas_slot(frame.slot, 0.0, 0.0, 64.0, 64.0, z=3)

    lock = add_widget(blueprint, unreal.Image.static_class(), "LockImage", canvas)
    invoke(lock.widget, "SetBrushFromTexture", load_texture("T_UI_SkillLock"), True)
    lock.widget.set_editor_property("visibility", unreal.SlateVisibility.COLLAPSED)
    set_canvas_slot(lock.slot, 18.0, 15.0, 28.0, 34.0, z=4)

    badge = add_widget(blueprint, unreal.Border.static_class(), "LevelBadge", canvas)
    style_border(
        badge.widget,
        unreal.LinearColor(0.01, 0.02, 0.03, 0.92),
        unreal.LinearColor(0.25, 0.82, 0.84, 0.95),
        1.0,
    )
    set_canvas_slot(badge.slot, 43.0, 43.0, 19.0, 19.0, z=5)

    level = add_widget(
        blueprint, unreal.TextBlock.static_class(), "LevelText", badge.widget
    )
    level.widget.set_editor_property("text", "1")
    set_text_style(
        level.widget,
        9,
        unreal.LinearColor(0.92, 1.0, 1.0, 1.0),
        unreal.TextJustify.CENTER,
    )

    set_as_variable(
        blueprint, icon.widget, frame.widget, overlay.widget, lock.widget, level.widget
    )
    compile_save(blueprint, asset_name)


def create_dialog_side_tab():
    asset_name = "WBP_DialogSideTabItem"
    blueprint = create_blueprint(
        asset_name, unreal.DialogSideTabWidget.static_class()
    )
    root = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "DialogSideTabRoot"
    ).widget
    button = add_widget(
        blueprint, unreal.Button.static_class(), "TabButton", root
    )
    button.widget.set_editor_property(
        "background_color", unreal.LinearColor(0.015, 0.035, 0.05, 0.82)
    )
    set_canvas_slot(button.slot, 0.0, 0.0, 40.0, 60.0, z=0)

    content = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "TabContent", button.widget
    ).widget
    label = add_widget(
        blueprint, unreal.TextBlock.static_class(), "LabelText", content
    )
    label.widget.set_editor_property("text", "门\n派")
    set_text_style(
        label.widget,
        13,
        unreal.LinearColor(0.96, 0.72, 0.12, 1.0),
        unreal.TextJustify.CENTER,
    )
    set_canvas_slot(label.slot, 7.0, 5.0, 26.0, 50.0, z=1)

    selection = add_widget(
        blueprint, unreal.Border.static_class(), "SelectionBar", root
    )
    style_border(selection.widget, unreal.LinearColor(0.18, 0.90, 0.92, 1.0))
    set_canvas_slot(selection.slot, 36.0, 3.0, 3.0, 54.0, z=2)

    set_as_variable(
        blueprint, button.widget, label.widget, selection.widget
    )
    compile_save(blueprint, asset_name)


def create_dialog_side_nav():
    asset_name = "WBP_DialogSideNav"
    blueprint = create_blueprint(
        asset_name, unreal.DialogSideNavWidget.static_class()
    )
    root = add_widget(
        blueprint, unreal.SizeBox.static_class(), "DialogSideNavRoot"
    ).widget
    invoke(root, "SetWidthOverride", 42.0)
    invoke(root, "SetHeightOverride", 382.0)
    frame = add_widget(
        blueprint, unreal.Border.static_class(), "NavFrame", root
    ).widget
    style_border(
        frame,
        unreal.LinearColor(0.012, 0.035, 0.052, 0.96),
        unreal.LinearColor(0.20, 0.62, 0.72, 0.88),
        1.0,
    )
    tabs = add_widget(
        blueprint, unreal.VerticalBox.static_class(), "TabListBox", frame
    ).widget
    set_as_variable(blueprint, tabs)
    compile_save(blueprint, asset_name)


def create_school_tab(icon_slot_class):
    asset_name = "WBP_SkillSchoolTab"
    blueprint = create_blueprint(
        asset_name, unreal.SkillSchoolTabWidget.static_class()
    )
    root = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "SkillSchoolTabRoot"
    ).widget
    button = add_widget(
        blueprint, unreal.Button.static_class(), "TabButton", root
    )
    set_canvas_slot(button.slot, 0.0, 0.0, 72.0, 104.0, z=0)

    content = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "TabContent", button.widget
    ).widget
    icon = add_widget(blueprint, icon_slot_class, "IconSlot", content)
    set_canvas_slot(icon.slot, 8.0, 4.0, 56.0, 56.0, z=1)

    label = add_widget(
        blueprint, unreal.TextBlock.static_class(), "LabelText", content
    )
    label.widget.set_editor_property("text", "门派")
    set_text_style(
        label.widget,
        11,
        unreal.LinearColor(0.88, 0.94, 0.98, 1.0),
        unreal.TextJustify.CENTER,
        True,
    )
    set_canvas_slot(label.slot, 2.0, 64.0, 68.0, 34.0, z=2)

    set_as_variable(blueprint, button.widget, icon.widget, label.widget)
    compile_save(blueprint, asset_name)


def create_list_entry(icon_slot_class):
    asset_name = "WBP_SkillEntry"
    blueprint = create_blueprint(
        asset_name, unreal.SkillListEntryWidget.static_class()
    )
    root = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "SkillListEntryRoot"
    ).widget

    row = add_widget(blueprint, unreal.Border.static_class(), "RowBorder", root)
    style_border(
        row.widget,
        unreal.LinearColor(0.08, 0.18, 0.23, 0.70),
        unreal.LinearColor(0.13, 0.38, 0.47, 0.55),
        1.0,
    )
    set_canvas_slot(row.slot, 0.0, 0.0, 238.0, 44.0, z=0)
    content = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "RowContent", row.widget
    ).widget

    icon = add_widget(blueprint, icon_slot_class, "IconSlot", content)
    set_canvas_slot(icon.slot, 2.0, 2.0, 40.0, 40.0, z=1)

    name = add_widget(
        blueprint, unreal.TextBlock.static_class(), "NameText", content
    )
    name.widget.set_editor_property("text", "技能名称")
    set_text_style(name.widget, 15, unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    set_canvas_slot(name.slot, 46.0, 1.0, 118.0, 21.0, z=1)

    summary = add_widget(
        blueprint, unreal.TextBlock.static_class(), "SummaryText", content
    )
    summary.widget.set_editor_property("text", "初窥门径")
    set_text_style(summary.widget, 9, unreal.LinearColor(1.0, 0.58, 0.22, 1.0))
    set_canvas_slot(summary.slot, 46.0, 22.0, 130.0, 18.0, z=1)

    level = add_widget(
        blueprint, unreal.TextBlock.static_class(), "LevelText", content
    )
    level.widget.set_editor_property("text", "1")
    set_text_style(
        level.widget,
        13,
        unreal.LinearColor(1.0, 1.0, 1.0, 1.0),
        unreal.TextJustify.CENTER,
    )
    set_canvas_slot(level.slot, 174.0, 10.0, 22.0, 22.0, z=1)

    bind = add_widget(
        blueprint, unreal.Button.static_class(), "BindButton", content
    )
    set_canvas_slot(bind.slot, 202.0, 8.0, 28.0, 28.0, z=2)
    bind_text = add_widget(
        blueprint, unreal.TextBlock.static_class(), "BindButtonText", bind.widget
    )
    bind_text.widget.set_editor_property("text", "+")
    set_text_style(
        bind_text.widget,
        17,
        unreal.LinearColor(1.0, 1.0, 1.0, 1.0),
        unreal.TextJustify.CENTER,
    )

    set_as_variable(
        blueprint,
        row.widget,
        icon.widget,
        name.widget,
        summary.widget,
        level.widget,
        bind.widget,
        bind_text.widget,
    )
    compile_save(blueprint, asset_name)


def create_skill_list():
    asset_name = "WBP_SkillList"
    blueprint = create_blueprint(
        asset_name, unreal.SkillListWidget.static_class()
    )
    root = add_widget(
        blueprint, unreal.SizeBox.static_class(), "SkillListRoot"
    ).widget
    invoke(root, "SetWidthOverride", 238.0)
    invoke(root, "SetHeightOverride", 279.0)
    entries = add_widget(
        blueprint, unreal.VerticalBox.static_class(), "EntryListBox", root
    ).widget
    set_as_variable(blueprint, entries)
    compile_save(blueprint, asset_name)


def create_detail(icon_slot_class):
    asset_name = "WBP_SkillDetailPanel"
    blueprint = create_blueprint(
        asset_name, unreal.SkillDetailWidget.static_class()
    )
    root = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "SkillDetailRoot"
    ).widget

    frame = add_widget(
        blueprint, unreal.Image.static_class(), "DetailFrameImage", root
    )
    frame.widget.set_editor_property(
        "brush",
        make_brush(
            load_texture("T_UI_SkillPanelBorder"),
            draw_as=unreal.SlateBrushDrawType.BOX,
            margin=0.12,
        ),
    )
    frame.widget.set_editor_property(
        "visibility", unreal.SlateVisibility.HIT_TEST_INVISIBLE
    )
    set_canvas_slot(frame.slot, 0.0, 0.0, 184.0, 322.0, z=0)

    title = add_widget(
        blueprint, unreal.TextBlock.static_class(), "SkillNameText", root
    )
    title.widget.set_editor_property("text", "技能详情")
    set_text_style(
        title.widget,
        16,
        unreal.LinearColor(0.82, 0.94, 1.0, 1.0),
        unreal.TextJustify.CENTER,
    )
    set_canvas_slot(title.slot, 10.0, 8.0, 164.0, 24.0, z=2)

    preview = add_widget(
        blueprint, unreal.Image.static_class(), "LockedPreviewImage", root
    )
    invoke(
        preview.widget,
        "SetBrushFromTexture",
        load_texture("T_UI_SkillLockedPreview"),
        True,
    )
    preview.widget.set_editor_property(
        "visibility", unreal.SlateVisibility.HIT_TEST_INVISIBLE
    )
    set_canvas_slot(preview.slot, 9.0, 36.0, 166.0, 188.0, z=1)

    locked = add_widget(
        blueprint, unreal.Border.static_class(), "LockedOverlay", root
    )
    style_border(locked.widget, unreal.LinearColor(0.0, 0.0, 0.0, 0.35))
    locked.widget.set_editor_property(
        "visibility", unreal.SlateVisibility.HIT_TEST_INVISIBLE
    )
    set_canvas_slot(locked.slot, 9.0, 36.0, 166.0, 188.0, z=2)

    lock = add_widget(blueprint, unreal.Image.static_class(), "LockImage", root)
    invoke(lock.widget, "SetBrushFromTexture", load_texture("T_UI_SkillLock"), True)
    lock.widget.set_editor_property(
        "visibility", unreal.SlateVisibility.HIT_TEST_INVISIBLE
    )
    set_canvas_slot(lock.slot, 65.0, 92.0, 54.0, 64.0, z=3)

    unlock = add_widget(
        blueprint, unreal.TextBlock.static_class(), "UnlockText", root
    )
    unlock.widget.set_editor_property("text", "尚未领悟")
    set_text_style(
        unlock.widget,
        12,
        unreal.LinearColor(0.78, 0.84, 0.88, 1.0),
        unreal.TextJustify.CENTER,
    )
    set_canvas_slot(unlock.slot, 24.0, 188.0, 136.0, 24.0, z=3)

    icon = add_widget(blueprint, icon_slot_class, "IconSlot", root)
    set_canvas_slot(icon.slot, 9.0, 236.0, 52.0, 52.0, z=2)

    rank = add_widget(
        blueprint, unreal.TextBlock.static_class(), "RankText", root
    )
    rank.widget.set_editor_property("text", "初窥门径")
    set_text_style(rank.widget, 10, unreal.LinearColor(0.46, 0.92, 0.88, 1.0))
    set_canvas_slot(rank.slot, 66.0, 234.0, 108.0, 19.0, z=2)

    description = add_widget(
        blueprint, unreal.TextBlock.static_class(), "DescriptionText", root
    )
    description.widget.set_editor_property("text", "选择技能查看说明")
    set_text_style(
        description.widget,
        9,
        unreal.LinearColor(0.80, 0.84, 0.86, 1.0),
        auto_wrap=True,
    )
    set_canvas_slot(description.slot, 66.0, 254.0, 108.0, 42.0, z=2)

    requirement = add_widget(
        blueprint, unreal.TextBlock.static_class(), "RequirementText", root
    )
    requirement.widget.set_editor_property("text", "需要装备对应武器")
    set_text_style(
        requirement.widget,
        8,
        unreal.LinearColor(0.30, 0.92, 0.48, 1.0),
        auto_wrap=True,
    )
    set_canvas_slot(requirement.slot, 9.0, 296.0, 166.0, 18.0, z=2)

    set_as_variable(
        blueprint,
        icon.widget,
        title.widget,
        rank.widget,
        description.widget,
        requirement.widget,
        locked.widget,
        lock.widget,
        unlock.widget,
    )
    compile_save(blueprint, asset_name)


def add_panel_border(blueprint, root, name, x, y, width, height, z=1):
    image = add_widget(blueprint, unreal.Image.static_class(), name, root)
    image.widget.set_editor_property(
        "brush",
        make_brush(
            load_texture("T_UI_SkillPanelBorder"),
            draw_as=unreal.SlateBrushDrawType.BOX,
            margin=0.12,
        ),
    )
    image.widget.set_editor_property(
        "visibility", unreal.SlateVisibility.HIT_TEST_INVISIBLE
    )
    set_canvas_slot(image.slot, x, y, width, height, z=z)
    return image


def add_main_text(blueprint, root, name, text, x, y, width, height, size,
                  color, justification=unreal.TextJustify.LEFT, z=5):
    info = add_widget(blueprint, unreal.TextBlock.static_class(), name, root)
    info.widget.set_editor_property("text", text)
    set_text_style(info.widget, size, color, justification)
    set_canvas_slot(info.slot, x, y, width, height, z=z)
    return info


def create_main_legacy(school_tab_class, list_entry_class, detail_class):
    asset_name = "WBP_SkillPanel_Composed"
    blueprint = create_blueprint(asset_name, unreal.SkillPanelWidget.static_class())
    root = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "SkillPanelRoot"
    ).widget
    panel_info = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "SkillPanelCanvas", root
    )
    panel = panel_info.widget
    set_canvas_slot(panel_info.slot, 32.0, 48.0, 560.0, 500.0, z=0)

    fill = add_widget(blueprint, unreal.Border.static_class(), "WindowFill", panel)
    style_border(fill.widget, unreal.LinearColor(0.015, 0.045, 0.065, 0.96))
    set_canvas_slot(fill.slot, 8.0, 38.0, 544.0, 454.0, z=0)

    outer = add_widget(
        blueprint, unreal.Image.static_class(), "WindowFrameImage", panel
    )
    invoke(
        outer.widget,
        "SetBrushFromTexture",
        load_texture("T_UI_SkillWindowFrame"),
        True,
    )
    outer.widget.set_editor_property(
        "visibility", unreal.SlateVisibility.HIT_TEST_INVISIBLE
    )
    set_canvas_slot(outer.slot, 0.0, 0.0, 560.0, 500.0, z=20)

    add_panel_border(blueprint, panel, "SchoolPanelFrame", 14, 50, 84, 378)
    add_panel_border(blueprint, panel, "SkillListFrame", 102, 50, 254, 322)
    add_panel_border(blueprint, panel, "FooterFrame", 14, 432, 532, 56)

    add_main_text(
        blueprint,
        panel,
        "TitleText",
        "技能",
        34,
        7,
        160,
        28,
        19,
        unreal.LinearColor(0.84, 0.94, 1.0, 1.0),
        z=25,
    )
    category_title = add_main_text(
        blueprint,
        panel,
        "CategoryTitleText",
        "天回云舞剑",
        112,
        56,
        234,
        24,
        15,
        unreal.LinearColor(0.84, 0.94, 1.0, 1.0),
        z=5,
    )

    close = add_widget(blueprint, unreal.Button.static_class(), "CloseButton", panel)
    close.widget.set_editor_property(
        "background_color", unreal.LinearColor(0.02, 0.12, 0.16, 0.76)
    )
    set_canvas_slot(close.slot, 516.0, 4.0, 34.0, 30.0, z=30)
    close_text = add_widget(
        blueprint, unreal.TextBlock.static_class(), "CloseGlyph", close.widget
    )
    close_text.widget.set_editor_property("text", "×")
    set_text_style(
        close_text.widget,
        18,
        unreal.LinearColor(0.28, 0.94, 1.0, 1.0),
        unreal.TextJustify.CENTER,
    )

    school_tabs = []
    for index, y in enumerate((58.0, 174.0, 290.0)):
        tab = add_widget(
            blueprint, school_tab_class, f"SchoolTab{index}", panel
        )
        set_canvas_slot(tab.slot, 20.0, y, 72.0, 104.0, z=5)
        school_tabs.append(tab.widget)

    skill_entries = []
    for index in range(6):
        entry = add_widget(
            blueprint, list_entry_class, f"SkillEntry{index}", panel
        )
        set_canvas_slot(entry.slot, 110.0, 84.0 + index * 47.0, 238.0, 44.0, z=5)
        skill_entries.append(entry.widget)
    ultimate = add_widget(
        blueprint, list_entry_class, "SkillEntry6", panel
    )
    set_canvas_slot(ultimate.slot, 104.0, 378.0, 250.0, 46.0, z=5)
    skill_entries.append(ultimate.widget)

    detail = add_widget(blueprint, detail_class, "SkillDetail", panel)
    set_canvas_slot(detail.slot, 360.0, 50.0, 184.0, 322.0, z=5)

    demo = add_widget(blueprint, unreal.Border.static_class(), "DemoHint", panel)
    style_border(
        demo.widget,
        unreal.LinearColor(0.10, 0.16, 0.30, 0.84),
        unreal.LinearColor(0.24, 0.48, 0.66, 0.80),
        1.0,
    )
    set_canvas_slot(demo.slot, 360.0, 378.0, 184.0, 46.0, z=4)
    demo_text = add_widget(
        blueprint, unreal.TextBlock.static_class(), "DemoHintText", demo.widget
    )
    demo_text.widget.set_editor_property("text", "技能演示  ·  选择技能查看说明")
    set_text_style(
        demo_text.widget,
        9,
        unreal.LinearColor(0.62, 0.74, 0.96, 1.0),
        unreal.TextJustify.CENTER,
        True,
    )

    add_main_text(
        blueprint,
        panel,
        "AttributeLabel",
        "悟性",
        28,
        443,
        42,
        20,
        10,
        unreal.LinearColor(0.84, 0.88, 0.90, 1.0),
    )
    add_main_text(
        blueprint,
        panel,
        "AttributeValue",
        "--",
        68,
        443,
        42,
        20,
        10,
        unreal.LinearColor(0.20, 1.0, 0.42, 1.0),
        unreal.TextJustify.CENTER,
    )
    add_main_text(
        blueprint,
        panel,
        "SkillPointLabel",
        "剩余技能点",
        122,
        443,
        84,
        20,
        10,
        unreal.LinearColor(0.84, 0.88, 0.90, 1.0),
    )
    skill_point = add_main_text(
        blueprint,
        panel,
        "SkillPointText",
        "--",
        205,
        443,
        78,
        20,
        10,
        unreal.LinearColor(0.20, 1.0, 0.70, 1.0),
        unreal.TextJustify.CENTER,
    )
    add_main_text(
        blueprint,
        panel,
        "CurrencyLabel",
        "修为  --    绑定金  --",
        294,
        443,
        228,
        20,
        10,
        unreal.LinearColor(0.90, 0.92, 0.94, 1.0),
        unreal.TextJustify.RIGHT,
    )
    add_main_text(
        blueprint,
        panel,
        "CurrencyDetail",
        "金 --   银 --",
        294,
        466,
        228,
        16,
        9,
        unreal.LinearColor(0.76, 0.84, 0.92, 1.0),
        unreal.TextJustify.RIGHT,
    )

    set_as_variable(
        blueprint,
        close.widget,
        category_title.widget,
        skill_point.widget,
        *school_tabs,
        *skill_entries,
        detail.widget,
    )
    compile_save(blueprint, asset_name)


def create_main(
    dialog_side_nav_class,
    school_tab_class,
    skill_list_class,
    list_entry_class,
    detail_class,
):
    asset_name = "WBP_SkillPanel_Composed"
    blueprint = create_blueprint(asset_name, unreal.SkillPanelWidget.static_class())
    root = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "SkillPanelRoot"
    ).widget
    panel_info = add_widget(
        blueprint, unreal.CanvasPanel.static_class(), "SkillPanelCanvas", root
    )
    panel = panel_info.widget
    set_canvas_slot(panel_info.slot, 32.0, 48.0, 620.0, 500.0, z=0)

    fill = add_widget(blueprint, unreal.Border.static_class(), "WindowFill", panel)
    style_border(fill.widget, unreal.LinearColor(0.015, 0.045, 0.065, 0.97))
    fill_brush = fill.widget.get_editor_property("background")
    fill_brush.draw_as = unreal.SlateBrushDrawType.BOX
    fill.widget.set_editor_property("background", fill_brush)
    # Match the transparent cavity of T_UI_SkillWindowFrame after its outer
    # transparent padding is removed by the brush UV region below.
    set_canvas_slot(fill.slot, 56.0, 47.0, 552.0, 444.0, z=0)

    outer = add_widget(
        blueprint, unreal.Image.static_class(), "WindowFrameImage", panel
    )
    outer.widget.set_editor_property(
        "brush",
        make_brush(
            load_texture("T_UI_SkillWindowFrame"),
            draw_as=unreal.SlateBrushDrawType.BOX,
            margin=0.07,
            # The 1327x1185 source has a 46/55/46/55 px transparent gutter.
            # Sampling only its alpha bounds makes the visible frame occupy
            # the full 576x500 slot instead of appearing undersized/offset.
            uv_region=(46.0 / 1327.0, 55.0 / 1185.0,
                       1281.0 / 1327.0, 1130.0 / 1185.0),
        ),
    )
    outer.widget.set_editor_property(
        "visibility", unreal.SlateVisibility.HIT_TEST_INVISIBLE
    )
    # The frame wraps only the main dialog body. The reusable side navigation
    # deliberately protrudes to the left, matching the reference layout.
    set_canvas_slot(outer.slot, 44.0, 0.0, 576.0, 500.0, z=20)

    add_panel_border(blueprint, panel, "SchoolPanelFrame", 50, 50, 84, 374)
    add_panel_border(blueprint, panel, "SkillListFrame", 138, 50, 246, 322)
    add_panel_border(blueprint, panel, "FooterFrame", 50, 432, 562, 56)

    add_main_text(
        blueprint,
        panel,
        "TitleText",
        "技能",
        64,
        7,
        160,
        28,
        19,
        unreal.LinearColor(0.84, 0.94, 1.0, 1.0),
        z=25,
    )
    category_title = add_main_text(
        blueprint,
        panel,
        "CategoryTitleText",
        "御剑术",
        146,
        56,
        228,
        24,
        15,
        unreal.LinearColor(0.84, 0.94, 1.0, 1.0),
        z=5,
    )

    close = add_widget(blueprint, unreal.Button.static_class(), "CloseButton", panel)
    close.widget.set_editor_property(
        "background_color", unreal.LinearColor(0.02, 0.12, 0.16, 0.76)
    )
    set_canvas_slot(close.slot, 582.0, 4.0, 30.0, 30.0, z=30)
    close_text = add_widget(
        blueprint, unreal.TextBlock.static_class(), "CloseGlyph", close.widget
    )
    close_text.widget.set_editor_property("text", "×")
    set_text_style(
        close_text.widget,
        18,
        unreal.LinearColor(0.28, 0.94, 1.0, 1.0),
        unreal.TextJustify.CENTER,
    )

    dialog_nav = add_widget(
        blueprint, dialog_side_nav_class, "DialogSideNav", panel
    )
    set_canvas_slot(dialog_nav.slot, 0.0, 52.0, 42.0, 382.0, z=24)

    school_tabs = add_widget(
        blueprint, unreal.VerticalBox.static_class(), "SchoolTabListBox", panel
    )
    set_canvas_slot(school_tabs.slot, 56.0, 58.0, 72.0, 342.0, z=5)

    skill_list = add_widget(
        blueprint, skill_list_class, "SkillList", panel
    )
    set_canvas_slot(skill_list.slot, 142.0, 84.0, 238.0, 279.0, z=5)

    special = add_widget(
        blueprint, list_entry_class, "SpecialSkillEntry", panel
    )
    set_canvas_slot(special.slot, 142.0, 378.0, 238.0, 44.0, z=5)

    detail = add_widget(blueprint, detail_class, "SkillDetail", panel)
    set_canvas_slot(detail.slot, 390.0, 50.0, 184.0, 322.0, z=5)

    demo = add_widget(blueprint, unreal.Border.static_class(), "DemoHint", panel)
    style_border(
        demo.widget,
        unreal.LinearColor(0.10, 0.16, 0.30, 0.84),
        unreal.LinearColor(0.24, 0.48, 0.66, 0.80),
        1.0,
    )
    set_canvas_slot(demo.slot, 390.0, 378.0, 184.0, 44.0, z=4)
    demo_text = add_widget(
        blueprint, unreal.TextBlock.static_class(), "DemoHintText", demo.widget
    )
    demo_text.widget.set_editor_property("text", "技能演示  ·  选择技能查看说明")
    set_text_style(
        demo_text.widget,
        9,
        unreal.LinearColor(0.62, 0.74, 0.96, 1.0),
        unreal.TextJustify.CENTER,
        True,
    )

    add_main_text(
        blueprint,
        panel,
        "AttributeLabel",
        "悟性",
        64,
        443,
        42,
        20,
        10,
        unreal.LinearColor(0.84, 0.88, 0.90, 1.0),
    )
    add_main_text(
        blueprint,
        panel,
        "AttributeValue",
        "--",
        104,
        443,
        42,
        20,
        10,
        unreal.LinearColor(0.20, 1.0, 0.42, 1.0),
        unreal.TextJustify.CENTER,
    )
    add_main_text(
        blueprint,
        panel,
        "SkillPointLabel",
        "剩余技能点",
        158,
        443,
        84,
        20,
        10,
        unreal.LinearColor(0.84, 0.88, 0.90, 1.0),
    )
    skill_point = add_main_text(
        blueprint,
        panel,
        "SkillPointText",
        "--",
        241,
        443,
        58,
        20,
        10,
        unreal.LinearColor(0.20, 1.0, 0.70, 1.0),
        unreal.TextJustify.CENTER,
    )
    add_main_text(
        blueprint,
        panel,
        "CurrencyLabel",
        "修为  --    绑定金  --",
        306,
        443,
        284,
        20,
        10,
        unreal.LinearColor(0.90, 0.92, 0.94, 1.0),
        unreal.TextJustify.RIGHT,
    )
    add_main_text(
        blueprint,
        panel,
        "CurrencyDetail",
        "金 --   银 --",
        306,
        466,
        284,
        16,
        9,
        unreal.LinearColor(0.76, 0.84, 0.92, 1.0),
        unreal.TextJustify.RIGHT,
    )

    set_as_variable(
        blueprint,
        close.widget,
        category_title.widget,
        skill_point.widget,
        dialog_nav.widget,
        school_tabs.widget,
        skill_list.widget,
        special.widget,
        detail.widget,
    )
    compile_save(blueprint, asset_name)


preflight_generated_assets()
try:
    if not unreal.EditorAssetLibrary.does_asset_exist(
        f"{WIDGET_FOLDER}/WBP_SkillIconSlot"
    ):
        create_icon_slot()
    icon_slot_class = load_generated_class("WBP_SkillIconSlot")
    create_dialog_side_tab()
    create_dialog_side_nav()
    if not unreal.EditorAssetLibrary.does_asset_exist(
        f"{WIDGET_FOLDER}/WBP_SkillSchoolTab"
    ):
        create_school_tab(icon_slot_class)
    create_list_entry(icon_slot_class)
    create_skill_list()
    if not unreal.EditorAssetLibrary.does_asset_exist(
        f"{WIDGET_FOLDER}/WBP_SkillDetailPanel"
    ):
        create_detail(icon_slot_class)
    create_main(
        load_generated_class("WBP_DialogSideNav"),
        load_generated_class("WBP_SkillSchoolTab"),
        load_generated_class("WBP_SkillList"),
        load_generated_class("WBP_SkillEntry"),
        load_generated_class("WBP_SkillDetailPanel"),
    )
except Exception:
    cleanup_created_assets()
    raise

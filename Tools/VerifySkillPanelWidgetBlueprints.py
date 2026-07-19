import unreal


FOLDER = "/Game/GameClient/UI/Skills/Widgets"
TOOL = unreal.UMGToolSet.get_default_object()


def invoke(target, function_name, *args):
    return target.call_method(function_name, args=args)


def load_widget_class(asset_name):
    generated_class = unreal.load_class(
        None, f"{FOLDER}/{asset_name}.{asset_name}_C"
    )
    if not generated_class:
        raise RuntimeError(f"Could not load generated class for {asset_name}")
    return generated_class


def verify_widget_blueprint(
    asset_name,
    expected_parent,
    required_widgets,
    required_variables,
    expected_count,
    expected_classes=None,
    expected_parents=None,
    expected_canvas_layout=None,
):
    asset_path = f"{FOLDER}/{asset_name}"
    blueprint = unreal.EditorAssetLibrary.load_asset(asset_path)
    if not blueprint:
        raise RuntimeError(f"Missing Widget Blueprint: {asset_path}")

    tree = invoke(TOOL, "GetWidgets", blueprint)
    if tree.info.parent_class != expected_parent:
        raise RuntimeError(
            f"Unexpected parent for {asset_name}: {tree.info.parent_class}; "
            f"expected {expected_parent}"
        )
    if tree.info.widget_count != expected_count:
        raise RuntimeError(
            f"{asset_name} has {tree.info.widget_count} widgets; "
            f"expected exactly {expected_count}"
        )

    widgets = {str(info.widget_name): info for info in tree.widgets}
    missing = sorted(set(required_widgets).difference(widgets))
    if missing:
        raise RuntimeError(f"{asset_name} is missing widgets: {missing}")

    not_variables = sorted(
        name for name in required_variables if not widgets[name].is_variable
    )
    if not_variables:
        raise RuntimeError(
            f"{asset_name} widgets are not exposed as variables: {not_variables}"
        )

    for name, expected_class in (expected_classes or {}).items():
        actual_class = widgets[name].widget.get_class()
        if actual_class != expected_class:
            raise RuntimeError(
                f"Unexpected class for {asset_name}.{name}: "
                f"{actual_class.get_path_name()}; "
                f"expected {expected_class.get_path_name()}"
            )

    for name, expected_parent_name in (expected_parents or {}).items():
        actual_parent = widgets[name].parent
        actual_parent_name = actual_parent.get_name() if actual_parent else None
        if actual_parent_name != expected_parent_name:
            raise RuntimeError(
                f"Unexpected parent for {asset_name}.{name}: "
                f"{actual_parent_name}; expected {expected_parent_name}"
            )

    for name, expected_layout in (expected_canvas_layout or {}).items():
        slot = widgets[name].slot
        if not slot:
            raise RuntimeError(f"{asset_name}.{name} has no Canvas slot")
        actual_position = invoke(slot, "GetPosition")
        actual_size = invoke(slot, "GetSize")
        expected_position, expected_size = expected_layout
        values = (
            actual_position.x,
            actual_position.y,
            actual_size.x,
            actual_size.y,
        )
        expected_values = (*expected_position, *expected_size)
        if any(
            abs(actual - expected) > 0.01
            for actual, expected in zip(values, expected_values)
        ):
            raise RuntimeError(
                f"Unexpected Canvas layout for {asset_name}.{name}: "
                f"{values}; expected {expected_values}"
            )

    if not invoke(TOOL, "CompileWidgetBlueprint", blueprint):
        raise RuntimeError(f"Widget Blueprint compile failed: {asset_name}")

    unreal.log(
        f"[RPG] Verified dynamic skill widget: {asset_path} "
        f"({tree.info.widget_count} widgets)"
    )
    return widgets


icon_slot_class = load_widget_class("WBP_SkillIconSlot")
dialog_tab_class = load_widget_class("WBP_DialogSideTabItem")
dialog_nav_class = load_widget_class("WBP_DialogSideNav")
school_tab_class = load_widget_class("WBP_SkillSchoolTab")
skill_entry_class = load_widget_class("WBP_SkillEntry")
skill_list_class = load_widget_class("WBP_SkillList")
detail_class = load_widget_class("WBP_SkillDetailPanel")


icon_widgets = verify_widget_blueprint(
    "WBP_SkillIconSlot",
    unreal.SkillIconSlotWidget.static_class(),
    {
        "SkillIconSlotRoot",
        "SkillIconDesignSize",
        "SkillIconCanvas",
        "IconImage",
        "StateOverlay",
        "FrameImage",
        "LockImage",
        "LevelBadge",
        "LevelText",
    },
    {"IconImage", "StateOverlay", "FrameImage", "LockImage", "LevelText"},
    9,
    {
        "SkillIconSlotRoot": unreal.ScaleBox.static_class(),
        "SkillIconDesignSize": unreal.SizeBox.static_class(),
        "SkillIconCanvas": unreal.CanvasPanel.static_class(),
    },
    {
        "SkillIconSlotRoot": None,
        "SkillIconDesignSize": "SkillIconSlotRoot",
        "SkillIconCanvas": "SkillIconDesignSize",
        "IconImage": "SkillIconCanvas",
        "StateOverlay": "SkillIconCanvas",
        "FrameImage": "SkillIconCanvas",
        "LockImage": "SkillIconCanvas",
        "LevelBadge": "SkillIconCanvas",
        "LevelText": "LevelBadge",
    },
)
if "SCALE_TO_FIT" not in str(
    icon_widgets["SkillIconSlotRoot"].widget.get_editor_property("stretch")
):
    raise RuntimeError("WBP_SkillIconSlot root ScaleBox is not ScaleToFit")


verify_widget_blueprint(
    "WBP_DialogSideTabItem",
    unreal.DialogSideTabWidget.static_class(),
    {"DialogSideTabRoot", "TabButton", "TabContent", "LabelText", "SelectionBar"},
    {"TabButton", "LabelText", "SelectionBar"},
    5,
    {
        "DialogSideTabRoot": unreal.CanvasPanel.static_class(),
        "TabButton": unreal.Button.static_class(),
        "TabContent": unreal.CanvasPanel.static_class(),
        "LabelText": unreal.TextBlock.static_class(),
        "SelectionBar": unreal.Border.static_class(),
    },
    {
        "DialogSideTabRoot": None,
        "TabButton": "DialogSideTabRoot",
        "TabContent": "TabButton",
        "LabelText": "TabContent",
        "SelectionBar": "DialogSideTabRoot",
    },
)


verify_widget_blueprint(
    "WBP_DialogSideNav",
    unreal.DialogSideNavWidget.static_class(),
    {"DialogSideNavRoot", "NavFrame", "TabListBox"},
    {"TabListBox"},
    3,
    {
        "DialogSideNavRoot": unreal.SizeBox.static_class(),
        "NavFrame": unreal.Border.static_class(),
        "TabListBox": unreal.VerticalBox.static_class(),
    },
    {
        "DialogSideNavRoot": None,
        "NavFrame": "DialogSideNavRoot",
        "TabListBox": "NavFrame",
    },
)


verify_widget_blueprint(
    "WBP_SkillSchoolTab",
    unreal.SkillSchoolTabWidget.static_class(),
    {"SkillSchoolTabRoot", "TabButton", "TabContent", "IconSlot", "LabelText"},
    {"TabButton", "IconSlot", "LabelText"},
    5,
    {"IconSlot": icon_slot_class},
    {
        "SkillSchoolTabRoot": None,
        "TabButton": "SkillSchoolTabRoot",
        "TabContent": "TabButton",
        "IconSlot": "TabContent",
        "LabelText": "TabContent",
    },
    {"IconSlot": ((8.0, 4.0), (56.0, 56.0))},
)


verify_widget_blueprint(
    "WBP_SkillEntry",
    unreal.SkillListEntryWidget.static_class(),
    {
        "SkillListEntryRoot",
        "RowBorder",
        "RowContent",
        "IconSlot",
        "NameText",
        "SummaryText",
        "LevelText",
        "BindButton",
        "BindButtonText",
    },
    {
        "RowBorder",
        "IconSlot",
        "NameText",
        "SummaryText",
        "LevelText",
        "BindButton",
        "BindButtonText",
    },
    9,
    {"IconSlot": icon_slot_class},
    {
        "SkillListEntryRoot": None,
        "RowBorder": "SkillListEntryRoot",
        "RowContent": "RowBorder",
        "IconSlot": "RowContent",
        "NameText": "RowContent",
        "SummaryText": "RowContent",
        "LevelText": "RowContent",
        "BindButton": "RowContent",
        "BindButtonText": "BindButton",
    },
    {"IconSlot": ((2.0, 2.0), (40.0, 40.0))},
)


verify_widget_blueprint(
    "WBP_SkillList",
    unreal.SkillListWidget.static_class(),
    {"SkillListRoot", "EntryListBox"},
    {"EntryListBox"},
    2,
    {
        "SkillListRoot": unreal.SizeBox.static_class(),
        "EntryListBox": unreal.VerticalBox.static_class(),
    },
    {"SkillListRoot": None, "EntryListBox": "SkillListRoot"},
)


verify_widget_blueprint(
    "WBP_SkillDetailPanel",
    unreal.SkillDetailWidget.static_class(),
    {
        "SkillDetailRoot",
        "DetailFrameImage",
        "SkillNameText",
        "LockedPreviewImage",
        "LockedOverlay",
        "LockImage",
        "UnlockText",
        "IconSlot",
        "RankText",
        "DescriptionText",
        "RequirementText",
    },
    {
        "SkillNameText",
        "LockedOverlay",
        "LockImage",
        "UnlockText",
        "IconSlot",
        "RankText",
        "DescriptionText",
        "RequirementText",
    },
    11,
    {"IconSlot": icon_slot_class},
    {"SkillDetailRoot": None, "IconSlot": "SkillDetailRoot"},
    {"IconSlot": ((9.0, 236.0), (52.0, 52.0))},
)


main_widgets = verify_widget_blueprint(
    "WBP_SkillPanel_Composed",
    unreal.SkillPanelWidget.static_class(),
    {
        "SkillPanelRoot",
        "SkillPanelCanvas",
        "WindowFill",
        "WindowFrameImage",
        "SchoolPanelFrame",
        "SkillListFrame",
        "FooterFrame",
        "TitleText",
        "CategoryTitleText",
        "CloseButton",
        "DialogSideNav",
        "SchoolTabListBox",
        "SkillList",
        "SpecialSkillEntry",
        "SkillDetail",
        "DemoHint",
        "SkillPointText",
    },
    {
        "CloseButton",
        "CategoryTitleText",
        "SkillPointText",
        "DialogSideNav",
        "SchoolTabListBox",
        "SkillList",
        "SpecialSkillEntry",
        "SkillDetail",
    },
    24,
    {
        "DialogSideNav": dialog_nav_class,
        "SchoolTabListBox": unreal.VerticalBox.static_class(),
        "SkillList": skill_list_class,
        "SpecialSkillEntry": skill_entry_class,
        "SkillDetail": detail_class,
    },
    {
        "SkillPanelRoot": None,
        "SkillPanelCanvas": "SkillPanelRoot",
        "WindowFrameImage": "SkillPanelCanvas",
        "DialogSideNav": "SkillPanelCanvas",
        "SchoolTabListBox": "SkillPanelCanvas",
        "SkillList": "SkillPanelCanvas",
        "SpecialSkillEntry": "SkillPanelCanvas",
        "SkillDetail": "SkillPanelCanvas",
    },
    {
        "SkillPanelCanvas": ((32.0, 48.0), (620.0, 500.0)),
        "WindowFill": ((56.0, 47.0), (552.0, 444.0)),
        "WindowFrameImage": ((44.0, 0.0), (576.0, 500.0)),
        "DialogSideNav": ((0.0, 52.0), (42.0, 382.0)),
        "SkillList": ((142.0, 84.0), (238.0, 279.0)),
        "SpecialSkillEntry": ((142.0, 378.0), (238.0, 44.0)),
        "SkillDetail": ((390.0, 50.0), (184.0, 322.0)),
    },
)

window_brush = main_widgets["WindowFrameImage"].widget.get_editor_property("brush")
if window_brush.draw_as != unreal.SlateBrushDrawType.BOX:
    raise RuntimeError("WindowFrameImage is not configured as a 9-slice Box")
if abs(window_brush.margin.left - 0.07) > 0.001:
    raise RuntimeError(
        f"Unexpected WindowFrameImage margin: {window_brush.margin.left}"
    )

window_fill_brush = main_widgets["WindowFill"].widget.get_editor_property("background")
if window_fill_brush.draw_as != unreal.SlateBrushDrawType.BOX:
    raise RuntimeError("WindowFill must be a rectangular Box brush")

expected_uv = (46.0 / 1327.0, 55.0 / 1185.0,
               1281.0 / 1327.0, 1130.0 / 1185.0)
actual_uv = window_brush.uv_region
actual_uv_values = (
    actual_uv.min.x,
    actual_uv.min.y,
    actual_uv.max.x,
    actual_uv.max.y,
)
if any(abs(actual - expected) > 0.001
       for actual, expected in zip(actual_uv_values, expected_uv)):
    raise RuntimeError(
        f"Unexpected WindowFrameImage UV region: {actual_uv_values}"
    )

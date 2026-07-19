import os

import unreal


ASSET_PATH = "/Game/GameClient/UI/Skills/T_UI_YijianSkillPanelFrame"
EXPECTED_SOURCE_SUFFIX = os.path.normcase(
    os.path.join(
        "SourceArt",
        "UI",
        "Skills",
        "Yijian",
        "SkillPanel",
        "T_UI_YijianSkillPanelFrame.png",
    )
)


texture = unreal.EditorAssetLibrary.load_asset(ASSET_PATH)
if not texture:
    raise RuntimeError(f"Missing skill panel texture: {ASSET_PATH}")

width = texture.blueprint_get_size_x()
height = texture.blueprint_get_size_y()
if (width, height) != (1098, 1433):
    raise RuntimeError(
        f"Unexpected skill panel size: {width}x{height}; expected 1098x1433"
    )

expected_properties = {
    "srgb": True,
    "lod_group": unreal.TextureGroup.TEXTUREGROUP_UI,
    "compression_settings": unreal.TextureCompressionSettings.TC_EDITOR_ICON,
    "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
    "never_stream": True,
    "address_x": unreal.TextureAddress.TA_CLAMP,
    "address_y": unreal.TextureAddress.TA_CLAMP,
}
for property_name, expected_value in expected_properties.items():
    actual_value = texture.get_editor_property(property_name)
    if actual_value != expected_value:
        raise RuntimeError(
            f"Unexpected {property_name}: {actual_value}; expected {expected_value}"
        )

import_data = texture.get_editor_property("asset_import_data")
source_filename = os.path.normcase(os.path.normpath(import_data.get_first_filename()))
if not source_filename.endswith(EXPECTED_SOURCE_SUFFIX):
    raise RuntimeError(
        f"Unexpected import source: {source_filename}; "
        f"expected suffix {EXPECTED_SOURCE_SUFFIX}"
    )

unreal.log(
    f"[RPG] Verified skill panel texture: {ASSET_PATH} "
    f"({width}x{height}, UI, no mips, clamped, never stream)"
)

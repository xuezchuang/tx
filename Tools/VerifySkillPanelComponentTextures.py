import os

import unreal


SOURCE_SUFFIX = os.path.normcase(
    os.path.join(
        "SourceArt", "UI", "Skills", "Yijian", "SkillPanel", "Components"
    )
)
ASSET_DIR = "/Game/GameClient/UI/Skills/Textures"
TEXTURES = {
    "T_UI_SkillWindowFrame": ("T_UI_SkillWindowFrame.png", 1024),
    "T_UI_SkillPanelBorder": ("T_UI_SkillPanelBorder.png", 1024),
    "T_UI_SkillSlotFrame": ("T_UI_SkillSlotFrame.png", 256),
    "T_UI_SkillLockedPreview": ("T_UI_SkillLockedPreview.png", 1024),
    "T_UI_SkillLock": ("T_UI_SkillLock.png", 256),
}


for asset_name, (source_name, max_texture_size) in TEXTURES.items():
    asset_path = f"{ASSET_DIR}/{asset_name}"
    texture = unreal.EditorAssetLibrary.load_asset(asset_path)
    if not texture:
        raise RuntimeError(f"Missing skill UI texture: {asset_path}")

    expected_properties = {
        "srgb": True,
        "lod_group": unreal.TextureGroup.TEXTUREGROUP_UI,
        "compression_settings": unreal.TextureCompressionSettings.TC_EDITOR_ICON,
        "mip_gen_settings": unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        "never_stream": True,
        "address_x": unreal.TextureAddress.TA_CLAMP,
        "address_y": unreal.TextureAddress.TA_CLAMP,
        "max_texture_size": max_texture_size,
    }
    for property_name, expected in expected_properties.items():
        actual = texture.get_editor_property(property_name)
        if actual != expected:
            raise RuntimeError(
                f"Unexpected {asset_name}.{property_name}: {actual}; "
                f"expected {expected}"
            )

    import_data = texture.get_editor_property("asset_import_data")
    source_file = os.path.normcase(os.path.normpath(import_data.get_first_filename()))
    expected_suffix = os.path.normcase(os.path.join(SOURCE_SUFFIX, source_name))
    if not source_file.endswith(expected_suffix):
        raise RuntimeError(
            f"Unexpected source for {asset_name}: {source_file}; "
            f"expected suffix {expected_suffix}"
        )

    unreal.log(
        f"[RPG] Verified skill UI texture: {asset_path} "
        f"({texture.blueprint_get_size_x()}x{texture.blueprint_get_size_y()})"
    )

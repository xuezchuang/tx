import unreal


PRESENTATIONS = (
    (
        "/Game/GameClient/Monsters/Quaternius/Skeleton/SK_Skeleton",
        (
            "/Game/GameClient/Monsters/Quaternius/Skeleton/SK_SkeletonSkeletonArmature_Skeleton_Idle",
            "/Game/GameClient/Monsters/Quaternius/Skeleton/SK_SkeletonSkeletonArmature_Skeleton_Running",
            "/Game/GameClient/Monsters/Quaternius/Skeleton/SK_SkeletonSkeletonArmature_Skeleton_Attack",
            "/Game/GameClient/Monsters/Quaternius/Skeleton/SK_SkeletonSkeletonArmature_Skeleton_Death",
            "/Game/GameClient/Monsters/Quaternius/Skeleton/SK_SkeletonSkeletonArmature_Skeleton_Spawn",
        ),
    ),
    (
        "/Game/GameClient/Monsters/Quaternius/Slime/SK_Slime",
        (
            "/Game/GameClient/Monsters/Quaternius/Slime/SK_SlimeArmature_Slime_Idle",
            "/Game/GameClient/Monsters/Quaternius/Slime/SK_SlimeArmature_Slime_Walk",
            "/Game/GameClient/Monsters/Quaternius/Slime/SK_SlimeArmature_Slime_Attack",
            "/Game/GameClient/Monsters/Quaternius/Slime/SK_SlimeArmature_Slime_Death",
        ),
    ),
    (
        "/Game/GameClient/Monsters/Quaternius/Dragon/Dragon",
        (
            "/Game/GameClient/Monsters/Quaternius/Dragon/SK_DragonDragonArmature_Dragon_Flying",
            "/Game/GameClient/Monsters/Quaternius/Dragon/SK_DragonDragonArmature_Dragon_Attack",
            "/Game/GameClient/Monsters/Quaternius/Dragon/SK_DragonDragonArmature_Dragon_Attack2",
            "/Game/GameClient/Monsters/Quaternius/Dragon/SK_DragonDragonArmature_Dragon_Hit",
            "/Game/GameClient/Monsters/Quaternius/Dragon/SK_DragonDragonArmature_Dragon_Death",
        ),
    ),
    (
        "/Game/GameClient/Monsters/Quaternius/Bat/Bat",
        (
            "/Game/GameClient/Monsters/Quaternius/Bat/SK_BatBatArmature_Bat_Flying",
            "/Game/GameClient/Monsters/Quaternius/Bat/SK_BatBatArmature_Bat_Attack",
            "/Game/GameClient/Monsters/Quaternius/Bat/SK_BatBatArmature_Bat_Attack2",
            "/Game/GameClient/Monsters/Quaternius/Bat/SK_BatBatArmature_Bat_Hit",
            "/Game/GameClient/Monsters/Quaternius/Bat/SK_BatBatArmature_Bat_Death",
        ),
    ),
)


def verify_assets():
    failures = 0
    verified_animations = 0
    for mesh_path, animation_paths in PRESENTATIONS:
        mesh = unreal.load_asset(mesh_path)
        if not mesh:
            unreal.log_error(f"[RPG] Monster mesh missing: {mesh_path}")
            failures += 1
            continue
        bounds = mesh.get_bounds()
        extent = bounds.box_extent
        unreal.log(
            f"[RPG] Monster bounds {mesh_path}: "
            f"extent=({extent.x:.2f}, {extent.y:.2f}, {extent.z:.2f}) "
            f"radius={bounds.sphere_radius:.2f}"
        )
        mesh_skeleton = mesh.get_editor_property("skeleton")
        mesh_skeleton_path = mesh_skeleton.get_path_name() if mesh_skeleton else ""
        for animation_path in animation_paths:
            animation = unreal.load_asset(animation_path)
            if not animation:
                unreal.log_error(f"[RPG] Monster animation missing: {animation_path}")
                failures += 1
                continue
            animation_skeleton = animation.get_editor_property("skeleton")
            animation_skeleton_path = (
                animation_skeleton.get_path_name() if animation_skeleton else ""
            )
            if not mesh_skeleton_path or animation_skeleton_path != mesh_skeleton_path:
                unreal.log_error(
                    f"[RPG] Monster animation skeleton mismatch: {animation_path} "
                    f"mesh={mesh_skeleton_path} animation={animation_skeleton_path}"
                )
                failures += 1
                continue
            verified_animations += 1
    if failures:
        raise RuntimeError(f"Monster asset verification failed: {failures}")
    unreal.log(
        f"[RPG] Monster asset verification passed: {len(PRESENTATIONS)} meshes, "
        f"{verified_animations} compatible animations"
    )


verify_assets()

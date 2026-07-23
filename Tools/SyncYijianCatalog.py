#!/usr/bin/env python3
"""Synchronize and verify the authoritative Yijian catalog artifacts.

Config/GameData in the UE repository is the only authoring source.  A sync
copies the exact JSON bytes, this verifier, and a deterministic manifest into
one or more server_mmorpg repositories.  Check mode never writes files.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import shutil
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Dict, Iterable, List, Mapping, Optional, Sequence, Set, Tuple


MANIFEST_NAME = "YijianCatalogManifest.json"
SKILL_CONFIG_NAME = "YijianSkillConfig.json"
STATUS_CONFIG_NAME = "YijianStatusConfig.json"
MANIFEST_FORMAT_VERSION = 1
ALGORITHM_VERSION = 1
FINGERPRINT_ALGORITHM = "fnv1a64-cr-stripped-ordered-pair-v1"
EXPECTED_SCHEMA_VERSION = 2
EXPECTED_SKILL_COUNT = 21
EXPECTED_STATUS_COUNT = 19
EXPECTED_RANGE_UNIT_CENTIMETERS = 100
FNV_OFFSET_BASIS = 14695981039346656037
FNV_PRIME = 1099511628211
UINT64_MASK = (1 << 64) - 1
INT64_MASK = (1 << 63) - 1

SKILL_ROOT_KEYS = {
    "SchemaVersion",
    "Faction",
    "RangeUnitCentimeters",
    "RangeUnitScaleConfirmed",
    "LearningRulesConfirmed",
    "Skills",
}
SKILL_REQUIRED_KEYS = {
    "NumericSkillId",
    "SkillId",
    "DisplayName",
    "SchoolId",
    "SchoolName",
    "Order",
    "LegacySkillIndex",
    "Category",
    "TargetMode",
    "TargetRelation",
    "RequiredWeaponTag",
    "ExclusiveGroup",
    "IconTexturePath",
    "Description",
    "ReferenceLevel",
    "ReferenceLevelConfirmed",
    "ImplementationState",
    "Levels",
}
SKILL_OPTIONAL_KEYS = {
    "RequiredWeaponEvidence",
    "LearningRulesEvidence",
    "MaximumLevel",
    "LearningRules",
}
LEVEL_REQUIRED_KEYS = {
    "Level",
    "SkillEnergyCost",
    "CastTimeMs",
    "CooldownMs",
    "GlobalCooldownMs",
    "RangeUnits",
    "RadiusUnits",
    "PowerPercent",
    "DamageValuesFinal",
    "Effects",
}
LEVEL_OPTIONAL_KEYS = {"SkillEnergyCostEvidence"}
EFFECT_REQUIRED_KEYS = {
    "EffectId",
    "EffectType",
    "Trigger",
    "Target",
    "DamageType",
    "MinValue",
    "MaxValue",
    "Value",
    "SecondaryValue",
    "Percent",
    "ProcChance",
    "StatusId",
    "StatusLevel",
    "StatusHitRating",
    "DurationMs",
    "IntervalMs",
    "TickCount",
    "MaxTargets",
    "DispelCount",
    "Notes",
}
EFFECT_OPTIONAL_KEYS = {
    "ProcChanceFinal",
    "FullChanceTargetLevelMax",
    "AboveThresholdProcPolicy",
}
LEARNING_RULE_KEYS = {
    "TargetLevel",
    "RequiredCharacterLevel",
    "RequiredRealmId",
    "SkillPointCost",
    "CurrencyCosts",
    "RequiredSkills",
    "RequiredQuestIds",
}
CURRENCY_COST_KEYS = {"CurrencyId", "Amount"}
REQUIRED_SKILL_KEYS = {"NumericSkillId", "MinimumLevel"}
STATUS_ROOT_KEYS = {"SchemaVersion", "Statuses"}
STATUS_REQUIRED_KEYS = {
    "NumericStatusId",
    "StatusId",
    "DisplayName",
    "Category",
    "DurationPolicy",
    "ExclusiveGroup",
    "Modifiers",
    "Immunities",
    "RemovesOnDamage",
    "DispelProtected",
    "Notes",
}
STATUS_OPTIONAL_KEYS = {"ExclusiveGroupExceptions", "RemoveOnDamageChance"}
MODIFIER_KEYS = {"Attribute", "Operation", "Value"}
MANIFEST_KEYS = {
    "ManifestFormatVersion",
    "AlgorithmVersion",
    "FingerprintAlgorithm",
    "SchemaVersion",
    "CatalogVersion",
    "SkillConfigSha256",
    "StatusConfigSha256",
    "CompatibilityFingerprint",
    "SkillCount",
    "StatusCount",
}
IMPLEMENTATION_STATES = {"Preview", "CoreLoop", "FullyExecutable"}


class CatalogError(RuntimeError):
    pass


@dataclass(frozen=True)
class CatalogState:
    schema_version: int
    skill_count: int
    status_count: int
    skill_sha256: str
    status_sha256: str
    compatibility_fingerprint: int


def _require_object(value: Any, location: str) -> Mapping[str, Any]:
    if not isinstance(value, dict):
        raise CatalogError(f"{location} must be a JSON object")
    return value


def _require_array(value: Any, location: str) -> List[Any]:
    if not isinstance(value, list):
        raise CatalogError(f"{location} must be a JSON array")
    return value


def _require_exact_keys(value: Mapping[str, Any], expected: Set[str], location: str) -> None:
    actual = set(value.keys())
    if actual == expected:
        return
    missing = sorted(expected - actual)
    unexpected = sorted(actual - expected)
    detail: List[str] = []
    if missing:
        detail.append("missing=" + ",".join(missing))
    if unexpected:
        detail.append("unexpected=" + ",".join(unexpected))
    raise CatalogError(f"{location} has invalid fields ({'; '.join(detail)})")


def _require_allowed_keys(
    value: Mapping[str, Any], required: Set[str], optional: Set[str], location: str
) -> None:
    actual = set(value.keys())
    missing = sorted(required - actual)
    unexpected = sorted(actual - required - optional)
    if not missing and not unexpected:
        return
    detail: List[str] = []
    if missing:
        detail.append("missing=" + ",".join(missing))
    if unexpected:
        detail.append("unexpected=" + ",".join(unexpected))
    raise CatalogError(f"{location} has invalid fields ({'; '.join(detail)})")


def _load_json(path: Path) -> Tuple[bytes, Mapping[str, Any]]:
    try:
        raw = path.read_bytes()
    except OSError as exc:
        raise CatalogError(f"cannot read {path}: {exc}") from exc
    try:
        text = raw.decode("utf-8")
    except UnicodeDecodeError as exc:
        raise CatalogError(f"{path} is not UTF-8: {exc}") from exc
    if text.startswith("\ufeff"):
        raise CatalogError(f"{path} must not contain a UTF-8 BOM")
    if b"\r" in raw:
        raise CatalogError(f"{path} must use LF line endings without CR bytes")
    try:
        parsed = json.loads(text)
    except json.JSONDecodeError as exc:
        raise CatalogError(f"invalid JSON in {path}: {exc}") from exc
    return raw, _require_object(parsed, str(path))


def _require_positive_unique_ids(
    rows: Iterable[Mapping[str, Any]], numeric_key: str, string_key: str, location: str
) -> None:
    numeric_ids: Set[int] = set()
    string_ids: Set[str] = set()
    for index, row in enumerate(rows):
        numeric = row.get(numeric_key)
        string = row.get(string_key)
        if isinstance(numeric, bool) or not isinstance(numeric, int) or numeric <= 0:
            raise CatalogError(f"{location}[{index}].{numeric_key} must be a positive integer")
        if not isinstance(string, str) or not string:
            raise CatalogError(f"{location}[{index}].{string_key} must be non-empty")
        if numeric in numeric_ids or string in string_ids:
            raise CatalogError(f"{location}[{index}] has a duplicate id")
        numeric_ids.add(numeric)
        string_ids.add(string)


def _validate_skill_config(root: Mapping[str, Any]) -> Tuple[int, int]:
    _require_exact_keys(root, SKILL_ROOT_KEYS, "skill root")
    schema = root.get("SchemaVersion")
    if schema != EXPECTED_SCHEMA_VERSION:
        raise CatalogError(f"skill SchemaVersion must be {EXPECTED_SCHEMA_VERSION}")
    if root.get("Faction") != "Yijian":
        raise CatalogError("skill Faction must be Yijian")
    range_unit_centimeters = root.get("RangeUnitCentimeters")
    if (
        isinstance(range_unit_centimeters, bool)
        or not isinstance(range_unit_centimeters, int)
        or range_unit_centimeters != EXPECTED_RANGE_UNIT_CENTIMETERS
    ):
        raise CatalogError(
            "skill RangeUnitCentimeters must be the JSON integer "
            f"{EXPECTED_RANGE_UNIT_CENTIMETERS}"
        )
    for field in ("RangeUnitScaleConfirmed", "LearningRulesConfirmed"):
        if not isinstance(root.get(field), bool):
            raise CatalogError(f"skill {field} must be boolean")
    skills = _require_array(root.get("Skills"), "Skills")
    if len(skills) != EXPECTED_SKILL_COUNT:
        raise CatalogError(f"Skills must contain exactly {EXPECTED_SKILL_COUNT} rows")
    skill_objects: List[Mapping[str, Any]] = []
    for skill_index, raw_skill in enumerate(skills):
        skill = _require_object(raw_skill, f"Skills[{skill_index}]")
        _require_allowed_keys(
            skill, SKILL_REQUIRED_KEYS, SKILL_OPTIONAL_KEYS, f"Skills[{skill_index}]"
        )
        implementation_state = skill.get("ImplementationState")
        if (
            not isinstance(implementation_state, str)
            or implementation_state not in IMPLEMENTATION_STATES
        ):
            raise CatalogError(
                f"Skills[{skill_index}].ImplementationState must be one of "
                "Preview, CoreLoop, FullyExecutable"
            )
        levels = _require_array(skill.get("Levels"), f"Skills[{skill_index}].Levels")
        if not levels:
            raise CatalogError(f"Skills[{skill_index}].Levels must not be empty")
        level_ids: Set[int] = set()
        for level_index, raw_level in enumerate(levels):
            level = _require_object(
                raw_level, f"Skills[{skill_index}].Levels[{level_index}]"
            )
            _require_allowed_keys(
                level,
                LEVEL_REQUIRED_KEYS,
                LEVEL_OPTIONAL_KEYS,
                f"Skills[{skill_index}].Levels[{level_index}]",
            )
            level_id = level.get("Level")
            if isinstance(level_id, bool) or not isinstance(level_id, int) or level_id <= 0:
                raise CatalogError(
                    f"Skills[{skill_index}].Levels[{level_index}].Level must be positive"
                )
            if level_id in level_ids:
                raise CatalogError(f"Skills[{skill_index}] has duplicate level {level_id}")
            level_ids.add(level_id)
            effects = _require_array(
                level.get("Effects"),
                f"Skills[{skill_index}].Levels[{level_index}].Effects",
            )
            if not effects:
                raise CatalogError(
                    f"Skills[{skill_index}].Levels[{level_index}].Effects must not be empty"
                )
            effect_ids: Set[str] = set()
            for effect_index, raw_effect in enumerate(effects):
                location = (
                    f"Skills[{skill_index}].Levels[{level_index}].Effects[{effect_index}]"
                )
                effect = _require_object(raw_effect, location)
                _require_allowed_keys(
                    effect, EFFECT_REQUIRED_KEYS, EFFECT_OPTIONAL_KEYS, location
                )
                effect_id = effect.get("EffectId")
                if not isinstance(effect_id, str) or not effect_id or effect_id in effect_ids:
                    raise CatalogError(f"{location}.EffectId is empty or duplicate")
                effect_ids.add(effect_id)
                proc_final = effect.get("ProcChanceFinal", True)
                if not isinstance(proc_final, bool):
                    raise CatalogError(f"{location}.ProcChanceFinal must be boolean")
                threshold = effect.get("FullChanceTargetLevelMax", 0)
                policy = effect.get("AboveThresholdProcPolicy", "")
                if "FullChanceTargetLevelMax" in effect and (
                    isinstance(threshold, bool) or not isinstance(threshold, int) or threshold < 0
                ):
                    raise CatalogError(
                        f"{location}.FullChanceTargetLevelMax must be a non-negative integer"
                    )
                if "AboveThresholdProcPolicy" in effect and not isinstance(policy, str):
                    raise CatalogError(f"{location}.AboveThresholdProcPolicy must be a string")
                if not proc_final and (threshold <= 0 or not policy):
                    raise CatalogError(
                        f"{location} requires a target threshold and policy when proc is not final"
                    )
                if implementation_state == "FullyExecutable" and not proc_final:
                    raise CatalogError(
                        f"{location}.ProcChanceFinal must be true for FullyExecutable skills"
                    )
        reference_level = skill.get("ReferenceLevel")
        if reference_level not in level_ids:
            raise CatalogError(f"Skills[{skill_index}].ReferenceLevel is missing from Levels")

        learning_evidence = skill.get("LearningRulesEvidence", "Unknown")
        learning_rules = skill.get("LearningRules", [])
        maximum_level = skill.get("MaximumLevel", 0)
        if learning_evidence not in ("Unknown", "Confirmed"):
            raise CatalogError(f"Skills[{skill_index}].LearningRulesEvidence is invalid")
        if learning_evidence == "Unknown" and (maximum_level != 0 or learning_rules):
            raise CatalogError(f"Skills[{skill_index}] has data under unknown learning rules")
        if learning_evidence == "Confirmed":
            rules = _require_array(learning_rules, f"Skills[{skill_index}].LearningRules")
            if isinstance(maximum_level, bool) or not isinstance(maximum_level, int) or maximum_level <= 0:
                raise CatalogError(f"Skills[{skill_index}].MaximumLevel must be positive")
            if len(rules) != maximum_level:
                raise CatalogError(f"Skills[{skill_index}] learning rules are incomplete")
            for rule_index, raw_rule in enumerate(rules):
                location = f"Skills[{skill_index}].LearningRules[{rule_index}]"
                rule = _require_object(raw_rule, location)
                _require_exact_keys(rule, LEARNING_RULE_KEYS, location)
                for cost_index, raw_cost in enumerate(
                    _require_array(rule.get("CurrencyCosts"), location + ".CurrencyCosts")
                ):
                    cost = _require_object(raw_cost, f"{location}.CurrencyCosts[{cost_index}]")
                    _require_exact_keys(cost, CURRENCY_COST_KEYS, f"{location}.CurrencyCosts[{cost_index}]")
                for required_index, raw_required in enumerate(
                    _require_array(rule.get("RequiredSkills"), location + ".RequiredSkills")
                ):
                    required = _require_object(
                        raw_required, f"{location}.RequiredSkills[{required_index}]"
                    )
                    _require_exact_keys(
                        required,
                        REQUIRED_SKILL_KEYS,
                        f"{location}.RequiredSkills[{required_index}]",
                    )
                _require_array(rule.get("RequiredQuestIds"), location + ".RequiredQuestIds")
        skill_objects.append(skill)
    _require_positive_unique_ids(skill_objects, "NumericSkillId", "SkillId", "Skills")
    return schema, len(skills)


def _validate_status_config(root: Mapping[str, Any]) -> Tuple[int, int]:
    _require_exact_keys(root, STATUS_ROOT_KEYS, "status root")
    schema = root.get("SchemaVersion")
    if schema != EXPECTED_SCHEMA_VERSION:
        raise CatalogError(f"status SchemaVersion must be {EXPECTED_SCHEMA_VERSION}")
    statuses = _require_array(root.get("Statuses"), "Statuses")
    if len(statuses) != EXPECTED_STATUS_COUNT:
        raise CatalogError(f"Statuses must contain exactly {EXPECTED_STATUS_COUNT} rows")
    status_objects: List[Mapping[str, Any]] = []
    for status_index, raw_status in enumerate(statuses):
        location = f"Statuses[{status_index}]"
        status = _require_object(raw_status, location)
        _require_allowed_keys(status, STATUS_REQUIRED_KEYS, STATUS_OPTIONAL_KEYS, location)
        modifiers = _require_array(status.get("Modifiers"), location + ".Modifiers")
        if not modifiers:
            raise CatalogError(location + ".Modifiers must not be empty")
        modifier_keys: Set[Tuple[str, str]] = set()
        for modifier_index, raw_modifier in enumerate(modifiers):
            modifier_location = f"{location}.Modifiers[{modifier_index}]"
            modifier = _require_object(raw_modifier, modifier_location)
            _require_exact_keys(modifier, MODIFIER_KEYS, modifier_location)
            key = (modifier.get("Attribute"), modifier.get("Operation"))
            if not all(isinstance(part, str) and part for part in key) or key in modifier_keys:
                raise CatalogError(modifier_location + " has an empty or duplicate key")
            modifier_keys.add(key)
        status_objects.append(status)
    _require_positive_unique_ids(status_objects, "NumericStatusId", "StatusId", "Statuses")
    return schema, len(statuses)


def _compatibility_fingerprint(skill_raw: bytes, status_raw: bytes) -> int:
    value = FNV_OFFSET_BASIS
    for raw in (skill_raw, status_raw):
        for byte in raw:
            if byte == 13:
                continue
            value ^= byte
            value = (value * FNV_PRIME) & UINT64_MASK
        value = (value * FNV_PRIME) & UINT64_MASK
    return value & INT64_MASK


def inspect_catalog(config_root: Path) -> CatalogState:
    skill_raw, skill_root = _load_json(config_root / SKILL_CONFIG_NAME)
    status_raw, status_root = _load_json(config_root / STATUS_CONFIG_NAME)
    skill_schema, skill_count = _validate_skill_config(skill_root)
    status_schema, status_count = _validate_status_config(status_root)
    if skill_schema != status_schema:
        raise CatalogError("skill and status SchemaVersion values differ")
    return CatalogState(
        schema_version=skill_schema,
        skill_count=skill_count,
        status_count=status_count,
        skill_sha256=hashlib.sha256(skill_raw).hexdigest().upper(),
        status_sha256=hashlib.sha256(status_raw).hexdigest().upper(),
        compatibility_fingerprint=_compatibility_fingerprint(skill_raw, status_raw),
    )


def manifest_payload(state: CatalogState, catalog_version: int) -> Dict[str, Any]:
    return {
        "ManifestFormatVersion": MANIFEST_FORMAT_VERSION,
        "AlgorithmVersion": ALGORITHM_VERSION,
        "FingerprintAlgorithm": FINGERPRINT_ALGORITHM,
        "SchemaVersion": state.schema_version,
        "CatalogVersion": catalog_version,
        "SkillConfigSha256": state.skill_sha256,
        "StatusConfigSha256": state.status_sha256,
        "CompatibilityFingerprint": f"0x{state.compatibility_fingerprint:016X}",
        "SkillCount": state.skill_count,
        "StatusCount": state.status_count,
    }


def manifest_bytes(state: CatalogState, catalog_version: int) -> bytes:
    text = json.dumps(
        manifest_payload(state, catalog_version),
        ensure_ascii=False,
        indent=2,
    ) + "\n"
    return text.encode("utf-8")


def load_and_validate_manifest(config_root: Path, state: CatalogState) -> Tuple[int, bytes]:
    path = config_root / MANIFEST_NAME
    raw, manifest = _load_json(path)
    _require_exact_keys(manifest, MANIFEST_KEYS, "manifest")
    catalog_version = manifest.get("CatalogVersion")
    if isinstance(catalog_version, bool) or not isinstance(catalog_version, int) or catalog_version <= 0:
        raise CatalogError("manifest CatalogVersion must be a positive integer")
    expected = manifest_payload(state, catalog_version)
    if dict(manifest) != expected:
        mismatched = sorted(
            key for key in MANIFEST_KEYS if manifest.get(key) != expected.get(key)
        )
        raise CatalogError("manifest does not match catalog: " + ",".join(mismatched))
    expected_raw = manifest_bytes(state, catalog_version)
    if raw != expected_raw:
        raise CatalogError("manifest serialization is not deterministic")
    return catalog_version, raw


def _default_source_root(script_path: Path) -> Path:
    repository_root = script_path.resolve().parent.parent
    ue_root = repository_root / "Config" / "GameData"
    if ue_root.is_dir():
        return ue_root
    server_root = repository_root / "bin" / "config"
    if server_root.is_dir():
        return server_root
    raise CatalogError("cannot infer Config/GameData or bin/config source root")


def _same_bytes(left: Path, right: Path) -> bool:
    try:
        return left.read_bytes() == right.read_bytes()
    except OSError:
        return False


def check_catalog(
    source_root: Path, server_roots: Sequence[Path], script_path: Path
) -> CatalogState:
    state = inspect_catalog(source_root)
    _, source_manifest = load_and_validate_manifest(source_root, state)
    for server_root in server_roots:
        config_root = server_root / "bin" / "config"
        for name in (SKILL_CONFIG_NAME, STATUS_CONFIG_NAME, MANIFEST_NAME):
            if not _same_bytes(source_root / name, config_root / name):
                raise CatalogError(f"server mirror differs: {server_root} ({name})")
        server_script = server_root / "tools" / script_path.name
        if not _same_bytes(script_path, server_script):
            raise CatalogError(f"server verifier differs: {server_script}")
        server_state = inspect_catalog(config_root)
        _, server_manifest = load_and_validate_manifest(config_root, server_state)
        if server_state != state or server_manifest != source_manifest:
            raise CatalogError(f"server catalog state differs: {server_root}")
    return state


def sync_catalog(
    source_root: Path,
    server_roots: Sequence[Path],
    script_path: Path,
    requested_catalog_version: Optional[int],
) -> CatalogState:
    if not server_roots:
        raise CatalogError("--sync requires at least one --server-root")
    state = inspect_catalog(source_root)
    manifest_path = source_root / MANIFEST_NAME
    old_version: Optional[int] = None
    old_state_matches = False
    if manifest_path.is_file():
        try:
            old_version, _ = load_and_validate_manifest(source_root, state)
            old_state_matches = True
        except CatalogError:
            _, old_manifest = _load_json(manifest_path)
            raw_version = old_manifest.get("CatalogVersion")
            if isinstance(raw_version, int) and not isinstance(raw_version, bool):
                old_version = raw_version

    if requested_catalog_version is None:
        if old_version is None:
            raise CatalogError("initial sync requires --catalog-version")
        if not old_state_matches:
            raise CatalogError(
                "catalog changed; rerun --sync with a CatalogVersion greater than "
                f"{old_version}"
            )
        catalog_version = old_version
    else:
        if requested_catalog_version <= 0:
            raise CatalogError("--catalog-version must be positive")
        if old_version is not None and not old_state_matches and requested_catalog_version <= old_version:
            raise CatalogError(
                f"changed catalog requires CatalogVersion greater than {old_version}"
            )
        if old_version is not None and old_state_matches and requested_catalog_version < old_version:
            raise CatalogError(f"CatalogVersion cannot decrease below {old_version}")
        catalog_version = requested_catalog_version

    generated_manifest = manifest_bytes(state, catalog_version)
    manifest_path.write_bytes(generated_manifest)
    for server_root in server_roots:
        config_root = server_root / "bin" / "config"
        tools_root = server_root / "tools"
        config_root.mkdir(parents=True, exist_ok=True)
        tools_root.mkdir(parents=True, exist_ok=True)
        for name in (SKILL_CONFIG_NAME, STATUS_CONFIG_NAME, MANIFEST_NAME):
            shutil.copyfile(source_root / name, config_root / name)
        shutil.copyfile(script_path, tools_root / script_path.name)
    check_catalog(source_root, server_roots, script_path)
    return state


def build_argument_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--sync", action="store_true", help="synchronize server mirrors")
    mode.add_argument("--check", action="store_true", help="verify without writing")
    parser.add_argument(
        "--source-root",
        type=Path,
        help="Config/GameData or server bin/config directory",
    )
    parser.add_argument(
        "--server-root",
        action="append",
        default=[],
        type=Path,
        help="server_mmorpg repository root; may be repeated",
    )
    parser.add_argument(
        "--catalog-version",
        type=int,
        help="required when synchronizing changed authoring data",
    )
    return parser


def main(argv: Optional[Sequence[str]] = None) -> int:
    parser = build_argument_parser()
    args = parser.parse_args(argv)
    script_path = Path(__file__).resolve()
    try:
        source_root = (args.source_root or _default_source_root(script_path)).resolve()
        server_roots = [root.resolve() for root in args.server_root]
        if args.check:
            if args.catalog_version is not None:
                raise CatalogError("--catalog-version is only valid with --sync")
            state = check_catalog(source_root, server_roots, script_path)
            action = "verified"
        else:
            state = sync_catalog(
                source_root,
                server_roots,
                script_path,
                args.catalog_version,
            )
            action = "synchronized"
        print(
            f"Yijian catalog {action}: schema={state.schema_version} "
            f"skills={state.skill_count} statuses={state.status_count} "
            f"fingerprint=0x{state.compatibility_fingerprint:016X}"
        )
        return 0
    except CatalogError as exc:
        print(f"Yijian catalog error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    raise SystemExit(main())

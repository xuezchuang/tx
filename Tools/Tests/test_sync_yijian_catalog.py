import json
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


SCRIPT = Path(__file__).resolve().parents[1] / "SyncYijianCatalog.py"
AUTHORING = Path(__file__).resolve().parents[2] / "Config" / "GameData"


class SyncYijianCatalogTests(unittest.TestCase):
    def run_tool(self, *args: object, expect_success: bool = True) -> subprocess.CompletedProcess[str]:
        result = subprocess.run(
            [sys.executable, str(SCRIPT), *(str(arg) for arg in args)],
            text=True,
            capture_output=True,
            check=False,
        )
        if expect_success and result.returncode != 0:
            self.fail(f"tool failed: {result.stderr}\n{result.stdout}")
        if not expect_success and result.returncode == 0:
            self.fail(f"tool unexpectedly succeeded: {result.stdout}")
        return result

    def make_source(self, root: Path) -> Path:
        source = root / "source"
        source.mkdir()
        for name in ("YijianSkillConfig.json", "YijianStatusConfig.json"):
            shutil.copyfile(AUTHORING / name, source / name)
        return source

    def read_skill_config(self, source: Path) -> dict[str, object]:
        return json.loads((source / "YijianSkillConfig.json").read_text(encoding="utf-8"))

    def write_skill_config(self, source: Path, config: dict[str, object]) -> None:
        serialized = json.dumps(config, ensure_ascii=False, indent=2) + "\n"
        (source / "YijianSkillConfig.json").write_bytes(serialized.encode("utf-8"))

    def test_sync_and_check_are_reproducible(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = self.make_source(root)
            server = root / "server"
            self.run_tool(
                "--sync",
                "--source-root",
                source,
                "--server-root",
                server,
                "--catalog-version",
                1,
            )
            first_manifest = (source / "YijianCatalogManifest.json").read_bytes()
            self.run_tool(
                "--sync", "--source-root", source, "--server-root", server
            )
            self.assertEqual(
                first_manifest, (source / "YijianCatalogManifest.json").read_bytes()
            )
            self.run_tool(
                "--check", "--source-root", source, "--server-root", server
            )

    def test_check_detects_a_drifted_server_copy(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = self.make_source(root)
            server = root / "server"
            self.run_tool(
                "--sync",
                "--source-root",
                source,
                "--server-root",
                server,
                "--catalog-version",
                1,
            )
            server_skill = server / "bin" / "config" / "YijianSkillConfig.json"
            server_skill.write_bytes(server_skill.read_bytes() + b"\n")
            result = self.run_tool(
                "--check",
                "--source-root",
                source,
                "--server-root",
                server,
                expect_success=False,
            )
            self.assertIn("server mirror differs", result.stderr)

    def test_changed_authoring_data_requires_version_bump(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = self.make_source(root)
            server = root / "server"
            self.run_tool(
                "--sync",
                "--source-root",
                source,
                "--server-root",
                server,
                "--catalog-version",
                1,
            )
            skill = source / "YijianSkillConfig.json"
            skill.write_bytes(skill.read_bytes() + b"\n")
            result = self.run_tool(
                "--sync",
                "--source-root",
                source,
                "--server-root",
                server,
                expect_success=False,
            )
            self.assertIn("CatalogVersion greater than 1", result.stderr)
            self.run_tool(
                "--sync",
                "--source-root",
                source,
                "--server-root",
                server,
                "--catalog-version",
                2,
            )
            self.run_tool(
                "--check", "--source-root", source, "--server-root", server
            )

    def test_check_rejects_crlf_authoring_bytes(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            source = self.make_source(root)
            skill = source / "YijianSkillConfig.json"
            skill.write_bytes(skill.read_bytes().replace(b"\n", b"\r\n"))
            result = self.run_tool(
                "--check",
                "--source-root",
                source,
                expect_success=False,
            )
            self.assertIn("must use LF line endings", result.stderr)

    def test_rejects_range_unit_wrong_value_or_json_type(self) -> None:
        for value in (99, 100.0, "100", True):
            with self.subTest(value=value), tempfile.TemporaryDirectory() as temporary:
                source = self.make_source(Path(temporary))
                config = self.read_skill_config(source)
                config["RangeUnitCentimeters"] = value
                self.write_skill_config(source, config)
                result = self.run_tool(
                    "--check", "--source-root", source, expect_success=False
                )
                self.assertIn(
                    "RangeUnitCentimeters must be the JSON integer 100",
                    result.stderr,
                )

    def test_rejects_non_boolean_skill_root_flags(self) -> None:
        for field in ("RangeUnitScaleConfirmed", "LearningRulesConfirmed"):
            with self.subTest(field=field), tempfile.TemporaryDirectory() as temporary:
                source = self.make_source(Path(temporary))
                config = self.read_skill_config(source)
                config[field] = 0
                self.write_skill_config(source, config)
                result = self.run_tool(
                    "--check", "--source-root", source, expect_success=False
                )
                self.assertIn(f"{field} must be boolean", result.stderr)

    def test_rejects_unknown_or_non_string_implementation_state(self) -> None:
        for value in ("Executable", 1):
            with self.subTest(value=value), tempfile.TemporaryDirectory() as temporary:
                source = self.make_source(Path(temporary))
                config = self.read_skill_config(source)
                skills = config["Skills"]
                self.assertIsInstance(skills, list)
                skills[0]["ImplementationState"] = value
                self.write_skill_config(source, config)
                result = self.run_tool(
                    "--check", "--source-root", source, expect_success=False
                )
                self.assertIn(
                    "ImplementationState must be one of Preview, CoreLoop, FullyExecutable",
                    result.stderr,
                )

    def test_rejects_unfinalized_proc_for_fully_executable_skill(self) -> None:
        with tempfile.TemporaryDirectory() as temporary:
            source = self.make_source(Path(temporary))
            config = self.read_skill_config(source)
            skills = config["Skills"]
            self.assertIsInstance(skills, list)
            you_gui = next(
                skill for skill in skills if skill["NumericSkillId"] == 11103
            )
            you_gui["ImplementationState"] = "FullyExecutable"
            self.write_skill_config(source, config)
            result = self.run_tool(
                "--check", "--source-root", source, expect_success=False
            )
            self.assertIn(
                "ProcChanceFinal must be true for FullyExecutable skills",
                result.stderr,
            )


if __name__ == "__main__":
    unittest.main()

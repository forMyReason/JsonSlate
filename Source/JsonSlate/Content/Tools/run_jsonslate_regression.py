#!/usr/bin/env python3
"""
Run JsonSlate JSON and source-contract checks without third-party dependencies.

The generator and this suite share the same in-memory schema. Widget keys and
allowed fields still originate from GetAllowedWidgetFields in the C++ converter.
"""

from __future__ import annotations

import json
from dataclasses import dataclass
from pathlib import Path
from typing import Dict, List, Tuple

from generate_jsonslate_schema import build_schema, parse_widget_fields


SCRIPT_DIR = Path(__file__).resolve().parent
CONTENT_DIR = SCRIPT_DIR.parent
REGRESSION_DIR = CONTENT_DIR / "Regression"
VALID_DIR = REGRESSION_DIR / "valid"
INVALID_DIR = REGRESSION_DIR / "invalid"
CONVERTER_CPP = CONTENT_DIR.parent / "Private" / "JsonToSlateWidgetConverter.cpp"
BUILD_CS = CONTENT_DIR.parent / "JsonSlate.Build.cs"
CONVERTER_HEADER = CONTENT_DIR.parent / "Public" / "JsonToSlateWidgetConverter.h"
PLUGIN_ROOT = CONTENT_DIR.parent.parent.parent
PLUGIN_DESCRIPTOR = PLUGIN_ROOT / "JsonSlate.uplugin"
FILTER_PLUGIN = PLUGIN_ROOT / "Config" / "FilterPlugin.ini"
ACTOR_EXPORT_SCRIPT = CONTENT_DIR.parent / "PythonScripts" / "Export" / "export_actor_json.py"
PRE_COMMIT_INSTALLER = CONTENT_DIR / "Tools" / "install_precommit_hook.ps1"


@dataclass
class ValidationResult:
    ok: bool
    errors: List[str]


def resolve_ref(reference: str, root_schema: Dict) -> Dict:
    if not reference.startswith("#/"):
        raise ValueError(f"Only local schema references are supported: {reference}")
    target = root_schema
    for part in reference[2:].split("/"):
        target = target[part.replace("~1", "/").replace("~0", "~")]
    return target


def matches_type(value: object, expected: str) -> bool:
    if expected == "object":
        return isinstance(value, dict)
    if expected == "array":
        return isinstance(value, list)
    if expected == "string":
        return isinstance(value, str)
    if expected == "boolean":
        return isinstance(value, bool)
    if expected == "number":
        return isinstance(value, (int, float)) and not isinstance(value, bool)
    if expected == "null":
        return value is None
    raise ValueError(f"Unsupported schema type: {expected}")


def validate_node(value: object, schema: Dict, root_schema: Dict, path: str = "$") -> List[str]:
    """Validate the JSON Schema subset emitted by generate_jsonslate_schema.py."""
    if "$ref" in schema:
        return validate_node(value, resolve_ref(schema["$ref"], root_schema), root_schema, path)

    errors: List[str] = []

    if "allOf" in schema:
        for branch in schema["allOf"]:
            errors.extend(validate_node(value, branch, root_schema, path))

    if "oneOf" in schema:
        branch_errors = [validate_node(value, branch, root_schema, path) for branch in schema["oneOf"]]
        matches = sum(not branch for branch in branch_errors)
        if matches != 1:
            errors.append(f"{path}: expected exactly one matching schema, matched {matches}")

    if "anyOf" in schema:
        if all(validate_node(value, branch, root_schema, path) for branch in schema["anyOf"]):
            errors.append(f"{path}: value does not match any allowed schema")

    if "not" in schema:
        if not validate_node(value, schema["not"], root_schema, path):
            errors.append(f"{path}: value matches a disallowed schema")

    expected_type = schema.get("type")
    if expected_type is not None:
        expected_types = expected_type if isinstance(expected_type, list) else [expected_type]
        if not any(matches_type(value, item) for item in expected_types):
            errors.append(f"{path}: expected type {expected_type}, got {type(value).__name__}")
            return errors

    if "enum" in schema and value not in schema["enum"]:
        errors.append(f"{path}: expected one of {schema['enum']}, got {value!r}")

    if isinstance(value, dict):
        for key in schema.get("required", []):
            if key not in value:
                errors.append(f"{path}: missing required key '{key}'")

        properties = schema.get("properties", {})
        if schema.get("additionalProperties") is False:
            for key in value:
                if key not in properties:
                    errors.append(f"{path}: unknown key '{key}'")

        for key, item in value.items():
            if key in properties:
                errors.extend(validate_node(item, properties[key], root_schema, f"{path}.{key}"))

    if isinstance(value, list):
        if "minItems" in schema and len(value) < schema["minItems"]:
            errors.append(f"{path}: expected at least {schema['minItems']} items")
        if "maxItems" in schema and len(value) > schema["maxItems"]:
            errors.append(f"{path}: expected at most {schema['maxItems']} items")
        if "items" in schema:
            for index, item in enumerate(value):
                errors.extend(validate_node(item, schema["items"], root_schema, f"{path}[{index}]"))

    return errors


def validate_document(doc: object, schema: Dict) -> ValidationResult:
    errors = validate_node(doc, schema, schema)
    return ValidationResult(ok=len(errors) == 0, errors=errors)


def run_case(file_path: Path, expect_valid: bool, schema: Dict) -> Tuple[bool, str]:
    try:
        data = json.loads(file_path.read_text(encoding="utf-8-sig"))
    except Exception as exc:
        is_ok = not expect_valid
        msg = f"{file_path.name}: parse error ({exc})"
        return is_ok, msg

    result = validate_document(data, schema)
    if expect_valid and result.ok:
        return True, f"{file_path.name}: PASS"
    if (not expect_valid) and (not result.ok):
        return True, f"{file_path.name}: PASS (expected failure)"

    detail = "; ".join(result.errors) if result.errors else "unexpected success"
    return False, f"{file_path.name}: FAIL -> {detail}"


def check_python_safety_contract(cpp_text: str) -> List[str]:
    """Keep the default build Python-free and require project-level execution consent."""
    errors: List[str] = []
    build_text = BUILD_CS.read_text(encoding="utf-8")
    descriptor = json.loads(PLUGIN_DESCRIPTOR.read_text(encoding="utf-8-sig"))

    required_snippets = {
        "Python support must be opt-in from project config": 'GetBool("JsonSlate", "bEnablePythonSupport"',
        "Python headers without static link": 'PrivateIncludePathModuleNames.Add("PythonScriptPlugin")',
        "Python module must be dynamically staged": 'DynamicallyLoadedModuleNames.Add("PythonScriptPlugin")',
    }
    for message, snippet in required_snippets.items():
        if snippet not in build_text:
            errors.append(message)

    if "PythonScriptPlugin/Private/" in cpp_text or "FPythonScriptPlugin" in cpp_text:
        errors.append("Use the public IPythonScriptPlugin interface instead of private Python internals")
    for snippet in (
        '#include "IPythonScriptPlugin.h"',
        'GConfig->GetBool(TEXT("JsonSlate"), TEXT("bAllowPythonExecution")',
        "#if !WITH_JSONSLATE_PYTHON",
        "FPaths::IsUnderDirectory(FullPath, ScriptsDirectory)",
        "MakePythonScriptsPathBootstrap",
        "_jsonslate_scripts",
    ):
        if snippet not in cpp_text:
            errors.append(f"Missing Python safety guard: {snippet}")

    python_references = [
        item for item in descriptor.get("Plugins", []) if item.get("Name") == "PythonScriptPlugin"
    ]
    if python_references != [{"Name": "PythonScriptPlugin", "Enabled": False, "Optional": True}]:
        errors.append("PythonScriptPlugin must remain an optional, disabled plugin reference")

    return errors


def check_public_release_contract(cpp_text: str) -> List[str]:
    """Check shared resources, public API boundaries, and portable release scripts."""
    errors: List[str] = []
    header_text = CONVERTER_HEADER.read_text(encoding="utf-8-sig")
    public_section = header_text.split("private:", 1)[0]
    if "class JSONSLATE_API FJsonToSlateWidgetConverter" not in public_section:
        errors.append("The JSON converter entry point must be exported")
    if "CreateWidgetFromJson" not in public_section or "CreateSButtonFromJson" in public_section:
        errors.append("Expose CreateWidgetFromJson without exposing widget factories")
    if "SetCommonProperties" in header_text or "SetCommonProperties" in cpp_text:
        errors.append("Remove the unused common-property stub")
    if cpp_text.count("MakeShared<FAssetThumbnailPool>") != 1:
        errors.append("Asset thumbnails must share one pool")
    temp_dir = CONTENT_DIR.parent / "Temp"
    if temp_dir.exists() and any(temp_dir.iterdir()):
        errors.append("Experimental Slate-to-JSON code must not ship in the module")

    filter_text = FILTER_PLUGIN.read_text(encoding="utf-8-sig")
    for entry in ("/.cursor/...", "/.vscode/...", "/Source/JsonSlate/Content/Tools/__pycache__/..."):
        if entry not in filter_text:
            errors.append(f"Missing BuildPlugin exclusion: {entry}")

    export_text = ACTOR_EXPORT_SCRIPT.read_text(encoding="utf-8-sig")
    for snippet in ("unreal.Paths.project_saved_dir()", "isinstance(actor, unreal.StaticMeshActor)", "transform.rotation.rotator()"):
        if snippet not in export_text:
            errors.append(f"Actor export is not portable or accurate: {snippet}")

    precommit_text = PRE_COMMIT_INSTALLER.read_text(encoding="utf-8-sig")
    if "Git repository root not found" not in precommit_text or "$relativeScript" not in precommit_text:
        errors.append("Pre-commit installation must support standalone and nested repositories")

    return errors


def main() -> int:
    if not CONVERTER_CPP.exists():
        print(f"[FAIL] Converter source not found: {CONVERTER_CPP}")
        return 1
    if not VALID_DIR.exists() or not INVALID_DIR.exists():
        print(f"[FAIL] Regression dirs not found under: {REGRESSION_DIR}")
        return 1

    cpp_text = CONVERTER_CPP.read_text(encoding="utf-8")
    schema = build_schema(parse_widget_fields(cpp_text))

    cases: List[Tuple[Path, bool]] = []
    cases.extend((p, True) for p in sorted(VALID_DIR.glob("*.json")))
    cases.extend((p, False) for p in sorted(INVALID_DIR.glob("*.json")))

    if not cases:
        print("[FAIL] No regression json files found.")
        return 1

    failed = 0
    for file_path, expect_valid in cases:
        ok, msg = run_case(file_path, expect_valid, schema)
        prefix = "[OK]" if ok else "[FAIL]"
        print(f"{prefix} {msg}")
        if not ok:
            failed += 1

    safety_errors = check_python_safety_contract(cpp_text)
    if safety_errors:
        failed += 1
        for error in safety_errors:
            print(f"[FAIL] Python safety contract: {error}")
    else:
        print("[OK] Python optional dependency and execution guard: PASS")

    release_errors = check_public_release_contract(cpp_text)
    if release_errors:
        failed += 1
        for error in release_errors:
            print(f"[FAIL] Public release contract: {error}")
    else:
        print("[OK] Public API, shared resources, and release scripts: PASS")

    print(f"[INFO] Total: {len(cases) + 2}, Failed: {failed}")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())

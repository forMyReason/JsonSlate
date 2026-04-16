#!/usr/bin/env python3
"""
Run JsonSlate JSON regression checks without third-party dependencies.

Checks:
1) All JSON files in Regression/valid must pass.
2) All JSON files in Regression/invalid must fail.

The validator intentionally mirrors current runtime rules:
- Widget keys and allowed fields are parsed from GetAllowedWidgetFields in
  JsonToSlateWidgetConverter.cpp.
- Slot child widgets follow current slot-branch implementation.
"""

from __future__ import annotations

import json
import re
import sys
from collections import OrderedDict
from dataclasses import dataclass
from pathlib import Path
from typing import Dict, List, Tuple


SCRIPT_DIR = Path(__file__).resolve().parent
CONTENT_DIR = SCRIPT_DIR.parent
REGRESSION_DIR = CONTENT_DIR / "Regression"
VALID_DIR = REGRESSION_DIR / "valid"
INVALID_DIR = REGRESSION_DIR / "invalid"
CONVERTER_CPP = CONTENT_DIR.parent / "Private" / "JsonToSlateWidgetConverter.cpp"

FIELD_SET_PATTERN = re.compile(
    r"static\s+const\s+TSet<FString>\s+(\w+)\s*=\s*\{([^}]*)\};",
    re.S,
)
TEXT_LITERAL_PATTERN = re.compile(r'TEXT\("([^"]+)"\)')
WIDGET_TO_SET_PATTERN = re.compile(
    r'if\s*\(WidgetType\.Equals\(TEXT\("([^"]+)"\)\)\)\s*return\s*&(\w+);'
)


SLOT_META_KEYS = {
    "Padding",
    "AutoWidth",
    "FillWidth",
    "AutoHeight",
    "FillHeight",
    "HAlign",
    "VAlign",
}

# Mirrors current SHorizontalBox/SVerticalBox slot branch list.
SLOT_ALLOWED_WIDGETS = {
    "STextBlock",
    "SButton",
    "SEditableTextBox",
    "SComboBox",
    "SSeparator",
    "SBorder",
    "SHorizontalBox",
    "SVerticalBox",
    "SImage",
    "SAssetThumbnail",
    "SScrollBox",
    "SListView",
    "SBox",
}

TOP_LEVEL_ALLOWED = {"Root", "TabLabel", "InitPyCmd", "InitTabSize", "_Note", "$schema"}


@dataclass
class ValidationResult:
    ok: bool
    errors: List[str]


def parse_widget_fields(cpp_text: str) -> "OrderedDict[str, List[str]]":
    set_fields: Dict[str, List[str]] = {}
    for set_name, body in FIELD_SET_PATTERN.findall(cpp_text):
        set_fields[set_name] = TEXT_LITERAL_PATTERN.findall(body)

    ordered: "OrderedDict[str, List[str]]" = OrderedDict()
    for widget, set_name in WIDGET_TO_SET_PATTERN.findall(cpp_text):
        fields = set_fields.get(set_name)
        if fields:
            ordered[widget] = fields
    if not ordered:
        raise RuntimeError("Failed to parse widget fields from converter source.")
    return ordered


def choose_widget_key(obj: Dict, widget_order: List[str]) -> str | None:
    for w in widget_order:
        if w in obj:
            return w
    return None


def validate_slot_item(
    item: object,
    widget_order: List[str],
    widget_fields: Dict[str, List[str]],
    errors: List[str],
    path: str,
) -> None:
    if not isinstance(item, dict):
        errors.append(f"{path}: slot item must be object")
        return

    widget_keys = [k for k in item.keys() if k in SLOT_ALLOWED_WIDGETS]
    unknown_keys = [k for k in item.keys() if k not in SLOT_META_KEYS and k not in SLOT_ALLOWED_WIDGETS]
    for k in unknown_keys:
        errors.append(f"{path}: unknown slot key '{k}'")

    if len(widget_keys) == 0:
        errors.append(f"{path}: slot item must contain one widget key")
        return
    if len(widget_keys) > 1:
        errors.append(f"{path}: slot item has multiple widget keys: {widget_keys}")

    widget = widget_keys[0]
    body = item.get(widget)
    validate_widget_body(widget, body, widget_order, widget_fields, errors, f"{path}.{widget}")


def validate_widget_wrapper(
    wrapper: object,
    widget_order: List[str],
    widget_fields: Dict[str, List[str]],
    errors: List[str],
    path: str,
) -> None:
    if not isinstance(wrapper, dict):
        errors.append(f"{path}: widget wrapper must be object")
        return

    widget_keys = [k for k in wrapper.keys() if k in widget_fields]
    if len(widget_keys) == 0:
        errors.append(f"{path}: unsupported widget keys: {list(wrapper.keys())}")
        return
    if len(widget_keys) > 1:
        errors.append(f"{path}: ambiguous wrapper (multiple widget keys): {widget_keys}")

    chosen = choose_widget_key(wrapper, widget_order)
    if chosen is None:
        errors.append(f"{path}: no recognizable widget in wrapper")
        return
    validate_widget_body(chosen, wrapper.get(chosen), widget_order, widget_fields, errors, f"{path}.{chosen}")


def validate_widget_body(
    widget: str,
    body: object,
    widget_order: List[str],
    widget_fields: Dict[str, List[str]],
    errors: List[str],
    path: str,
) -> None:
    if not isinstance(body, dict):
        errors.append(f"{path}: widget body must be object")
        return

    allowed_fields = set(widget_fields[widget])
    for key in body.keys():
        if key not in allowed_fields:
            errors.append(f"{path}: unknown field '{key}' for {widget}")

    if "Child" in body:
        validate_widget_wrapper(body["Child"], widget_order, widget_fields, errors, f"{path}.Child")

    if "Slots" in body:
        slots = body["Slots"]
        if not isinstance(slots, list):
            errors.append(f"{path}.Slots: must be array")
        else:
            for i, slot in enumerate(slots):
                validate_slot_item(slot, widget_order, widget_fields, errors, f"{path}.Slots[{i}]")

    if widget == "SCheckBox" and "Content" in body:
        content = body["Content"]
        if not isinstance(content, list):
            errors.append(f"{path}.Content: must be array")
        else:
            for i, item in enumerate(content):
                if not isinstance(item, dict):
                    errors.append(f"{path}.Content[{i}]: must be object")
                    continue
                keys = list(item.keys())
                if keys != ["STextBlock"] and sorted(keys) != ["STextBlock"]:
                    errors.append(f"{path}.Content[{i}]: only STextBlock is supported in current runtime")
                if "STextBlock" in item:
                    validate_widget_body(
                        "STextBlock", item["STextBlock"], widget_order, widget_fields, errors, f"{path}.Content[{i}].STextBlock"
                    )


def validate_document(doc: object, widget_order: List[str], widget_fields: Dict[str, List[str]]) -> ValidationResult:
    errors: List[str] = []
    if not isinstance(doc, dict):
        return ValidationResult(False, ["root json must be object"])

    for key in doc.keys():
        if key not in TOP_LEVEL_ALLOWED:
            errors.append(f"top-level: unknown key '{key}'")

    if "Root" not in doc:
        errors.append("top-level: missing required key 'Root'")
    else:
        validate_widget_wrapper(doc["Root"], widget_order, widget_fields, errors, "Root")

    return ValidationResult(ok=len(errors) == 0, errors=errors)


def run_case(file_path: Path, expect_valid: bool, widget_order: List[str], widget_fields: Dict[str, List[str]]) -> Tuple[bool, str]:
    try:
        data = json.loads(file_path.read_text(encoding="utf-8"))
    except Exception as exc:
        is_ok = not expect_valid
        msg = f"{file_path.name}: parse error ({exc})"
        return is_ok, msg

    result = validate_document(data, widget_order, widget_fields)
    if expect_valid and result.ok:
        return True, f"{file_path.name}: PASS"
    if (not expect_valid) and (not result.ok):
        return True, f"{file_path.name}: PASS (expected failure)"

    detail = "; ".join(result.errors) if result.errors else "unexpected success"
    return False, f"{file_path.name}: FAIL -> {detail}"


def main() -> int:
    if not CONVERTER_CPP.exists():
        print(f"[FAIL] Converter source not found: {CONVERTER_CPP}")
        return 1
    if not VALID_DIR.exists() or not INVALID_DIR.exists():
        print(f"[FAIL] Regression dirs not found under: {REGRESSION_DIR}")
        return 1

    cpp_text = CONVERTER_CPP.read_text(encoding="utf-8")
    widget_fields = parse_widget_fields(cpp_text)
    widget_order = list(widget_fields.keys())

    cases: List[Tuple[Path, bool]] = []
    cases.extend((p, True) for p in sorted(VALID_DIR.glob("*.json")))
    cases.extend((p, False) for p in sorted(INVALID_DIR.glob("*.json")))

    if not cases:
        print("[FAIL] No regression json files found.")
        return 1

    failed = 0
    for file_path, expect_valid in cases:
        ok, msg = run_case(file_path, expect_valid, widget_order, widget_fields)
        prefix = "[OK]" if ok else "[FAIL]"
        print(f"{prefix} {msg}")
        if not ok:
            failed += 1

    print(f"[INFO] Total: {len(cases)}, Failed: {failed}")
    return 1 if failed else 0


if __name__ == "__main__":
    raise SystemExit(main())

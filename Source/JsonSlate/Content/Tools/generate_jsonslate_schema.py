#!/usr/bin/env python3
"""
Auto-generate JsonSlate.schema.json from JsonToSlateWidgetConverter.cpp.

Usage (from repo root):
  python JsonSlate/Source/JsonSlate/Content/Tools/generate_jsonslate_schema.py
  python JsonSlate/Source/JsonSlate/Content/Tools/generate_jsonslate_schema.py --check
"""

from __future__ import annotations

import argparse
import json
import re
from collections import OrderedDict
from pathlib import Path
from typing import Dict, List, Tuple


SCRIPT_DIR = Path(__file__).resolve().parent
DEFAULT_CONVERTER = SCRIPT_DIR.parents[1] / "Private" / "JsonToSlateWidgetConverter.cpp"
DEFAULT_OUTPUT = SCRIPT_DIR.parent / "JsonSlate.schema.json"


FIELD_SET_PATTERN = re.compile(
    r"static\s+const\s+TSet<FString>\s+(\w+)\s*=\s*\{([^}]*)\};",
    re.S,
)
TEXT_LITERAL_PATTERN = re.compile(r'TEXT\("([^"]+)"\)')
WIDGET_TO_SET_PATTERN = re.compile(
    r'if\s*\(WidgetType\.Equals\(TEXT\("([^"]+)"\)\)\)\s*return\s*&(\w+);'
)


ALIGN_ENUM_H = ["Left", "Center", "Right", "Fill"]
ALIGN_ENUM_V = ["Top", "Center", "Bottom", "Fill"]


def widget_skeleton(widget: str) -> Dict | None:
    skeletons: Dict[str, Dict] = {
        "SButton": {
            "Text": "按钮",
            "FontSize": 14,
            "FontStyle": "Automation.ReportHeader",
            "FontColor": [0.95, 0.95, 0.95, 1.0],
            "HAlign": "Center",
            "VAlign": "Center",
            "ButtonColor": [0.2, 0.52, 0.34, 1.0],
            "Padding": [12, 8],
            "OnClick": "button_click_sample.py",
        },
        "STextBlock": {
            "Text": "文本",
            "FontSize": 12,
            "FontColor": [0.9, 0.9, 0.9, 1.0],
            "HAlign": "Left",
            "VAlign": "Center",
        },
        "SEditableTextBox": {
            "Text": "",
            "HintText": "请输入",
            "IsReadOnly": False,
            "WidthOverride": 200,
            "HeightOverride": 28,
        },
        "SComboBox": {
            "Items": ["选项A", "选项B"],
            "SelectedIndex": 0,
            "WidthOverride": 220,
            "HeightOverride": 28,
        },
        "SSeparator": {
            "Orientation": "Horizontal",
            "Thickness": 1,
            "Color": [0.5, 0.5, 0.5, 1.0],
            "Padding": [0, 6],
        },
        "SBox": {
            "WidthOverride": 260,
            "HeightOverride": 80,
            "Padding": 8,
            "HAlign": "Fill",
            "VAlign": "Fill",
            "Child": {
                "STextBlock": {
                    "Text": "SBox.Child",
                    "FontSize": 12,
                }
            },
        },
        "SHorizontalBox": {
            "Slots": [
                {
                    "AutoWidth": True,
                    "SButton": {
                        "Text": "左侧"
                    },
                },
                {
                    "FillWidth": 1,
                    "STextBlock": {
                        "Text": "右侧内容"
                    },
                },
            ]
        },
        "SVerticalBox": {
            "Slots": [
                {
                    "AutoHeight": True,
                    "STextBlock": {
                        "Text": "第一行"
                    },
                },
                {
                    "AutoHeight": True,
                    "SButton": {
                        "Text": "第二行按钮"
                    },
                },
            ]
        },
        "SImage": {
            "Texture": "/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture",
            "DesiredSize": [64, 64],
            "Tint": [1.0, 1.0, 1.0, 1.0],
        },
        "SAssetThumbnail": {
            "ObjectPath": "/Game/YourAsset.YourAsset",
            "Width": 200,
            "Height": 112,
        },
        "SScrollBox": {
            "Orientation": "Vertical",
            "Child": {
                "SVerticalBox": {
                    "Slots": [
                        {
                            "AutoHeight": True,
                            "STextBlock": {
                                "Text": "Scroll item 1"
                            },
                        }
                    ]
                }
            },
        },
        "SListView": {
            "Items": ["Item A", "Item B", "Item C"],
            "ItemHeight": 22,
        },
        "SCheckBox": {
            "Padding": 4,
            "Content": [
                {
                    "STextBlock": {
                        "Text": "启用选项"
                    }
                }
            ],
        },
        # 按用户要求：SBorder 暂不提供模板，避免误导固定结构
    }
    return skeletons.get(widget)


def parse_widget_fields(cpp_text: str) -> "OrderedDict[str, List[str]]":
    set_fields: Dict[str, List[str]] = {}
    for set_name, body in FIELD_SET_PATTERN.findall(cpp_text):
        fields = TEXT_LITERAL_PATTERN.findall(body)
        set_fields[set_name] = fields

    ordered_widgets: "OrderedDict[str, List[str]]" = OrderedDict()
    for widget, set_name in WIDGET_TO_SET_PATTERN.findall(cpp_text):
        fields = set_fields.get(set_name)
        if not fields:
            continue
        ordered_widgets[widget] = fields
    if not ordered_widgets:
        raise RuntimeError("Failed to parse widget/field mapping from converter source.")
    return ordered_widgets


def ref(name: str) -> Dict[str, str]:
    return {"$ref": f"#/$defs/{name}"}


def field_schema(widget: str, field: str) -> Dict:
    if field in {"Text", "HintText", "FontStyle", "OnClick", "Texture", "Image", "ObjectPath", "SoftObjectPath"}:
        return {"type": "string"}

    if field in {
        "FontSize",
        "WidthOverride",
        "HeightOverride",
        "MinDesiredWidth",
        "MinDesiredHeight",
        "SelectedIndex",
        "Thickness",
        "ItemHeight",
        "Width",
        "Height",
    }:
        return {"type": "number"}

    if field in {"IsReadOnly"}:
        return {"type": "boolean"}

    if field in {"Color", "FontColor", "ButtonColor", "Tint", "ColorAndOpacity"}:
        return ref("number3or4")

    if field in {"DesiredSize", "ImageSize"}:
        return ref("number2")

    if field == "Padding":
        if widget in {"SBorder", "SCheckBox"}:
            return {"type": "number"}
        if widget == "SBox":
            return {"oneOf": [{"type": "number"}, ref("paddingArray")]}
        return ref("number2")

    if field == "HAlign":
        return {"type": "string", "enum": ALIGN_ENUM_H}

    if field == "VAlign":
        return {"type": "string", "enum": ALIGN_ENUM_V}

    if field == "Orientation":
        return {"type": "string", "enum": ["Horizontal", "Vertical"]}

    if field == "Items":
        return {"type": "array", "items": {"type": ["string", "number"]}}

    if field == "Child":
        return ref("widgetWrapper")

    if field == "Slots":
        slot_def = "horizontalSlotItem" if widget == "SHorizontalBox" else "verticalSlotItem"
        return {"type": "array", "items": ref(slot_def)}

    if field == "Content":
        if widget == "SCheckBox":
            return {
                "type": "array",
                "items": {
                    "type": "object",
                    "additionalProperties": False,
                    "properties": {"STextBlock": ref("STextBlock")},
                    "required": ["STextBlock"],
                },
            }
        return {"type": "array", "items": ref("widgetWrapper")}

    # Fallback: avoid blocking unknown future scalar/object usages too hard.
    return {"anyOf": [{"type": "string"}, {"type": "number"}, {"type": "boolean"}, {"type": "array"}, {"type": "object"}]}


def exactly_one_required(keys: List[str]) -> Dict:
    """Require exactly one key even when another widget payload is invalid."""
    return {
        "oneOf": [
            {
                "required": [key],
                "not": {"anyOf": [{"required": [other]} for other in keys if other != key]},
            }
            for key in keys
        ]
    }


def build_widget_wrapper(widgets: List[str]) -> Dict:
    properties = OrderedDict((w, ref(w)) for w in widgets)
    schema: Dict = {
        "type": "object",
        "additionalProperties": False,
        "properties": properties,
        "allOf": [ref("exactlyOneWidget")],
    }

    snippets = []
    for widget in widgets:
        skeleton = widget_skeleton(widget)
        if not skeleton:
            continue
        snippets.append(
            {
                "label": f"{widget} skeleton",
                "description": f"Insert {widget} template",
                "body": {widget: skeleton},
            }
        )
    if snippets:
        schema["defaultSnippets"] = snippets

    return schema


def build_slot_item(widgets: List[str], orientation: str) -> Dict:
    properties = OrderedDict()
    properties["Padding"] = ref("number2")
    if orientation == "Horizontal":
        properties["AutoWidth"] = {"type": "boolean"}
        properties["FillWidth"] = {"oneOf": [{"type": "number"}, {"type": "boolean"}]}
    else:
        properties["AutoHeight"] = {"type": "boolean"}
        properties["FillHeight"] = {"oneOf": [{"type": "number"}, {"type": "boolean"}]}
    properties["HAlign"] = {"type": "string", "enum": ALIGN_ENUM_H}
    properties["VAlign"] = {"type": "string", "enum": ALIGN_ENUM_V}
    for w in widgets:
        properties[w] = ref(w)

    schema: Dict = {
        "type": "object",
        "additionalProperties": False,
        "properties": properties,
        "allOf": [ref("exactlyOneWidget")],
    }

    # Slot 内不提供“整段 Slot 模板”，只提供控件键对应的最小骨架
    snippets = []
    for widget in widgets:
        skeleton = widget_skeleton(widget)
        if not skeleton:
            continue
        snippets.append(
            {
                "label": f"{widget} in slot",
                "description": f"Insert {widget} payload inside slot item",
                "body": {widget: skeleton},
            }
        )
    if snippets:
        schema["defaultSnippets"] = snippets

    return schema


def build_widget_definitions(widget_fields: "OrderedDict[str, List[str]]") -> Dict[str, Dict]:
    defs: Dict[str, Dict] = {}
    for widget, fields in widget_fields.items():
        properties = OrderedDict((f, field_schema(widget, f)) for f in fields)
        node: Dict = {
            "type": "object",
            "additionalProperties": False,
            "properties": properties,
        }

        if widget in {"SBox", "SScrollBox", "SHorizontalBox", "SVerticalBox"}:
            required = {
                "SBox": ["Child"],
                "SScrollBox": ["Child"],
                "SHorizontalBox": ["Slots"],
                "SVerticalBox": ["Slots"],
            }[widget]
            node["required"] = required

        if widget == "SImage":
            node["anyOf"] = [{"required": ["Texture"]}, {"required": ["Image"]}]
        if widget == "SAssetThumbnail":
            node["anyOf"] = [{"required": ["ObjectPath"]}, {"required": ["SoftObjectPath"]}]

        # 在 "SButton": <这里> 的值位置也可出现模板候选
        skeleton = widget_skeleton(widget)
        if skeleton:
            node["defaultSnippets"] = [
                {
                    "label": f"{widget} payload",
                    "description": f"Insert {widget} object fields",
                    "body": skeleton,
                }
            ]

        defs[widget] = node
    return defs


def build_schema(widget_fields: "OrderedDict[str, List[str]]") -> Dict:
    widgets = list(widget_fields.keys())
    defs = OrderedDict()

    defs["templateDocument"] = {
        "type": "object",
        "additionalProperties": False,
        "properties": {
            "$schema": {"type": "string"},
            "TabLabel": {"type": "string"},
            "InitPyCmd": {"type": "string"},
            "InitTabSize": ref("number2"),
            "_Note": {"type": "array", "items": {"type": "string"}},
            "Root": ref("widgetWrapper"),
        },
        "required": ["Root"],
    }

    defs["exactlyOneWidget"] = exactly_one_required(widgets)
    defs["widgetWrapper"] = build_widget_wrapper(widgets)
    defs["number2"] = {"type": "array", "items": {"type": "number"}, "minItems": 2, "maxItems": 2}
    defs["number3or4"] = {"type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 4}
    defs["paddingArray"] = {"type": "array", "items": {"type": "number"}, "minItems": 2, "maxItems": 4}
    defs["horizontalSlotItem"] = build_slot_item(widgets, "Horizontal")
    defs["verticalSlotItem"] = build_slot_item(widgets, "Vertical")

    for widget, node in build_widget_definitions(widget_fields).items():
        defs[widget] = node

    return {
        "$schema": "https://json-schema.org/draft/2020-12/schema",
        "$id": "https://jsonslate.local/schema/JsonSlate.schema.json",
        "title": "JsonSlate UI Schema",
        "description": "Auto-generated schema for JsonSlate widget JSON files.",
        **ref("templateDocument"),
        "$defs": defs,
    }


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Generate JsonSlate.schema.json from converter source.")
    parser.add_argument("--converter", type=Path, default=DEFAULT_CONVERTER, help="Path to JsonToSlateWidgetConverter.cpp")
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT, help="Output JsonSlate.schema.json path")
    parser.add_argument("--check", action="store_true", help="Do not write file; only validate that output is up to date")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    converter_path = args.converter.resolve()
    output_path = args.output.resolve()

    if not converter_path.exists():
        raise FileNotFoundError(f"Converter source not found: {converter_path}")

    cpp_text = converter_path.read_text(encoding="utf-8")
    widget_fields = parse_widget_fields(cpp_text)
    schema = build_schema(widget_fields)
    rendered = json.dumps(schema, ensure_ascii=False, indent=2) + "\n"

    if args.check:
        if not output_path.exists():
            print(f"[FAIL] Schema not found: {output_path}")
            return 1
        current = output_path.read_text(encoding="utf-8")
        if current != rendered:
            print(f"[FAIL] Schema out of date: {output_path}")
            return 1
        print(f"[OK] Schema is up to date: {output_path}")
        return 0

    output_path.parent.mkdir(parents=True, exist_ok=True)
    output_path.write_text(rendered, encoding="utf-8")
    print(f"[OK] Wrote schema: {output_path}")
    print(f"[INFO] Widgets: {', '.join(widget_fields.keys())}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

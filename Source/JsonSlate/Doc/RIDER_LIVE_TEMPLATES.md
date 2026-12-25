# Rider Live Templates（JsonSlate）

本文用于 Rider 用户：在 Schema 的 `defaultSnippets` 覆盖不足或不便触发时（例如部分控件在生成器里未提供骨架），可用 Live Templates 实现“输入缩写 -> Tab 展开骨架”。当前仓库为 **14** 个顶层控件各提供一条模板，与 C++ 关键字一致。

## 适用范围

- 文件类型：`JSON`
- 目录建议：`Source/JsonSlate/Content/**/*.json`（插件 Git 根相对路径；monorepo 嵌入时前加 `JsonSlate/`）

> 说明：Live Template 与 C++ 中 `GetAllowedWidgetFields` 支持的顶层控件关键字**一一对应**（共 14 条）。展开后请按实际场景修改字段；`Slots` / `Child` 嵌套结构仅作示例。

---

## 一键安装（推荐）

本仓库已提供可直接导入 Rider 的模板文件与安装脚本：

- 模板源文件：`../Content/Tools/JsonSlate.LiveTemplates.xml`
- 安装脚本：`../Content/Tools/install_rider_live_templates.ps1`

在含 `JsonSlate.uplugin` 的 Git 仓库根执行：

- 安装到脚本检测到的 Rider 版本目录（通常为本机已安装的 Rider）：
  - `powershell -ExecutionPolicy Bypass -File Source/JsonSlate/Content/Tools/install_rider_live_templates.ps1`
- 安装到所有 Rider 版本目录：
  - `powershell -ExecutionPolicy Bypass -File Source/JsonSlate/Content/Tools/install_rider_live_templates.ps1 -AllVersions`
- 覆盖已安装模板：
  - `powershell -ExecutionPolicy Bypass -File Source/JsonSlate/Content/Tools/install_rider_live_templates.ps1 -Force`

安装后请重启 Rider（或执行 `File -> Invalidate Caches / Restart`）。

安装成功后，在 `Settings` → `Editor` → `Live Templates` 中应出现 **JsonSlate** 分组（含 14 条模板）。

---

## 在 Rider 里创建模板（一次性）

1. 打开 `Settings`  
2. 进入 `Editor` -> `Live Templates`  
3. 点击 `+`，新建 `Template Group`（例如 `JsonSlate`）  
4. 在该 Group 里逐条新增模板（下方给出缩写和内容）  
5. `Applicable in` 选择 `JSON`  
6. `Expand with` 建议选择 `Tab`  

---

## 模板清单

## 1) SButton

- Abbreviation: `jsbtn`
- Description: `JsonSlate SButton skeleton`

```json
"SButton": {
  "Text": "按钮",
  "FontSize": 14,
  "FontStyle": "Automation.ReportHeader",
  "FontColor": [0.95, 0.95, 0.95, 1.0],
  "HAlign": "Center",
  "VAlign": "Center",
  "ButtonColor": [0.2, 0.52, 0.34, 1.0],
  "Padding": [12, 8],
  "OnClick": "button_click_sample.py"
}$END$
```

## 2) STextBlock

- Abbreviation: `jstxt`
- Description: `JsonSlate STextBlock skeleton`

```json
"STextBlock": {
  "Text": "文本",
  "FontSize": 12,
  "FontColor": [0.9, 0.9, 0.9, 1.0],
  "HAlign": "Left",
  "VAlign": "Center"
}$END$
```

## 3) SEditableTextBox

- Abbreviation: `jsedit`
- Description: `JsonSlate SEditableTextBox skeleton`

```json
"SEditableTextBox": {
  "Text": "",
  "HintText": "请输入",
  "IsReadOnly": false,
  "WidthOverride": 200,
  "HeightOverride": 28
}$END$
```

## 4) SComboBox

- Abbreviation: `jscmb`
- Description: `JsonSlate SComboBox skeleton`

```json
"SComboBox": {
  "Items": ["选项A", "选项B"],
  "SelectedIndex": 0,
  "WidthOverride": 220,
  "HeightOverride": 28
}$END$
```

## 5) SBox

- Abbreviation: `jsbox`
- Description: `JsonSlate SBox skeleton`

```json
"SBox": {
  "WidthOverride": 260,
  "HeightOverride": 80,
  "Padding": 8,
  "HAlign": "Fill",
  "VAlign": "Fill",
  "Child": {
    "STextBlock": {
      "Text": "SBox.Child",
      "FontSize": 12
    }
  }
}$END$
```

## 6) SHorizontalBox

- Abbreviation: `jshb`
- Description: `JsonSlate SHorizontalBox skeleton`

```json
"SHorizontalBox": {
  "Slots": [
    {
      "AutoWidth": true,
      "SButton": {
        "Text": "左侧"
      }
    },
    {
      "FillWidth": 1,
      "STextBlock": {
        "Text": "右侧内容"
      }
    }
  ]
}$END$
```

## 7) SVerticalBox

- Abbreviation: `jsvb`
- Description: `JsonSlate SVerticalBox skeleton`

```json
"SVerticalBox": {
  "Slots": [
    {
      "AutoHeight": true,
      "STextBlock": {
        "Text": "第一行"
      }
    },
    {
      "AutoHeight": true,
      "SButton": {
        "Text": "第二行按钮"
      }
    }
  ]
}$END$
```

## 8) SImage

- Abbreviation: `jsimg`
- Description: `JsonSlate SImage skeleton`

```json
"SImage": {
  "Texture": "/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture",
  "DesiredSize": [64, 64],
  "Tint": [1.0, 1.0, 1.0, 1.0]
}$END$
```

## 9) SScrollBox

- Abbreviation: `jsscroll`
- Description: `JsonSlate SScrollBox skeleton`

```json
"SScrollBox": {
  "Orientation": "Vertical",
  "Child": {
    "SVerticalBox": {
      "Slots": [
        {
          "AutoHeight": true,
          "STextBlock": {
            "Text": "Scroll item 1"
          }
        }
      ]
    }
  }
}$END$
```

## 10) SAssetThumbnail

- Abbreviation: `jsath`
- Description: `JsonSlate SAssetThumbnail skeleton (editor targets)`

```json
"SAssetThumbnail": {
  "ObjectPath": "/Engine/EditorResources/S_Actor.S_Actor",
  "Width": 120,
  "Height": 120
}$END$
```

## 11) SBorder

- Abbreviation: `jsbrd`
- Description: `JsonSlate SBorder skeleton`

```json
"SBorder": {
  "Color": [0.12, 0.13, 0.15, 1.0],
  "Padding": 8,
  "Child": {
    "STextBlock": {
      "Text": "SBorder.Child",
      "FontSize": 12
    }
  }
}$END$
```

## 12) SCheckBox

- Abbreviation: `jscheck`
- Description: `JsonSlate SCheckBox skeleton`

```json
"SCheckBox": {
  "Padding": 2,
  "Content": [
    {
      "STextBlock": {
        "Text": "选项",
        "FontSize": 12
      }
    }
  ]
}$END$
```

## 13) SListView

- Abbreviation: `jslist`
- Description: `JsonSlate SListView skeleton`

```json
"SListView": {
  "Items": ["A", "B", "C"],
  "ItemHeight": 24
}$END$
```

## 14) SSeparator

- Abbreviation: `jssep`
- Description: `JsonSlate SSeparator skeleton`

```json
"SSeparator": {
  "Orientation": "Horizontal",
  "Thickness": 1.0,
  "Color": [0.4, 0.4, 0.45, 1.0],
  "Padding": [0, 4]
}$END$
```

---

## 使用建议

- 在对象位置输入缩写（如 `jsbtn`）后按 `Tab` 展开。
- 展开后先改 `Text / OnClick / Padding` 等关键参数。
- 结构组合时优先参考：
  - `../Content/Dev/Template.json`
  - `../Content/Dev/*.json`

---

## 和 Schema 的关系

- Schema 负责：字段提示、类型校验、拼写报错
- Rider Live Templates 负责：快速插入骨架

两者配合，效果最接近 VSCode 的“提示 + 模板”体验。

# 通过 JSON 生成 Slate UI — 使用说明

本文档描述 **JsonSlate** 插件中 `FJsonToSlateWidgetConverter` 与 `FJsonSlateModule::GenerateSlateFromJsonFile` 的行为：如何用 JSON 描述界面、运行时如何加载、**Python 如何作为当前唯一的脚本触发层**，以及实践注意点。

**版本基线**：本文与当前回归套件以 **UE 5.4** 为开发验证版本。

**路径约定**：下文以 `…/Plugins/L_UnrealPlugins/JsonSlate/Source/JsonSlate/` 为准（随工程插件挂载路径可能略有不同）。插件目录名须与 `IPluginManager::FindPlugin("JsonSlate")` 一致。模块入口类为 **`FJsonSlateModule`**（见 `Public/JsonSlate.h`）。**默认 `JsonFilePath`** 在头文件中为 `FolderPath + "PythonBridgeDemo.json"`，即 **`Content/PythonBridgeDemo.json`**（`FolderPath` 指向本模块 `Content/` 目录）。

### 编辑器入口

在关卡编辑器中打开 JsonSlate 的 Nomad 标签页（标题 **JsonSlate**）：

| 位置 | 说明 |
|------|------|
| **窗口** 菜单 | `LevelEditor.MainMenu.Window` → **WindowLayout** 分组中的 **JsonSlate** 菜单项（Windows 上比「帮助」菜单更稳定可见）。 |
| **主工具栏** | `LevelEditor.LevelEditorToolBar.PlayToolBar` → 段 **`JsonSlateTools`** 中的工具栏按钮。 |

二者均绑定同一命令 `FJsonSlateCommands::Get().JsonSlatePluginAction`，用于 `TryInvokeTab` / 首次打开 Tab。

---

## 1. 整体流程与执行顺序

### 1.1 从打开标签页到显示 UI

1. **入口**：通过上述菜单或工具栏打开 Nomad 标签页 → `OnSpawnPluginTab` → `GenerateSlateFromJsonFile`。
2. **读文件**：从 `FJsonSlateModule::JsonFilePath` 读取 JSON 文本（默认见 `JsonSlate.h`：`Content/PythonBridgeDemo.json`；可按需改为 `Content/` 下其它 JSON 或 `Source/JsonSlate/Example/MiniExample.json` 等）。
3. **反序列化**：`FJsonSerializer::Deserialize` → 根对象 `FJsonObject`。
4. **构建界面**：若存在 `Root`，取其对象，调用 `CreateWidgetFromJson(Root)` 递归生成 `SWidget` 树。
5. **InitPyCmd（可选）**：若根 JSON 含 `InitPyCmd`，在**界面已成功生成后**调用 `ExecPythonSpecification`（规则见 §3）。
6. **Tab 标题**：若存在 `TabLabel`，由 `InitWidgetProperty` 设置 Dock Tab 标题。
7. **热重载**：`DirectoryWatcher` 监听 **`FPaths::GetPath(JsonFilePath)`**（即 JSON 文件**所在目录**，不是整个插件根目录）。当**当前加载的 JSON 文件名**与磁盘上被修改的文件一致时，下一帧刷新 Tab 内容，并再次执行步骤 4–6（含 `InitPyCmd`、`TabLabel`）。默认指向 `Content/PythonBridgeDemo.json` 时，监视的是 **`Content/`**；若将 `JsonFilePath` 改为 `Source/JsonSlate/Example/MiniExample.json`，监视目录会变为 **`Source/JsonSlate/Example/`**。

```
读 JsonFilePath → Deserialize
       → 有 Root? → CreateWidgetFromJson(Root) → Slate 树
       → InitPyCmd? → ExecPythonSpecification
       → TabLabel → SetLabel
```

### 1.2 与 Python 无关时

仅描述 `Root` 下控件树、**不写** `InitPyCmd`、且所有 `SButton` **不写** `OnClick` 时，**不需要**执行任何 Python，也**不要求**编辑器启用 Python 插件——界面仍可由 JSON 单独驱动。

### 1.3 JSON Schema 与 IDE 提示

为提升 JSON 编写效率，建议在 `Content/**/*.json` 中保留 `$schema` 字段，例如：

```json
{
  "$schema": "../JsonSlate.schema.json"
}
```

说明：

- Schema 文件：`Source/JsonSlate/Content/JsonSlate.schema.json`
- 生成脚本：`Source/JsonSlate/Content/Tools/generate_jsonslate_schema.py`
- 维护说明：`Source/JsonSlate/Doc/SCHEMA_MAINTENANCE.md`

IDE 体验差异：

- **VSCode / Cursor**：字段补全 + 类型校验 + `defaultSnippets` 模板骨架
- **Rider**：字段补全 + 类型校验；模板骨架建议使用 Live Templates（见 `Source/JsonSlate/Doc/RIDER_LIVE_TEMPLATES.md`）

---

## 2. Python 触发机制（当前实现）

**当前版本中，所有「脚本类」交互均通过 `ExecPythonSpecification` 走 Python**：无其它内置触发类型（如 Exec 命令、打开资产等）。

实现位置：`Private/JsonToSlateWidgetConverter.cpp` 中 `ExecPythonSpecification`。

### 2.1 调用入口（两处）

| 来源 | JSON 字段 | 触发时机 |
|------|-----------|----------|
| 根对象 | `InitPyCmd` | 每次成功生成 Root 界面之后（打开 Tab 或 JSON 热重载后各一次）。 |
| `SButton` | `OnClick` | 用户点击该按钮时（需字段存在且非空字符串）。 |

两处**共用同一套解析规则**，见下节。

### 2.2 `ExecPythonSpecification` 规则

1. 对字符串 **Trim**；若为空，**不执行**并返回失败。
2. 若 **Python 脚本插件不可用**（`FPythonScriptPlugin::Get()` 为空），记录错误日志，**不执行**。
3. **若以 `.py` 结尾**（大小写按实现中 `ToLower` 后判断）：  
   - 将字符串视为**相对于 `PythonScripts/` 目录的文件名**（如 `init_sample.py`）。  
   - 完整路径 = `GetPythonScriptsDirectory()` + 该文件名；文件须存在且可读，读入全文后作为 **Python 源码**执行。  
   - 找不到或读失败会打日志。
4. **若不满足 3**：将**整段字符串**当作 **Python 源码**直接执行（适合 `print(...)` 或单行语句）。

### 2.3 `PythonScripts` 目录如何解析

- 优先：`IPluginManager::FindPlugin("JsonSlate")` → `插件根/Source/JsonSlate/PythonScripts/`（与 `GetPythonScriptsDirectory()` 一致）。
- 失败时：回退为 `…/Plugins/L_UnrealPlugins/JsonSlate/Source/JsonSlate/PythonScripts/`（见 `JsonToSlateWidgetConverter.cpp`）。

### 2.4 按钮 `OnClick` 的局限（刻意保持简单）

- **仅** `SButton` 支持 `OnClick`；未配置时按钮**无点击回调**（仍可显示、可被点到，无逻辑）。
- `OnClick`**只**调用 `ExecPythonSpecification`，**不会**调用 C++ 其它 API、不会执行控制台命令。
- 需要复杂逻辑时：把逻辑放在 `PythonScripts/` 下的 `.py` 模块中，`OnClick` 写 `import` + 调用或 `exec(open(...))` 等（仍属 Python）。

### 2.5 依赖与排查

- **编辑器需启用 Python 插件**，否则 `InitPyCmd` / `OnClick` 均无法执行。
- 失败时查看 **Output Log** 中带 `JsonSlate` / 实现中日志前缀的 `UE_LOG`。
- `.py` 文件须放在上述 **`PythonScripts`** 目录下，且路径与 JSON 中文件名一致。

---

## 3. 关键字总表（控件与顶层）

### 3.1 顶层 JSON（与 `GenerateSlateFromJsonFile`）

| 关键字 | 类型 | 说明 |
| ------ | ---- | ---- |
| `Root` | Object | **必填**（否则见 §4 错误面板）。唯一根控件对象，见 §3.2。 |
| `TabLabel` | String | 可选。Dock Tab 标题。 |
| `InitPyCmd` | String | 可选。生成 Widget 后执行 Python，规则见 §2。 |
| `InitTabSize` | Array | 预留；当前未应用。 |

### 3.2 根控件键（`Root` 内仅择一，`CreateWidgetFromJson` **匹配顺序**）

同一对象上若误写多个控件键，**以表中自上而下最先命中者为准**（与代码 `if` 链一致）。

| 顺序 | 关键字 | 说明 |
| --- | ------ | ---- |
| 1 | `SCheckBox` | 见 §3.6。 |
| 2 | `STextBlock` | 见 §3.4。 |
| 3 | `SButton` | 见 §3.5（含 `OnClick`）。 |
| 4 | `SEditableTextBox` | 见 §3.7。 |
| 5 | `SComboBox` | 见 §3.8（静态 Items）。 |
| 6 | `SSeparator` | 见 §3.9。 |
| 7 | `SBorder` | 见 §3.10。 |
| 8 | `SBox` | 见 §3.11。 |
| 9 | `SHorizontalBox` | 见 §3.3。 |
| 10 | `SVerticalBox` | 见 §3.3。 |
| 11 | `SImage` | 见 §3.12。 |
| 12 | `SAssetThumbnail` | 见 §3.13（**仅编辑器 `WITH_EDITOR`**）。 |
| 13 | `SScrollBox` | 见 §3.14。 |
| 14 | `SListView` | 见 §3.15。 |

### 3.3 `SHorizontalBox` / `SVerticalBox` 槽位

| 关键字 | 类型 | 说明 |
| ------ | ---- | ---- |
| `Slots` | Array | **必填**。 |
| `Padding` | `[左右, 上下]` | 可选。 |
| `AutoWidth` | Bool | 仅横向盒；`true` 为按内容宽度。 |
| `FillWidth` | Number 或 Bool | 仅横向盒；数字为权重；`true` 等价 `1`。 |
| `AutoHeight` | Bool | 仅纵向盒。 |
| `FillHeight` | Number 或 Bool | 仅纵向盒。 |
| `HAlign` / `VAlign` | String | 可选。 |
| 子控件 | Object | 每槽**仅一个**：`STextBlock` / `SButton` / `SEditableTextBox` / `SComboBox` / `SSeparator` / `SBorder` / `SHorizontalBox` / `SVerticalBox` / `SImage` / `SAssetThumbnail` / `SScrollBox` / `SListView` / `SBox`。 |

### 3.4 `STextBlock`

| 关键字 | 类型 | 说明 |
| ------ | ---- | ---- |
| `Text` | String | 文本。 |
| `FontSize` | Number | 若提供：与 `FontStyle` 一起设置字体信息；未提供则 `FontStyle` 不生效。 |
| `FontStyle` | String | 与 `FontSize` 联用；缺省 `Automation.ReportHeader`。 |
| `FontColor` | `[R,G,B]` 或 `[R,G,B,A]` | 可选。 |
| `HAlign` / `VAlign` | String | 可选；可能外包 `SBox`。 |

### 3.5 `SButton`

| 关键字 | 类型 | 说明 |
| ------ | ---- | ---- |
| `Text` / `FontSize` / `FontStyle` / `FontColor` | 同 `STextBlock` | 按钮文字。 |
| `HAlign` / `VAlign` | String | 可选。 |
| `ButtonColor` | `[R,G,B]` 或 `[R,G,B,A]` | 可选。 |
| `Padding` | `[左右, 上下]` | 可选；外包 `SBox`。 |
| `OnClick` | String | 可选。**仅 Python**（与 `InitPyCmd` 相同规则），见 §2。 |

### 3.6 `SCheckBox`

| 关键字 | 类型 | 说明 |
| ------ | ---- | ---- |
| `Content` | Array | 元素为含 `STextBlock` 的对象，纵向排列。 |
| `Padding` | Number | 可选。 |

### 3.7 `SEditableTextBox`

| 关键字 | 类型 | 说明 |
| ------ | ---- | ---- |
| `Text` | String | 初始文本。 |
| `HintText` | String | 占位提示文本。 |
| `IsReadOnly` | Bool | 是否只读。 |
| `WidthOverride` / `HeightOverride` | Number | 可选，`> 0` 时用 `SBox` 包装并覆盖尺寸。 |

### 3.8 `SComboBox`

| 关键字 | 类型 | 说明 |
| ------ | ---- | ---- |
| `Items` | Array | 字符串或数字数组；为空时会给一个空字符串兜底项。 |
| `SelectedIndex` | Number | 初始选中项，越界会自动夹取。 |
| `WidthOverride` / `HeightOverride` | Number | 可选，`> 0` 时用 `SBox` 包装并覆盖尺寸。 |

### 3.9 `SSeparator`

| 关键字 | 类型 | 说明 |
| ------ | ---- | ---- |
| `Orientation` | String | `Vertical` 为竖线，否则横线。 |
| `Thickness` | Number | 分隔线粗细，`> 0` 生效。 |
| `Color` | `[R,G,B]` 或 `[R,G,B,A]` | 颜色。 |
| `Padding` | `[左右, 上下]` | 可选；存在时外包 `SBox`。 |

### 3.10 `SBorder`

| 关键字 | 类型 | 说明 |
| ------ | ---- | ---- |
| `Color` | `[R,G,B]` 或 `[R,G,B,A]` | 背景色。 |
| `Padding` | Number | 统一内边距。 |
| `Child` | Object | 可选。递归子树根。 |

### 3.11 `SBox`

| 关键字 | 类型 | 说明 |
| ------ | ---- | ---- |
| `Child` | Object | **必填**。 |
| `WidthOverride` / `HeightOverride` / `MinDesiredWidth` / `MinDesiredHeight` | Number | 可选，`> 0` 时生效。 |
| `Padding` | Number 或 `[左右, 上下]` | 可选。 |
| `HAlign` / `VAlign` | String | 可选。 |

### 3.12 `SImage`

| 关键字 | 类型 | 说明 |
| ------ | ---- | ---- |
| `Texture` 或 `Image` | String | `UTexture2D` 路径。 |
| `DesiredSize` / `ImageSize` | `[W,H]` | 可选。 |
| `Width` / `Height` | Number | 可选；可外包 `SBox`。 |
| `Tint` / `ColorAndOpacity` | 颜色数组 | 可选。 |

### 3.13 `SAssetThumbnail`

仅编辑器构建；`ObjectPath` / `SoftObjectPath`，可选 `Width` / `Height`。

### 3.14 `SScrollBox`

`Child` 必填；`Orientation` 为 `Horizontal` 时横向滚动。

### 3.15 `SListView`

`Items` 为字符串或数字数组；`ItemHeight` 可选。

---

## 4. 加载失败时的界面

无法生成正常 UI 时，Tab 内显示统一错误面板（`MakeJsonSlateJsonErrorPanel` 或等价实现），标题为 **`[错误类型] …`**，并附带当前 **`JsonFilePath`** 提示。

| 条件 | 说明 |
|------|------|
| 路径为空或读文件失败 | 无法读取 JSON。 |
| 反序列化失败 | JSON 语法无效。 |
| 合法 JSON 但缺 `Root` 或内容为空 | 无法构建 UI。 |
| 使用了未支持的控件键或字段 | 显示“Json 关键字无效”错误面板（含具体 Keys 列表）。 |

---

## 5. 结构与行为补充

- 每个节点对象上**只应出现一个控件类型键**；根上按 §3.2 顺序匹配，否则报 “Unsupported widget type”。
- 每个控件对象字段会做白名单校验（`TryBuildUnknownFieldMessage`）；出现未知字段时直接显示错误面板，避免“静默忽略”。
- `Slots` 非法时显示红色错误提示，避免崩溃。
- 热重载后 `TabLabel`、`InitPyCmd` 会随新 JSON 再次应用。

---

## 6. 亮点与边界

**亮点**：数据驱动布局、目录热重载、根级 `TabLabel` + `InitPyCmd` 与树结构同文件。

**边界（与当前代码一致）**

- 根键须为 `Root`。
- **交互脚本**：仅 Python（`InitPyCmd`、`SButton.OnClick`），见 §2。
- `SAssetThumbnail` 非编辑器目标不可用。
- 已支持 `SEditableTextBox`、静态 `SComboBox.Items` 与 `SSeparator`；复杂数据绑定/双向状态仍需扩展。

---

## 7. 提效与排查

1. 团队内统一 `JsonFilePath` 约定（或后续改配置化）；修改后注意热重载监视的是**新文件所在目录**（见 §1.1 步骤 7）。
2. 默认已用 **`Content/PythonBridgeDemo.json`** 联调 `InitPyCmd` / `OnClick`；另可试用 **`Source/JsonSlate/Example/MiniExample.json`**、**`Content/Dev/`**、**`Content/Preset/`** 与 **`Content/Complex/`** 样例（索引见 **`Source/JsonSlate/Content/CONTENT.md`**）。
3. 在**当前 `JsonFilePath` 所在目录**下保存该 JSON，即可触发 Tab 刷新。
4. Python 逻辑放在 `PythonScripts/` 模块中，JSON 只写短 `InitPyCmd` / `OnClick`。
5. 扩展新控件：在 `CreateWidgetFromJson` 与横/纵槽位链中同步增加分支。
6. 问题排查：Output Log 中带 `JsonSlate` 的日志 + 确认 Python 插件 + `.py` 路径与 §2.3 目录一致。
7. 改动关键字/字段后，建议运行回归：
   - `python JsonSlate/Source/JsonSlate/Content/Tools/run_jsonslate_regression.py`

---

## 8. 最小示例

```json
{
    "TabLabel": "我的工具",
    "InitPyCmd": "print('面板已打开')",
    "Root": {
        "SHorizontalBox": {
            "Slots": [
                {
                    "STextBlock": {
                        "Text": "说明文字",
                        "FontSize": 14
                    }
                },
                {
                    "SButton": {
                        "Text": "操作",
                        "HAlign": "Center",
                        "VAlign": "Center",
                        "OnClick": "print('点击')"
                    }
                }
            ]
        }
    }
}
```

保存为 `JsonFilePath` 指向的文件后打开 JsonSlate 插件标签页验证（需启用 Python 插件以执行 `InitPyCmd` / `OnClick`）。

---

## 9. 相关源文件索引

| 文件 | 作用 |
|------|------|
| `Public/JsonToSlateWidgetConverter.h` | 转换器声明 |
| `Private/JsonToSlateWidgetConverter.cpp` | JSON → Slate；`ExecPythonSpecification`、`GetPythonScriptsDirectory` |
| `Private/JsonSlate.cpp` | 读文件、`Root` / `InitPyCmd`、错误面板、目录监控、Tab 刷新；菜单与 `JsonSlateTools` 工具栏 |
| `Public/JsonSlate.h` | `FJsonSlateModule`；`JsonFilePath`、`FolderPath` 等静态默认路径 |
| `Public/JsonSlateCommands.h` / `Private/JsonSlateCommands.cpp` | 编辑器命令 `JsonSlatePluginAction` |
| `Public/JsonSlateStyle.h` / `Private/JsonSlateStyle.cpp` | 工具栏图标样式（`JsonSlateStyle`） |
| `Content/PythonBridgeDemo.json` | 代码默认 `JsonFilePath` 指向；`InitPyCmd` / `OnClick` 与 `PythonScripts/` 联调 |
| `Content/CONTENT.md` | `Content/` 下样例目录说明（Dev / Preset / Complex / Tools / Regression） |
| `Source/JsonSlate/Example/MiniExample.json` | 可选入门/嵌套布局示例（需在 `JsonSlate.h` 中改 `JsonFilePath`） |
| `PythonScripts/*.py` | 供 JSON 中 `*.py` 文件名引用 |

---

*若修改 `Root` 约定、错误面板、`ExecPythonSpecification` 行为或新增控件类型，请同步更新本文档。*

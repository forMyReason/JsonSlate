# 通过 JSON 生成 Slate UI — 使用说明

本文档描述 **JsonSlate** 插件中 `FJsonToSlateWidgetConverter` 与 `FJsonSlateModule::GenerateSlateFromJsonFile` 的行为：如何用 JSON 描述界面、运行时如何加载、**Python 如何作为当前唯一的脚本触发层**，以及实践注意点。

**版本基线**：本文与当前回归套件以 **UE 5.4** 为开发验证版本。

**路径约定**：下文以 `插件根/Source/JsonSlate/` 为模块根。运行时使用 `IPluginManager::FindPlugin("JsonSlate")` 定位插件，不依赖其上级目录名称。模块入口类为 **`FJsonSlateModule`**（见 `Public/JsonSlate.h`）。**默认 `JsonFilePath`** 在头文件中为 `FolderPath + "PythonBridgeDemo.json"`，即 **`Content/PythonBridgeDemo.json`**（`FolderPath` 指向本模块 `Content/` 目录）。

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
2. **读文件**：从 `FJsonSlateModule::JsonFilePath` 读取 JSON 文本（默认见 `JsonSlate.h`：`Content/PythonBridgeDemo.json`；可按需改为 `Content/` 下其它 JSON 或 `Example/MiniExample.json` 等）。
3. **反序列化**：`FJsonSerializer::Deserialize` → 根对象 `FJsonObject`。
4. **构建界面**：若存在 `Root`，取其对象，调用 `CreateWidgetFromJson(Root)` 递归生成 `SWidget` 树。
5. **InitPyCmd（可选）**：若根 JSON 含 `InitPyCmd`，在**首次打开面板并成功生成界面后**调用 `ExecPythonSpecification`（规则见 §2）。
6. **Tab 标题 / 窗口大小**：若存在 `TabLabel`，由 `InitWidgetProperty` 设置 Dock Tab 标题。若存在 `InitTabSize` `[W,H]`，在 Nomad **浮动窗口**就绪后 `Resize`（首次 spawn 时 Tab 尚未入窗，会延后一拍）；停靠在主编辑器内时不改主窗口尺寸。
7. **热重载**：**JsonSlate 面板 Tab 存活期间**，`DirectoryWatcher` 监听 **`FPaths::GetPath(JsonFilePath)`**（即 JSON 文件**所在目录**，不是整个插件根目录）。关闭 Tab 会注销监视；再次打开会从磁盘重读 JSON 并重新注册。当**当前加载的 JSON 文件名**与磁盘上被修改的文件一致时，合并同帧通知并在下一帧刷新 Tab 内容、重新应用 `TabLabel` 与 `InitTabSize`；**不会重复执行 `InitPyCmd`**。默认指向 `Content/PythonBridgeDemo.json` 时，监视的是 **`Content/`**；若将 `JsonFilePath` 改为 `Example/MiniExample.json`，监视目录会变为 **`Example/`**。

```
读 JsonFilePath → Deserialize
       → 有 Root? → CreateWidgetFromJson(Root) → Slate 树
       → InitPyCmd? → ExecPythonSpecification
       → TabLabel → SetLabel
       → InitTabSize → Resize 浮动窗口
```

### 1.2 与 Python 无关时

默认构建不包含 Python 依赖，仅描述 `Root` 下控件树即可由 JSON 单独驱动界面。即使 JSON 写了 `InitPyCmd` 或 `OnClick`，未显式完成 §2.5 的构建、插件和项目配置三步授权时也只会拒绝执行并记录日志，不影响界面生成。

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
| 根对象 | `InitPyCmd` | 首次打开 Tab 并成功生成 Root 界面之后执行一次；JSON 热重载不重复执行。 |
| `SButton` | `OnClick` | 用户点击该按钮时（需字段存在且非空字符串）。 |

两处**共用同一套解析规则**，见下节。

### 2.2 `ExecPythonSpecification` 规则

1. 对字符串 **Trim**；若为空，**不执行**并返回失败。
2. 读取项目 `DefaultGame.ini` 的 `[JsonSlate] bAllowPythonExecution`；缺省为 `False`，未显式设为 `True` 时记录日志并拒绝执行。JSON 自身不能开启此开关。
3. 若当前构建未启用 Python（项目 `DefaultGame.ini` 的 `[JsonSlate] bEnablePythonSupport` 在**编译时**未设为 `True`），记录错误日志并拒绝执行；缺省为 `False`。
4. 若 **Python 脚本插件不可用**（公开接口 `IPythonScriptPlugin::Get()` 为空），记录错误日志，**不执行**。
5. **若以 `.py` 结尾**（大小写按实现中 `ToLower` 后判断）：
   - 将字符串视为**相对于 `PythonScripts/` 目录的文件名**（如 `init_sample.py`，允许其子目录）。
   - 完整路径 = `GetPythonScriptsDirectory()` + 该文件名；拒绝解析后越出该目录的路径，文件须存在且可读，读入全文后作为 **Python 源码**执行（`ExecPythonCommand` 以字符串 `exec` 运行，**无 `__file__`**）。
   - 执行前 C++ 会在源码前注入 `PythonScripts` 根目录到 `sys.path`，以便子目录脚本 `import jsonslate_deferred` 等同目录模块。
   - 找不到或读失败会打日志。
6. **若不满足 5**：将**整段字符串**当作 **Python 源码**直接执行（适合 `print(...)` 或单行语句）；不自动注入 `sys.path`。
7. **调度（对 UI 非阻塞提交）**：通过上述校验后，将 `IPythonScriptPlugin::ExecPythonCommand` **投递到 Game Thread 任务图**（`AsyncTask`），`ExecPythonSpecification` **立即返回**，不在本次 `OnClick` 调用栈里同步跑完整段脚本。返回值 `true` 表示**校验通过且已入队**，不表示 Python 已成功跑完。实际完成或失败见 Output Log 中 `JsonSlate: Python 后台执行完成/失败`。
8. **执行（仍在 Game Thread）**：Python 编辑器 API 须在 **Game Thread**；`AsyncTask` **不会**把工作线程并行化。单次 `ExecPythonCommand` 在语义上仍是**同步执行**该次提交的源码，直到该次调用返回（见 §2.6 分帧）。
9. **隔离**：Python 脚本自身的语法/运行时错误由解释器处理（`ExecPythonCommand` 返回失败并打日志）。C++ 侧对 `ExecPythonSpecification` 与 Game Thread 上的 `ExecPythonCommand` 做 **try/catch**，桥接层若抛出 C++ 异常也只记 `已隔离，不影响界面`，**不会让 Tab/按钮 Slate 崩溃或卡死**。

### 2.3 `PythonScripts` 目录如何解析

- 通过 `IPluginManager::FindPlugin("JsonSlate")` 解析 `插件根/Source/JsonSlate/PythonScripts/`（与 `GetPythonScriptsDirectory()` 一致），不依赖插件在磁盘上的父目录名称。
- 无法定位插件时记录错误并拒绝执行脚本文件。

### 2.4 按钮 `OnClick` 的局限（刻意保持简单）

- **仅** `SButton` 支持 `OnClick`；未配置时按钮**无点击回调**（仍可显示、可被点到，无逻辑）。
- `OnClick`**只**调用 `ExecPythonSpecification`，**不会**调用 C++ 其它 API、不会执行控制台命令。
- 需要复杂逻辑时：把逻辑放在 `PythonScripts/` 下的 `.py` 模块中；子目录脚本可 `import` 根目录模块（如 `jsonslate_deferred`，依赖 §2.2 的 `sys.path` 注入）。

### 2.5 启用、安全与排查

Python 默认关闭，必须同时满足以下条件：

1. 在 `Config/DefaultGame.ini` 的 `[JsonSlate]` 下设置 `bEnablePythonSupport=True` 并**重新编译**（编译期开关；缺省 `False` 时不编译 Python 路径；为 `True` 时动态加载 `PythonScriptPlugin`，非静态模块依赖）。
2. 在项目中启用 **Python Editor Script Plugin** 并重启编辑器；JsonSlate 的可选插件引用不会自动启用它。
3. 对可信项目，在同一节显式设置：

```ini
[JsonSlate]
bEnablePythonSupport=True
bAllowPythonExecution=True
```

- 开关缺失或为 `False` 时，`InitPyCmd` / `OnClick` 均拒绝执行；Python 不是沙箱，内联代码与 `.py` 文件都拥有编辑器 Python 的完整权限，不要执行不可信 JSON。
- `.py` 文件须放在上述 **`PythonScripts`** 目录及其子目录内，且路径与 JSON 中文件名一致；拒绝 `..` 等越界路径。
- 失败时查看 **Output Log** 中带 `JsonSlate` 的日志，依次检查执行开关、编译开关、Python 插件和脚本路径。

### 2.6 长耗时脚本与分帧（避免卡编辑器）

JsonSlate **不会**对任意 `OnClick` / `InitPyCmd` 脚本自动分帧。若脚本在单次 `ExecPythonCommand` 内长时间占用 Game Thread（如 `time.sleep`、超大循环、一次性遍历全关卡），编辑器仍会明显卡顿。`AsyncTask` 只解决**尽快结束点击回调与入队**，不缩短脚本本身的占用时间。

**推荐做法**（仍在 Game Thread，按 Slate Tick 摊销工作量）：

| 组件 | 路径 | 作用 |
|------|------|------|
| 分帧工具 | `PythonScripts/jsonslate_deferred.py` | `run_after_elapsed`（跨帧累计等待，不用 `sleep`）、`run_batched`（每帧处理有限个元素） |
| 参考实现 | `PythonScripts/Export/export_actor_json.py` | 先分帧等待（可调 `BLOCK_SECONDS`），再分帧导出（`USE_DEFERRED_EXPORT`、`ACTORS_PER_TICK`） |
| 同类模式 | `PythonScripts/Export/merge_static_actor_to_fbx.py` | 使用 `register_slate_pre_tick_callback` 将销毁等操作推迟到下一 Tick |

给同事或 AI 生成脚本时：短逻辑可直接写；**导出、批处理、模拟长任务**应参照 `export_actor_json.py` 使用 `jsonslate_deferred`，或自行注册 Slate Tick。内联 Python（非 `.py` 文件）无法享受 C++ 的 `sys.path` 注入，不应依赖 `import jsonslate_deferred`，除非自行修改 `sys.path`。

---

## 3. 关键字总表（控件与顶层）

### 3.1 顶层 JSON（与 `GenerateSlateFromJsonFile`）

| 关键字 | 类型 | 说明 |
| ------ | ---- | ---- |
| `$schema` | String | 可选。JSON Schema 路径，用于 IDE 补全与校验。 |
| `Root` | Object | **必填**（否则见 §4 错误面板）。唯一根控件对象，见 §3.2。 |
| `TabLabel` | String | 可选。Dock Tab 标题。 |
| `InitPyCmd` | String | 可选。生成 Widget 后执行 Python，规则见 §2。 |
| `InitTabSize` | `[W,H]` | 可选。Nomad 浮动窗口客户区大小（Slate 单位）。停靠进主编辑器时忽略。 |
| `_Note` | String Array | 可选。仅记录说明，不参与界面构建。 |

### 3.2 根控件键（`Root` 内仅择一，`CreateWidgetFromJson`）

每个节点必须且只能包含一个控件类型键；同一对象上误写多个控件键会显示校验错误。下表顺序仅用于文档索引。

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
| 子控件 | Object | 每槽**仅一个**：支持 §3.2 中全部 14 种控件。 |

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

- 每个节点对象必须且只能包含一个控件类型键；多控件键、未知节点键或非对象负载都会显示校验错误。
- 根节点、`Child` 与横/纵 `Slots` 使用相同的控件分发和字段白名单校验；出现未知字段时直接显示错误面板，避免“静默忽略”。
- `Slots` 非法时显示红色错误提示，避免崩溃。
- 热重载后 `TabLabel` 与 `InitTabSize` 会随新 JSON 再次应用；`InitPyCmd` 仅在首次打开面板时执行。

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
2. 默认已用 **`Content/PythonBridgeDemo.json`** 联调 `InitPyCmd` / `OnClick`；另可试用 **`Example/MiniExample.json`**、**`Content/Dev/`**、**`Content/Preset/`** 与 **`Content/Complex/`** 样例（索引见 **`Content/CONTENT.md`**）。
3. 在**当前 `JsonFilePath` 所在目录**下保存该 JSON，即可触发 Tab 刷新。
4. Python 逻辑放在 `PythonScripts/` 模块中，JSON 只写短 `InitPyCmd` / `OnClick`。
5. 扩展新控件：在 `GetAllowedWidgetFields` 与 `CreateWidgetFromJsonInternal` 的工厂表中登记字段和工厂，横/纵槽位会自动走同一分发。
6. 问题排查：查看 Output Log 中带 `JsonSlate` 的日志，按 §2.5 检查执行开关、编译开关、Python 插件与 `.py` 路径。
7. 改动关键字/字段后，建议运行回归：
   - `python Source/JsonSlate/Content/Tools/run_jsonslate_regression.py`（插件 Git 根；monorepo 嵌入时路径前加 `JsonSlate/`）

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

保存为 `JsonFilePath` 指向的文件后打开 JsonSlate 插件标签页验证。界面默认可显示；如需执行示例中的 `InitPyCmd` / `OnClick`，须先完成 §2.5 的三步启用。

---

## 9. 相关源文件索引

| 文件 | 作用 |
|------|------|
| `Public/JsonToSlateWidgetConverter.h` | 转换器声明 |
| `Private/JsonToSlateWidgetConverter.cpp` | JSON → Slate；`ExecPythonSpecification`、`GetPythonScriptsDirectory` |
| `Private/JsonSlate.cpp` | 读文件、`Root` / `InitPyCmd`、错误面板、目录监控、Tab 刷新；菜单与 `JsonSlateTools` 工具栏 |
| `Public/JsonSlate.h` | `FJsonSlateModule`；`JsonFilePath`、`FolderPath` 等静态默认路径 |
| `Private/JsonSlateCommands.h` / `Private/JsonSlateCommands.cpp` | 编辑器命令 `JsonSlatePluginAction` |
| `Private/JsonSlateStyle.h` / `Private/JsonSlateStyle.cpp` | 工具栏图标样式（`JsonSlateStyle`） |
| `Content/PythonBridgeDemo.json` | 代码默认 `JsonFilePath` 指向；`InitPyCmd` / `OnClick` 与 `PythonScripts/` 联调 |
| `Content/CONTENT.md` | `Content/` 下样例目录说明（Dev / Preset / Complex / Tools / Regression） |
| `Example/MiniExample.json` | 可选入门/嵌套布局示例（需在 `JsonSlate.h` 中改 `JsonFilePath`） |
| `PythonScripts/*.py` | 供 JSON 中 `*.py` 文件名引用 |
| `PythonScripts/jsonslate_deferred.py` | Slate Tick 分帧；长耗时脚本见 §2.6 |
| `PythonScripts/Export/export_actor_json.py` | 分帧导出 StaticMeshActor Transform 样例 |

---

*若修改 `Root` 约定、错误面板、`ExecPythonSpecification` 行为或新增控件类型，请同步更新本文档。*

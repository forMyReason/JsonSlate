# JsonSlate

> 在虚幻编辑器中用 **JSON 数据驱动实时生成 Slate UI**，且支持 Python 联动触发逻辑。
>
> 配合关键字白名单校验和从 C++ 自动同步的 Schema/工具链，把界面迭代从反复编译变成「改配置即预览」
>
> **项目定位**：一个 Schema 驱动、适合人与 AI 共同编写的 Unreal 编辑器工具 UI 框架。


## 目录

- [公开发布状态](#公开发布状态)
- [模块说明](#模块说明)
- [功能概要](#功能概要)
- [安装与快速开始](#安装与快速开始)
- [编辑器里如何打开](#编辑器里如何打开)
- [默认 JSON 路径（可改）](#默认-json-路径可改)
- [已支持的控件（节选）](#已支持的控件节选)
- [JSON 智能提示与模板](#json-智能提示与模板)
- [Schema 维护与自动化](#schema-维护与自动化)
- [回归测试套件](#回归测试套件)
- [兼容性说明](#兼容性说明)
- [依赖与环境](#依赖与环境)
- [KeyWords](#keywords)

---

## 公开发布状态

JsonSlate 的版本元数据已设为 **0.1.0**。首版范围保持为 **Unreal Engine 5.4、仅编辑器、JSON → Slate**；Slate → JSON、异步资源加载和其他引擎版本暂不属于首版兼容承诺。

- 本仓库以 [MIT License](LICENSE) 发布，可自由使用、修改和分发，但需保留许可证与版权声明。
- 插件依赖 Unreal Engine；引擎及第三方内容仍遵循各自许可证，MIT 许可不改变其授权条款。
- 0.1.0 包含 14 种控件、JSON 校验错误面板、热重载、Schema/样例及可选 Python 联动；Python 默认不参与构建且拒绝执行。
- 原 `Temp/` 下未完成的 Slate → JSON 实验代码已移除，不属于公开功能。
- 静态回归与 CI 不等同于 Unreal 验收；正式标记发布前仍须完成下述 UE 5.4 编译、Automation、BuildPlugin 与编辑器 smoke 验证。

---

## 模块说明

| 说明 | 路径 |
|------|------|
| AI / Agent 速查（路径、命令、红线） | `AGENTS.md` |
| 模块入口（`FJsonSlateModule`、`JsonFilePath` / `FolderPath` 静态默认值） | `Source/JsonSlate/Public/JsonSlate.h` |
| JSON → Slate 转换 | `Source/JsonSlate/Public/JsonToSlateWidgetConverter.h` |
| 读文件、Nomad Tab、目录监视、错误面板 | `Source/JsonSlate/Private/JsonSlate.cpp` |
| 完整 JSON 关键字、Python 规则、流程 | `Source/JsonSlate/Doc/JsonSlateUsage.md` |
| `Content/` 下样例索引 | `Source/JsonSlate/Content/CONTENT.md` |
| JSON Schema（自动生成） | `Source/JsonSlate/Content/JsonSlate.schema.json` |
| Schema 生成脚本 | `Source/JsonSlate/Content/Tools/generate_jsonslate_schema.py` |
| Schema 维护说明 | `Source/JsonSlate/Doc/SCHEMA_MAINTENANCE.md` |
| Rider Live Templates 指南 | `Source/JsonSlate/Doc/RIDER_LIVE_TEMPLATES.md` |

---

## 功能概要

1. **用 JSON 描述界面**：一份**页面级**配置文件描述整页布局与控件树（排列、文本、按钮、图片、列表等），须包含 **`Root`**，其值为单棵控件树（`Source/JsonSlate/Content/Dev/*.json` 等单控件片段见 `Source/JsonSlate/Content/CONTENT.md`）。结构约定见 `Source/JsonSlate/Doc/JsonSlateUsage.md` 与下文 **KeyWords**。
2. **保存即刷新**：只监视**当前所用配置文件所在文件夹**；该文件在磁盘保存后，下一帧刷新已打开的 JsonSlate 面板（须先打开面板）。
3. **同层多实例**：同一行或同一列中可多次放置同类控件。
4. **可选 Python**：首次打开面板后可执行初始化脚本，按钮点击也可触发。默认构建不包含 Python 依赖，且脚本执行开关默认关闭；启用方式见“依赖与环境”，脚本写法见 `Source/JsonSlate/Doc/JsonSlateUsage.md`。
5. **嵌套布局**：`SBorder`、`SScrollBox`、`SBox` 与 `SHorizontalBox`、`SVerticalBox` 等可多层嵌套组合。
6. **可选**：在配置里为 JsonSlate 面板设置自定义标题。
7. **错误提示**：文件读不到、格式非法、缺少根界面或关键字不受支持时，在面板内给出中文说明并提示路径/字段。
8. **关键字校验**：控件字段采用白名单校验（未知字段直接报错面板），便于快速定位拼写问题。
9. **JSON 智能提示（Schema）**：`Source/JsonSlate/Content/**/*.json` 可使用 `JsonSlate.schema.json` 获取字段补全、类型校验与关键字拼写约束。
10. **模板骨架（VSCode/Cursor）**：Schema 提供控件骨架模板（如 `SButton skeleton` / `SButton payload`），提升录入速度。
11. **Rider 方案**：Rider 侧可用 Schema 做校验提示，并通过 Live Templates 获得模板插入（见 `Source/JsonSlate/Doc/RIDER_LIVE_TEMPLATES.md`）。

---

## 安装与快速开始

### 安装到项目

1. 准备 **UE 5.4**、Visual Studio 2022 及“使用 C++ 的游戏开发”工作负载。
2. 将本仓库完整放到 `<YourProject>/Plugins/JsonSlate/`，确保 `JsonSlate.uplugin` 直接位于该目录。可在项目的 `Plugins` 目录执行：

```powershell
git clone https://github.com/forMyReason/JsonSlate.git JsonSlate
```

3. 使用 UE 5.4 打开宿主 `.uproject`，按提示编译插件；也可通过项目 IDE 重新生成并构建编辑器目标。
4. 在 **编辑 → 插件** 中确认 JsonSlate 已启用，然后按下一节打开面板。默认配置无需 Python 插件。

从压缩包安装时同样保留上述目录层级，不要只复制 `Source/`。源码插件需要可用的 C++ 编译环境；本仓库当前不提供已验证的预编译二进制包。

### 从旧源码版本升级

关闭编辑器后，用新版本**完整替换**旧的 `Plugins/JsonSlate/` 目录，再重新生成项目文件并编译。不要直接覆盖保留旧文件，以免已删除的 `Temp/` 或旧公开头文件残留。若旧配置使用 `InitPyCmd` / `OnClick`，还需按下文“Python 可选支持”重新完成三项显式启用。

### 构建发布包

在具有 UE 5.4 的 Windows 环境执行以下 `BuildPlugin` 命令（替换引擎和输出路径），并在干净宿主工程中安装生成的包做 smoke 验证：

```powershell
& "C:\Program Files\Epic Games\UE_5.4\Engine\Build\BatchFiles\RunUAT.bat" `
  BuildPlugin `
  -Plugin="$PWD\JsonSlate.uplugin" `
  -Package="C:\Temp\JsonSlate-0.1.0" `
  -TargetPlatforms=Win64
```

发布前应确认：UE 5.4 编辑器目标编译成功、`JsonSlate.Converter` Automation 全部通过、默认面板打开与 JSON 热重载正常、非法 JSON 显示错误面板，以及 Python 默认拒绝执行。启用 Python 的发布包还需单独验证可选依赖与目录限制。

---

## 编辑器里如何打开

- **菜单**：关卡编辑器 → **窗口 (Window)** → **WindowLayout** 分组中的 **JsonSlate**。
- **工具栏**：关卡编辑器主工具栏 **Play** 条上的 **JsonSlate** 按钮。

> 首次打开会生成标题为 **JsonSlate** 的 Nomad 标签页，内容来自 `FJsonSlateModule::JsonFilePath`。

---

## 默认 JSON 路径（可改）

`FJsonSlateModule::JsonFilePath` 定义在 `Source/JsonSlate/Public/JsonSlate.h`，默认值为：

- `FolderPath + "PythonBridgeDemo.json"`（即 `Source/JsonSlate/Content/PythonBridgeDemo.json`）

你可以按需改为（路径均相对于插件根目录 `JsonSlate/`，与 `JsonSlate.h` 中 `FolderPath` / `JsonFilePath` 写法一致）：

- `Source/JsonSlate/Content/Dev/*.json`（调试关键字与控件结构）
- `Source/JsonSlate/Content/Preset/*.json` 或 `Source/JsonSlate/Content/Complex/*.json`（样式/流程样例）
- `Source/JsonSlate/Example/MiniExample.json`（入门最小样例）

注意：

- 热重载监听的是 **当前 JsonFilePath 对应文件所在目录**
- 若切换路径到其它目录（如 `Source/JsonSlate/Example/`），监视目录也会一起切换

---

## 已支持的控件（节选）

与 `JsonToSlateWidgetConverter::CreateWidgetFromJson` 一致。

当前可写 JSON 键包括：`SCheckBox`、`STextBlock`、`SButton`、`SEditableTextBox`、`SComboBox`、`SSeparator`、`SBorder`、`SBox`、`SHorizontalBox`、`SVerticalBox`、`SImage`、`SAssetThumbnail`（仅编辑器构建）、`SScrollBox`、`SListView`。

完整字段与顺序见下文 **KeyWords**

细节与示例见 `Source/JsonSlate/Doc/JsonSlateUsage.md`、`Source/JsonSlate/Content/CONTENT.md`。

---

## JSON 智能提示与模板

- **Schema 文件**：`Source/JsonSlate/Content/JsonSlate.schema.json`
- **适用范围**：`Source/JsonSlate/Content/**/*.json`
- **推荐写法**：在 JSON 中保留
  - `"$schema": "../JsonSlate.schema.json"`（按相对路径调整）
- **编辑器行为差异**（各软件如何让 schema 生效见 [Schema 维护 · 第 4 节](Source/JsonSlate/Doc/SCHEMA_MAINTENANCE.md#schema-ide)）：
  - **VSCode / Cursor**：支持字段补全 + 校验 + `defaultSnippets` 模板骨架
  - **Rider**：稳定支持字段补全 + 校验；模板骨架建议使用 Live Templates（见下文与 `Source/JsonSlate/Doc/RIDER_LIVE_TEMPLATES.md`）

---

## Schema 维护与自动化

- **不要手改** `JsonSlate.schema.json`，应修改生成来源后重新生成。
- **字段关键字来源**：
  - `Source/JsonSlate/Private/JsonToSlateWidgetConverter.cpp`
  - 关键函数：`GetAllowedWidgetFields`
- **类型/模板规则来源**：
  - `Source/JsonSlate/Content/Tools/generate_jsonslate_schema.py`
  - 关键函数：`field_schema`、`widget_skeleton`

常用命令（在**本仓库根**执行，即含 `JsonSlate.uplugin` 的目录，与 `.github/workflows/ci.yml` 一致）：

- 生成/更新 Schema：
  - `powershell -ExecutionPolicy Bypass -File Source/JsonSlate/Content/Tools/update_jsonslate_schema.ps1`
- 仅检查是否过期（CI 推荐）：
  - `powershell -ExecutionPolicy Bypass -File Source/JsonSlate/Content/Tools/update_jsonslate_schema.ps1 -Check`
- 安装 pre-commit（提交前自动更新并暂存 schema）：
  - `powershell -ExecutionPolicy Bypass -File Source/JsonSlate/Content/Tools/install_precommit_hook.ps1`
- 安装 Rider Live Templates（一键）：
  - `powershell -ExecutionPolicy Bypass -File Source/JsonSlate/Content/Tools/install_rider_live_templates.ps1`

若本插件作为 `JsonSlate/` 子目录嵌入更大 monorepo，在 monorepo 根执行时，为上述路径加上 `JsonSlate/` 前缀。

详细维护流程与 IDE 配置见：

- `Source/JsonSlate/Doc/SCHEMA_MAINTENANCE.md`
- `Source/JsonSlate/Doc/RIDER_LIVE_TEMPLATES.md`

---

## 回归测试套件

- 套件目录：`Source/JsonSlate/Content/Regression/`
  - `valid/`：应通过样例
  - `invalid/`：应失败样例
- 执行脚本：`Source/JsonSlate/Content/Tools/run_jsonslate_regression.py`
- 运行命令（本仓库根）：
  - `python Source/JsonSlate/Content/Tools/run_jsonslate_regression.py`

该脚本与 Schema 生成器共用同一份契约，校验关键字白名单、字段类型、必填项、递归结构及横纵 Slot 规则，并静态检查 Python 可选依赖与默认拒绝执行的安全边界，适合在改动关键字/字段或脚本集成后做快速回归。

持续集成配置位于 `.github/workflows/ci.yml`，在 Windows 环境执行 Schema 过期检查、上述静态回归与 Python 语法检查。该工作流**不编译 Unreal C++，也不运行编辑器测试**。

### UE Automation 测试

`Source/JsonSlate/Private/Tests/JsonSlateWidgetConverterTests.cpp` 包含 `JsonSlate.Converter.SupportedWidgets`、`NestedLayout` 与 `InvalidNodes` 三组编辑器测试，覆盖基础控件构造、嵌套 Slot 与非法节点错误面板。也可在编辑器 **Session Frontend → Automation** 中搜索 `JsonSlate` 运行。

先将本插件安装到宿主工程并完成 UE 5.4 编译，再在 PowerShell 执行（替换引擎与工程路径）：

```powershell
& "C:\Program Files\Epic Games\UE_5.4\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" `
  "C:\Path\YourProject.uproject" `
  -ExecCmds="Automation RunTests JsonSlate" `
  -TestExit="Automation Test Queue Empty" `
  -unattended -NullRHI -nop4 -log
```

检查日志中的测试成功/失败计数，不要仅凭进程退出码判断结果。自动化 CI 若需执行此步骤，应使用安装 UE 5.4 且能访问宿主工程的 Windows 自托管 runner。

---

## 兼容性说明

- **当前开发与文档验证版本**：`Unreal Engine 5.4`
- 本插件能力（关键字、错误面板、Schema、回归脚本）均以 UE5.4 当前实现为基准维护。
- 若升级 UE 版本（如 5.5+）：
  - 请先跑 `run_jsonslate_regression.py`
  - 再跑 `update_jsonslate_schema.ps1 -Check`
  - 如 `JsonToSlateWidgetConverter.cpp` 逻辑有改动，请同步更新 `JsonSlateUsage.md` 与 Schema 相关文档。

---

## 依赖与环境

- **运行环境**：本仓库中 `JsonSlate` 为 **Editor 类型**插件（见 `JsonSlate.uplugin`），仅在**虚幻编辑器**中加载，不参与打包后的纯运行时逻辑。
- **模块依赖**：核心为 Slate、Json、编辑器与 **DirectoryWatcher**（热重载）等。默认构建不引用 Python 模块，未安装或未启用 Python 插件时仍可仅用 JSON 出界面。
- **其它**：`JsonSlate.Build.cs` 还声明了 `Json`、`JsonUtilities`、`AssetRegistry` 等模块依赖；若后续裁剪依赖需同步改构建并自测。
- **公开接口**：其他 C++ 模块通过 `JSONSLATE_API FJsonToSlateWidgetConverter::CreateWidgetFromJson` 构建控件树；具体控件工厂和编辑器内部样式不进入公开接口。
- **发布过滤**：`Config/FilterPlugin.ini` 供 Unreal `BuildPlugin` 排除本地 IDE 配置与 Python 缓存；示例、Schema、文档和脚本仍随源码发布。

### Python 可选支持（默认关闭）

Python 可执行编辑器内任意代码，JSON 中的 `InitPyCmd` / `OnClick` **不是授权开关**。只有同时完成以下三步才会执行：

1. 在项目 `Config/DefaultGame.ini` 的 `[JsonSlate]` 下设置 `bEnablePythonSupport=True` 并重新编译；缺省为 `false`，此模式不需要 Python 插件。
2. 在项目中启用 **Python Editor Script Plugin** 并重启编辑器。`JsonSlate.uplugin` 只声明可选关系，不会自动启用它。
3. 仅对可信 JSON 和脚本，在同一节显式配置：

```ini
[JsonSlate]
bEnablePythonSupport=True
bAllowPythonExecution=True
```

删除该配置或设为 `False` 会同时拒绝 `InitPyCmd` 与按钮 `OnClick`，并记录日志。脚本文件只能位于插件 `Source/JsonSlate/PythonScripts/` 内；内联 Python 不做沙箱隔离，请勿对不可信配置开启。

长耗时脚本须在 Python 侧按 Slate Tick 分帧（`PythonScripts/jsonslate_deferred.py`），否则仍会占用 Game Thread；调度语义与示例见 `Source/JsonSlate/Doc/JsonSlateUsage.md` §2.6。

---

## KeyWords

### 顶层 JSON（与 `GenerateSlateFromJsonFile` / `InitWidgetProperty`）

| 字段 | 说明 |
|------|------|
| `Root` | **必填**。根控件对象（内含且仅一个控件类型键，见下节匹配顺序）。 |
| `TabLabel` | 可选。Nomad 标签页标题。 |
| `InitPyCmd` | 可选。生成界面成功后执行 Python（规则见 `Source/JsonSlate/Doc/JsonSlateUsage.md` §2）。 |
| `InitTabSize` | 可选。`[W,H]`，Nomad 浮动窗口客户区大小；停靠在主编辑器时忽略。 |

### 单节点控件键（`CreateWidgetFromJson`）

每个节点必须且只能包含一个控件类型键；写成多个控件键会显示校验错误。支持：

```
SCheckBox → STextBlock → SButton → SEditableTextBox → SComboBox → SSeparator → SBorder → SBox → SHorizontalBox → SVerticalBox → SImage → SAssetThumbnail → SScrollBox → SListView
```

### 各控件 JSON 字段（与实现一致）

- **SCheckBox**
  - `Content`：数组，元素为含 `STextBlock` 的对象（纵向排列）；**不含 `STextBlock` 的项会被跳过**（不报错）。
  - `Padding`：数值，可选（`SCheckBox` 外边距）。

- **STextBlock**
  - `Text`
  - `FontSize`（与 `FontStyle` 联用；未给 `FontSize` 则 `FontStyle` 不生效）
  - `FontStyle`
  - `FontColor`：`[R,G,B]` 或 `[R,G,B,A]`
  - `HAlign` / `VAlign`：字符串（可与 `SBox` 外包对齐）

- **SButton**（按钮文字走与 `STextBlock` 相同字段：`Text`、`FontSize`、`FontStyle`、`FontColor`）
  - `HAlign` / `VAlign`
  - `OnClick`：字符串，Python 规格（同 `InitPyCmd`）
  - `ButtonColor`：`[R,G,B]` 或 `[R,G,B,A]`
  - `Padding`：`[左右, 上下]`，可选（外包 `SBox`）

- **SEditableTextBox**
  - `Text`、`HintText`、`IsReadOnly`
  - `WidthOverride` / `HeightOverride`

- **SComboBox**（静态选项）
  - `Items`（字符串或数字数组）
  - `SelectedIndex`
  - `WidthOverride` / `HeightOverride`

- **SSeparator**
  - `Orientation`：为 `Vertical`（忽略大小写）时为竖线，否则为**横向**（默认）。
  - `Thickness`
  - `Color`：`[R,G,B]` 或 `[R,G,B,A]`
  - `Padding`：可选；**须为** `[左右, 上下]` 数组（与 `SButton` 槽外包形式相同），否则不包外层 `SBox`。

- **SHorizontalBox** / **SVerticalBox**
  - `Slots`：**必填**，JSON 数组。
  - **每个槽位对象**可带：
    - `Padding`：`[左右, 上下]`（仅槽位 Padding）
    - **横向盒**：`AutoWidth`、`FillWidth`（数值或 `true`）、`HAlign`、`VAlign`
    - **纵向盒**：`AutoHeight`、`FillHeight`（数值或 `true`）、`HAlign`、`VAlign`
  - 槽内**子控件**必须且只能包含一种控件类型键，支持全部已登记控件；槽位属性与控件负载使用同一套校验流程。

- **SBorder**
  - `Color`：`[R,G,B]` 或 `[R,G,B,A]`
  - `Padding`：数值
  - `Child`：可选；若提供则为单个对象，内部再写一个控件键（递归）。省略时仅渲染边框样式，无子控件。

- **SBox**
  - `Child`：**必填**（单控件键对象）
  - `WidthOverride` / `HeightOverride` / `MinDesiredWidth` / `MinDesiredHeight`
  - `Padding`：数值或 `[左右, 上下]`
  - `HAlign` / `VAlign`

- **SImage**
  - `Texture` 或 `Image`：`UTexture2D` 对象路径字符串
  - `DesiredSize` / `ImageSize`：`[W, H]`
  - `Tint` / `ColorAndOpacity`：颜色数组
  - `Width` / `Height`：可选，非零时可外包 `SBox`

- **SAssetThumbnail**（**仅编辑器 `WITH_EDITOR`**）
  - `ObjectPath` 或 `SoftObjectPath`
  - `Width` / `Height`

- **SScrollBox**
  - `Child`：**必填**（单控件键对象）
  - `Orientation`：`Horizontal` 时为横向滚动，否则纵向

- **SListView**
  - `Items`：字符串或数字组成的数组（缺省或空则列表为空）
  - `ItemHeight`：可选；未写或 ≤0 时按 **22** 逻辑像素行高

更细的约定、错误面板与 Python 规则见 **`Source/JsonSlate/Doc/JsonSlateUsage.md`**（文中 `Content/`、`Example/`、`Public/` 等路径相对于模块根 **`Source/JsonSlate/`**，与 `JsonSlate.h` 中 `FolderPath` 一致；本文 `README` 则多用相对插件根 `JsonSlate/` 的完整路径）。

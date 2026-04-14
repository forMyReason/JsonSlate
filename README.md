# JsonSlate

> 在虚幻编辑器中用 **JSON 数据驱动实时生成 Slate UI**，且支持 Python 联动触发逻辑。

## 目录

- [模块说明](#模块说明)
- [功能概要](#功能概要)
- [编辑器里如何打开](#编辑器里如何打开)
- [默认 JSON 路径（可改）](#默认-json-路径可改)
- [已支持的控件（节选）](#已支持的控件节选)
- [依赖与环境](#依赖与环境)
- [KeyWords](#keywords)

---

## 模块说明

| 说明 | 路径 |
|------|------|
| 模块入口（`FJsonSlateModule`、`JsonFilePath` / `FolderPath` 静态默认值） | `Source/JsonSlate/Public/JsonSlate.h` |
| JSON → Slate 转换 | `Source/JsonSlate/Public/JsonToSlateWidgetConverter.h` |
| 读文件、Nomad Tab、目录监视、错误面板 | `Source/JsonSlate/Private/JsonSlate.cpp` |
| 完整 JSON 关键字、Python 规则、流程 | `Source/JsonSlate/Doc/JsonSlateUsage.md` |
| `Content/` 下样例索引 | `Source/JsonSlate/Content/README.md` |

---

## 功能概要

1. **用 JSON 描述界面**：一份配置文件描述整页布局与控件树（排列、文本、按钮、图片、列表等），顶层 JSON 必须包含 **`Root`**，其值为单棵控件树。结构约定见 `Source/JsonSlate/Doc/JsonSlateUsage.md` 与下文 **KeyWords**。
2. **保存即刷新**：只监视**当前所用配置文件所在文件夹**；该文件在磁盘保存后，下一帧刷新已打开的 JsonSlate 面板（须先打开面板）。
3. **同层多实例**：同一行或同一列中可多次放置同类控件。
4. **Python**：界面加载完成后可执行脚本，按钮点击也可触发；需启用编辑器 Python 插件；脚本放在 `Source/JsonSlate/PythonScripts/`，写法见 `Source/JsonSlate/Doc/JsonSlateUsage.md`。
5. **嵌套布局**：`SBorder`、`SScrollBox`、`SBox` 与 `SHorizontalBox`、`SVerticalBox` 等可多层嵌套组合。
6. **可选**：在配置里为 JsonSlate 面板设置自定义标题。
7. **错误提示**：文件读不到、格式非法、缺少根界面或关键字不受支持时，在面板内给出中文说明并提示路径/字段。
8. **关键字校验**：控件字段采用白名单校验（未知字段直接报错面板），便于快速定位拼写问题。
9. **`Temp/`**：目录内为 Slate 与 JSON 互转的试验工具，和主流程解耦；主能力仍是 JSON 驱动编辑器内 Slate 界面。

---

## 编辑器里如何打开

- **菜单**：关卡编辑器 → **窗口 (Window)** → **WindowLayout** 分组中的 **JsonSlate**。
- **工具栏**：关卡编辑器主工具栏 **Play** 条上的 **JsonSlate** 按钮。

> 首次打开会生成标题为 **JsonSlate** 的 Nomad 标签页，内容来自 `FJsonSlateModule::JsonFilePath`。

---

## 已支持的控件（节选）

与 `JsonToSlateWidgetConverter::CreateWidgetFromJson` 一致。

当前可写 JSON 键包括：`SCheckBox`、`STextBlock`、`SButton`、`SEditableTextBox`、`SComboBox`、`SSeparator`、`SBorder`、`SBox`、`SHorizontalBox`、`SVerticalBox`、`SImage`、`SAssetThumbnail`（仅编辑器构建）、`SScrollBox`、`SListView`。

完整字段与顺序见下文 **KeyWords**

细节与示例见 `Source/JsonSlate/Doc/JsonSlateUsage.md`、`Content/README.md`。

---

## 依赖与环境

- **运行环境**：本仓库中 `JsonSlate` 为 **Editor 类型**插件（见 `JsonSlate.uplugin`），仅在**虚幻编辑器**中加载，不参与打包后的纯运行时逻辑。
- **模块依赖**：核心为 Slate、Json、编辑器与 **DirectoryWatcher**（热重载）等；`PythonScriptPlugin` / `Python3` 供可选脚本能力，未启用 Python 时仍可仅用 JSON 出界面（不使用脚本相关字段即可）。
- **其它**：`JsonSlate.Build.cs` 还声明了 `Json`、`JsonUtilities`、`AssetRegistry` 等模块依赖；若后续裁剪依赖需同步改构建并自测。

---

## KeyWords

### 顶层 JSON（与 `GenerateSlateFromJsonFile` / `InitWidgetProperty`）

| 字段 | 说明 |
|------|------|
| `Root` | **必填**。根控件对象（内含且仅一个控件类型键，见下节匹配顺序）。 |
| `TabLabel` | 可选。Nomad 标签页标题。 |
| `InitPyCmd` | 可选。生成界面成功后执行 Python（规则见 `Source/JsonSlate/Doc/JsonSlateUsage.md` §2）。 |
| `InitTabSize` | 出现在 JSON 中但 **当前未应用**（`InitWidgetProperty` 内仍为 TODO）。 |

### 单节点控件键匹配顺序（`CreateWidgetFromJson`）

同一对象上若写了多个控件键，**按下面顺序命中第一个**（与 `if` 链一致）：

```
SCheckBox → STextBlock → SButton → SEditableTextBox → SComboBox → SSeparator → SBorder → SBox → SHorizontalBox → SVerticalBox → SImage → SAssetThumbnail → SScrollBox → SListView
```

### 各控件 JSON 字段（与实现一致）

- **SCheckBox**
  - `Content`：数组，元素为含 `STextBlock` 的对象（纵向排列）。
  - `Padding`：数值，可选。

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
  - `Orientation`（`Vertical` 或默认横向）
  - `Thickness`
  - `Color`
  - `Padding`

- **SHorizontalBox** / **SVerticalBox**
  - `Slots`：**必填**，JSON 数组。
  - **每个槽位对象**可带：
    - `Padding`：`[左右, 上下]`（仅槽位 Padding）
    - **横向盒**：`AutoWidth`、`FillWidth`（数值或 `true`）、`HAlign`、`VAlign`
    - **纵向盒**：`AutoHeight`、`FillHeight`（数值或 `true`）、`HAlign`、`VAlign`
  - 槽内**子控件**（每槽仅一种，与代码分支一致）：`STextBlock`、`SButton`、`SEditableTextBox`、`SComboBox`、`SSeparator`、`SBorder`、`SHorizontalBox`、`SVerticalBox`、`SImage`、`SAssetThumbnail`、`SScrollBox`、`SListView`、`SBox`
  - **说明**：槽位数组**不包含** `SCheckBox` 分支；若需要 `SCheckBox`，请放在 `SBorder` / `SBox` / `SScrollBox` 的 **`Child`** 等递归路径中（`Child` 仍走完整 `CreateWidgetFromJson`）。

- **SBorder**
  - `Color`：`[R,G,B]` 或 `[R,G,B,A]`
  - `Padding`：数值
  - `Child`：单个对象，内部再写一个控件键（递归）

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
  - `Items`：字符串或数字组成的数组
  - `ItemHeight`：可选

更细的约定、错误面板与 Python 规则见 **`Source/JsonSlate/Doc/JsonSlateUsage.md`**（文中路径均相对于本插件根目录 `JsonSlate/`）。

# JsonSlate Schema 维护指南

本文给未来维护者说明：**如何修改 `JsonSlate.schema.json`，以及应该改哪里**。

> 结论先说：不要手改 `JsonSlate.schema.json`，应修改生成来源并重新生成。

---

## 文件关系（先理解这一张图）

- 运行时关键字来源：`Source/JsonSlate/Private/JsonToSlateWidgetConverter.cpp`（相对含 `JsonSlate.uplugin` 的 Git 根）
  - 关键函数：`GetAllowedWidgetFields`
- Schema 生成器：`Source/JsonSlate/Content/Tools/generate_jsonslate_schema.py`
- 生成结果：`Source/JsonSlate/Content/JsonSlate.schema.json`
- 静态回归：`Source/JsonSlate/Content/Tools/run_jsonslate_regression.py`
  - 直接复用生成器的 `build_schema`，不再另维护控件、Slot 或字段类型清单

也就是说：

1. C++ 决定“支持哪些控件/字段”
2. Python 决定“字段类型、必填项、Slot 规则、模板骨架、提示行为”
3. 最后生成 JSON Schema；回归脚本使用同一份内存 Schema 校验正反例

---

## 常用命令

在含 `JsonSlate.uplugin` 的 Git 仓库根执行（与 `.github/workflows/ci.yml` 一致）：

- 生成/更新 schema
  - `powershell -ExecutionPolicy Bypass -File Source/JsonSlate/Content/Tools/update_jsonslate_schema.ps1`
- 仅检查 schema 是否过期（CI 推荐）
  - `powershell -ExecutionPolicy Bypass -File Source/JsonSlate/Content/Tools/update_jsonslate_schema.ps1 -Check`
- 直接调用 Python 生成器
  - `python Source/JsonSlate/Content/Tools/generate_jsonslate_schema.py`
- 运行静态回归
  - `python Source/JsonSlate/Content/Tools/run_jsonslate_regression.py`

嵌入 monorepo 的 `JsonSlate/` 子目录时，在 monorepo 根执行并为路径加上 `JsonSlate/` 前缀。

---

## 你该改哪里

### 1. 新增/删除控件字段（关键字）

改 `JsonToSlateWidgetConverter.cpp` 的 `GetAllowedWidgetFields`：

- 例如 `SButtonFields`、`SBoxFields`、`SImageFields` 这些集合
- 修改后重新运行生成脚本，schema 会自动同步新增/删除字段

### 2. 修改字段类型规则

改 `generate_jsonslate_schema.py` 的 `field_schema(widget, field)`：

- 这里控制字段是 `string/number/boolean/array/object`
- 例如：
  - `Padding` 在不同控件可映射为 number 或数组
  - `Color`、`FontColor` 使用 `number3or4`
  - `HAlign/VAlign` 使用枚举

如果某字段类型不符合预期，优先看这个函数。

### 3. 修改自动补全模板（骨架）

改 `generate_jsonslate_schema.py` 的 `widget_skeleton(widget)`：

- 每个控件骨架都在这个字典里
- 例如 `SButton` 的默认模板字段与默认值
- 返回 `None` 代表该控件不提供模板

当前策略说明：

- **`defaultSnippets`（VSCode / Cursor）**：`SBorder` 在 `widget_skeleton` 中仍**不提供** Schema 插入模板（避免误导固定结构）；Rider 侧另有 **14 控件** Live Templates（含 `SBorder`），见 `Doc/RIDER_LIVE_TEMPLATES.md`。安装脚本会校验模板数量与 `GetAllowedWidgetFields` 一致。
- `slotItem` 不提供“整段 Slot 模板”，只提供控件键值模板

### 4. 修改模板出现的位置（defaultSnippets）

`generate_jsonslate_schema.py` 中有三处 `defaultSnippets`：

- `build_widget_wrapper`：顶层对象里提示 “`SButton skeleton`” 这种整段模板
- `build_slot_item`：Slot 内提示 “`SButton in slot`”
- `build_widget_definitions`：在 `"SButton": <value>` 的值位置提示 “`SButton payload`”

如果你觉得模板太多/太少，可以在这三处调整。

---

## 推荐修改流程（每次都照做）

1. 改 C++ 关键字（如有）
2. 改 Python 生成规则（类型/模板）
3. 运行：
   - `update_jsonslate_schema.ps1`
4. 打开 `Dev/*.json` 手测补全
5. 运行：
   - `update_jsonslate_schema.ps1 -Check`
   - `run_jsonslate_regression.py`
6. 提交变更（建议 C++ 与 schema 同一提交）

---

## 常见问题排查

### 只看到字段名，看不到模板

先检查：

- 当前 JSON 是否语法正确（多一个 `}` 会严重影响提示）
- 当前光标是否在“对象值位置”
- 是否在 `slotItem` 语境（与顶层语境不同）

然后：

- `Developer: Reload Window` 重新加载编辑器（schema 缓存可能未刷新）

---

<a id="schema-ide"></a>

### 不同 IDE 下如何让 schema 生效（Rider / VSCode / Cursor）

#### 通用做法（推荐）

在 JSON 文件里保留 `$schema` 字段，例如：

```json
{
  "$schema": "../JsonSlate.schema.json"
}
```

这样同一份文件在不同编辑器中都更容易自动识别。

#### VSCode / Cursor

Schema 映射由版本库内的配置文件提供：

- 工作区为**本插件 Git 根**（含 `JsonSlate.uplugin`）时：`.vscode/settings.json`（匹配 `Source/JsonSlate/Content/**/*.json`）。
- 工作区为**嵌入 monorepo 的父仓库根**时：父级 `.vscode/settings.json`（常见匹配 `JsonSlate/Source/JsonSlate/Content/**/*.json`，例如历史布局 `L_UnrealPlugins`）。

若仍未生效，可手动检查：

- 是否用上述其一作为 Cursor/VSCode 的「文件夹」根打开（只打开更深层的子目录时 `fileMatch` 可能对不上）
- `fileMatch` 是否覆盖当前 JSON 的相对路径
- 执行 `Developer: Reload Window` 刷新缓存

#### Rider

若 `$schema` 未自动生效，可手动配置：

1. 打开 `Settings`
2. 进入 `Languages & Frameworks` -> `Schemas and DTDs` -> `JSON Schema Mappings`
3. 新增一个本地 schema，指向仓库内的 `Source/JsonSlate/Content/JsonSlate.schema.json`（monorepo 嵌入时路径前加 `JsonSlate/`）。
4. 添加文件匹配模式：`Source/JsonSlate/Content/**/*.json`（嵌入时同理加 `JsonSlate/` 前缀）。

配置后重新打开 JSON 文件，补全与校验应生效。

### 改了 C++ 字段，但 schema 没变化

通常原因：

- 忘了重新生成 schema
- `GetAllowedWidgetFields` 的写法偏离当前解析正则（生成器依赖该结构）

可先运行：

- `python Source/JsonSlate/Content/Tools/generate_jsonslate_schema.py --check`

### 想临时手改 schema 可以吗

可以，但**不建议**。下次执行生成脚本会被覆盖。  
正确做法是改生成器，再生成。

---

## 维护原则（建议）

- 运行时真实支持什么，schema 就写什么（避免“提示可写但运行时报错”）
- 模板只放常用、低歧义控件
- 节点与 Slot 使用共享的 `exactlyOneWidget` 约束，确保多控件键始终被拒绝
- 水平/垂直 Slot 分别使用 `horizontalSlotItem` / `verticalSlotItem`，与运行时元字段白名单一致

---

如需进一步降低维护成本，可继续把 `field_schema` 拆成“按控件的独立映射表”，让非 Python 熟悉者也能快速编辑。

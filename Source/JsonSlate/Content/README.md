# Content 目录说明

以下为 **JSON → Slate** 测试样例的**文件一览**。编号约定：**`Feature/`** 为 `01`–`11`（基础与单控件）；**`Complex/`** 为 `09`–`18`（复杂工作流，与 Feature 编号有重叠仅为命名习惯）。

将 `JsonSlate.h` 中 **`FJsonSlateModule::JsonFilePath`** 指向对应文件后，在编辑器中打开 JsonSlate 插件 Tab 即可预览。所有样例均使用根字段 **`Root`**（与 `GenerateSlateFromJsonFile` 中 `HasField("Root")` 一致）。

**默认入口（代码中的初始值）**：`JsonSlate.h` 里 `JsonFilePath = FolderPath + "PythonBridgeDemo.json"`，即本目录下的 **`PythonBridgeDemo.json`**。若需试用其它样例，请在 `JsonSlate.h` 中把 `JsonFilePath` 改为例如 `FolderPath + "Feature/01_MinHorizontal.json"`，或指向 `../Example/MiniExample.json`（注意热重载监视的是该文件**所在目录**）。

**加载失败时**：若路径无效、JSON 语法错、或缺少 `Root`，面板会显示 **`[错误类型]`** 中文说明与当前路径，而非空白；详见 `Doc/JsonSlateUsage.md` **第 4 节**。

**Python 联动**：`InitPyCmd` / 按钮 `OnClick` 支持 `PythonScripts/` 下 `.py` 文件或内联代码，详见 `Doc/JsonSlateUsage.md` 第 2 节；完整联调示例见本目录下的 `PythonBridgeDemo.json`。

## 基础与特性样例（`Feature/`）


| 文件                                 | 场景简述                                                                    |
| ---------------------------------- | ----------------------------------------------------------------------- |
| `Feature/01_MinHorizontal.json`    | 最小横向布局：`TabLabel`、`SHorizontalBox`、`STextBlock`、`SButton`、`槽位 Padding`。 |
| `Feature/02_VerticalNested.json`   | 纵向嵌套横向：`SVerticalBox` 内嵌 `SHorizontalBox`、多按钮与 `ButtonColor`。           |
| `Feature/03_TextBlockStyles.json`  | 文本样式：`FontSize`、`FontStyle`、`FontColor`（RGBA）、`HAlign`/`VAlign`、横排多列文本。 |
| `Feature/04_RootCheckBox.json`     | 根级 `SCheckBox`：`Content` 数组内多条 `STextBlock`；可与 `Padding` 同用。            |
| `Feature/05_BorderHorizontal.json` | `SBorder`（`Color`、`Padding`）；横向槽位示例（纵向槽位亦支持 `SBorder`）。                 |
| `Feature/06_RootVerticalBox.json`  | 根为 `SVerticalBox`：纵向按钮与对齐、`ButtonColor`。                                |
| `Feature/07_MixedLayout.json`      | 混合布局：横向分栏 + 纵向区块 + 内层横向按钮组。                                             |
| `Feature/08_InitPyCmd.json`        | 根级 `InitPyCmd`：打开面板时执行 Python；简单纵向布局（无 `OnClick`）。                      |
| `Feature/09_SImage.json`           | `SImage`：`Texture`/`Image`、`DesiredSize`/`ImageSize`、`Tint`；引擎白贴图 + 并排说明。        |
| `Feature/10_SScrollBox.json`       | `SScrollBox`：`Child` 内嵌 `SVerticalBox` 长列表、`Orientation`；底部提示宿主高度与滚动条。   |
| `Feature/11_SListView.json`        | `SListView`：`Items` 字符串列表、`ItemHeight`；模拟检查结果行 + 图例横排说明。                 |


## 工作流向复杂样例（`Complex/`，编号自 `09` 起）


| 文件                                       | 场景简述                                                   |
| ---------------------------------------- | ------------------------------------------------------ |
| `Complex/09_ContentBrowserWorkflow.json` | 内容浏览器 / 资源管理：三栏（`SListView` 目录与资产表、统一工具栏与筛选、`SImage` 预览占位、右侧操作）。 |
| `Complex/10_BuildCookDeploy.json`        | 构建 / Cook / 部署：平台选择、管线按钮、分步进度与日志区、中止与导出。               |
| `Complex/11_ReleaseQA_Checklist.json`    | 发版 / QA Release Gate：阻断项与建议项、签核区、多组操作按钮。               |
| `Complex/12_MultiplayerSession.json`     | 联机 / 会话：服务器列表与详情、房间操作、队伍分列。                            |
| `Complex/13_MaterialLiveTune.json`       | 材质调参工具向：参数分组、色块占位条、质量档与 Shader 相关按钮；含 `InitPyCmd`。     |
| `Complex/14_AnimationSequencer.json`     | 动画 / Sequencer 与 Notify：序列信息、Notify 轨道行、预览与调试操作区（三栏）。  |
| `Complex/15_VFXBudgetNiagara.json`       | VFX / Niagara 与性能预算：发射器占用、平台档、批处理建议、Debugger 摘要区。      |
| `Complex/16_LightingBuild.json`          | 光照烘焙：关卡上下文、Lightmass / Lumen / 反射捕获行、构建与告警统计（三栏）。      |
| `Complex/17_DataTableLocalization.json`  | 数据表与本地化：导入导出、多行 Key 状态、校验规则、Cook 语言包操作（双栏 + 底栏）。       |
| `Complex/18_SourceControlReview.json`    | 版本管理 / 提交审查：变更列表、待提交文件与 diff 条、说明区与提交动作；含 `InitPyCmd`。 |


## 其它

- `PythonBridgeDemo.json`：`InitPyCmd` + `OnClick` 与 `PythonScripts/` 联调示例（非 `Feature/` 编号系列）。
- `Source/JsonSlate/PythonScripts/`：由 `GetPythonScriptsDirectory()` 解析、供 `.py` 文件名引用。
- `../Example/MiniExample.json`：可选入门/嵌套示例；默认 `JsonFilePath` 已指向同目录 `PythonBridgeDemo.json`，改用 MiniExample 时请在 `JsonSlate.h` 中修改。
- `current.json`：开发与调试用的当前布局草稿（非 `01`–`18` 系列）。
- `Dev/`：早期或单项控件试验 JSON，结构与上述系列不一定一致（`UILayout.json` 已使用 `Root`，与当前约定一致）。

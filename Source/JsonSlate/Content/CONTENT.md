# Content 目录说明

本目录是 `JsonSlate` 的 JSON 样例集合。将 `JsonSlate.h` 中 `FJsonSlateModule::JsonFilePath` 指向目标 JSON 后，打开 JsonSlate Tab 即可预览。

- 默认入口：`PythonBridgeDemo.json`（`JsonFilePath = FolderPath + "PythonBridgeDemo.json"`，定义见 `Public/JsonSlate.h`）。
- **页面级** JSON（默认入口、`Preset/`、`Complex/`、`Dev/Template.json` 等）以 `**Root`** 为内容根；`**Dev/*.json**`（除 `Template.json`）为单控件参考片段，不含外层 `Root`。
- 热重载监听 `**JsonFilePath` 所指文件所在目录**。

## Dev/

`Dev/`：各已支持控件的参考 JSON（以单控件为主，少量含组合）。

联调以 `Dev/Template.json` 为入口：将 `Dev/*.json` 中的控件定义并入 `Root.SBorder.Child`（约定见 `_Note`），并使 `JsonFilePath` 指向该文件。

- `SAssetThumbnail`
- `SBorder`
- `SBox`
- `SButton`
- `SCheckBox`
- `SComboBox`
- `SEditableTextBox`
- `SHorizontalBox`
- `SImage`
- `SListView`
- `SScrollBox`
- `SSeparator`
- `STextBlock`
- `SVerticalBox`


与 `JsonToSlateWidgetConverter` 行为对齐时请注意：

- `**SAssetThumbnail`**：完整缩略图仅在 **编辑器构建**（`WITH_EDITOR`）下可用；打包/非编辑器目标会退化为提示用 `STextBlock`，不会加载真实缩略图。
- `**SCheckBox` 与 `Slots`**：`SHorizontalBox` / `SVerticalBox` 的 `Slots` 数组项**不能**把 `SCheckBox` 当作该对象上的唯一顶层键（槽位解析链未包含它）。需要放进横向/竖向布局时，请外包一层会走通用 `Child` 解析的容器（例如 `SBox`、`SBorder`、`SScrollBox` 的 `Child`），再在子对象里写 `SCheckBox`。

## Preset/

`Preset/` 文件夹提供了若干可直接复用的页面配色方案与风格模板（如 `Band`、`Ember`、`Lunar`、`Polish`、`Tide`、`Triptych`、`Sidebar`）。

## Complex/

`Complex/` 中的样例仍处于**开发初期**：主要面向**游戏研发管线**（构建、资源、协作、工具链等）相关的界面示意，结构与文案会持续调整，**不代表最终定稿**。若你有更贴近实际管线的布局、命名或交互想法，欢迎直接提交 **Pull Request** 一起完善。


| 文件                                       | 场景简述                |
| ---------------------------------------- | ------------------- |
| `Complex/09_ContentBrowserWorkflow.json` | 内容浏览器 / 资源管理三栏布局。   |
| `Complex/10_BuildCookDeploy.json`        | 构建 / Cook / 部署流程。   |
| `Complex/11_ReleaseQA_Checklist.json`    | 发版 QA 检查与签核。        |
| `Complex/12_MultiplayerSession.json`     | 联机会话管理。             |
| `Complex/13_MaterialLiveTune.json`       | 材质参数调优。             |
| `Complex/14_AnimationSequencer.json`     | 动画 / Sequencer 工作流。 |
| `Complex/15_VFXBudgetNiagara.json`       | VFX 预算与诊断。          |
| `Complex/16_LightingBuild.json`          | 光照构建流程。             |
| `Complex/17_DataTableLocalization.json`  | 数据表与本地化流程。          |
| `Complex/18_SourceControlReview.json`    | 版本审查与提交确认。          |


## Tools/

`JsonSlate.schema.json` 可由脚本自动生成，避免手工维护关键字列表。
详细维护说明见：`../Doc/SCHEMA_MAINTENANCE.md`。

以下 **PowerShell / Python** 命令与仓库主 `README.md` 一致：默认在 **L_UnrealPlugins 仓库根目录**（包含 `JsonSlate/` 子目录的那一层）下执行。若你当前目录已是插件根目录 `JsonSlate/`，请去掉命令里路径最前面的 `JsonSlate/` 前缀。

- 生成/更新 Schema：
  - `powershell -ExecutionPolicy Bypass -File JsonSlate/Source/JsonSlate/Content/Tools/update_jsonslate_schema.ps1`
- 仅检查是否最新（适合 CI）：
  - `powershell -ExecutionPolicy Bypass -File JsonSlate/Source/JsonSlate/Content/Tools/update_jsonslate_schema.ps1 -Check`
- 安装 pre-commit（自动更新并 `git add` Schema）：
  - `powershell -ExecutionPolicy Bypass -File JsonSlate/Source/JsonSlate/Content/Tools/install_precommit_hook.ps1`
  - 若本地已有其他 pre-commit，可用 `-Force` 覆盖：`...install_precommit_hook.ps1 -Force`
- Rider Live Templates（一键安装）：
  - `powershell -ExecutionPolicy Bypass -File JsonSlate/Source/JsonSlate/Content/Tools/install_rider_live_templates.ps1`
  - 详细说明见：`../Doc/RIDER_LIVE_TEMPLATES.md`

Schema 生成脚本来源：`Tools/generate_jsonslate_schema.py`，会解析 `Source/JsonSlate/Private/JsonToSlateWidgetConverter.cpp` 中 `GetAllowedWidgetFields` 的控件与字段集合（路径相对于 **插件根目录** `JsonSlate/`）。

## Regression/

回归测试目录，包含 JSON 结构回归样例（`valid/` 与 `invalid/`）。

- 执行命令：
  - `python JsonSlate/Source/JsonSlate/Content/Tools/run_jsonslate_regression.py`
- 详细说明：
  - `Regression/README.md`

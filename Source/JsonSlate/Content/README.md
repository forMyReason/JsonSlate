# Content 目录说明

本目录是 `JsonSlate` 的 JSON 样例集合。将 `JsonSlate.h` 中 `FJsonSlateModule::JsonFilePath` 指向目标 JSON 后，打开 JsonSlate Tab 即可预览。

- 默认入口：`PythonBridgeDemo.json`（`JsonFilePath = FolderPath + "PythonBridgeDemo.json"`）。
- 所有样例均按 `Root` 作为根节点组织。
- 热重载监听的是 **当前 JSON 所在目录**。

## Dev

`Dev/` 里提供了每种已支持 widget 的 JSON 写法示例（包含单控件与部分组合示例）。

将任一示例内容复制到 `Dev/Template.json`，保存后即可看到窗口内容自动更新效果。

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


## Preset

`Preset/` 文件夹提供了若干可直接复用的页面配色方案与风格模板（如 `Band`、`Ember`、`Lunar`、`Polish`、`Tide`、`Triptych`、`Sidebar`）。

## Complex

| 文件 | 场景简述 |
| --- | --- |
| `Complex/09_ContentBrowserWorkflow.json` | 内容浏览器 / 资源管理三栏布局。 |
| `Complex/10_BuildCookDeploy.json` | 构建 / Cook / 部署流程。 |
| `Complex/11_ReleaseQA_Checklist.json` | 发版 QA 检查与签核。 |
| `Complex/12_MultiplayerSession.json` | 联机会话管理。 |
| `Complex/13_MaterialLiveTune.json` | 材质参数调优。 |
| `Complex/14_AnimationSequencer.json` | 动画 / Sequencer 工作流。 |
| `Complex/15_VFXBudgetNiagara.json` | VFX 预算与诊断。 |
| `Complex/16_LightingBuild.json` | 光照构建流程。 |
| `Complex/17_DataTableLocalization.json` | 数据表与本地化流程。 |
| `Complex/18_SourceControlReview.json` | 版本审查与提交确认。 |

## 其它

- `current.json`：当前调试中的临时布局草稿。
- `AllKeywordsDemo.json`：关键字段覆盖样例。
- `../Example/MiniExample.json`：插件目录外的可选入门示例。
- Python 联动（`InitPyCmd` / `OnClick`）依赖 `Source/JsonSlate/PythonScripts/` 与 Python 插件。

## Json Schema 自动生成

`JsonSlate.schema.json` 可由脚本自动生成，避免手工维护关键字列表。
详细维护说明见：`../Doc/SCHEMA_MAINTENANCE.md`。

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

Schema 生成脚本来源：`Tools/generate_jsonslate_schema.py`，会解析 `Private/JsonToSlateWidgetConverter.cpp` 中 `GetAllowedWidgetFields` 的控件与字段集合。

## 回归测试

`Regression/` 目录包含 JSON 结构回归样例（`valid/` 与 `invalid/`）。

- 执行命令：
  - `python JsonSlate/Source/JsonSlate/Content/Tools/run_jsonslate_regression.py`
- 详细说明：
  - `Regression/README.md`

# JsonSlate — Agent 速查

面向在本仓库内协作的 AI：完整功能说明以根目录 `README.md` 为准；本节只保留路径、命令与约束摘要（最后同步梳理：2026-12-26）。

## 定位

- **项目定位**：一个 Schema 驱动、适合人与 AI 共同编写的 Unreal 编辑器工具 UI 框架。这是当前定位，不是未来目标。
- **插件根目录**：与本文件同目录（含 `JsonSlate.uplugin`、`Source/`）。
- **默认 JSON 路径**：`Source/JsonSlate/Public/JsonSlate.h` 中 `FJsonSlateModule::JsonFilePath`（默认 `Content/PythonBridgeDemo.json`，相对模块根 `Source/JsonSlate/`）。
- **路径写法**：`README.md` 多用相对插件根 `JsonSlate/` 的完整路径；`JsonSlateUsage.md` 多用相对模块根 `Source/JsonSlate/` 的简写（`Content/`、`Example/` 等）。
- **JSON → Slate**：`Source/JsonSlate/Private/JsonToSlateWidgetConverter.cpp`（`CreateWidgetFromJson`、`GetAllowedWidgetFields`）。

## 文档地图

| 需求 | 路径 |
|------|------|
| 功能、控件清单、命令 | `README.md` |
| JSON / Python 行为与关键字表 | `Source/JsonSlate/Doc/JsonSlateUsage.md` |
| Schema 生成与 IDE | `Source/JsonSlate/Doc/SCHEMA_MAINTENANCE.md` |
| Rider Live Templates | `Source/JsonSlate/Doc/RIDER_LIVE_TEMPLATES.md` |
| `Content/` 样例索引 | `Source/JsonSlate/Content/CONTENT.md` |
| 回归套件 | `Source/JsonSlate/Content/Regression/README.md` |

## 命令（在含 `JsonSlate.uplugin` 的 Git 仓库根执行）

与 `.github/workflows/ci.yml` 一致；当前远程为独立插件仓 `forMyReason/JsonSlate`。

- 生成/更新 Schema：`powershell -ExecutionPolicy Bypass -File Source/JsonSlate/Content/Tools/update_jsonslate_schema.ps1`
- 仅检查 Schema 是否过期：同上，追加 `-Check`
- 回归：`python Source/JsonSlate/Content/Tools/run_jsonslate_regression.py`
- UE Automation：在已编译插件的 UE 5.4 宿主工程中运行 `JsonSlate` 测试组；命令行示例见 `README.md#回归测试套件`。
- 可选（`Source/JsonSlate/Content/Tools/`）：`install_precommit_hook.ps1`（提交前自动更新 Schema）、`install_rider_live_templates.ps1`

若插件作为子目录嵌入 monorepo（例如 `L_UnrealPlugins/JsonSlate/`），在 monorepo 根执行，并在上述路径前加 `JsonSlate/`。

## 约束

- **勿手改** `Source/JsonSlate/Content/JsonSlate.schema.json`；改 `JsonToSlateWidgetConverter.cpp` 或 `generate_jsonslate_schema.py` 后重新生成。
- 控件与字段以 C++ 白名单为准；更新关键字后同步 `JsonSlateUsage.md`、Schema 流程与回归预期。
- **开发与文档基线**：UE 5.4（见 `README.md` 兼容性说明）。
- **Python 长耗时**：框架不自动分帧；脚本用 `Source/JsonSlate/PythonScripts/jsonslate_deferred.py`，规则见 `Source/JsonSlate/Doc/JsonSlateUsage.md` §2.6。

## IDE：JSON Schema 映射

- 工作区为本插件 Git 根（含 `JsonSlate.uplugin`）：`.vscode/settings.json`
- 工作区为嵌入 monorepo 的父仓库根：父级 `.vscode/settings.json`（`fileMatch` 通常带 `JsonSlate/` 前缀，见 `SCHEMA_MAINTENANCE.md`）

细节见 `Source/JsonSlate/Doc/SCHEMA_MAINTENANCE.md` 中锚点 `#schema-ide`。

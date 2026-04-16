# JsonSlate Regression Suite

该目录用于 JSON 结构回归测试，目标是防止关键字/字段规则改动后出现静默回退。

## 目录

- `valid/`：应当通过的样例
- `invalid/`：应当失败的样例

## 运行方式

在仓库根目录执行：

```powershell
python JsonSlate/Source/JsonSlate/Content/Tools/run_jsonslate_regression.py
```

## 当前校验覆盖

- 顶层键约束（`Root` 必填）
- 控件关键字识别（与 `GetAllowedWidgetFields` 解析结果一致）
- 控件字段白名单
- `Child` 递归结构
- `Slots` 必须是数组、槽位对象结构
- `SCheckBox.Content` 当前实现约束

> 说明：该脚本是轻量回归校验，不依赖第三方库；主要覆盖当前运行时关键路径，适合作为本地快速检查与 CI 前置检查。

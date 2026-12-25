# JsonSlate Regression Suite

该目录用于 JSON 结构回归测试，目标是防止关键字/字段规则改动后出现静默回退。

## 目录

- `valid/`：应当通过的样例
- `invalid/`：应当失败的样例

## 运行方式

在含 `JsonSlate.uplugin` 的 Git 仓库根执行：

```powershell
python Source/JsonSlate/Content/Tools/run_jsonslate_regression.py
```

## 当前校验覆盖

- 顶层元字段与 `Root` 必填约束
- 控件关键字、字段白名单与字段类型（与 Schema 生成器共用契约）
- 每个节点及 Slot 必须且只能包含一个控件键
- `Child` 递归结构与嵌套字段白名单
- `Slots` 类型、必填约束及水平/垂直 Slot 元字段隔离
- `SCheckBox.Content` 当前实现约束

> 说明：该脚本直接调用 `generate_jsonslate_schema.py` 构建同一份内存 Schema，再用内置的 JSON Schema 子集校验器执行回归，不依赖第三方库，适合作为本地快速检查与 CI 前置检查。脚本另含 Python 安全边界与发布资源的静态契约检查，但不替代 UE 编译或编辑器 Automation 测试。

## UE Automation 测试

真实 Slate 构造测试位于 `Source/JsonSlate/Private/Tests/JsonSlateWidgetConverterTests.cpp`，测试组为 `JsonSlate.Converter`。在已安装并编译插件的 UE 5.4 宿主工程中，通过 Session Frontend 或根目录 `README.md` 的命令行示例运行。

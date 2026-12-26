#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"
#include "Dom/JsonObject.h"

/** JSON → Slate 的公开入口。控件工厂仅作为模块内部实现。 */
class JSONSLATE_API FJsonToSlateWidgetConverter
{
public:
	/** 从包含且仅包含一个控件类型键的 JSON 对象创建控件树。 */
	static TSharedRef<SWidget> CreateWidgetFromJson(const TSharedPtr<FJsonObject>& JsonObject);

	// 插件内 PythonScripts 目录（绝对路径）
	static FString GetPythonScriptsDirectory();

	/**
	 * 异步执行 Python（投递到 Game Thread 任务图，立即返回，不阻塞 Slate UI）。
	 * 若以 .py 结尾则从 GetPythonScriptsDirectory() 加载文件内容再执行，否则将整段字符串当作 Python 源码执行。
	 * 返回 true 表示已通过校验并已排队；实际执行结果见 Output Log。校验失败或未授权时返回 false。
	 * 脚本或桥接层异常仅打日志，不向上抛出，不影响 Tab/按钮界面。
	 * 需在 DefaultGame.ini [JsonSlate] 编译期 bEnablePythonSupport=True、运行时 bAllowPythonExecution=True。
	 */
	static bool ExecPythonSpecification(const FString& Spec);

private:
	static TSharedRef<SWidget> CreateSCheckBoxFromJson(const TSharedPtr<FJsonObject>& CheckBoxJson);
	static TSharedRef<SWidget> CreateSTextBlockFromJson(const TSharedPtr<FJsonObject>& TextBlockJson);
	static TSharedRef<SWidget> CreateSButtonFromJson(const TSharedPtr<FJsonObject>& ButtonJson);
	static TSharedRef<SWidget> CreateSEditableTextBoxFromJson(const TSharedPtr<FJsonObject>& EditableTextBoxJson);
	static TSharedRef<SWidget> CreateSComboBoxFromJson(const TSharedPtr<FJsonObject>& ComboBoxJson);
	static TSharedRef<SWidget> CreateSSeparatorFromJson(const TSharedPtr<FJsonObject>& SeparatorJson);
	static TSharedRef<SWidget> CreateSHorizontalBoxFromJson(const TSharedPtr<FJsonObject>& HorizontalBoxJson);
	static TSharedRef<SWidget> CreateSVerticalBoxFromJson(const TSharedPtr<FJsonObject>& VerticalBoxJson);
	static TSharedRef<SWidget> CreateSBorderFromJson(const TSharedPtr<FJsonObject>& BorderJson);
	static TSharedRef<SWidget> CreateSBoxFromJson(const TSharedPtr<FJsonObject>& BoxJson);
	static TSharedRef<SWidget> CreateSImageFromJson(const TSharedPtr<FJsonObject>& ImageJson);
	static TSharedRef<SWidget> CreateSAssetThumbnailFromJson(const TSharedPtr<FJsonObject>& ThumbnailJson);
	static TSharedRef<SWidget> CreateSScrollBoxFromJson(const TSharedPtr<FJsonObject>& ScrollJson);
	static TSharedRef<SWidget> CreateSListViewFromJson(const TSharedPtr<FJsonObject>& ListJson);

	static TSharedRef<SWidget> CreateWidgetFromJsonInternal(
		const TSharedPtr<FJsonObject>& JsonObject,
		const TSet<FString>* AdditionalNodeFields);
};

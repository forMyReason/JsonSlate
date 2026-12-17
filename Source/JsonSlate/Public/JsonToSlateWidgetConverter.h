#pragma once

#include "CoreMinimal.h"
#include "Widgets/SWidget.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBox.h"
#include "Dom/JsonObject.h"
#include "Internationalization/Text.h"

class FJsonToSlateWidgetConverter
{
public:
	// 主转换函数 - 从 JSON 直接创建 Slate 控件
	static TSharedRef<SWidget> CreateWidgetFromJson(const TSharedPtr<FJsonObject>& JsonObject);

	// 插件内 PythonScripts 目录（绝对路径）
	static FString GetPythonScriptsDirectory();

	/**
	 * 执行 Python：若以 .py 结尾则从 GetPythonScriptsDirectory() 加载文件内容再执行，否则将整段字符串当作 Python 源码执行。
	 * 需在 Build.cs 启用 Python 支持，并在项目 DefaultGame.ini 中显式设置 [JsonSlate] bAllowPythonExecution=True；失败时写日志。
	 */
	static bool ExecPythonSpecification(const FString& Spec);

	// SCheckBox
	static TSharedRef<SWidget> CreateSCheckBoxFromJson(const TSharedPtr<FJsonObject>& CheckBoxJson);

	// STextBlock
	static TSharedRef<SWidget> CreateSTextBlockFromJson(const TSharedPtr<FJsonObject>& TextBlockJson);

	// SButton
	static TSharedRef<SWidget> CreateSButtonFromJson(const TSharedPtr<FJsonObject>& ButtonJson);

	// SEditableTextBox
	static TSharedRef<SWidget> CreateSEditableTextBoxFromJson(const TSharedPtr<FJsonObject>& EditableTextBoxJson);

	// SComboBox（静态 Items）
	static TSharedRef<SWidget> CreateSComboBoxFromJson(const TSharedPtr<FJsonObject>& ComboBoxJson);

	// SSeparator
	static TSharedRef<SWidget> CreateSSeparatorFromJson(const TSharedPtr<FJsonObject>& SeparatorJson);
	
	// SHorizontalBox & SVerticalBox
	static TSharedRef<SWidget> CreateSHorizontalBoxFromJson(const TSharedPtr<FJsonObject>& HorizontalBoxJson);
	static TSharedRef<SWidget> CreateSVerticalBoxFromJson(const TSharedPtr<FJsonObject>& VerticalBoxJson);

	// SBorder（可选 Child 子控件）
	static TSharedRef<SWidget> CreateSBorderFromJson(const TSharedPtr<FJsonObject>& BorderJson);

	// SBox（Child 单控件；可选 WidthOverride / MinDesiredWidth 等）
	static TSharedRef<SWidget> CreateSBoxFromJson(const TSharedPtr<FJsonObject>& BoxJson);

	// SImage（纹理 SoftObjectPath / 资源路径）
	static TSharedRef<SWidget> CreateSImageFromJson(const TSharedPtr<FJsonObject>& ImageJson);

	// SAssetThumbnail（编辑器资产缩略图；ObjectPath 如 /Game/A/B.AssetName）
	static TSharedRef<SWidget> CreateSAssetThumbnailFromJson(const TSharedPtr<FJsonObject>& ThumbnailJson);

	// SScrollBox（单个子控件 Child）
	static TSharedRef<SWidget> CreateSScrollBoxFromJson(const TSharedPtr<FJsonObject>& ScrollJson);

	// SListView（字符串列表 Items）
	static TSharedRef<SWidget> CreateSListViewFromJson(const TSharedPtr<FJsonObject>& ListJson);

private:
	// TODO: 设置控件属性
	static void SetCommonProperties(const TSharedPtr<FJsonObject>& JsonObject, TSharedRef<SWidget> Widget);
};
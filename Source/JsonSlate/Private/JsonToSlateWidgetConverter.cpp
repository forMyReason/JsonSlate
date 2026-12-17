#include "JsonToSlateWidgetConverter.h"
#include "JsonSlateErrorPanel.h"
#include "PythonScriptPlugin/Private/PythonScriptPlugin.h"
#include "Styling/SlateStyleRegistry.h"
#include "Styling/CoreStyle.h"
#include "Interfaces/IPluginManager.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "Widgets/Layout/SBox.h"
#include "SlateBasics.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Input/SComboBox.h"
#include "Widgets/Layout/SSeparator.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Views/SListView.h"
#include "Widgets/Views/STableRow.h"
#include "Engine/Texture2D.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/SoftObjectPath.h"
#include "Math/UnrealMathUtility.h"

#if WITH_EDITOR
#include "AssetThumbnail.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Modules/ModuleManager.h"
#endif

/** 持有 FSlateBrush，避免 SImage 悬空指针 */
class SJsonImageWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SJsonImageWidget) {}
		SLATE_ARGUMENT(UTexture2D*, Texture)
		SLATE_ARGUMENT(FVector2D, DesiredSize)
		SLATE_ARGUMENT(bool, bHasTint)
		SLATE_ARGUMENT(FLinearColor, Tint)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		UTexture2D* Tex = InArgs._Texture;
		const FVector2D Size = InArgs._DesiredSize;
		const bool bTint = InArgs._bHasTint;
		const FLinearColor TintColor = InArgs._Tint;

		Brush.SetResourceObject(Tex);
		Brush.DrawAs = ESlateBrushDrawType::Image;
		if (Size.X > 0.f && Size.Y > 0.f)
		{
			Brush.ImageSize = Size;
		}

		TSharedRef<SImage> Img = SNew(SImage).Image(&Brush);
		if (bTint)
		{
			Img->SetColorAndOpacity(TintColor);
		}

		ChildSlot
		[
			Img
		];
	}

private:
	FSlateBrush Brush;
};

/** 持有 ItemPtrs 供 SListView::ListItemsSource 使用 */
class SJsonStringListView : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SJsonStringListView) {}
		SLATE_ARGUMENT(TArray<FString>, Items)
		SLATE_ARGUMENT(float, ItemHeight)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TArray<TSharedPtr<FString>> ItemPtrs;
};

/** 持有静态选项，提供字符串下拉框 */
class SJsonStringComboBoxWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SJsonStringComboBoxWidget) {}
		SLATE_ARGUMENT(TArray<FString>, Items)
		SLATE_ARGUMENT(int32, SelectedIndex)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		for (const FString& Item : InArgs._Items)
		{
			OptionItems.Add(MakeShared<FString>(Item));
		}

		int32 InitIndex = InArgs._SelectedIndex;
		if (OptionItems.Num() == 0)
		{
			OptionItems.Add(MakeShared<FString>(TEXT("")));
			InitIndex = 0;
		}
		InitIndex = FMath::Clamp(InitIndex, 0, OptionItems.Num() - 1);
		CurrentItem = OptionItems[InitIndex];

		ChildSlot
		[
			SAssignNew(ComboBox, SComboBox<TSharedPtr<FString>>)
			.OptionsSource(&OptionItems)
			.InitiallySelectedItem(CurrentItem)
			.OnGenerateWidget_Lambda([](TSharedPtr<FString> InItem)
			{
				return SNew(STextBlock)
					.Text(FText::FromString(InItem.IsValid() ? *InItem : FString()))
					.Font(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Regular")), 11));
			})
			.OnSelectionChanged_Lambda([this](TSharedPtr<FString> InItem, ESelectInfo::Type)
			{
				CurrentItem = InItem;
				if (DisplayTextBlock.IsValid())
				{
					DisplayTextBlock->SetText(FText::FromString(CurrentItem.IsValid() ? *CurrentItem : FString()));
				}
			})
			[
				SAssignNew(DisplayTextBlock, STextBlock)
				.Text(FText::FromString(CurrentItem.IsValid() ? *CurrentItem : FString()))
				.Font(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Regular")), 11))
			]
		];
	}

private:
	TArray<TSharedPtr<FString>> OptionItems;
	TSharedPtr<FString> CurrentItem;
	TSharedPtr<SComboBox<TSharedPtr<FString>>> ComboBox;
	TSharedPtr<STextBlock> DisplayTextBlock;
};

void SJsonStringListView::Construct(const FArguments& InArgs)
{
	const TArray<FString>& Lines = InArgs._Items;
	float RowH = InArgs._ItemHeight;
	if (RowH <= 0.f)
	{
		RowH = 22.f;
	}

	ItemPtrs.Reserve(Lines.Num());
	for (const FString& S : Lines)
	{
		ItemPtrs.Add(MakeShared<FString>(S));
	}

	ChildSlot
	[
		SNew(SListView<TSharedPtr<FString>>)
		.ItemHeight(RowH)
		.ListItemsSource(&ItemPtrs)
		.OnGenerateRow_Lambda([](TSharedPtr<FString> Item, const TSharedRef<STableViewBase>& OwnerTable)
		{
			return SNew(STableRow<TSharedPtr<FString>>, OwnerTable)
				.Padding(FMargin(4.f, 2.f))
				[
					SNew(STextBlock)
					.Text(FText::FromString(Item.IsValid() ? **Item : FString()))
					.Font(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Regular")), 11))
				];
		})
	];
}

#if WITH_EDITOR
/** 持有 FAssetThumbnail，显示编辑器资产缩略图（与内容浏览器同源） */
class SJsonAssetThumbnailWidget : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SJsonAssetThumbnailWidget) {}
		SLATE_ARGUMENT(FString, ObjectPath)
		SLATE_ARGUMENT(uint32, ThumbWidth)
		SLATE_ARGUMENT(uint32, ThumbHeight)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TSharedPtr<FAssetThumbnailPool> ThumbnailPool;
	TSharedPtr<FAssetThumbnail> AssetThumbnail;
};

void SJsonAssetThumbnailWidget::Construct(const FArguments& InArgs)
{
	const FString Path = InArgs._ObjectPath;
	const uint32 W = InArgs._ThumbWidth > 0 ? InArgs._ThumbWidth : 200u;
	const uint32 H = InArgs._ThumbHeight > 0 ? InArgs._ThumbHeight : 112u;

	if (Path.IsEmpty())
	{
		ChildSlot
		[
			SNew(STextBlock)
			.Text(FText::FromString(TEXT("SAssetThumbnail: 需要 ObjectPath")))
			.ColorAndOpacity(FLinearColor::Red)
		];
		return;
	}

	// UE5.4：不依赖 UThumbnailManager::GetThumbnailPool()（部分版本无此 API），使用本地池即可
	ThumbnailPool = MakeShared<FAssetThumbnailPool>(1024);

	UObject* Asset = LoadObject<UObject>(nullptr, *Path);
	if (!Asset)
	{
		Asset = FSoftObjectPath(Path).TryLoad();
	}
	if (!Asset)
	{
		// UE5.4：使用 GetAssetByObjectPath(FSoftObjectPath) 单条查询，替代 GetAssetsByObjectPaths 重载差异
		FAssetRegistryModule& Arm = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
		const FAssetData AssetData = Arm.Get().GetAssetByObjectPath(FSoftObjectPath(Path), false, false);
		if (AssetData.IsValid())
		{
			AssetThumbnail = MakeShared<FAssetThumbnail>(AssetData, W, H, ThumbnailPool);
		}
	}
	else
	{
		AssetThumbnail = MakeShared<FAssetThumbnail>(Asset, W, H, ThumbnailPool);
	}

	if (!AssetThumbnail.IsValid())
	{
		ChildSlot
		[
			SNew(STextBlock)
			.Text(FText::FromString(FString::Printf(TEXT("SAssetThumbnail: 无法解析 %s"), *Path)))
			.ColorAndOpacity(FLinearColor::Red)
		];
		return;
	}

	ChildSlot
	[
		SNew(SBox)
		.WidthOverride(static_cast<float>(W))
		.HeightOverride(static_cast<float>(H))
		[
			AssetThumbnail->MakeThumbnailWidget()
		]
	];
}
#endif

namespace JsonSlateUI
{
	static const TSet<FString>* GetAllowedWidgetFields(const FString& WidgetType)
	{
		static const TSet<FString> SCheckBoxFields = { TEXT("Content"), TEXT("Padding") };
		static const TSet<FString> STextBlockFields = { TEXT("Text"), TEXT("FontSize"), TEXT("FontStyle"), TEXT("FontColor"), TEXT("HAlign"), TEXT("VAlign") };
		static const TSet<FString> SButtonFields = { TEXT("Text"), TEXT("FontSize"), TEXT("FontStyle"), TEXT("FontColor"), TEXT("HAlign"), TEXT("VAlign"), TEXT("OnClick"), TEXT("ButtonColor"), TEXT("Padding") };
		static const TSet<FString> SEditableTextBoxFields = { TEXT("Text"), TEXT("HintText"), TEXT("IsReadOnly"), TEXT("WidthOverride"), TEXT("HeightOverride") };
		static const TSet<FString> SComboBoxFields = { TEXT("Items"), TEXT("SelectedIndex"), TEXT("WidthOverride"), TEXT("HeightOverride") };
		static const TSet<FString> SSeparatorFields = { TEXT("Orientation"), TEXT("Thickness"), TEXT("Color"), TEXT("Padding") };
		static const TSet<FString> SBorderFields = { TEXT("Color"), TEXT("Padding"), TEXT("Child") };
		static const TSet<FString> SBoxFields = { TEXT("Child"), TEXT("WidthOverride"), TEXT("HeightOverride"), TEXT("MinDesiredWidth"), TEXT("MinDesiredHeight"), TEXT("Padding"), TEXT("HAlign"), TEXT("VAlign") };
		static const TSet<FString> SHorizontalBoxFields = { TEXT("Slots") };
		static const TSet<FString> SVerticalBoxFields = { TEXT("Slots") };
		static const TSet<FString> SImageFields = { TEXT("Texture"), TEXT("Image"), TEXT("DesiredSize"), TEXT("ImageSize"), TEXT("Tint"), TEXT("ColorAndOpacity"), TEXT("Width"), TEXT("Height") };
		static const TSet<FString> SAssetThumbnailFields = { TEXT("ObjectPath"), TEXT("SoftObjectPath"), TEXT("Width"), TEXT("Height") };
		static const TSet<FString> SScrollBoxFields = { TEXT("Orientation"), TEXT("Child") };
		static const TSet<FString> SListViewFields = { TEXT("Items"), TEXT("ItemHeight") };

		if (WidgetType.Equals(TEXT("SCheckBox"))) return &SCheckBoxFields;
		if (WidgetType.Equals(TEXT("STextBlock"))) return &STextBlockFields;
		if (WidgetType.Equals(TEXT("SButton"))) return &SButtonFields;
		if (WidgetType.Equals(TEXT("SEditableTextBox"))) return &SEditableTextBoxFields;
		if (WidgetType.Equals(TEXT("SComboBox"))) return &SComboBoxFields;
		if (WidgetType.Equals(TEXT("SSeparator"))) return &SSeparatorFields;
		if (WidgetType.Equals(TEXT("SBorder"))) return &SBorderFields;
		if (WidgetType.Equals(TEXT("SBox"))) return &SBoxFields;
		if (WidgetType.Equals(TEXT("SHorizontalBox"))) return &SHorizontalBoxFields;
		if (WidgetType.Equals(TEXT("SVerticalBox"))) return &SVerticalBoxFields;
		if (WidgetType.Equals(TEXT("SImage"))) return &SImageFields;
		if (WidgetType.Equals(TEXT("SAssetThumbnail"))) return &SAssetThumbnailFields;
		if (WidgetType.Equals(TEXT("SScrollBox"))) return &SScrollBoxFields;
		if (WidgetType.Equals(TEXT("SListView"))) return &SListViewFields;
		return nullptr;
	}

	static bool TryBuildUnknownFieldMessage(const FString& WidgetType, const TSharedPtr<FJsonObject>& WidgetJson, FString& OutMessage)
	{
		if (!WidgetJson.IsValid())
		{
			return false;
		}

		const TSet<FString>* AllowedFields = GetAllowedWidgetFields(WidgetType);
		if (!AllowedFields)
		{
			return false;
		}

		TArray<FString> UnknownKeys;
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : WidgetJson->Values)
		{
			if (!AllowedFields->Contains(Pair.Key))
			{
				UnknownKeys.Add(Pair.Key);
			}
		}

		if (UnknownKeys.Num() == 0)
		{
			return false;
		}

		UnknownKeys.Sort();
		TArray<FString> QualifiedUnknownKeys;
		QualifiedUnknownKeys.Reserve(UnknownKeys.Num());
		for (const FString& Key : UnknownKeys)
		{
			QualifiedUnknownKeys.Add(FString::Printf(TEXT("%s.%s"), *WidgetType, *Key));
		}
		OutMessage = FString::Printf(TEXT("Unsupported widget type. Keys: %s"), *FString::Join(QualifiedUnknownKeys, TEXT(", ")));
		return true;
	}

	static TSharedRef<SWidget> MakeValidationErrorWidget(const FString& Message)
	{
		const FString Title = TEXT("[错误类型] Json 关键字无效");
		const FString Body = FString::Printf(
			TEXT("原因：检测到未支持的控件类型或字段。\n解决：请检查关键字拼写，确认仅使用当前版本支持的字段。\n\n详情：%s"),
			*Message);
		return MakeJsonSlateJsonErrorPanel(Title, Body, FString());
	}

	static FString BuildUnsupportedWidgetTypeMessage(const TSharedPtr<FJsonObject>& JsonObject)
	{
		if (!JsonObject.IsValid())
		{
			return TEXT("Unsupported widget type (invalid json object)");
		}

		TArray<FString> Keys;
		JsonObject->Values.GetKeys(Keys);
		Keys.Sort();

		if (Keys.Num() == 0)
		{
			return TEXT("Unsupported widget type (empty object)");
		}

		return FString::Printf(TEXT("Unsupported widget type. Keys: %s"), *FString::Join(Keys, TEXT(", ")));
	}

	static FLinearColor LinearColorFromJsonArray(const TArray<TSharedPtr<FJsonValue>>* ColorArray)
	{
		if (!ColorArray || ColorArray->Num() < 3)
		{
			return FLinearColor::White;
		}
		const float R = static_cast<float>((*ColorArray)[0]->AsNumber());
		const float G = static_cast<float>((*ColorArray)[1]->AsNumber());
		const float B = static_cast<float>((*ColorArray)[2]->AsNumber());
		const float A = ColorArray->Num() >= 4 ? static_cast<float>((*ColorArray)[3]->AsNumber()) : 1.0f;
		return FLinearColor(R, G, B, A);
	}

	static bool IsValidSlotsArray(const TSharedPtr<FJsonValue>& SlotsValue)
	{
		return SlotsValue.IsValid() && SlotsValue->Type == EJson::Array;
	}

	static EHorizontalAlignment ParseHAlignString(const FString& HAlign)
	{
		if (HAlign.Equals(TEXT("Center")))
		{
			return EHorizontalAlignment::HAlign_Center;
		}
		if (HAlign.Equals(TEXT("Right")))
		{
			return EHorizontalAlignment::HAlign_Right;
		}
		if (HAlign.Equals(TEXT("Left")))
		{
			return EHorizontalAlignment::HAlign_Left;
		}
		return EHorizontalAlignment::HAlign_Fill;
	}

	static EVerticalAlignment ParseVAlignString(const FString& VAlign)
	{
		if (VAlign.Equals(TEXT("Top")))
		{
			return EVerticalAlignment::VAlign_Top;
		}
		if (VAlign.Equals(TEXT("Bottom")))
		{
			return EVerticalAlignment::VAlign_Bottom;
		}
		if (VAlign.Equals(TEXT("Center")))
		{
			return EVerticalAlignment::VAlign_Center;
		}
		return EVerticalAlignment::VAlign_Fill;
	}
}

FString FJsonToSlateWidgetConverter::GetPythonScriptsDirectory()
{
	TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("JsonSlate"));
	if (Plugin.IsValid())
	{
		return FPaths::ConvertRelativePathToFull(
			FPaths::Combine(Plugin->GetBaseDir(), TEXT("Source/JsonSlate/PythonScripts")));
	}
	UE_LOG(LogTemp, Error, TEXT("JsonSlate: 无法通过插件管理器定位 PythonScripts 目录"));
	return FString();
}

bool FJsonToSlateWidgetConverter::ExecPythonSpecification(const FString& SpecIn)
{
	const FString Spec = SpecIn.TrimStartAndEnd();
	if (Spec.IsEmpty())
	{
		return false;
	}

	FPythonScriptPlugin* PyPlugin = FPythonScriptPlugin::Get();
	if (!PyPlugin)
	{
		UE_LOG(LogTemp, Error, TEXT("JsonSlate: Python Script Plugin 不可用，无法执行: %s"), *Spec);
		return false;
	}

	FString Source;
	FString Lower = Spec.ToLower();
	if (Lower.EndsWith(TEXT(".py")))
	{
		const FString ScriptsDirectory = GetPythonScriptsDirectory();
		if (ScriptsDirectory.IsEmpty())
		{
			return false;
		}
		const FString FullPath = FPaths::ConvertRelativePathToFull(FPaths::Combine(ScriptsDirectory, Spec));
		if (FPaths::FileExists(FullPath) && FFileHelper::LoadFileToString(Source, *FullPath))
		{
			const bool bOk = PyPlugin->ExecPythonCommand(*Source);
			if (!bOk)
			{
				UE_LOG(LogTemp, Error, TEXT("JsonSlate: Python 执行失败（脚本文件）: %s"), *FullPath);
			}
			return bOk;
		}
		UE_LOG(LogTemp, Error, TEXT("JsonSlate: 未找到或无法读取 Python 脚本: %s"), *FullPath);
		return false;
	}

	const bool bOk = PyPlugin->ExecPythonCommand(*Spec);
	if (!bOk)
	{
		UE_LOG(LogTemp, Error, TEXT("JsonSlate: Python 执行失败（内联命令）"));
	}
	return bOk;
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateWidgetFromJson(const TSharedPtr<FJsonObject>& JsonObject)
{
	if (!JsonObject.IsValid())
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("Invalid Json")));
	}

	if (JsonObject->HasField(TEXT("SCheckBox")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SCheckBox"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SCheckBox"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSCheckBoxFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("STextBlock")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("STextBlock"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("STextBlock"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSTextBlockFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("SButton")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SButton"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SButton"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSButtonFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("SEditableTextBox")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SEditableTextBox"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SEditableTextBox"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSEditableTextBoxFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("SComboBox")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SComboBox"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SComboBox"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSComboBoxFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("SSeparator")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SSeparator"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SSeparator"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSSeparatorFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("SBorder")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SBorder"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SBorder"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSBorderFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("SBox")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SBox"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SBox"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSBoxFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("SHorizontalBox")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SHorizontalBox"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SHorizontalBox"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSHorizontalBoxFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("SVerticalBox")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SVerticalBox"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SVerticalBox"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSVerticalBoxFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("SImage")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SImage"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SImage"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSImageFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("SAssetThumbnail")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SAssetThumbnail"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SAssetThumbnail"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSAssetThumbnailFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("SScrollBox")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SScrollBox"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SScrollBox"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSScrollBoxFromJson(WidgetJson);
	}
	if (JsonObject->HasField(TEXT("SListView")))
	{
		const TSharedPtr<FJsonObject> WidgetJson = JsonObject->GetObjectField(TEXT("SListView"));
		FString Message;
		if (JsonSlateUI::TryBuildUnknownFieldMessage(TEXT("SListView"), WidgetJson, Message))
		{
			return JsonSlateUI::MakeValidationErrorWidget(Message);
		}
		return CreateSListViewFromJson(WidgetJson);
	}

	const FString UnsupportedMessage = JsonSlateUI::BuildUnsupportedWidgetTypeMessage(JsonObject);
	return JsonSlateUI::MakeValidationErrorWidget(UnsupportedMessage);
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSCheckBoxFromJson(const TSharedPtr<FJsonObject>& CheckBoxJson)
{
	TSharedRef<SVerticalBox> VerticalBox = SNew(SVerticalBox);

	if (CheckBoxJson.IsValid() && CheckBoxJson->HasField(TEXT("Content")))
	{
		const TSharedPtr<FJsonValue> ContentValue = CheckBoxJson->TryGetField(TEXT("Content"));
		if (ContentValue.IsValid() && ContentValue->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& Item : ContentValue->AsArray())
			{
				if (!Item.IsValid() || Item->Type != EJson::Object)
				{
					continue;
				}
				const TSharedPtr<FJsonObject> ItemObject = Item->AsObject();
				if (ItemObject.IsValid() && ItemObject->HasField(TEXT("STextBlock")))
				{
					VerticalBox->AddSlot()
					.AutoHeight()
					[
						CreateSTextBlockFromJson(ItemObject->GetObjectField(TEXT("STextBlock")))
					];
				}
			}
		}
	}

	double PaddingValue = 0.0;
	const bool bHasPadding = CheckBoxJson.IsValid() && CheckBoxJson->TryGetNumberField(TEXT("Padding"), PaddingValue);

	// 使用单次 SNew，避免先 SetContent 再 SNew 导致丢失子控件
	const float Pad = static_cast<float>(PaddingValue);
	if (bHasPadding)
	{
		return SNew(SCheckBox).Padding(FMargin(Pad))[VerticalBox];
	}
	return SNew(SCheckBox)[VerticalBox];
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSHorizontalBoxFromJson(const TSharedPtr<FJsonObject>& HorizontalBoxJson)
{
	TSharedRef<SHorizontalBox> HorizontalBox = SNew(SHorizontalBox);
	if (!HorizontalBoxJson.IsValid() || !HorizontalBoxJson->HasField(TEXT("Slots")))
	{
		HorizontalBox->AddSlot()
		.AutoWidth()
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("SHorizontalBox 必须在 JSON 中提供 Slots 数组")))
			.ColorAndOpacity(FLinearColor::Red)
		];
		return HorizontalBox;
	}

	const TSharedPtr<FJsonValue> SlotsValue = HorizontalBoxJson->TryGetField(TEXT("Slots"));
	if (!JsonSlateUI::IsValidSlotsArray(SlotsValue))
	{
		HorizontalBox->AddSlot()
		.AutoWidth()
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("SHorizontalBox.Slots 必须是 JSON 数组")))
			.ColorAndOpacity(FLinearColor::Red)
		];
		return HorizontalBox;
	}

	for (const TSharedPtr<FJsonValue>& Item : SlotsValue->AsArray())
	{
		if (!Item.IsValid() || Item->Type != EJson::Object)
		{
			continue;
		}

		const TSharedPtr<FJsonObject> ItemObject = Item->AsObject();
		if (!ItemObject.IsValid())
		{
			continue;
		}

		auto Slot = HorizontalBox->AddSlot();

		if (ItemObject->HasField(TEXT("Padding")))
		{
			const TArray<TSharedPtr<FJsonValue>>* PaddingArray = nullptr;
			if (ItemObject->TryGetArrayField(TEXT("Padding"), PaddingArray) && PaddingArray->Num() >= 2)
			{
				const float LeftRight = static_cast<float>((*PaddingArray)[0]->AsNumber());
				const float TopBottom = static_cast<float>((*PaddingArray)[1]->AsNumber());
				Slot.Padding(FMargin(LeftRight, TopBottom));
			}
		}

		{
			bool bAutoW = false;
			if (ItemObject->TryGetBoolField(TEXT("AutoWidth"), bAutoW) && bAutoW)
			{
				Slot.AutoWidth();
			}
			else
			{
				double FillW = 0.0;
				if (ItemObject->TryGetNumberField(TEXT("FillWidth"), FillW) && FillW > 0.0)
				{
					Slot.FillWidth(static_cast<float>(FillW));
				}
				else if (ItemObject->HasField(TEXT("FillWidth")))
				{
					bool bFill = false;
					if (ItemObject->TryGetBoolField(TEXT("FillWidth"), bFill) && bFill)
					{
						Slot.FillWidth(1.f);
					}
				}
			}
			FString SlotHStr, SlotVStr;
			if (ItemObject->TryGetStringField(TEXT("HAlign"), SlotHStr))
			{
				Slot.HAlign(JsonSlateUI::ParseHAlignString(SlotHStr));
			}
			if (ItemObject->TryGetStringField(TEXT("VAlign"), SlotVStr))
			{
				Slot.VAlign(JsonSlateUI::ParseVAlignString(SlotVStr));
			}
		}

		TSharedPtr<SWidget> SlotWidget;
		if (ItemObject->HasField(TEXT("STextBlock")))
		{
			SlotWidget = CreateSTextBlockFromJson(ItemObject->GetObjectField(TEXT("STextBlock")));
		}
		else if (ItemObject->HasField(TEXT("SButton")))
		{
			SlotWidget = CreateSButtonFromJson(ItemObject->GetObjectField(TEXT("SButton")));
		}
		else if (ItemObject->HasField(TEXT("SEditableTextBox")))
		{
			SlotWidget = CreateSEditableTextBoxFromJson(ItemObject->GetObjectField(TEXT("SEditableTextBox")));
		}
		else if (ItemObject->HasField(TEXT("SComboBox")))
		{
			SlotWidget = CreateSComboBoxFromJson(ItemObject->GetObjectField(TEXT("SComboBox")));
		}
		else if (ItemObject->HasField(TEXT("SSeparator")))
		{
			SlotWidget = CreateSSeparatorFromJson(ItemObject->GetObjectField(TEXT("SSeparator")));
		}
		else if (ItemObject->HasField(TEXT("SBorder")))
		{
			SlotWidget = CreateSBorderFromJson(ItemObject->GetObjectField(TEXT("SBorder")));
		}
		else if (ItemObject->HasField(TEXT("SHorizontalBox")))
		{
			SlotWidget = CreateSHorizontalBoxFromJson(ItemObject->GetObjectField(TEXT("SHorizontalBox")));
		}
		else if (ItemObject->HasField(TEXT("SVerticalBox")))
		{
			SlotWidget = CreateSVerticalBoxFromJson(ItemObject->GetObjectField(TEXT("SVerticalBox")));
		}
		else if (ItemObject->HasField(TEXT("SImage")))
		{
			SlotWidget = CreateSImageFromJson(ItemObject->GetObjectField(TEXT("SImage")));
		}
		else if (ItemObject->HasField(TEXT("SAssetThumbnail")))
		{
			SlotWidget = CreateSAssetThumbnailFromJson(ItemObject->GetObjectField(TEXT("SAssetThumbnail")));
		}
		else if (ItemObject->HasField(TEXT("SScrollBox")))
		{
			SlotWidget = CreateSScrollBoxFromJson(ItemObject->GetObjectField(TEXT("SScrollBox")));
		}
		else if (ItemObject->HasField(TEXT("SListView")))
		{
			SlotWidget = CreateSListViewFromJson(ItemObject->GetObjectField(TEXT("SListView")));
		}
		else if (ItemObject->HasField(TEXT("SBox")))
		{
			SlotWidget = CreateSBoxFromJson(ItemObject->GetObjectField(TEXT("SBox")));
		}

		if (SlotWidget.IsValid())
		{
			Slot[SlotWidget.ToSharedRef()];
		}
	}
	return HorizontalBox;
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSVerticalBoxFromJson(const TSharedPtr<FJsonObject>& VerticalBoxJson)
{
	TSharedRef<SVerticalBox> VerticalBox = SNew(SVerticalBox);
	if (!VerticalBoxJson.IsValid() || !VerticalBoxJson->HasField(TEXT("Slots")))
	{
		VerticalBox->AddSlot()
		.AutoHeight()
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("SVerticalBox 必须在 JSON 中提供 Slots 数组")))
			.ColorAndOpacity(FLinearColor::Red)
		];
		return VerticalBox;
	}

	const TSharedPtr<FJsonValue> SlotsValue = VerticalBoxJson->TryGetField(TEXT("Slots"));
	if (!JsonSlateUI::IsValidSlotsArray(SlotsValue))
	{
		VerticalBox->AddSlot()
		.AutoHeight()
		[
			SNew(STextBlock).Text(FText::FromString(TEXT("SVerticalBox.Slots 必须是 JSON 数组")))
			.ColorAndOpacity(FLinearColor::Red)
		];
		return VerticalBox;
	}

	for (const TSharedPtr<FJsonValue>& Item : SlotsValue->AsArray())
	{
		if (!Item.IsValid() || Item->Type != EJson::Object)
		{
			continue;
		}

		const TSharedPtr<FJsonObject> ItemObject = Item->AsObject();
		if (!ItemObject.IsValid())
		{
			continue;
		}

		auto Slot = VerticalBox->AddSlot();

		if (ItemObject->HasField(TEXT("Padding")))
		{
			const TArray<TSharedPtr<FJsonValue>>* PaddingArray = nullptr;
			if (ItemObject->TryGetArrayField(TEXT("Padding"), PaddingArray) && PaddingArray->Num() >= 2)
			{
				const float LeftRight = static_cast<float>((*PaddingArray)[0]->AsNumber());
				const float TopBottom = static_cast<float>((*PaddingArray)[1]->AsNumber());
				Slot.Padding(FMargin(LeftRight, TopBottom));
			}
		}

		{
			bool bAutoH = false;
			if (ItemObject->TryGetBoolField(TEXT("AutoHeight"), bAutoH) && bAutoH)
			{
				Slot.AutoHeight();
			}
			else
			{
				double FillH = 0.0;
				if (ItemObject->TryGetNumberField(TEXT("FillHeight"), FillH) && FillH > 0.0)
				{
					Slot.FillHeight(static_cast<float>(FillH));
				}
				else if (ItemObject->HasField(TEXT("FillHeight")))
				{
					bool bFill = false;
					if (ItemObject->TryGetBoolField(TEXT("FillHeight"), bFill) && bFill)
					{
						Slot.FillHeight(1.f);
					}
				}
			}
			FString SlotHStr, SlotVStr;
			if (ItemObject->TryGetStringField(TEXT("HAlign"), SlotHStr))
			{
				Slot.HAlign(JsonSlateUI::ParseHAlignString(SlotHStr));
			}
			if (ItemObject->TryGetStringField(TEXT("VAlign"), SlotVStr))
			{
				Slot.VAlign(JsonSlateUI::ParseVAlignString(SlotVStr));
			}
		}

		TSharedPtr<SWidget> SlotWidget;
		if (ItemObject->HasField(TEXT("STextBlock")))
		{
			SlotWidget = CreateSTextBlockFromJson(ItemObject->GetObjectField(TEXT("STextBlock")));
		}
		else if (ItemObject->HasField(TEXT("SButton")))
		{
			SlotWidget = CreateSButtonFromJson(ItemObject->GetObjectField(TEXT("SButton")));
		}
		else if (ItemObject->HasField(TEXT("SEditableTextBox")))
		{
			SlotWidget = CreateSEditableTextBoxFromJson(ItemObject->GetObjectField(TEXT("SEditableTextBox")));
		}
		else if (ItemObject->HasField(TEXT("SComboBox")))
		{
			SlotWidget = CreateSComboBoxFromJson(ItemObject->GetObjectField(TEXT("SComboBox")));
		}
		else if (ItemObject->HasField(TEXT("SSeparator")))
		{
			SlotWidget = CreateSSeparatorFromJson(ItemObject->GetObjectField(TEXT("SSeparator")));
		}
		else if (ItemObject->HasField(TEXT("SBorder")))
		{
			SlotWidget = CreateSBorderFromJson(ItemObject->GetObjectField(TEXT("SBorder")));
		}
		else if (ItemObject->HasField(TEXT("SHorizontalBox")))
		{
			SlotWidget = CreateSHorizontalBoxFromJson(ItemObject->GetObjectField(TEXT("SHorizontalBox")));
		}
		else if (ItemObject->HasField(TEXT("SVerticalBox")))
		{
			SlotWidget = CreateSVerticalBoxFromJson(ItemObject->GetObjectField(TEXT("SVerticalBox")));
		}
		else if (ItemObject->HasField(TEXT("SImage")))
		{
			SlotWidget = CreateSImageFromJson(ItemObject->GetObjectField(TEXT("SImage")));
		}
		else if (ItemObject->HasField(TEXT("SAssetThumbnail")))
		{
			SlotWidget = CreateSAssetThumbnailFromJson(ItemObject->GetObjectField(TEXT("SAssetThumbnail")));
		}
		else if (ItemObject->HasField(TEXT("SScrollBox")))
		{
			SlotWidget = CreateSScrollBoxFromJson(ItemObject->GetObjectField(TEXT("SScrollBox")));
		}
		else if (ItemObject->HasField(TEXT("SListView")))
		{
			SlotWidget = CreateSListViewFromJson(ItemObject->GetObjectField(TEXT("SListView")));
		}
		else if (ItemObject->HasField(TEXT("SBox")))
		{
			SlotWidget = CreateSBoxFromJson(ItemObject->GetObjectField(TEXT("SBox")));
		}

		if (SlotWidget.IsValid())
		{
			Slot[SlotWidget.ToSharedRef()];
		}
	}
	return VerticalBox;
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSBorderFromJson(const TSharedPtr<FJsonObject>& BorderJson)
{
	TSharedRef<SBorder> BorderBlock = SNew(SBorder);

	const TArray<TSharedPtr<FJsonValue>>* ColorArray = nullptr;
	if (BorderJson.IsValid() && BorderJson->HasField(TEXT("Color")) && BorderJson->TryGetArrayField(TEXT("Color"), ColorArray))
	{
		BorderBlock->SetBorderBackgroundColor(JsonSlateUI::LinearColorFromJsonArray(ColorArray));
	}

	float PaddingValue = 0.f;
	if (BorderJson.IsValid() && BorderJson->HasField(TEXT("Padding")) && BorderJson->TryGetNumberField(TEXT("Padding"), PaddingValue))
	{
		BorderBlock->SetPadding(FMargin(PaddingValue));
	}

	const TSharedPtr<FJsonValue> ChildVal = BorderJson.IsValid() ? BorderJson->TryGetField(TEXT("Child")) : nullptr;
	if (ChildVal.IsValid() && ChildVal->Type == EJson::Object)
	{
		const TSharedPtr<FJsonObject> ChildObj = ChildVal->AsObject();
		if (ChildObj.IsValid())
		{
			const TSharedRef<SWidget> Inner = CreateWidgetFromJson(ChildObj);
			BorderBlock->SetContent(Inner);
		}
	}

	return BorderBlock;
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSBoxFromJson(const TSharedPtr<FJsonObject>& BoxJson)
{
	if (!BoxJson.IsValid())
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SBox: 无效 JSON")));
	}

	const TSharedPtr<FJsonValue> ChildVal = BoxJson->TryGetField(TEXT("Child"));
	if (!ChildVal.IsValid() || ChildVal->Type != EJson::Object)
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SBox: 需要 Child 对象（单控件键）")));
	}
	const TSharedPtr<FJsonObject> ChildObj = ChildVal->AsObject();
	if (!ChildObj.IsValid())
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SBox: 无效 Child")));
	}

	const TSharedRef<SWidget> Inner = CreateWidgetFromJson(ChildObj);
	TSharedRef<SBox> Box = SNew(SBox)[Inner];

	float W = 0.f, H = 0.f, MinW = 0.f, MinH = 0.f;
	if (BoxJson->TryGetNumberField(TEXT("WidthOverride"), W) && W > 0.f)
	{
		Box->SetWidthOverride(W);
	}
	if (BoxJson->TryGetNumberField(TEXT("HeightOverride"), H) && H > 0.f)
	{
		Box->SetHeightOverride(H);
	}
	if (BoxJson->TryGetNumberField(TEXT("MinDesiredWidth"), MinW) && MinW > 0.f)
	{
		Box->SetMinDesiredWidth(MinW);
	}
	if (BoxJson->TryGetNumberField(TEXT("MinDesiredHeight"), MinH) && MinH > 0.f)
	{
		Box->SetMinDesiredHeight(MinH);
	}

	const TArray<TSharedPtr<FJsonValue>>* PadArr = nullptr;
	if (BoxJson->TryGetArrayField(TEXT("Padding"), PadArr) && PadArr && PadArr->Num() >= 2)
	{
		const float LR = static_cast<float>((*PadArr)[0]->AsNumber());
		const float TB = static_cast<float>((*PadArr)[1]->AsNumber());
		Box->SetPadding(FMargin(LR, TB));
	}
	else
	{
		double PadUniform = 0.0;
		if (BoxJson->TryGetNumberField(TEXT("Padding"), PadUniform) && PadUniform > 0.0)
		{
			const float P = static_cast<float>(PadUniform);
			Box->SetPadding(FMargin(P));
		}
	}

	FString HStr, VStr;
	if (BoxJson->TryGetStringField(TEXT("HAlign"), HStr))
	{
		Box->SetHAlign(JsonSlateUI::ParseHAlignString(HStr));
	}
	if (BoxJson->TryGetStringField(TEXT("VAlign"), VStr))
	{
		Box->SetVAlign(JsonSlateUI::ParseVAlignString(VStr));
	}

	return Box;
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSTextBlockFromJson(const TSharedPtr<FJsonObject>& TextBlockJson)
{
	TSharedRef<STextBlock> TextBlock = SNew(STextBlock);

	if (TextBlockJson.IsValid())
	{
		FString TextValue;
		if (TextBlockJson->HasField(TEXT("Text")) && TextBlockJson->TryGetStringField(TEXT("Text"), TextValue))
		{
			TextBlock->SetText(FText::FromString(TextValue));
		}

		float FontSizeValue = 12.0f;
		if (TextBlockJson->HasField(TEXT("FontSize")) && TextBlockJson->TryGetNumberField(TEXT("FontSize"), FontSizeValue))
		{
			FString FontStyle = TEXT("Automation.ReportHeader");
			TextBlockJson->TryGetStringField(TEXT("FontStyle"), FontStyle);

			FSlateFontInfo FontInfo;
			const ISlateStyle* Style = FSlateStyleRegistry::FindSlateStyle(TEXT("AutomationWindowStyle"));
			if (Style)
			{
				FontInfo = Style->GetWidgetStyle<FTextBlockStyle>(FName(*FontStyle)).Font;
			}
			else
			{
				FontInfo = FCoreStyle::GetDefaultFontStyle(FName(TEXT("Regular")), FMath::RoundToInt(FontSizeValue));
			}
			FontInfo.Size = FontSizeValue;
			TextBlock->SetFont(FontInfo);
		}

		const TArray<TSharedPtr<FJsonValue>>* ColorArray = nullptr;
		if (TextBlockJson->HasField(TEXT("FontColor")) && TextBlockJson->TryGetArrayField(TEXT("FontColor"), ColorArray))
		{
			TextBlock->SetColorAndOpacity(JsonSlateUI::LinearColorFromJsonArray(ColorArray));
		}

		const bool bAlignH = TextBlockJson->HasField(TEXT("HAlign"));
		const bool bAlignV = TextBlockJson->HasField(TEXT("VAlign"));
		if (bAlignH || bAlignV)
		{
			EHorizontalAlignment HA = EHorizontalAlignment::HAlign_Fill;
			EVerticalAlignment VA = EVerticalAlignment::VAlign_Fill;
			FString HStr, VStr;
			if (bAlignH && TextBlockJson->TryGetStringField(TEXT("HAlign"), HStr))
			{
				HA = JsonSlateUI::ParseHAlignString(HStr);
			}
			if (bAlignV && TextBlockJson->TryGetStringField(TEXT("VAlign"), VStr))
			{
				VA = JsonSlateUI::ParseVAlignString(VStr);
			}
			return SNew(SBox).HAlign(HA).VAlign(VA)[TextBlock];
		}
	}
	return TextBlock;
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSButtonFromJson(const TSharedPtr<FJsonObject>& ButtonJson)
{
	TSharedRef<SButton> Button = SNew(SButton);
	if (ButtonJson.IsValid())
	{
		TSharedRef<SWidget> TextWidget = CreateSTextBlockFromJson(ButtonJson);
		Button->SetContent(TextWidget);

		FString HAlignStr;
		if (ButtonJson->HasField(TEXT("HAlign")) && ButtonJson->TryGetStringField(TEXT("HAlign"), HAlignStr))
		{
			Button->SetHAlign(JsonSlateUI::ParseHAlignString(HAlignStr));
		}

		FString VAlignStr;
		if (ButtonJson->HasField(TEXT("VAlign")) && ButtonJson->TryGetStringField(TEXT("VAlign"), VAlignStr))
		{
			Button->SetVAlign(JsonSlateUI::ParseVAlignString(VAlignStr));
		}

		if (ButtonJson->HasField(TEXT("OnClick")))
		{
			FString OnClickSpec;
			if (ButtonJson->TryGetStringField(TEXT("OnClick"), OnClickSpec))
			{
				Button->SetOnClicked(FOnClicked::CreateLambda([OnClickSpec]()
				{
					ExecPythonSpecification(OnClickSpec);
					return FReply::Handled();
				}));
			}
		}

		const TArray<TSharedPtr<FJsonValue>>* ButtonColorArray = nullptr;
		if (ButtonJson->HasField(TEXT("ButtonColor")) && ButtonJson->TryGetArrayField(TEXT("ButtonColor"), ButtonColorArray))
		{
			Button->SetColorAndOpacity(JsonSlateUI::LinearColorFromJsonArray(ButtonColorArray));
		}

		const TArray<TSharedPtr<FJsonValue>>* PaddingArray = nullptr;
		if (ButtonJson->HasField(TEXT("Padding")) && ButtonJson->TryGetArrayField(TEXT("Padding"), PaddingArray) && PaddingArray->Num() >= 2)
		{
			const float LeftRight = static_cast<float>((*PaddingArray)[0]->AsNumber());
			const float TopBottom = static_cast<float>((*PaddingArray)[1]->AsNumber());
			return SNew(SBox).Padding(FMargin(LeftRight, TopBottom))[Button];
		}
	}

	return Button;
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSEditableTextBoxFromJson(const TSharedPtr<FJsonObject>& EditableTextBoxJson)
{
	if (!EditableTextBoxJson.IsValid())
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SEditableTextBox: 无效 JSON")));
	}

	TSharedRef<SEditableTextBox> EditableTextBox = SNew(SEditableTextBox);

	FString TextValue;
	if (EditableTextBoxJson->TryGetStringField(TEXT("Text"), TextValue))
	{
		EditableTextBox->SetText(FText::FromString(TextValue));
	}

	FString HintValue;
	if (EditableTextBoxJson->TryGetStringField(TEXT("HintText"), HintValue))
	{
		EditableTextBox->SetHintText(FText::FromString(HintValue));
	}

	bool bReadOnly = false;
	if (EditableTextBoxJson->TryGetBoolField(TEXT("IsReadOnly"), bReadOnly))
	{
		EditableTextBox->SetIsReadOnly(bReadOnly);
	}

	float Width = 0.f;
	float Height = 0.f;
	const bool bHasWidth = EditableTextBoxJson->TryGetNumberField(TEXT("WidthOverride"), Width) && Width > 0.f;
	const bool bHasHeight = EditableTextBoxJson->TryGetNumberField(TEXT("HeightOverride"), Height) && Height > 0.f;

	if (bHasWidth || bHasHeight)
	{
		TSharedRef<SBox> Wrapper = SNew(SBox);
		if (bHasWidth)
		{
			Wrapper->SetWidthOverride(Width);
		}
		if (bHasHeight)
		{
			Wrapper->SetHeightOverride(Height);
		}
		Wrapper->SetContent(EditableTextBox);
		return Wrapper;
	}

	return EditableTextBox;
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSComboBoxFromJson(const TSharedPtr<FJsonObject>& ComboBoxJson)
{
	if (!ComboBoxJson.IsValid())
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SComboBox: 无效 JSON")));
	}

	TArray<FString> Items;
	const TArray<TSharedPtr<FJsonValue>>* ItemsArray = nullptr;
	if (ComboBoxJson->TryGetArrayField(TEXT("Items"), ItemsArray) && ItemsArray)
	{
		for (const TSharedPtr<FJsonValue>& ItemVal : *ItemsArray)
		{
			if (!ItemVal.IsValid())
			{
				continue;
			}
			if (ItemVal->Type == EJson::String)
			{
				Items.Add(ItemVal->AsString());
			}
			else if (ItemVal->Type == EJson::Number)
			{
				Items.Add(FString::Printf(TEXT("%g"), ItemVal->AsNumber()));
			}
		}
	}
	if (Items.Num() == 0)
	{
		Items.Add(TEXT(""));
	}

	int32 SelectedIndex = 0;
	double SelectedIndexJson = 0.0;
	if (ComboBoxJson->TryGetNumberField(TEXT("SelectedIndex"), SelectedIndexJson))
	{
		SelectedIndex = FMath::Clamp(FMath::FloorToInt(static_cast<float>(SelectedIndexJson)), 0, Items.Num() - 1);
	}

	TSharedRef<SWidget> ComboWidget = SNew(SJsonStringComboBoxWidget)
		.Items(Items)
		.SelectedIndex(SelectedIndex);

	float Width = 0.f;
	float Height = 0.f;
	const bool bHasWidth = ComboBoxJson->TryGetNumberField(TEXT("WidthOverride"), Width) && Width > 0.f;
	const bool bHasHeight = ComboBoxJson->TryGetNumberField(TEXT("HeightOverride"), Height) && Height > 0.f;
	if (bHasWidth || bHasHeight)
	{
		TSharedRef<SBox> Wrapper = SNew(SBox);
		if (bHasWidth)
		{
			Wrapper->SetWidthOverride(Width);
		}
		if (bHasHeight)
		{
			Wrapper->SetHeightOverride(Height);
		}
		Wrapper->SetContent(ComboWidget);
		return Wrapper;
	}

	return ComboWidget;
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSSeparatorFromJson(const TSharedPtr<FJsonObject>& SeparatorJson)
{
	if (!SeparatorJson.IsValid())
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SSeparator: 无效 JSON")));
	}

	EOrientation Orientation = Orient_Horizontal;
	FString OrientationStr;
	if (SeparatorJson->TryGetStringField(TEXT("Orientation"), OrientationStr)
		&& OrientationStr.Equals(TEXT("Vertical"), ESearchCase::IgnoreCase))
	{
		Orientation = Orient_Vertical;
	}

	float Thickness = 1.0f;
	double ThicknessNumber = 0.0;
	if (SeparatorJson->TryGetNumberField(TEXT("Thickness"), ThicknessNumber) && ThicknessNumber > 0.0)
	{
		Thickness = static_cast<float>(ThicknessNumber);
	}

	FLinearColor SeparatorColor = FLinearColor::White;
	const TArray<TSharedPtr<FJsonValue>>* ColorArray = nullptr;
	if (SeparatorJson->TryGetArrayField(TEXT("Color"), ColorArray))
	{
		SeparatorColor = JsonSlateUI::LinearColorFromJsonArray(ColorArray);
	}

	TSharedRef<SSeparator> Separator = SNew(SSeparator)
		.Orientation(Orientation)
		.Thickness(Thickness)
		.ColorAndOpacity(SeparatorColor);

	const TArray<TSharedPtr<FJsonValue>>* PaddingArray = nullptr;
	if (SeparatorJson->TryGetArrayField(TEXT("Padding"), PaddingArray) && PaddingArray && PaddingArray->Num() >= 2)
	{
		const float LeftRight = static_cast<float>((*PaddingArray)[0]->AsNumber());
		const float TopBottom = static_cast<float>((*PaddingArray)[1]->AsNumber());
		return SNew(SBox).Padding(FMargin(LeftRight, TopBottom))[Separator];
	}

	return Separator;
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSImageFromJson(const TSharedPtr<FJsonObject>& ImageJson)
{
	if (!ImageJson.IsValid())
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SImage: 无效 JSON")));
	}

	FString Path;
	if (!ImageJson->TryGetStringField(TEXT("Texture"), Path))
	{
		ImageJson->TryGetStringField(TEXT("Image"), Path);
	}
	if (Path.IsEmpty())
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SImage: 需要 Texture 或 Image（资源路径）")));
	}

	UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path);
	if (!Tex)
	{
		return SNew(STextBlock)
			.Text(FText::FromString(FString::Printf(TEXT("SImage: 无法加载纹理 %s"), *Path)))
			.ColorAndOpacity(FLinearColor::Red);
	}

	FVector2D DesiredSize(0.f, 0.f);
	const TArray<TSharedPtr<FJsonValue>>* SizeArr = nullptr;
	if (ImageJson->TryGetArrayField(TEXT("DesiredSize"), SizeArr) && SizeArr && SizeArr->Num() >= 2)
	{
		DesiredSize.X = static_cast<float>((*SizeArr)[0]->AsNumber());
		DesiredSize.Y = static_cast<float>((*SizeArr)[1]->AsNumber());
	}
	else if (ImageJson->TryGetArrayField(TEXT("ImageSize"), SizeArr) && SizeArr && SizeArr->Num() >= 2)
	{
		DesiredSize.X = static_cast<float>((*SizeArr)[0]->AsNumber());
		DesiredSize.Y = static_cast<float>((*SizeArr)[1]->AsNumber());
	}

	bool bHasTint = false;
	FLinearColor Tint = FLinearColor::White;
	const TArray<TSharedPtr<FJsonValue>>* TintArr = nullptr;
	if (ImageJson->TryGetArrayField(TEXT("Tint"), TintArr) && TintArr && TintArr->Num() >= 3)
	{
		bHasTint = true;
		Tint = JsonSlateUI::LinearColorFromJsonArray(TintArr);
	}
	else if (ImageJson->TryGetArrayField(TEXT("ColorAndOpacity"), TintArr) && TintArr && TintArr->Num() >= 3)
	{
		bHasTint = true;
		Tint = JsonSlateUI::LinearColorFromJsonArray(TintArr);
	}

	TSharedRef<SJsonImageWidget> ImgWidget = SNew(SJsonImageWidget)
		.Texture(Tex)
		.DesiredSize(DesiredSize)
		.bHasTint(bHasTint)
		.Tint(Tint);

	float W = 0.f, H = 0.f;
	const bool bW = ImageJson->TryGetNumberField(TEXT("Width"), W);
	const bool bH = ImageJson->TryGetNumberField(TEXT("Height"), H);
	if (bW && W > 0.f && bH && H > 0.f)
	{
		return SNew(SBox).WidthOverride(W).HeightOverride(H)[ImgWidget];
	}
	if (bW && W > 0.f)
	{
		return SNew(SBox).WidthOverride(W)[ImgWidget];
	}
	if (bH && H > 0.f)
	{
		return SNew(SBox).HeightOverride(H)[ImgWidget];
	}

	return ImgWidget;
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSAssetThumbnailFromJson(const TSharedPtr<FJsonObject>& ThumbnailJson)
{
#if !WITH_EDITOR
	return SNew(STextBlock).Text(FText::FromString(TEXT("SAssetThumbnail 仅编辑器目标可用")));
#else
	if (!ThumbnailJson.IsValid())
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SAssetThumbnail: 无效 JSON")));
	}

	FString ObjPath;
	if (!ThumbnailJson->TryGetStringField(TEXT("ObjectPath"), ObjPath))
	{
		ThumbnailJson->TryGetStringField(TEXT("SoftObjectPath"), ObjPath);
	}

	uint32 W = 200;
	uint32 H = 112;
	double Dw = 0.0;
	double Dh = 0.0;
	if (ThumbnailJson->TryGetNumberField(TEXT("Width"), Dw) && Dw > 0.0)
	{
		W = static_cast<uint32>(Dw);
	}
	if (ThumbnailJson->TryGetNumberField(TEXT("Height"), Dh) && Dh > 0.0)
	{
		H = static_cast<uint32>(Dh);
	}

	return SNew(SJsonAssetThumbnailWidget)
		.ObjectPath(ObjPath)
		.ThumbWidth(W)
		.ThumbHeight(H);
#endif
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSScrollBoxFromJson(const TSharedPtr<FJsonObject>& ScrollJson)
{
	if (!ScrollJson.IsValid())
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SScrollBox: 无效 JSON")));
	}

	const TSharedPtr<FJsonValue> ChildVal = ScrollJson->TryGetField(TEXT("Child"));
	if (!ChildVal.IsValid() || ChildVal->Type != EJson::Object)
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SScrollBox: 需要 Child 对象（单控件键，如 SVerticalBox）")));
	}
	const TSharedPtr<FJsonObject> ChildObj = ChildVal->AsObject();
	if (!ChildObj.IsValid())
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SScrollBox: 需要 Child 对象（单控件键，如 SVerticalBox）")));
	}

	EOrientation Orient = Orient_Vertical;
	FString OriStr;
	if (ScrollJson->TryGetStringField(TEXT("Orientation"), OriStr) && OriStr.Equals(TEXT("Horizontal"), ESearchCase::IgnoreCase))
	{
		Orient = Orient_Horizontal;
	}

	const TSharedRef<SWidget> Inner = CreateWidgetFromJson(ChildObj);

	return SNew(SScrollBox)
		.Orientation(Orient)
		+ SScrollBox::Slot()
		[
			Inner
		];
}

TSharedRef<SWidget> FJsonToSlateWidgetConverter::CreateSListViewFromJson(const TSharedPtr<FJsonObject>& ListJson)
{
	if (!ListJson.IsValid())
	{
		return SNew(STextBlock).Text(FText::FromString(TEXT("SListView: 无效 JSON")));
	}

	TArray<FString> Lines;
	const TArray<TSharedPtr<FJsonValue>>* ItemsArr = nullptr;
	if (ListJson->TryGetArrayField(TEXT("Items"), ItemsArr) && ItemsArr)
	{
		for (const TSharedPtr<FJsonValue>& V : *ItemsArr)
		{
			if (!V.IsValid())
			{
				continue;
			}
			if (V->Type == EJson::String)
			{
				Lines.Add(V->AsString());
			}
			else if (V->Type == EJson::Number)
			{
				Lines.Add(FString::Printf(TEXT("%g"), V->AsNumber()));
			}
		}
	}

	double ItemHeight = 0.0;
	ListJson->TryGetNumberField(TEXT("ItemHeight"), ItemHeight);

	return SNew(SJsonStringListView)
		.Items(Lines)
		.ItemHeight(static_cast<float>(ItemHeight));
}

void FJsonToSlateWidgetConverter::SetCommonProperties(const TSharedPtr<FJsonObject>& JsonObject, TSharedRef<SWidget> Widget)
{
}

// Copyright Epic Games, Inc. All Rights Reserved.

#include "JsonSlate.h"
#include "JsonSlateStyle.h"
#include "JsonSlateCommands.h"
#include "JsonSlateErrorPanel.h"
#include "DirectoryWatcherModule.h"
#include "FileCache.h"
#include "Misc/MessageDialog.h"
#include "ToolMenus.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "JsonToSlateWidgetConverter.h"
#include "Interfaces/IPluginManager.h"
#include "Containers/Ticker.h"

#define LOCTEXT_NAMESPACE "FJsonSlateModule"

namespace
{
	FString GetJsonSlateContentDirectory()
	{
		const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("JsonSlate"));
		if (!Plugin.IsValid())
		{
			UE_LOG(LogTemp, Error, TEXT("JsonSlate: 无法通过插件管理器定位 JsonSlate 插件目录"));
			return FString();
		}

		return FPaths::ConvertRelativePathToFull(
			FPaths::Combine(Plugin->GetBaseDir(), TEXT("Source/JsonSlate/Content/")));
	}
}

FString FJsonSlateModule::FolderPath = GetJsonSlateContentDirectory();
FString FJsonSlateModule::JsonFilePath = FJsonSlateModule::FolderPath + TEXT("PythonBridgeDemo.json");
FString FJsonSlateModule::JsonPath_SCheckBox = FJsonSlateModule::FolderPath + TEXT("SCheckBox.json");
FString FJsonSlateModule::JsonPath_SHorizontalBox = FJsonSlateModule::FolderPath + TEXT("SHorizontalBox.json");
FString FJsonSlateModule::JsonPath_SBorder = FJsonSlateModule::FolderPath + TEXT("SBorder.json");
FString FJsonSlateModule::JsonPath_current = FJsonSlateModule::FolderPath + TEXT("current.json");

static const FName JsonSlateTabName("JsonSlate");

/** JSON 加载失败时的统一错误面板：标题 + 说明（含路径提示） */
TSharedRef<SWidget> MakeJsonSlateJsonErrorPanel(const FString& ErrorTypeTitle, const FString& DetailBody, const FString& FilePathForHint)
{
	const FString PathBlock = FilePathForHint.IsEmpty()
		? FString()
		: FString::Printf(TEXT("\n\n当前 JsonFilePath：\n%s"), *FilePathForHint);

	return SNew(SBorder)
		.Padding(FMargin(20.f))
		.BorderBackgroundColor(FLinearColor(0.06f, 0.06f, 0.08f, 1.f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.f, 0.f, 0.f, 10.f)
			[
				SNew(STextBlock)
				.Text(FText::FromString(ErrorTypeTitle))
				.Font(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Regular")), 13))
				.ColorAndOpacity(FLinearColor(1.f, 0.45f, 0.4f, 1.f))
			]
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(STextBlock)
				.Text(FText::FromString(DetailBody + PathBlock))
				.AutoWrapText(true)
				.Font(FCoreStyle::GetDefaultFontStyle(FName(TEXT("Regular")), 11))
				.ColorAndOpacity(FLinearColor(0.82f, 0.84f, 0.88f, 1.f))
			]
		];
}

void FJsonSlateModule::StartupModule()
{
	// This code will execute after your module is loaded into memory; the exact timing is specified in the .uplugin file per-module
	
	FJsonSlateStyle::Initialize();
	FJsonSlateStyle::ReloadTextures();

	FJsonSlateCommands::Register();
	
	JsonSlateCommandList = MakeShareable(new FUICommandList);
	JsonSlateCommandList->MapAction(
		FJsonSlateCommands::Get().JsonSlatePluginAction,
		FExecuteAction::CreateRaw(this, &FJsonSlateModule::PluginButtonClicked),
		FCanExecuteAction());

	UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FJsonSlateModule::RegisterMenus));
	
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(JsonSlateTabName, FOnSpawnTab::CreateRaw(this, &FJsonSlateModule::OnSpawnPluginTab))
		.SetDisplayName(LOCTEXT("FJsonSlateModuleTabTitle", "JsonSlate"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);
	
	// 创建文件监控对象
	SetupFileWatcher();
}

void FJsonSlateModule::SetupFileWatcher()
{
	FDirectoryWatcherModule& DirectoryWatcherModule = FModuleManager::LoadModuleChecked<FDirectoryWatcherModule>(TEXT("DirectoryWatcher"));
	if (IDirectoryWatcher* DirectoryWatcher = DirectoryWatcherModule.Get())
	{
		FString Directory = FPaths::GetPath(FJsonSlateModule::JsonFilePath);
        
		// 创建委托并绑定回调函数
		IDirectoryWatcher::FDirectoryChanged OnFileChangedDelegate;
		OnFileChangedDelegate.BindRaw(this, &FJsonSlateModule::OnFileChanged);
        
		// 注册目录变化回调并保存返回的句柄
		DirectoryWatcher->RegisterDirectoryChangedCallback_Handle(
			Directory, 
			IDirectoryWatcher::FDirectoryChanged::CreateRaw(this, &FJsonSlateModule::OnFileChanged),
			DirectoryWatcherHandle
		);
        
		if (!DirectoryWatcherHandle.IsValid())
		{
			UE_LOG(LogTemp, Error, TEXT("Failed to register directory watcher"));
		}
	}
}

void FJsonSlateModule::DestroyFileWatcher() const
{
	// 取消文件监视
	if (DirectoryWatcherHandle.IsValid())
	{
		FDirectoryWatcherModule& DirectoryWatcherModule = FModuleManager::LoadModuleChecked<FDirectoryWatcherModule>(TEXT("DirectoryWatcher"));
		if (IDirectoryWatcher* DirectoryWatcher = DirectoryWatcherModule.Get())
		{
			// 获取文件所在目录
			FString Directory = FPaths::GetPath(FJsonSlateModule::JsonFilePath);
			DirectoryWatcher->UnregisterDirectoryChangedCallback_Handle(Directory, DirectoryWatcherHandle);
		}
	}
}

// Json文件更新，UI 自动更新
void FJsonSlateModule::OnFileChanged(const TArray<FFileChangeData>& FileChanges)
{
	FString FileName = FPaths::GetCleanFilename(FJsonSlateModule::JsonFilePath);
    UE_LOG(LogTemp, Log, TEXT("OnFileChanged: %s"), *FileName);
	for (const FFileChangeData& ChangeData : FileChanges)
	{
		if (FPaths::GetCleanFilename(ChangeData.Filename) == FileName)
		{
			if ((ChangeData.Action == FFileChangeData::FCA_Modified || ChangeData.Action == FFileChangeData::FCA_Added)
				&& !bReloadQueued)
			{
				// 合并同一帧内的多次文件通知，并通过句柄在模块卸载时取消回调。
				bReloadQueued = true;
				ReloadTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this](float)
				{
					ReloadTickerHandle.Reset();
					bReloadQueued = false;

					TSharedPtr<SDockTab> CurrentTab = FGlobalTabmanager::Get()->FindExistingLiveTab(JsonSlateTabName);
					if (CurrentTab.IsValid())
					{
						TSharedPtr<FJsonObject> JsonObject;
						CurrentTab->SetContent(GenerateSlateFromJsonFile(JsonObject));
						InitWidgetProperty(CurrentTab.ToSharedRef(), JsonObject);
					}
					return false;
				}));
			}
			break;
		}
	}
}

void FJsonSlateModule::ShutdownModule()
{
	// This function may be called during shutdown to clean up your module.  For modules that support dynamic reloading,
	// we call this function before unloading the module.

	if (ReloadTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(ReloadTickerHandle);
		ReloadTickerHandle.Reset();
	}
	bReloadQueued = false;

	UToolMenus::UnRegisterStartupCallback(this);

	UToolMenus::UnregisterOwner(this);

	FJsonSlateStyle::Shutdown();

	FJsonSlateCommands::Unregister();

	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(JsonSlateTabName);
	
	// 清理文件监控
	DestroyFileWatcher();
}

// 只用来生成Slate
TSharedRef<SWidget> FJsonSlateModule::GenerateSlateFromJsonFile(TSharedPtr<FJsonObject>& JsonObject)
{
	auto FilePath = FJsonSlateModule::JsonFilePath;

	FString JsonString;
	if (FilePath.Equals("") || !FFileHelper::LoadFileToString(JsonString, *FilePath))
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to load JSON file: %s"), *FilePath);
		const FString Title = TEXT("[错误类型] 无法读取 JSON 文件");
		const FString Body = FilePath.Equals(TEXT(""))
			? TEXT("原因：JsonFilePath 为空，未指定要加载的 JSON 文件。\n解决：在 JsonSlate.h 中为 JsonFilePath 设置有效路径。")
			: TEXT("原因：文件不存在、无读取权限或路径无效。\n解决：确认路径正确、文件已保存，且位于可访问磁盘上。");
		return MakeJsonSlateJsonErrorPanel(Title, Body, FilePath);
	}
	
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);
	if (!FJsonSerializer::Deserialize(Reader, JsonObject))
	{
		UE_LOG(LogTemp, Error, TEXT("Failed to deserialize JSON file: %s"), *FilePath);
		const FString Title = TEXT("[错误类型] JSON 解析失败（格式无效）");
		const FString Body = TEXT("原因：文件内容不是合法 JSON（例如缺少引号、多余逗号、括号不匹配等）。\n解决：用编辑器或 JSON 校验工具修正语法后保存。");
		return MakeJsonSlateJsonErrorPanel(Title, Body, FilePath);
	}

	// DEBUG: 打印json字符串
	// UE_LOG(LogTemp, Display, TEXT("JsonString: %s"), *JsonString);

	// 转换为 Slate 代码
	// 每次生成Slate代码，都触发一下python
	TSharedPtr<FJsonObject> RootJsonObject = nullptr;
	if (!JsonString.IsEmpty() && JsonObject->HasField(TEXT("Root")))
	{
		return FJsonToSlateWidgetConverter::CreateWidgetFromJson(JsonObject->GetObjectField(TEXT("Root")));
	}

	// 文件可读且为合法 JSON，但无法生成 UI：内容为空或缺少 Root
	const FString Title = TEXT("[错误类型] 无法生成 UI（缺少 Root 或内容为空）");
	FString Body;
	if (JsonString.IsEmpty())
	{
		Body = TEXT("原因：JSON 文件内容为空字符串。\n解决：在文件中写入至少包含 \"Root\" 对象的 JSON。");
	}
	else
	{
		Body = TEXT("原因：顶层对象缺少必填字段 \"Root\"。\n解决：根对象需包含 \"Root\": { \"SHorizontalBox\" | \"SVerticalBox\" | \"SCheckBox\" : { ... } }。");
	}
	return MakeJsonSlateJsonErrorPanel(Title, Body, FilePath);
}

TSharedRef<SDockTab> FJsonSlateModule::OnSpawnPluginTab(const FSpawnTabArgs& SpawnTabArgs)
{
	TSharedRef<SDockTab> SlateResult = SNew(SDockTab)
		.TabRole(ETabRole::NomadTab);

	TSharedPtr<FJsonObject> JsonObject;
	SlateResult->SetContent(GenerateSlateFromJsonFile(JsonObject));
	InitWidgetProperty(SlateResult, JsonObject);

	// 初始化脚本只在首次打开面板时执行，热重载仅重建 UI。
	if (JsonObject.IsValid() && JsonObject->HasField(TEXT("Root")) && JsonObject->HasField(TEXT("InitPyCmd")))
	{
		FString InitPyCmd;
		JsonObject->TryGetStringField(TEXT("InitPyCmd"), InitPyCmd);
		if (FJsonToSlateWidgetConverter::ExecPythonSpecification(InitPyCmd))
		{
			UE_LOG(LogTemp, Log, TEXT("JsonSlate: InitPyCmd 已执行。"));
		}
	}
	return SlateResult;
}

void FJsonSlateModule::PluginButtonClicked()
{
	FGlobalTabmanager::Get()->TryInvokeTab(JsonSlateTabName);
}

void FJsonSlateModule::InitWidgetProperty(const TSharedRef<SDockTab>& SlateResult, TSharedPtr<FJsonObject>& JsonObject)
{
	if (!JsonObject.IsValid())
	{
		return;
	}
	FString TabLabel;
	if (JsonObject->HasField(TEXT("TabLabel")) && JsonObject->TryGetStringField(TEXT("TabLabel"), TabLabel))
	{
		SlateResult->SetLabel(FText::FromString(TabLabel));
	}
	
	// TODO: Tabsize
	// const TArray<TSharedPtr<FJsonValue>>* TabSizeArray = nullptr;
	// if (JsonObject->HasField(TEXT("InitTabSize")) && JsonObject->TryGetArrayField(TEXT("InitTabSize"), TabSizeArray) && TabSizeArray->Num() >= 2)
	// {
	// 	float Width = (*TabSizeArray)[0]->AsNumber();
	// 	float Height = (*TabSizeArray)[1]->AsNumber();
	// 	UE_LOG(LogTemp, Display, TEXT("TabSize: %f, %f"), Width, Height);
	// 	// 尝试获取父窗口并设置大小
	// 	TSharedPtr<SWindow> ParentWindow = FSlateApplication::Get().FindWidgetWindow(SlateResult);
	// 	if (!ParentWindow.IsValid())
	// 	{
	// 		UE_LOG(LogTemp, Error, TEXT("ParentWindow Error"));
	// 	}
	// 	else
	// 	{
	// 		ParentWindow->Resize(FVector2D(Width, Height));
	// 	}
	// }
}

void FJsonSlateModule::RegisterMenus()
{
	// Owner will be used for cleanup in call to UToolMenus::UnregisterOwner
	FToolMenuOwnerScoped OwnerScoped(this);

	{
		UToolMenu* Menu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu.Window");
		{
			FToolMenuSection& Section = Menu->FindOrAddSection("WindowLayout");
			Section.AddMenuEntryWithCommandList(FJsonSlateCommands::Get().JsonSlatePluginAction, JsonSlateCommandList);
		}
	}

	{
		UToolMenu* ToolbarMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.LevelEditorToolBar.PlayToolBar");
		{
			FToolMenuSection& Section = ToolbarMenu->FindOrAddSection("JsonSlateTools");
			{
				FToolMenuEntry& Entry = Section.AddEntry(FToolMenuEntry::InitToolBarButton(FJsonSlateCommands::Get().JsonSlatePluginAction));
				Entry.SetCommandList(JsonSlateCommandList);
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
	
IMPLEMENT_MODULE(FJsonSlateModule, JsonSlate)

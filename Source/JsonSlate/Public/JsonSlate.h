// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "IDirectoryWatcher.h"
#include "Modules/ModuleManager.h"

class FToolBarBuilder;
class FMenuBuilder;
struct FJsonSlateDirectoryWatchScope;

class FJsonSlateModule : public IModuleInterface
{
public:

	virtual ~FJsonSlateModule() override;

	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
	
	/** This function will be bound to Command. */
	void PluginButtonClicked();

	void InitWidgetProperty(const TSharedRef<SDockTab>& SlateResult, TSharedPtr<FJsonObject>& JsonObject);

private:
	TSharedPtr<class FUICommandList> JsonSlateCommandList;

	void RegisterMenus();
	TSharedRef<class SDockTab> OnSpawnPluginTab(const class FSpawnTabArgs& SpawnTabArgs);
	
	static FString FolderPath;
	static FString JsonPath_SCheckBox;
	static FString JsonPath_SHorizontalBox;
	static FString JsonFilePath;
	static FString JsonPath_SBorder;
	static FString JsonPath_current;
	
	static TSharedRef<SWidget> GenerateSlateFromJsonFile(TSharedPtr<FJsonObject>& JsonObject);

	TSharedPtr<FJsonSlateDirectoryWatchScope> JsonFileDirectoryWatch;
	FTSTicker::FDelegateHandle ReloadTickerHandle;
	bool bReloadQueued = false;
	void OnFileChanged(const TArray<FFileChangeData>& FileChanges);
	void OnJsonSlateTabClosed(TSharedRef<class SDockTab> Tab);
};

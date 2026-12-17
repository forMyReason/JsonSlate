// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class JsonSlate : ModuleRules
{
	public JsonSlate(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		
		PublicIncludePaths.AddRange(
			new string[] {
				// ... add public include paths required here ...
			}
			);
				
		
		PrivateIncludePaths.AddRange(
			new string[] {
				// ... add other private include paths required here ...
			}
			);
			
		
		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"DirectoryWatcher",
				// ... add other public dependencies that you statically link with here ...
			}
			);
			
		
		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Projects",
				"InputCore",
				"EditorFramework",
				"UnrealEd",
				"ToolMenus",
				"CoreUObject",
				"Engine",
				"Slate",
				"SlateCore",
				"Json",
				"JsonUtilities",
				"EditorStyle",
				"AssetRegistry"
				// ... add private dependencies that you statically link with here ...	
			}
			);
		
		
		// 默认不引用 Python 模块，纯 JSON → Slate 不依赖 Python 插件。
		// 需要脚本联动时改为 true，并在项目中启用 Python Editor Script Plugin。
		const bool bEnablePythonSupport = false;
		PrivateDefinitions.Add("WITH_JSONSLATE_PYTHON=" + (bEnablePythonSupport ? "1" : "0"));
		if (bEnablePythonSupport)
		{
			PrivateDependencyModuleNames.Add("PythonScriptPlugin");
			DynamicallyLoadedModuleNames.Add("PythonScriptPlugin");
		}
	}
}

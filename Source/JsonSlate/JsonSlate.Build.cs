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
		
		// 编译期从宿主项目 DefaultGame.ini [JsonSlate] bEnablePythonSupport 读取；缺省 false，不链接 Python 模块。
		// 运行时执行仍须 bAllowPythonExecution=True，并在项目中启用 Python Editor Script Plugin。
		bool bEnablePythonSupport = false;
		if (Target.ProjectFile != null)
		{
			ConfigHierarchy GameConfig = ConfigCache.ReadHierarchy(ConfigHierarchyType.Game, Target.ProjectFile.Directory, Target.Platform);
			GameConfig.GetBool("JsonSlate", "bEnablePythonSupport", out bEnablePythonSupport);
		}
		
		PrivateDefinitions.Add("WITH_JSONSLATE_PYTHON=" + (bEnablePythonSupport ? "1" : "0"));
		if (bEnablePythonSupport)
		{
			PrivateIncludePathModuleNames.Add("PythonScriptPlugin");
			DynamicallyLoadedModuleNames.Add("PythonScriptPlugin");
		}
	}
}

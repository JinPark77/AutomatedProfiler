using UnrealBuildTool;

public class AutomatedProfilerEditor : ModuleRules
{
	public AutomatedProfilerEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.Add("AutomatedProfiler");
		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "EditorSubsystem", "UnrealEd", "Slate", "SlateCore", "ToolMenus", "PropertyEditor", "InputCore", "Json"});
	}
}

// Reconstructed module rules (UE 4.8). The shipping exe links Core, CoreUObject, Engine, InputCore and AIModule
// (path following, AI controllers) plus UMG for the win widget.

using UnrealBuildTool;

public class HelloNeighbour : ModuleRules
{
	public HelloNeighbour(TargetInfo Target)
	{
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "AIModule", "UMG", "Slate", "SlateCore" });
	}
}

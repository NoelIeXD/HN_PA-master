// Editor-only tools module: the HNImport commandlet that rebuilds the game's editor-side assets (re-saves converted
// packages through the engine, creates sound cues, Blueprints, anim Blueprints and the map's gameplay actors).
// Never part of a game build.

using UnrealBuildTool;

public class HelloNeighbourTools : ModuleRules
{
	public HelloNeighbourTools(TargetInfo Target)
	{
		PrivateDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "UnrealEd", "AssetRegistry", "AssetTools",
			"BlueprintGraph", "Kismet", "KismetCompiler", "AnimGraph", "GraphEditor",
			"AIModule", "UMG", "UMGEditor", "MovieSceneCore", "Landscape", "Slate", "SlateCore", "RenderCore", "HelloNeighbour"
		});
	}
}

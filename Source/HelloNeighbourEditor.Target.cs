// Reconstructed editor build target for the game (UE 4.8).

using UnrealBuildTool;
using System.Collections.Generic;

public class HelloNeighbourEditorTarget : TargetRules
{
	public HelloNeighbourEditorTarget(TargetInfo Target)
	{
		Type = TargetType.Editor;
	}

	public override void SetupBinaries(
		TargetInfo Target,
		ref List<UEBuildBinaryConfiguration> OutBuildBinaryConfigurations,
		ref List<string> OutExtraModuleNames
		)
	{
		OutExtraModuleNames.Add("HelloNeighbour");
		OutExtraModuleNames.Add("HelloNeighbourTools");
	}
}

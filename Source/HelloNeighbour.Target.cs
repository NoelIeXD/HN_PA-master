// Reconstructed build target for the game (UE 4.8).

using UnrealBuildTool;
using System.Collections.Generic;

public class HelloNeighbourTarget : TargetRules
{
	public HelloNeighbourTarget(TargetInfo Target)
	{
		Type = TargetType.Game;
	}

	public override void SetupBinaries(
		TargetInfo Target,
		ref List<UEBuildBinaryConfiguration> OutBuildBinaryConfigurations,
		ref List<string> OutExtraModuleNames
		)
	{
		OutExtraModuleNames.Add("HelloNeighbour");
	}
}

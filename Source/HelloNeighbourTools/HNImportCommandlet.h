// HNImport commandlet: builds the editor-side assets of the rebuilt project from the converted game data.
//
//   UE4Editor-Cmd.exe HelloNeighbour.uproject -run=HNImport -mode=<mode> [-list=<file>] [-hnx=<file>]
//
// Modes
//   resave   loads every package named in -list (one long package name per line), reports what it contains and
//            saves it again through the engine (so the editor writes its own asset registry data)
//   check    like resave, without saving (load test)
//   cues     creates the sound cues of an HNX file (nodes, properties and the editor graph)
//   animbp   creates the anim Blueprints (/Game/sosed/NewAnimBlueprint, /Game/player/player_blueprint) with their
//            anim graphs, state machines and event graphs; node values come from the HNX file
//   blueprints  creates every Blueprint class of an HNX file (components, variables, defaults, event graphs)
//   map      adds the original level's Blueprint actors, navigation links, sky sphere, level Blueprint and world
//            settings to /Game/levels/BaseMap (HNX of the cooked BaseMap)
//   sosedscript  makes /Game/sosed_controller a working script on a Neighbor of its own (not in the original)
//   landscape  replaces the terrain stand-in of BaseMap with a real landscape (-data=<landscape export of ue4dec>)
//            with the original's baked lighting (-hnx=<HNX of the cooked BaseMap>)

#pragma once

#include "Commandlets/Commandlet.h"
#include "HNImportCommandlet.generated.h"

class FHnxFile;
struct FHnxObject;
class UAnimGraphNode_Base;
class UAnimBlueprint;
struct FHNBlueprintJob;

UCLASS()
class UHNImportCommandlet : public UCommandlet
{
	GENERATED_UCLASS_BODY()

	virtual int32 Main(const FString& Params) override;

private:
	int32 Resave(const TArray<FString>& PackageNames);
	bool SaveAsset(UObject* Asset);
	UPackage* NewAssetPackage(const FString& PackageName, const FString& AssetName);

	int32 BuildSoundCues(FHnxFile& Hnx);

	bool BuildNeighborAnimBP(FHnxFile& Hnx);
	bool BuildPlayerAnimBP(FHnxFile& Hnx);
	UAnimBlueprint* NewAnimBlueprint(const FString& PackageName, const FString& Name, USkeleton* Skeleton);
	bool SetupAnimNode(FHnxFile& Hnx, const FHnxObject& CDO, UAnimGraphNode_Base* Node, const FString& PropertyName, const TCHAR* ObjectName);
	bool FinishBlueprint(UBlueprint* BP);

	int32 BuildBlueprints(FHnxFile& Hnx);
	void RebuildComponents(FHnxFile& Hnx, FHNBlueprintJob& Job, TSet<FName>& ComponentVariables);
	void RebuildVariables(FHnxFile& Hnx, FHNBlueprintJob& Job, const TSet<FName>& ComponentVariables);
	void RebuildWidgetTree(FHnxFile& Hnx, FHNBlueprintJob& Job);
	void BuildBlueprintGraphs(FHnxFile& Hnx, FHNBlueprintJob& Job);
	void BuildSkySphereGraphs(FHnxFile& Hnx, FHNBlueprintJob& Job);
	bool CompileBlueprintChecked(UBlueprint* BP);

	int32 BuildMap(FHnxFile& Hnx);
	int32 BuildLandscape(const FString& DataFile, FHnxFile& Hnx);
	void ApplyLandscapeLighting(FHnxFile& Hnx, class ALandscape* Landscape);
	UWorld* LoadBaseMap();
	bool SaveMap(UWorld* World);
	void BuildLevelBlueprint(FHnxFile& Hnx, UWorld* World, const TArray<int32>& CookedActors);
	void RestoreActorOrder(FHnxFile& Hnx, ULevel* Level);
	int32 KeepBakedTextures(FHnxFile& Hnx);
	bool BuildSosedScript();
	void ReleaseBakedTextures(FHnxFile& Hnx);

	int32 Errors;
	bool bCheckOnly;
};

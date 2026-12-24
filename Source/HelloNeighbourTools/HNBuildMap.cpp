// BaseMap: the actors the converter cannot write itself (instances of the game's Blueprints, navigation links, the
// game's sky sphere, the level Blueprint and the world settings that name Blueprint classes) are added to the
// composed map with the values of the original level, through the engine's own property loader.

#include "HelloNeighbourTools.h"
#include "HNImportCommandlet.h"
#include "HnxFile.h"
#include "HNGraphBuilder.h"
#include "AssetRegistryModule.h"
#include "EngineUtils.h"
#include "Engine/LevelScriptBlueprint.h"
#include "Engine/LevelScriptActor.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet/KismetMathLibrary.h"
#include "K2Node_ActorBoundEvent.h"
#include "K2Node_IfThenElse.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LightComponent.h"
#include "LightMap.h"
#include "ShadowMap.h"

DEFINE_LOG_CATEGORY_STATIC(LogHNMap, Log, All);

namespace
{
	// Native actor classes the map composer already wrote (or that the editor makes itself)
	bool IsComposedClass(const FString& ClassPath)
	{
		static const TCHAR* Composed[] = {
			TEXT("/Script/Engine.DirectionalLight"), TEXT("/Script/Engine.SkyLight"), TEXT("/Script/Engine.AtmosphericFog"),
			TEXT("/Script/Engine.ExponentialHeightFog"), TEXT("/Script/Engine.PostProcessVolume"), TEXT("/Script/Engine.SphereReflectionCapture"),
			TEXT("/Script/Engine.LightmassImportanceVolume"), TEXT("/Script/Engine.Emitter"), TEXT("/Script/Engine.BlockingVolume"),
			TEXT("/Script/Engine.NavMeshBoundsVolume"), TEXT("/Script/Engine.TriggerBox"), TEXT("/Script/Engine.PlayerStart"),
			TEXT("/Script/Engine.WindDirectionalSource"), TEXT("/Script/Engine.WorldSettings"), TEXT("/Script/Engine.Brush"),
			TEXT("/Script/Landscape.Landscape"), TEXT("/Script/Landscape.LandscapeGizmoActiveActor"), TEXT("/Script/Foliage.InstancedFoliageActor"),
			TEXT("/Script/Engine.AbstractNavData"), TEXT("/Script/Engine.RecastNavMesh"), TEXT("/Script/HelloNeighbour.AmbienceVolume"),
			TEXT("/Script/Engine.LevelScriptActor"),
		};
		for (const TCHAR* C : Composed)
		{
			if (ClassPath == C)
			{
				return true;
			}
		}
		return false;
	}

	bool ReadVector(FHnxFile& Hnx, int32 Obj, const TCHAR* Name, FVector& Out)
	{
		const FHnxObject* O = Hnx.Get(Obj);
		if (!O)
		{
			return false;
		}
		TArray<FHnxTag> Tags;
		Hnx.ParseTags(O->Tags, 0, O->Tags.Num(), Tags);
		const FHnxTag* T = Hnx.FindTag(Tags, Name);
		if (!T || T->Type != TEXT("StructProperty") || T->Size != 12)
		{
			return false;
		}
		const float* F = (const float*)(O->Tags.GetData() + T->ValueOffset);
		Out = FVector(F[0], F[1], F[2]);
		return true;
	}

	bool ReadRotator(FHnxFile& Hnx, int32 Obj, const TCHAR* Name, FRotator& Out)
	{
		FVector V;
		if (!ReadVector(Hnx, Obj, Name, V))
		{
			return false;
		}
		Out = FRotator(V.X, V.Y, V.Z);
		return true;
	}

	// Maps the cooked subobjects of an actor (its components and their subobjects) to the actor's objects by name
	void MapSubobjects(FHnxFile& Hnx, int32 CookedOuter, UObject* Outer)
	{
		for (int32 c : Hnx.Children(CookedOuter))
		{
			UObject* Sub = StaticFindObjectFast(UObject::StaticClass(), Outer, FName(*Hnx.Get(c)->Name));
			if (Sub)
			{
				Hnx.SetResolved(c, Sub);
				MapSubobjects(Hnx, c, Sub);
			}
		}
	}

	void ApplySubobjects(FHnxFile& Hnx, int32 CookedOuter)
	{
		for (int32 c : Hnx.Children(CookedOuter))
		{
			if (UObject* Sub = Hnx.Get(c)->Resolved)
			{
				ApplySubobjects(Hnx, c);
				Hnx.ApplyTags(c, Sub);
			}
		}
	}

	struct FBakedLightingStats
	{
		int32 Meshes, MeshLightMaps, MeshShadowMaps, Lights, DepthMaps, Failed;
		FBakedLightingStats() : Meshes(0), MeshLightMaps(0), MeshShadowMaps(0), Lights(0), DepthMaps(0), Failed(0) {}
	};

	// TArray<FStaticMeshComponentLODInfo> as StaticMeshComponent.cpp serializes it (that serializer is not exported):
	// strip flags, lightmap, shadowmap, override vertex colors (the game has none), painted vertices (stripped when cooked)
	void ReadMeshLODData(FArchive& Ar, UStaticMeshComponent* Mesh)
	{
		int32 Count = 0;
		Ar << Count;
		if (Count < 0 || Count > MAX_STATIC_MESH_LODS)
		{
			Ar.ArIsError = true;
			return;
		}
		Mesh->SetLODDataCount(0, 0);
		Mesh->SetLODDataCount(Count, Count);
		for (int32 i = 0; i < Count && !Ar.IsError(); i++)
		{
			FStaticMeshComponentLODInfo& LOD = Mesh->LODData[i];
			uint8 GlobalStripFlags = 0, ClassStripFlags = 0;
			Ar << GlobalStripFlags << ClassStripFlags;
			if (!(GlobalStripFlags & 2))
			{
				Ar << LOD.LightMap;
				Ar << LOD.ShadowMap;
			}
			if (!(ClassStripFlags & 1))
			{
				uint8 bLoadVertexColorData = 0;
				Ar << bLoadVertexColorData;
				Ar.ArIsError |= bLoadVertexColorData != 0;
			}
			// cooked objects only: no painted vertices
			Ar.ArIsError |= !(GlobalStripFlags & 1);
		}
	}

	// FStaticShadowDepthMap as LightComponent.cpp serializes it (not exported either)
	void ReadShadowDepthMap(FArchive& Ar, FStaticShadowDepthMap& Map)
	{
		Map.Empty();
		Ar << Map.WorldToLight;
		Ar << Map.ShadowMapSizeX;
		Ar << Map.ShadowMapSizeY;
		Ar << Map.DepthSamples;
	}

	// The original level's baked lighting on the components of an actor, from the cooked objects: lightmaps and
	// shadowmaps of static mesh components, static shadow depth maps of lights. The light GUIDs these refer to and
	// the components' lighting flags are among the tagged properties applied before.
	void ApplyBakedLighting(FHnxFile& Hnx, int32 CookedOuter, FBakedLightingStats& Stats)
	{
		for (int32 c : Hnx.Children(CookedOuter))
		{
			UObject* Sub = Hnx.Get(c)->Resolved;
			if (!Sub)
			{
				continue;
			}
			ApplyBakedLighting(Hnx, c, Stats);
			int32 Remaining = 0;
			bool bOk = true;
			UStaticMeshComponent* Mesh = Cast<UStaticMeshComponent>(Sub);
			if (Mesh && !Mesh->IsA<UInstancedStaticMeshComponent>())
			{
				bOk = Hnx.ReadNative(c, [Mesh](FArchive& Ar) { ReadMeshLODData(Ar, Mesh); }, Remaining);
				Stats.Meshes++;
				for (const FStaticMeshComponentLODInfo& LOD : Mesh->LODData)
				{
					Stats.MeshLightMaps += LOD.LightMap ? 1 : 0;
					Stats.MeshShadowMaps += LOD.ShadowMap ? 1 : 0;
				}
				Mesh->MarkRenderStateDirty();
			}
			else if (ULightComponent* Light = Cast<ULightComponent>(Sub))
			{
				BeginReleaseResource(&Light->StaticShadowDepthMap);
				FlushRenderingCommands();
				bOk = Hnx.ReadNative(c, [Light](FArchive& Ar) { ReadShadowDepthMap(Ar, Light->StaticShadowDepthMap); }, Remaining);
				if (Light->HasStaticShadowing() && !Light->HasStaticLighting())
				{
					BeginInitResource(&Light->StaticShadowDepthMap);
				}
				Stats.Lights++;
				Stats.DepthMaps += Light->StaticShadowDepthMap.ShadowMapSizeX > 0 ? 1 : 0;
				Light->MarkRenderStateDirty();
			}
			else
			{
				continue;
			}
			if (!bOk || Remaining != 0)
			{
				UE_LOG(LogHNMap, Error, TEXT("Baked lighting of %s: %s"), *Sub->GetPathName(),
					bOk ? *FString::Printf(TEXT("%d bytes not read"), Remaining) : TEXT("cannot be read"));
				Stats.Failed++;
			}
		}
	}
}

// The original's lightmap, sky occlusion and shadowmap textures in the map package: nothing references them until
// the lighting is applied, so they are kept from garbage collection, and saved (standalone) while the landscape that
// uses some of them is not built yet. ReleaseBakedTextures makes them ordinary map objects again.
int32 UHNImportCommandlet::KeepBakedTextures(FHnxFile& Hnx)
{
	int32 Kept = 0;
	for (int32 i = 1; i <= Hnx.Objects.Num(); i++)
	{
		const FHnxObject& O = *Hnx.Get(i);
		if (O.Kind != 1 || (O.ClassPath != TEXT("/Script/Engine.LightMapTexture2D") && O.ClassPath != TEXT("/Script/Engine.ShadowMapTexture2D")))
		{
			continue;
		}
		UObject* Texture = Hnx.Resolve(i);
		if (!Texture || Texture->GetClass()->GetPathName() != O.ClassPath)
		{
			UE_LOG(LogHNMap, Error, TEXT("Baked lighting texture %s is not in the map"), *O.Path);
			Errors++;
			continue;
		}
		Texture->AddToRoot();
		Texture->SetFlags(RF_Standalone);
		Kept++;
	}
	UE_LOG(LogHNMap, Display, TEXT("Baked lighting textures in the map: %d"), Kept);
	return Kept;
}

void UHNImportCommandlet::ReleaseBakedTextures(FHnxFile& Hnx)
{
	for (int32 i = 1; i <= Hnx.Objects.Num(); i++)
	{
		FHnxObject& O = *Hnx.Get(i);
		if (O.Kind == 1 && O.Resolved && (O.ClassPath == TEXT("/Script/Engine.LightMapTexture2D") || O.ClassPath == TEXT("/Script/Engine.ShadowMapTexture2D")))
		{
			O.Resolved->ClearFlags(RF_Standalone);
			O.Resolved->RemoveFromRoot();
		}
	}
}

// The level's actor list in the original's order (it decides the order of BeginPlay, ticking and actor iterators,
// e.g. GetAllActorsOfClass). The world settings stay first and the builder brush second, as the editor needs; actors
// the game does not have (editor-only ones) follow the original's.
void UHNImportCommandlet::RestoreActorOrder(FHnxFile& Hnx, ULevel* Level)
{
	const int32 CookedLevel = Hnx.FindIndex(TEXT("/Game/levels/BaseMap.BaseMap:PersistentLevel"));
	const FHnxObject* LevelObject = Hnx.Get(CookedLevel);
	if (!LevelObject || LevelObject->Native.Num() < 8)
	{
		UE_LOG(LogHNMap, Error, TEXT("The HNX file has no BaseMap actor list"));
		Errors++;
		return;
	}
	FMemoryReader Ar(LevelObject->Native);
	int32 Owner = 0, Count = 0;
	Ar << Owner << Count;
	TArray<AActor*> Ordered;
	TSet<AActor*> Placed;
	auto Place = [&Ordered, &Placed](AActor* Actor)
	{
		if (Actor && !Placed.Contains(Actor))
		{
			Ordered.Add(Actor);
			Placed.Add(Actor);
		}
	};
	Place(Level->Actors.Num() > 0 ? Level->Actors[0] : nullptr);
	Place(Level->Actors.Num() > 1 ? Cast<ABrush>(Level->Actors[1]) : nullptr);
	int32 Matched = 0, Unmatched = 0;
	for (int32 i = 0; i < Count && !Ar.IsError(); i++)
	{
		int32 Index = 0;
		Ar << Index;
		const FHnxObject* O = Hnx.Get(Index);
		if (!O)
		{
			continue;
		}
		AActor* Actor = FindObject<AActor>(Level, *O->Name);
		if (Actor)
		{
			Place(Actor);
			Matched++;
		}
		else
		{
			UE_LOG(LogHNMap, Display, TEXT("Actor order: %s (%s) is not in the level"), *O->Name, *O->ClassPath);
			Unmatched++;
		}
	}
	TArray<FString> Extra;
	for (AActor* Actor : Level->Actors)
	{
		if (Actor && !Placed.Contains(Actor))
		{
			Extra.Add(Actor->GetName());
		}
		Place(Actor);
	}
	Level->Actors.AssignButKeepOwner(Ordered);
	UE_LOG(LogHNMap, Display, TEXT("Actor order: %d actors in the original's order, %d of the original not present, %d not in the original (%s)"),
		Matched, Unmatched, Extra.Num(), *FString::Join(Extra, TEXT(", ")));
}

int32 UHNImportCommandlet::BuildMap(FHnxFile& Hnx)
{
	UPackage* Package = LoadPackage(nullptr, TEXT("/Game/levels/BaseMap"), LOAD_None);
	UWorld* World = Package ? UWorld::FindWorldInPackage(Package) : nullptr;
	if (!World)
	{
		UE_LOG(LogHNMap, Error, TEXT("/Game/levels/BaseMap could not be loaded"));
		Errors++;
		return 0;
	}
	World->WorldType = EWorldType::Editor;
	World->AddToRoot();
	KeepBakedTextures(Hnx);
	if (!World->bIsWorldInitialized)
	{
		UWorld::InitializationValues IVS;
		IVS.RequiresHitProxies(false);
		IVS.ShouldSimulatePhysics(false);
		IVS.EnableTraceCollision(false);
		IVS.CreateNavigation(false);
		IVS.CreateAISystem(false);
		IVS.AllowAudioPlayback(false);
		IVS.CreatePhysicsScene(true);
		World->InitWorld(IVS);
		World->PersistentLevel->UpdateModelComponents();
		World->UpdateWorldComponents(true, false);
	}
	GEditor->GetEditorWorldContext().SetCurrentWorld(World);
	GWorld = World;
	ULevel* Level = World->PersistentLevel;

	const int32 CookedWorld = Hnx.FindIndex(TEXT("/Game/levels/BaseMap.BaseMap"));
	const int32 CookedLevel = Hnx.FindIndex(TEXT("/Game/levels/BaseMap.BaseMap:PersistentLevel"));
	if (!CookedLevel)
	{
		UE_LOG(LogHNMap, Error, TEXT("The HNX file has no BaseMap level"));
		Errors++;
		return 0;
	}
	Hnx.SetResolved(CookedWorld, World);
	Hnx.SetResolved(CookedLevel, Level);

	// actors that are already in the composed map keep their place; their objects are what references resolve to
	TArray<int32> CookedActors = Hnx.Children(CookedLevel);
	TArray<int32> ToSpawn;
	for (int32 a : CookedActors)
	{
		FHnxObject& O = *Hnx.Get(a);
		if (AActor* Existing = FindObject<AActor>(Level, *O.Name))
		{
			Hnx.SetResolved(a, Existing);
			MapSubobjects(Hnx, a, Existing);
			continue;
		}
		if (IsComposedClass(O.ClassPath) || O.ClassPath.StartsWith(TEXT("/Game/levels/")) || O.ClassPath == TEXT("/Script/Engine.Model"))
		{
			continue;
		}
		UClass* Class = FindObject<UClass>(nullptr, *O.ClassPath);
		if (!Class && O.ClassPath.StartsWith(TEXT("/Game/")))
		{
			Class = LoadObject<UClass>(nullptr, *O.ClassPath);
		}
		if (!Class || !Class->IsChildOf(AActor::StaticClass()))
		{
			continue;
		}
		ToSpawn.Add(a);
	}

	// the template's engine sky sphere stands in for the game's own one
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		if (It->GetClass()->GetName() == TEXT("BP_Sky_Sphere_C"))
		{
			UE_LOG(LogHNMap, Display, TEXT("Replacing the stand-in %s with the game's sky_sphere"), *It->GetName());
			World->EditorDestroyActor(*It, false);
		}
	}

	TArray<int32> Spawned;
	for (int32 a : ToSpawn)
	{
		FHnxObject& O = *Hnx.Get(a);
		UClass* Class = FindObject<UClass>(nullptr, *O.ClassPath);
		if (!Class)
		{
			Class = LoadObject<UClass>(nullptr, *O.ClassPath);
		}
		const int32 Root = Hnx.ObjectTag(a, TEXT("RootComponent"));
		FVector Location(0, 0, 0), Scale(1, 1, 1);
		FRotator Rotation(0, 0, 0);
		ReadVector(Hnx, Root, TEXT("RelativeLocation"), Location);
		ReadRotator(Hnx, Root, TEXT("RelativeRotation"), Rotation);
		ReadVector(Hnx, Root, TEXT("RelativeScale3D"), Scale);

		FActorSpawnParameters Params;
		Params.Name = FName(*O.Name);
		Params.OverrideLevel = Level;
		Params.bNoCollisionFail = true;
		Params.bNoFail = true;
		AActor* Actor = World->SpawnActor(Class, &Location, &Rotation, Params);
		if (!Actor)
		{
			UE_LOG(LogHNMap, Error, TEXT("Could not spawn %s (%s)"), *O.Name, *O.ClassPath);
			Errors++;
			continue;
		}
		Actor->SetActorScale3D(Scale);
		Hnx.SetResolved(a, Actor);
		MapSubobjects(Hnx, a, Actor);
		Spawned.Add(a);
	}

	// values of the original instances (references between actors resolve now that all exist)
	for (int32 a : Spawned)
	{
		AActor* Actor = CastChecked<AActor>(Hnx.Get(a)->Resolved);
		ApplySubobjects(Hnx, a);
		Hnx.ApplyTags(a, Actor);
		if (USceneComponent* RootComp = Actor->GetRootComponent())
		{
			RootComp->UpdateComponentToWorld();
		}
		Actor->MarkComponentsRenderStateDirty();
	}

	// world settings: the game's game mode and the rest of its settings
	if (AWorldSettings* Settings = World->GetWorldSettings())
	{
		for (int32 a : CookedActors)
		{
			if (Hnx.Get(a)->ClassPath == TEXT("/Script/Engine.WorldSettings"))
			{
				Hnx.SetResolved(a, Settings);
				Hnx.ApplyTags(a, Settings);
				UE_LOG(LogHNMap, Display, TEXT("World settings: game mode %s"), Settings->DefaultGameMode ? *Settings->DefaultGameMode->GetPathName() : TEXT("none"));
			}
		}
	}

	BuildLevelBlueprint(Hnx, World, CookedActors);

	// the original's baked lighting (its lightmap textures and precomputed light volume are in the composed map)
	FBakedLightingStats Stats;
	for (int32 a : CookedActors)
	{
		if (Hnx.Get(a)->Resolved)
		{
			ApplyBakedLighting(Hnx, a, Stats);
		}
	}
	UE_LOG(LogHNMap, Display, TEXT("Baked lighting: %d static mesh components (%d lightmaps, %d shadowmaps), %d lights (%d static shadow depth maps)"),
		Stats.Meshes, Stats.MeshLightMaps, Stats.MeshShadowMaps, Stats.Lights, Stats.DepthMaps);
	Errors += Stats.Failed;

	RestoreActorOrder(Hnx, Level);

	UE_LOG(LogHNMap, Display, TEXT("BaseMap: placed %d actors"), Spawned.Num());
	Package->SetDirtyFlag(true);
	const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetMapPackageExtension());
	// standalone objects too: the landscape's baked textures, which only the landscape step will reference
	if (!UPackage::SavePackage(Package, World, RF_Standalone, *File, GError, nullptr, false, true, SAVE_NoError))
	{
		UE_LOG(LogHNMap, Error, TEXT("Failed to save %s"), *File);
		Errors++;
	}
	return Spawned.Num();
}

// The level Blueprint: the back door trigger (TriggerBox_1) tells the Neighbor when the player walks in.
void UHNImportCommandlet::BuildLevelBlueprint(FHnxFile& Hnx, UWorld* World, const TArray<int32>& CookedActors)
{
	ULevel* Level = World->PersistentLevel;
	ULevelScriptBlueprint* LSB = Level->GetLevelScriptBlueprint(false);
	if (!LSB)
	{
		UE_LOG(LogHNMap, Error, TEXT("No level Blueprint"));
		Errors++;
		return;
	}
	for (UEdGraph* Graph : LSB->UbergraphPages)
	{
		TArray<UEdGraphNode*> Existing = Graph->Nodes;
		for (UEdGraphNode* N : Existing)
		{
			FBlueprintEditorUtils::RemoveNode(LSB, N, true);
		}
	}
	const UEdGraphSchema_K2* K2 = GetDefault<UEdGraphSchema_K2>();
	if (FBlueprintEditorUtils::FindNewVariableIndex(LSB, TEXT("IntroCamera1")) == INDEX_NONE)
	{
		FBlueprintEditorUtils::AddMemberVariable(LSB, TEXT("IntroCamera1"), FEdGraphPinType(K2->PC_Object, TEXT(""), UObject::StaticClass(), false, false));
		const int32 Var = FBlueprintEditorUtils::FindNewVariableIndex(LSB, TEXT("IntroCamera1"));
		if (Var != INDEX_NONE)
		{
			LSB->NewVariables[Var].PropertyFlags = CPF_Edit | CPF_BlueprintVisible | CPF_DisableEditOnTemplate;
		}
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(LSB);

	UClass* SosedClass = FindObject<UClass>(nullptr, TEXT("/Script/HelloNeighbour.Sosed"));
	UClass* HumanClass = FindObject<UClass>(nullptr, TEXT("/Script/HelloNeighbour.Human"));
	AActor* Trigger = FindObject<AActor>(Level, TEXT("TriggerBox_1"));
	FHNGraphBuilder G(LSB, LSB->UbergraphPages[0], Errors);
	G.OverrideEvent(AActor::StaticClass(), TEXT("ReceiveBeginPlay"), 0, -200);
	if (Trigger && SosedClass && HumanClass)
	{
		FGraphNodeCreator<UK2Node_ActorBoundEvent>* C;
		UK2Node_ActorBoundEvent* Bound = G.Begin<UK2Node_ActorBoundEvent>(0, 0, C);
		Bound->InitializeActorBoundEventParams(Trigger, FindField<UMulticastDelegateProperty>(AActor::StaticClass(), TEXT("OnActorBeginOverlap")));
		G.End(C);
		UK2Node_DynamicCast* AsHuman = G.CastTo(HumanClass, 300, 0);
		UK2Node_CallFunction* Find = G.Call(SosedClass, TEXT("FindSosed"), 600, 0);
		UK2Node_CallFunction* NotEq = G.Call(UKismetMathLibrary::StaticClass(), TEXT("NotEqual_ObjectObject"), 850, 150);
		UK2Node_IfThenElse* Branch = G.Add<UK2Node_IfThenElse>(1100, 0);
		UK2Node_CallFunction* Action = G.Call(SosedClass, TEXT("OnGameAction"), 1350, 0);
		G.Link(G.Then(Bound), G.ExecIn(AsHuman));
		G.Link(G.Pin(Bound, TEXT("OtherActor")), AsHuman->GetCastSourcePin());
		G.Link(AsHuman->GetValidCastPin(), G.ExecIn(Find));
		G.Link(G.Then(Find), G.ExecIn(Branch));
		G.Link(FHNGraphBuilder::Result(Find), G.Pin(NotEq, TEXT("A")));
		G.Link(FHNGraphBuilder::Result(NotEq), Branch->GetConditionPin());
		G.Link(Branch->GetThenPin(), G.ExecIn(Action));
		G.Link(FHNGraphBuilder::Result(Find), FHNGraphBuilder::Self(Action));
		if (UEdGraphPin* P = G.Pin(Action, TEXT("action")))
		{
			P->DefaultValue = TEXT("Backdoor");
		}
	}
	else
	{
		UE_LOG(LogHNMap, Error, TEXT("Level Blueprint: TriggerBox_1 or the game classes are missing"));
		Errors++;
	}
	CompileBlueprintChecked(LSB);

	// values of the original level script actor
	if (ALevelScriptActor* LSA = Level->GetLevelScriptActor())
	{
		for (int32 a : CookedActors)
		{
			if (Hnx.Get(a)->ClassPath == TEXT("/Game/levels/BaseMap.BaseMap_C"))
			{
				Hnx.SetResolved(a, LSA);
				Hnx.ApplyTags(a, LSA);
			}
		}
	}
}

// The game's landscape as a real, editable Landscape: same origin, transform, component layout, 16-bit heights,
// paint layers with their weights, material and LOD settings, and the original's baked lighting. Replaces the
// static-mesh terrain stand-in.

#include "HelloNeighbourTools.h"
#include "HNImportCommandlet.h"
#include "HnxFile.h"
#include "EngineUtils.h"
#include "LightMap.h"
#include "ShadowMap.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "LandscapeComponent.h"
#include "LandscapeHeightfieldCollisionComponent.h"
#include "LandscapeLayerInfoObject.h"

DEFINE_LOG_CATEGORY_STATIC(LogHNLandscape, Log, All);

UWorld* UHNImportCommandlet::LoadBaseMap()
{
	UPackage* Package = LoadPackage(nullptr, TEXT("/Game/levels/BaseMap"), LOAD_None);
	UWorld* World = Package ? UWorld::FindWorldInPackage(Package) : nullptr;
	if (!World)
	{
		return nullptr;
	}
	World->WorldType = EWorldType::Editor;
	World->AddToRoot();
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
	return World;
}

bool UHNImportCommandlet::SaveMap(UWorld* World)
{
	UPackage* Package = World->GetOutermost();
	Package->SetDirtyFlag(true);
	const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetMapPackageExtension());
	if (!UPackage::SavePackage(Package, World, RF_NoFlags, *File, GError, nullptr, false, true, SAVE_NoError))
	{
		UE_LOG(LogHNLandscape, Error, TEXT("Failed to save %s"), *File);
		Errors++;
		return false;
	}
	return true;
}

// The original's baked lighting on the landscape: each component gets the lightmap and shadowmap of the original
// component at the same section base, with that component's lighting values (precomputed visibility id, lights it
// ignores, cached-lighting flag, state id). Runs after every landscape edit, as edits drop lighting.
void UHNImportCommandlet::ApplyLandscapeLighting(FHnxFile& Hnx, ALandscape* Landscape)
{
	TMap<FIntPoint, int32> Original;
	for (int32 i = 1; i <= Hnx.Objects.Num(); i++)
	{
		const FHnxObject& O = *Hnx.Get(i);
		if (O.Kind != 1 || O.ClassPath != TEXT("/Script/Landscape.LandscapeComponent"))
		{
			continue;
		}
		TArray<FHnxTag> Tags;
		Hnx.ParseTags(O.Tags, 0, O.Tags.Num(), Tags);
		const FHnxTag* X = Hnx.FindTag(Tags, TEXT("SectionBaseX"));
		const FHnxTag* Y = Hnx.FindTag(Tags, TEXT("SectionBaseY"));
		Original.Add(FIntPoint(X ? Hnx.Int32At(O.Tags, X->ValueOffset) : 0, Y ? Hnx.Int32At(O.Tags, Y->ValueOffset) : 0), i);
	}

	TArray<FString> LightingProperties;
	LightingProperties.Add(TEXT("VisibilityId"));
	LightingProperties.Add(TEXT("IrrelevantLights"));
	LightingProperties.Add(TEXT("bHasCachedStaticLighting"));
	LightingProperties.Add(TEXT("StateId"));

	int32 Applied = 0, LightMaps = 0, ShadowMaps = 0, BoundsDiffer = 0;
	for (ULandscapeComponent* Component : Landscape->LandscapeComponents)
	{
		const int32* Found = Original.Find(FIntPoint(Component->SectionBaseX, Component->SectionBaseY));
		if (!Found)
		{
			UE_LOG(LogHNLandscape, Error, TEXT("No original landscape component at %d,%d"), Component->SectionBaseX, Component->SectionBaseY);
			Errors++;
			continue;
		}
		const FHnxObject& O = *Hnx.Get(*Found);

		// the heights must be the original's for its lighting to fit: compare the component bounds
		TArray<FHnxTag> Tags;
		Hnx.ParseTags(O.Tags, 0, O.Tags.Num(), Tags);
		if (const FHnxTag* Box = Hnx.FindTag(Tags, TEXT("CachedLocalBox")))
		{
			const float* F = (const float*)(O.Tags.GetData() + Box->ValueOffset);
			const FBox OriginalBox(FVector(F[0], F[1], F[2]), FVector(F[3], F[4], F[5]));
			if (OriginalBox.Min != Component->CachedLocalBox.Min || OriginalBox.Max != Component->CachedLocalBox.Max)
			{
				UE_LOG(LogHNLandscape, Error, TEXT("%s: bounds %s differ from the original's %s"), *Component->GetName(),
					*Component->CachedLocalBox.ToString(), *OriginalBox.ToString());
				BoundsDiffer++;
				Errors++;
			}
		}

		Hnx.ApplyTags(*Found, Component, LightingProperties);
		int32 Remaining = 0;
		if (!Hnx.ReadNative(*Found, [Component](FArchive& Ar) { Ar << Component->LightMap; Ar << Component->ShadowMap; }, Remaining))
		{
			UE_LOG(LogHNLandscape, Error, TEXT("Baked lighting of %s cannot be read"), *O.Path);
			Errors++;
			continue;
		}
		LightMaps += Component->LightMap ? 1 : 0;
		ShadowMaps += Component->ShadowMap ? 1 : 0;
		Component->MarkRenderStateDirty();
		Applied++;
	}
	UE_LOG(LogHNLandscape, Display, TEXT("Landscape baked lighting: %d of %d components (%d lightmaps, %d shadowmaps), %d with other bounds than the original"),
		Applied, Landscape->LandscapeComponents.Num(), LightMaps, ShadowMaps, BoundsDiffer);
}

int32 UHNImportCommandlet::BuildLandscape(const FString& DataFile, FHnxFile& Hnx)
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *DataFile))
	{
		UE_LOG(LogHNLandscape, Error, TEXT("Cannot read %s"), *DataFile);
		Errors++;
		return 0;
	}
	FMemoryReader Ar(Bytes);
	uint8 Magic[4];
	Ar.Serialize(Magic, 4);
	int32 MinX, MinY, VertsX, VertsY, ComponentQuads, NumSubsections, SubsectionQuads, MaxLOD, Falloff;
	float LODDistance;
	double Loc[3], Rot[3], Scale[3];
	Ar << MinX << MinY << VertsX << VertsY << ComponentQuads << NumSubsections << SubsectionQuads << MaxLOD << Falloff << LODDistance;
	for (int32 i = 0; i < 3; i++) Ar << Loc[i];
	for (int32 i = 0; i < 3; i++) Ar << Rot[i];
	for (int32 i = 0; i < 3; i++) Ar << Scale[i];
	FString ActorName, GuidText, MaterialPath;
	Ar << ActorName << GuidText << MaterialPath;
	int32 NumComponents = 0;
	Ar << NumComponents;
	TSet<FIntPoint> Present;
	for (int32 i = 0; i < NumComponents; i++)
	{
		int32 X, Y;
		Ar << X << Y;
		Present.Add(FIntPoint(X, Y));
	}
	int32 NumLayers = 0;
	Ar << NumLayers;
	TArray<FString> LayerNames, LayerInfoPaths;
	for (int32 i = 0; i < NumLayers; i++)
	{
		FString N, P;
		Ar << N << P;
		LayerNames.Add(N);
		LayerInfoPaths.Add(P);
	}
	TArray<uint16> Heights;
	Heights.SetNumUninitialized(VertsX * VertsY);
	Ar.Serialize(Heights.GetData(), Heights.Num() * sizeof(uint16));
	TArray<FLandscapeImportLayerInfo> Layers;
	for (int32 i = 0; i < NumLayers; i++)
	{
		FLandscapeImportLayerInfo Info;
		Info.LayerName = FName(*LayerNames[i]);
		Info.LayerInfo = LoadObject<ULandscapeLayerInfoObject>(nullptr, *LayerInfoPaths[i]);
		Info.LayerData.SetNumUninitialized(VertsX * VertsY);
		Ar.Serialize(Info.LayerData.GetData(), Info.LayerData.Num());
		if (!Info.LayerInfo)
		{
			UE_LOG(LogHNLandscape, Error, TEXT("Layer info %s not found"), *LayerInfoPaths[i]);
			Errors++;
		}
		Layers.Add(Info);
	}
	if (Ar.IsError() || MinX != 0 || MinY != 0)
	{
		UE_LOG(LogHNLandscape, Error, TEXT("%s is not valid landscape data"), *DataFile);
		Errors++;
		return 0;
	}

	UWorld* World = LoadBaseMap();
	if (!World)
	{
		UE_LOG(LogHNLandscape, Error, TEXT("/Game/levels/BaseMap could not be loaded"));
		Errors++;
		return 0;
	}
	KeepBakedTextures(Hnx);

	// the static-mesh stand-in and any landscape from an earlier run go
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* Actor = *It;
		bool bRemove = Actor->IsA<ALandscapeProxy>();
		if (AStaticMeshActor* SMA = Cast<AStaticMeshActor>(Actor))
		{
			UStaticMesh* Mesh = SMA->GetStaticMeshComponent() ? SMA->GetStaticMeshComponent()->StaticMesh : nullptr;
			bRemove = Mesh && Mesh->GetOutermost()->GetName() == TEXT("/Game/levels/BaseMap_Terrain");
		}
		if (bRemove)
		{
			UE_LOG(LogHNLandscape, Display, TEXT("Removing %s"), *Actor->GetName());
			World->EditorDestroyActor(Actor, false);
		}
	}
	CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);

	FActorSpawnParameters Params;
	Params.Name = FName(*ActorName);
	Params.bNoCollisionFail = true;
	const FVector Location(Loc[0], Loc[1], Loc[2]);
	const FRotator Rotation(Rot[0], Rot[1], Rot[2]);
	ALandscape* Landscape = World->SpawnActor<ALandscape>(ALandscape::StaticClass(), Location, Rotation, Params);
	Landscape->SetActorRelativeScale3D(FVector(Scale[0], Scale[1], Scale[2]));
	Landscape->LandscapeMaterial = LoadObject<UMaterialInterface>(nullptr, *MaterialPath);
	Landscape->MaxLODLevel = MaxLOD;
	Landscape->LODDistanceFactor = LODDistance;
	Landscape->LODFalloff = Falloff == 1 ? ELandscapeLODFalloff::SquareRoot : ELandscapeLODFalloff::Linear;
	FGuid Guid;
	if (!FGuid::Parse(GuidText, Guid))
	{
		Guid = FGuid::NewGuid();
	}
	Landscape->Import(Guid, VertsX, VertsY, ComponentQuads, NumSubsections, SubsectionQuads, Heights.GetData(), TEXT(""), Layers);
	// as the editor's new-landscape tool does
	Landscape->StaticLightingLOD = FMath::DivideAndRoundUp(FMath::CeilLogTwo((VertsX * VertsY) / (2048 * 2048) + 1), (uint32)2);
	ULandscapeInfo* Info = Landscape->GetLandscapeInfo(true);
	Info->UpdateLayerInfoMap(Landscape);

	// components the game's landscape does not have
	TArray<ULandscapeComponent*> Components = Landscape->LandscapeComponents;
	int32 Removed = 0;
	for (ULandscapeComponent* Component : Components)
	{
		if (Present.Contains(FIntPoint(Component->SectionBaseX, Component->SectionBaseY)))
		{
			continue;
		}
		if (ULandscapeHeightfieldCollisionComponent* Collision = Component->CollisionComponent.Get())
		{
			Landscape->CollisionComponents.Remove(Collision);
			Collision->DestroyComponent();
		}
		Landscape->LandscapeComponents.Remove(Component);
		Component->DestroyComponent();
		Removed++;
	}
	ULandscapeInfo::RecreateLandscapeInfo(World, true);

	UE_LOG(LogHNLandscape, Display, TEXT("Landscape %s: %dx%d vertices, %d components (%d removed), %d paint layers, material %s"),
		*Landscape->GetName(), VertsX, VertsY, Landscape->LandscapeComponents.Num(), Removed, NumLayers,
		Landscape->LandscapeMaterial ? *Landscape->LandscapeMaterial->GetPathName() : TEXT("none"));
	if (Landscape->LandscapeComponents.Num() != NumComponents)
	{
		UE_LOG(LogHNLandscape, Error, TEXT("Expected %d components"), NumComponents);
		Errors++;
	}
	ApplyLandscapeLighting(Hnx, Landscape);
	RestoreActorOrder(Hnx, World->PersistentLevel);
	// every baked texture is referenced by a component now
	ReleaseBakedTextures(Hnx);

	// what the saved map carries (Blueprint construction scripts ran again on load)
	int32 MeshLightMaps = 0, MeshShadowMaps = 0, DepthMaps = 0;
	for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
	{
		if (It->GetOutermost() == World->GetOutermost() && !It->IsPendingKill() && !It->IsTemplate())
		{
			bool bLightMap = false, bShadowMap = false;
			for (const FStaticMeshComponentLODInfo& LOD : It->LODData)
			{
				bLightMap |= LOD.LightMap != nullptr;
				bShadowMap |= LOD.ShadowMap != nullptr;
			}
			MeshLightMaps += bLightMap ? 1 : 0;
			MeshShadowMaps += bShadowMap ? 1 : 0;
		}
	}
	for (TObjectIterator<ULightComponent> It; It; ++It)
	{
		if (It->GetOutermost() == World->GetOutermost() && !It->IsPendingKill() && !It->IsTemplate())
		{
			DepthMaps += It->StaticShadowDepthMap.ShadowMapSizeX > 0 ? 1 : 0;
		}
	}
	UE_LOG(LogHNLandscape, Display, TEXT("Baked lighting in the map: %d static mesh components with lightmaps, %d with shadowmaps, %d lights with static shadow depth maps"),
		MeshLightMaps, MeshShadowMaps, DepthMaps);
	SaveMap(World);
	return Landscape->LandscapeComponents.Num();
}

#include "HelloNeighbourTools.h"
#include "HNImportCommandlet.h"
#include "HnxFile.h"
#include "AssetRegistryModule.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Animation/BlendSpaceBase.h"
#include "PhysicsEngine/PhysicsAsset.h"

DEFINE_LOG_CATEGORY_STATIC(LogHNImport, Log, All);

namespace
{
	// Puts fatal errors (failed checks, out of memory) into the log with their message and call stack before the
	// engine's own handling, which in a commandlet can fail before it writes them
	class FHNErrorDevice : public FOutputDeviceError
	{
	public:
		FOutputDeviceError* Inner;

		explicit FHNErrorDevice(FOutputDeviceError* InInner) : Inner(InInner) {}

		virtual void Serialize(const TCHAR* Msg, ELogVerbosity::Type Verbosity, const class FName& Category) override
		{
			static ANSICHAR Stack[65536];
			Stack[0] = 0;
			FPlatformStackWalk::StackWalkAndDump(Stack, sizeof(Stack), 1);
			GLog->Logf(ELogVerbosity::Error, TEXT("HNImport fatal error: %s"), Msg);
			GLog->Logf(ELogVerbosity::Error, TEXT("%s"), ANSI_TO_TCHAR(Stack));
			GLog->Flush();
			Inner->Serialize(Msg, Verbosity, Category);
		}

		virtual void HandleError() override
		{
			Inner->HandleError();
		}
	};
}

UHNImportCommandlet::UHNImportCommandlet(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, Errors(0)
	, bCheckOnly(false)
{
	IsClient = false;
	IsServer = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UHNImportCommandlet::Main(const FString& Params)
{
	FString Mode;
	FParse::Value(*Params, TEXT("mode="), Mode);

	static FHNErrorDevice ErrorDevice(GError);
	GError = &ErrorDevice;

	// The asset registry is used while saving; have it complete before anything is loaded or saved.
	FAssetRegistryModule& AssetRegistryModule = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry"));
	AssetRegistryModule.Get().SearchAllAssets(true);

	if (Mode == TEXT("resave") || Mode == TEXT("check"))
	{
		FString ListFile;
		FParse::Value(*Params, TEXT("list="), ListFile);
		TArray<FString> Lines;
		if (!FFileHelper::LoadANSITextFileToStrings(*ListFile, nullptr, Lines))
		{
			UE_LOG(LogHNImport, Error, TEXT("Cannot read %s"), *ListFile);
			return 1;
		}
		TArray<FString> Names;
		for (const FString& Line : Lines)
		{
			FString Name = Line;
			Name.Trim();
			Name.TrimTrailing();
			if (!Name.IsEmpty())
			{
				Names.Add(Name);
			}
		}
		bCheckOnly = Mode == TEXT("check");
		Resave(Names);
	}
	else if (Mode == TEXT("cues") || Mode == TEXT("animbp") || Mode == TEXT("blueprints") || Mode == TEXT("map"))
	{
		FString HnxName;
		FParse::Value(*Params, TEXT("hnx="), HnxName);
		FHnxFile Hnx;
		if (!Hnx.Load(HnxName))
		{
			return 1;
		}
		if (Mode == TEXT("cues"))
		{
			const int32 Built = BuildSoundCues(Hnx);
			UE_LOG(LogHNImport, Display, TEXT("Built %d sound cues"), Built);
		}
		else if (Mode == TEXT("map"))
		{
			const int32 Placed = BuildMap(Hnx);
			UE_LOG(LogHNImport, Display, TEXT("Placed %d actors"), Placed);
		}
		else if (Mode == TEXT("blueprints"))
		{
			const int32 Built = BuildBlueprints(Hnx);
			UE_LOG(LogHNImport, Display, TEXT("Built %d Blueprints"), Built);
		}
		else
		{
			BuildNeighborAnimBP(Hnx);
			BuildPlayerAnimBP(Hnx);
		}
		for (const FString& M : Hnx.Missing)
		{
			UE_LOG(LogHNImport, Warning, TEXT("Unresolved: %s"), *M);
		}
	}
	else if (Mode == TEXT("sosedscript"))
	{
		BuildSosedScript();
	}
	else if (Mode == TEXT("landscape"))
	{
		FString DataFile, HnxName;
		FParse::Value(*Params, TEXT("data="), DataFile);
		FParse::Value(*Params, TEXT("hnx="), HnxName);
		FHnxFile Hnx;
		if (!Hnx.Load(HnxName))
		{
			return 1;
		}
		BuildLandscape(DataFile, Hnx);
		for (const FString& M : Hnx.Missing)
		{
			UE_LOG(LogHNImport, Warning, TEXT("Unresolved: %s"), *M);
		}
	}
	else
	{
		UE_LOG(LogHNImport, Error, TEXT("Unknown mode '%s'"), *Mode);
		return 1;
	}

	UE_LOG(LogHNImport, Display, TEXT("HNImport %s finished with %d error(s)"), *Mode, Errors);
	return Errors == 0 ? 0 : 1;
}

bool UHNImportCommandlet::SaveAsset(UObject* Asset)
{
	UPackage* Package = Asset->GetOutermost();
	const FString File = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
	Package->SetDirtyFlag(true);
	if (!UPackage::SavePackage(Package, Asset, RF_Standalone, *File, GError, nullptr, false, true, SAVE_NoError))
	{
		UE_LOG(LogHNImport, Error, TEXT("Failed to save %s"), *File);
		Errors++;
		return false;
	}
	return true;
}

int32 UHNImportCommandlet::Resave(const TArray<FString>& PackageNames)
{
	TArray<UObject*> Assets;
	for (const FString& Name : PackageNames)
	{
		UPackage* Package = LoadPackage(nullptr, *Name, LOAD_None);
		UObject* Asset = Package ? FindObject<UObject>(Package, *FPackageName::GetLongPackageAssetName(Name)) : nullptr;
		if (!Asset)
		{
			UE_LOG(LogHNImport, Error, TEXT("Could not load %s"), *Name);
			Errors++;
			continue;
		}
		Assets.Add(Asset);
	}

	for (UObject* Asset : Assets)
	{
		FString Info;
		if (USkeletalMesh* Mesh = Cast<USkeletalMesh>(Asset))
		{
			FSkeletalMeshResource* Resource = Mesh->GetImportedResource();
			const FStaticLODModel& LOD = Resource->LODModels[0];
			int32 Soft = 0, Rigid = 0;
			for (const FSkelMeshChunk& Chunk : LOD.Chunks)
			{
				Soft += Chunk.SoftVertices.Num();
				Rigid += Chunk.RigidVertices.Num();
			}
			Info = FString::Printf(TEXT("%d bones, %d LODs, LOD0: %d vertices (%d rigid + %d soft), %d sections, %d indices, skeleton %s, physics %s"),
				Mesh->RefSkeleton.GetNum(), Resource->LODModels.Num(), LOD.NumVertices, Rigid, Soft, LOD.Sections.Num(),
				LOD.MultiSizeIndexContainer.GetIndexBuffer()->Num(),
				Mesh->Skeleton ? *Mesh->Skeleton->GetName() : TEXT("none"), Mesh->PhysicsAsset ? *Mesh->PhysicsAsset->GetName() : TEXT("none"));
			if (Rigid + Soft != (int32)LOD.NumVertices)
			{
				UE_LOG(LogHNImport, Error, TEXT("%s: chunk vertices do not add up"), *Asset->GetPathName());
				Errors++;
			}
		}
		else if (UAnimSequence* Seq = Cast<UAnimSequence>(Asset))
		{
			Info = FString::Printf(TEXT("%d frames, %.4f s, %d raw tracks, %d track names, %d compressed bytes, skeleton %s"),
				Seq->NumFrames, Seq->SequenceLength, Seq->RawAnimationData.Num(), Seq->AnimationTrackNames.Num(),
				Seq->CompressedByteStream.Num(), Seq->GetSkeleton() ? *Seq->GetSkeleton()->GetName() : TEXT("none"));
			if (Seq->RawAnimationData.Num() != Seq->TrackToSkeletonMapTable.Num() || Seq->AnimationTrackNames.Num() != Seq->TrackToSkeletonMapTable.Num())
			{
				UE_LOG(LogHNImport, Error, TEXT("%s: raw data / track tables do not match"), *Asset->GetPathName());
				Errors++;
			}
			for (const FRawAnimSequenceTrack& Track : Seq->RawAnimationData)
			{
				if ((Track.PosKeys.Num() != 1 && Track.PosKeys.Num() != Seq->NumFrames) || (Track.RotKeys.Num() != 1 && Track.RotKeys.Num() != Seq->NumFrames))
				{
					UE_LOG(LogHNImport, Error, TEXT("%s: raw track key counts are wrong"), *Asset->GetPathName());
					Errors++;
					break;
				}
			}
		}
		else if (USkeleton* Skeleton = Cast<USkeleton>(Asset))
		{
			Info = FString::Printf(TEXT("%d bones, %d bone tree nodes, guid %s"), Skeleton->GetReferenceSkeleton().GetNum(),
				Skeleton->GetBoneTree().Num(), *Skeleton->GetGuid().ToString());
		}
		else if (UPhysicsAsset* Physics = Cast<UPhysicsAsset>(Asset))
		{
			Info = FString::Printf(TEXT("%d bodies, %d constraints"), Physics->BodySetup.Num(), Physics->ConstraintSetup.Num());
		}
		else if (UBlendSpaceBase* BlendSpace = Cast<UBlendSpaceBase>(Asset))
		{
			Info = FString::Printf(TEXT("%d samples, skeleton %s"), BlendSpace->GetBlendSamples().Num(),
				BlendSpace->GetSkeleton() ? *BlendSpace->GetSkeleton()->GetName() : TEXT("none"));
		}
		UE_LOG(LogHNImport, Display, TEXT("%s %s: %s"), *Asset->GetClass()->GetName(), *Asset->GetPathName(), *Info);
	}

	int32 Saved = 0;
	for (UObject* Asset : Assets)
	{
		if (bCheckOnly)
		{
			continue;
		}
		if (SaveAsset(Asset))
		{
			Saved++;
		}
	}
	UE_LOG(LogHNImport, Display, TEXT("Saved %d of %d packages"), Saved, PackageNames.Num());
	return Saved;
}

// The Neighbor's navigation grid - port of the decompiled code (RVAs of HelloNeighbour-Win64-Shipping.exe)

#include "HelloNeighbour.h"
#include "PathManager.h"
#include "FlatObject.h"
#include "Sosed.h"
#include "FlatComponents.h"

// A probe of the grid build: one per grid position (0x1c bytes)
struct FHNProbe
{
	FVector Center;
	int32 X;
	int32 Y;
	int32 Z;
	int32 Type;                                                    // 0 standing fits, 1 crouching fits, 3 blocked/outside
};

static void AddLink(FHNCell* Cell, FHNCell* Target, AFlatDoor* Door, int32 DoorPart)
{
	FHNCellLink Link;
	Link.Cell = Target;
	Link.Door = Door;
	Link.DoorPart = DoorPart;
	Cell->Links.Add(Link);
}

static bool IsDoor(UObject* Object)
{
	return Object && Object->GetClass()->IsChildOf(AFlatDoor::StaticClass());
}

// FUN_1400FE510
APathManager::APathManager(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	cellSize = FVector(50.f, 50.f, 40.f);
	PrimaryActorTick.bCanEverTick = true;
	surfaceAngle = 45.f;
	showCells = false;
	showPaths = false;
	characterCapsuleHalfHeight = 88.f;
	characterCapsuleRadius = 34.f;
	characterCrouchCapsuleHalfHeight = 40.f;
	surfaceMaxHeight = 40.f;
	BuildStep = 0;
	GridMin = FVector::ZeroVector;
	GridSize = FIntVector(0, 0, 0);
	LastChangeTime = 0.f;
}

// 0x118FC0
void APathManager::FinishDestroy()
{
	Super::FinishDestroy();
	for (int32 i = 0; i < Cells.Num(); i++)
	{
		if (Cells[i])
		{
			delete Cells[i];
		}
	}
	Cells.Empty();
}

// 0x138F70: spawns the Neighbor in a standalone game (in the editor key O does), builds the grid on the fourth tick
// and draws it for debugging
void APathManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!ASosed::FindSosed())
	{
		if (GetWorld()->WorldType == EWorldType::PIE)
		{
			// "Create the neighbor - key 'O' or 'Start'"
			GEngine->AddOnScreenDebugMessage(-1, -1.f, FColor::White,
				FString(TEXT("\x0421\x043E\x0437\x0434\x0430\x0442\x044C \x0441\x043E\x0441\x0435\x0434\x0430 - \x043A\x043D\x043E\x043F\x043A\x0430 'O' \x0438\x043B\x0438 'Start'")));
		}
		else
		{
			ASosed* NewSosed = Cast<ASosed>(GetWorld()->SpawnActor(ASosed::StaticClass(), nullptr, nullptr, FActorSpawnParameters()));
			NewSosed->RestartScript();
			NewSosed->SpawnDefaultController();
		}
	}
	else if (BuildStep < 4)
	{
		if (BuildStep < 3)
		{
			if (GetWorld()->WorldType == EWorldType::PIE && BuildStep == 0)
			{
				// "Building the paths, wait. Do not resize the window!"
				GEngine->AddOnScreenDebugMessage(-1, 1.f, FColor::White,
					FString(TEXT("\x0421\x0442\x0440\x043E\x0438\x043C \x043F\x0443\x0442\x0438, \x043F\x043E\x0433\x043E\x0434\x0438\x0442\x0435. \x041D\x0435 \x043C\x0435\x043D\x044F\x0442\x044C \x0440\x0430\x0437\x043C\x0435\x0440 \x043E\x043A\x043D\x0430!")));
			}
			BuildStep++;
		}
		else
		{
			BuildStep = 4;
			BuildGrid();
		}
	}
	if (showCells)
	{
		for (int32 i = 0; i < Cells.Num(); i++)
		{
			FHNCell* Cell = Cells[i];
			if (!Cell)
			{
				continue;
			}
			FColor Color;
			if (Cell->Objects.Num() < 1 && Cell->Doors.Num() < 1)
			{
				Color = FColor(0, 255, 0, 255);
			}
			else if (!Cell->bBlocked)
			{
				Color = FColor(255, 0, 0, 255);
			}
			else
			{
				Color = FColor(255, 0, 255, 255);
			}
			const FVector Extent(cellSize.X * 0.475f, cellSize.Y * 0.475f, cellSize.Z * 0.475f);
			DrawDebugBox(GetWorld(), Cell->Location, Extent, Color, false, -1.f, 0);
		}
	}
	if (showPaths)
	{
		for (int32 i = 0; i < Cells.Num(); i++)
		{
			if (!Cells[i])
			{
				continue;
			}
			for (int32 j = 0; j < Cells[i]->Links.Num(); j++)
			{
				FHNCell* Cell = Cells[i];
				FHNCell* Target = Cell->Links[j].Cell;
				FColor Color;
				if (!Cell->bSpecial && !Target->bSpecial)
				{
					if (!Cell->bBlocked || !Target->bBlocked)
					{
						if ((Cell->Objects.Num() < 1 || Target->Objects.Num() < 1) && Cell->Doors.Num() < 1)
						{
							Color = (Cell->Type == 1 || Target->Type == 1) ? FColor(255, 255, 0, 255) : FColor(0, 255, 0, 255);
						}
						else
						{
							Color = FColor(255, 0, 0, 255);
						}
					}
					else
					{
						Color = FColor(255, 0, 255, 255);
					}
				}
				else if (!Cell->bBlocked && !Target->bBlocked)
				{
					Color = (Cell->Objects.Num() < 1 && Target->Objects.Num() < 1) ? FColor(0, 255, 255, 255) : FColor(255, 128, 0, 255);
				}
				else
				{
					Color = FColor(0, 0, 255, 255);
				}
				const FVector End(Target->Location.X, Target->Location.Y, (Target->Location.Z - cellSize.Z * 0.5f) + 10.f);
				const FVector Start(Cell->Location.X, Cell->Location.Y, (Cell->Location.Z - cellSize.Z * 0.5f) + 10.f);
				DrawDebugLine(GetWorld(), Start, End, Color, false, -1.f, 0, 0.f);
			}
		}
	}
}

// 0x110530: a capsule sweep from slightly above the probe down by a cell; hits higher than a step above the probe are
// ignored, the first remaining one is the floor
bool APathManager::FloorProbe(FHitResult& OutHit, const FVector& Location, bool bStanding)
{
	const float HalfHeight = bStanding ? characterCapsuleHalfHeight : characterCrouchCapsuleHalfHeight;
	float Drop = cellSize.Z;
	const float Step = cellSize.Z * 0.5f + surfaceMaxHeight;
	if (!(Drop > Step))
	{
		Drop = Step;
	}
	const float Top = HalfHeight * 1.05f + Location.Z;
	const FVector Start(Location.X, Location.Y, Top);
	const FVector End(Location.X, Location.Y, Top - Drop);
	TArray<FHitResult> Hits;
	const bool bHit = GetWorld()->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, ECC_FlatStatic,
		FCollisionShape::MakeCapsule(characterCapsuleRadius, HalfHeight), FCollisionQueryParams());
	if (!bHit)
	{
		return false;
	}
	for (int32 i = 0; i < Hits.Num(); i++)
	{
		if (Location.Z + surfaceMaxHeight < cellSize.Z * 0.5f + Hits[i].ImpactPoint.Z)
		{
			Hits.RemoveAt(i);
			i--;
		}
	}
	if (Hits.Num() < 1)
	{
		return false;
	}
	OutHit = Hits[0];
	return true;
}

// 0x110800: no blocking overlap of the capsule (FlatStatic, or FlatDynamic for the live updates) and no door inside a
// standing capsule
bool APathManager::CapsuleFits(TArray<FOverlapResult>& OutOverlaps, const FVector& Location, bool bStanding, bool bDynamic)
{
	const float HalfHeight = bStanding ? characterCapsuleHalfHeight : characterCrouchCapsuleHalfHeight;
	const FVector Position(Location.X, Location.Y, (HalfHeight * 1.05f - cellSize.Z * 0.5f) + Location.Z);
	if (GetWorld()->OverlapMultiByChannel(OutOverlaps, Position, FQuat::Identity, bDynamic ? ECC_FlatDynamic : ECC_FlatStatic,
		FCollisionShape::MakeCapsule(characterCapsuleRadius, HalfHeight), FCollisionQueryParams()))
	{
		return false;
	}
	TArray<FOverlapResult> DoorOverlaps;
	if (bDynamic && bStanding)
	{
		if (&DoorOverlaps != &OutOverlaps)
		{
			DoorOverlaps = OutOverlaps;
		}
	}
	else
	{
		GetWorld()->OverlapMultiByChannel(DoorOverlaps, Position, FQuat::Identity, ECC_FlatDynamic,
			FCollisionShape::MakeCapsule(characterCapsuleRadius, characterCapsuleHalfHeight), FCollisionQueryParams());
	}
	for (int32 i = 0; i < DoorOverlaps.Num(); i++)
	{
		// (an overlap without an actor would crash the original; it is skipped here)
		if (IsDoor(DoorOverlaps[i].GetActor()))
		{
			return false;
		}
	}
	return true;
}

// 0x110AB0: searches a box of cells around Location (at least the capsule height up and down) for the cell on the
// closest level, then the closest one
FHNCell* APathManager::FindCell(const FVector& Location, float Radius)
{
	int32 Range[3];
	for (int32 i = 0; i < 3; i++)
	{
		Range[i] = (int32)(Radius / cellSize[i]);
		if (Range[i] < 1)
		{
			Range[i] = 1;
		}
	}
	const float InvZ = 1.f / cellSize.Z;
	if (Range[2] < (int32)(characterCapsuleHalfHeight * InvZ) + 1)
	{
		Range[2] = 1 - (int32)(characterCapsuleHalfHeight * -2.f * InvZ);
	}
	int32 Center[3];
	for (int32 i = 0; i < 3; i++)
	{
		Center[i] = (int32)((Location[i] - GridMin[i]) / cellSize[i]);
	}
	FHNCell* Best = nullptr;
	int32 BestZ = 0;
	float BestDistance = 0.f;
	for (int32 DX = -Range[0]; DX <= Range[0]; DX++)
	{
		for (int32 DY = -Range[1]; DY <= Range[1]; DY++)
		{
			const int32 X = Center[0] + DX;
			const int32 Y = Center[1] + DY;
			int32 Z = Range[2] + Center[2];
			do
			{
				if (X > -1 && X < GridSize.X && Y > -1 && Y < GridSize.Y && Z > -1 && Z < GridSize.Z)
				{
					FHNCell* Cell = GetCell(X, Y, Z);
					if (Cell)
					{
						const float Distance = FMath::Sqrt((Cell->Location.Y - Location.Y) * (Cell->Location.Y - Location.Y)
							+ (Cell->Location.X - Location.X) * (Cell->Location.X - Location.X)
							+ (Cell->Location.Z - Location.Z) * (Cell->Location.Z - Location.Z));
						const int32 Level = FMath::Abs(Cell->Index.Z - Center[2]);
						const int32 BestLevel = FMath::Abs(BestZ - Center[2]);
						if (!Best || Level < BestLevel || (Level == BestLevel && Distance < BestDistance))
						{
							BestZ = Cell->Index.Z;
							Best = Cell;
							BestDistance = Distance;
						}
					}
				}
				Z--;
			}
			while (-Range[2] <= Z - Center[2]);
		}
	}
	return Best;
}

// 0x1101D0: the cells 40 units in front of and behind the wing's path center
void APathManager::GetDoorCells(AFlatDoor* Door, int32 Part, FHNCell*& OutFront, FHNCell*& OutBack)
{
	const FDoorPart& DoorPart = Part != 0 ? Door->doorPart2 : Door->doorPart1;
	OutFront = nullptr;
	OutBack = nullptr;
	const FRotator Rotation = Door->GetActorRotation();
	const FVector Location = Door->GetActorLocation();
	const FVector Offset = Rotation.RotateVector(DoorPart.pathCenterPoint);
	const FVector Center(Location.X + Offset.X, Location.Y + Offset.Y, Location.Z + Offset.Z);
	const FVector Direction = Door->GetOpenDirection();
	const FVector Front(Direction.X * 40.f + Center.X, Direction.Y * 40.f + Center.Y, Direction.Z * 40.f + Center.Z);
	const FVector Direction2 = Door->GetOpenDirection();
	const FVector Back(Center.X - Direction2.X * 40.f, Center.Y - Direction2.Y * 40.f, Center.Z - Direction2.Z * 40.f);
	OutFront = FindCell(Front, powf(cellSize.X * cellSize.Y, 0.5f) * 0.8f);
	OutBack = FindCell(Back, powf(cellSize.X * cellSize.Y, 0.5f) * 0.8f);
}

// 0x110E30: the cells within the primitive's bounds widened by the capsule (X by its radius, Y and Z by its height, as
// in the original)
void APathManager::GetPrimitiveCells(UPrimitiveComponent* Primitive, TArray<FIntVector>& OutCells)
{
	const FBoxSphereBounds Bounds = Primitive->CalcBounds(Primitive->ComponentToWorld);
	int32 Min[3];
	int32 Max[3];
	for (int32 i = 0; i < 3; i++)
	{
		const float Pad = i < 1 ? characterCapsuleRadius : characterCapsuleHalfHeight;
		Min[i] = (int32)((((Bounds.Origin[i] - Bounds.BoxExtent[i]) - GridMin[i]) - Pad * 2.f) / cellSize[i]) - 1;
	}
	for (int32 i = 0; i < 3; i++)
	{
		const float Pad = i < 1 ? characterCapsuleRadius : characterCapsuleHalfHeight;
		Max[i] = (int32)((((Bounds.BoxExtent[i] + Bounds.Origin[i]) - GridMin[i]) + Pad * 2.f) / cellSize[i]) + 1;
	}
	for (int32 X = Min[0]; X <= Max[0]; X++)
	{
		for (int32 Y = Min[1]; Y <= Max[1]; Y++)
		{
			for (int32 Z = Min[2]; Z <= Max[2]; Z++)
			{
				if (X > -1 && X < GridSize.X && Y > -1 && Y < GridSize.Y && Z > -1 && Z < GridSize.Z && GetCell(X, Y, Z))
				{
					OutCells.Add(GetCell(X, Y, Z)->Index);
				}
			}
		}
	}
	AActor* Owner = Primitive->GetOwner();
	if (Owner && Owner->IsA(AFlatDoor::StaticClass()))
	{
		AFlatDoor* Door = (AFlatDoor*)Owner;
		for (int32 Part = 0; Part < (Door->doorPart2.staticMeshComponent->StaticMesh != nullptr) + 1; Part++)
		{
			FHNCell* Front;
			FHNCell* Back;
			GetDoorCells(Door, Part, Front, Back);
			if (Front && Back)
			{
				OutCells.Add(Front->Index);
				OutCells.Add(Back->Index);
			}
		}
	}
}

// 0x1112E0: the closed doors on the cell's links, the obstacles a standing (or crouching) capsule overlaps on the
// FlatDynamic channel, and the window/mechanic/blocked flags
void APathManager::UpdateCells(const TArray<FIntVector>& Indices)
{
	for (int32 n = 0; n < Indices.Num(); n++)
	{
		const FIntVector& Index = Indices[n];
		FHNCell* Cell = GetCell(Index.X, Index.Y, Index.Z);
		if (!Cell)
		{
			continue;
		}
		Cell->Objects.SetNum(0);
		Cell->Doors.SetNum(0);
		Cell->bBlocked = false;
		Cell->bSpecial = false;
		for (int32 i = 0; i < Cell->Links.Num(); i++)
		{
			AFlatDoor* Door = Cell->Links[i].Door;
			if (Door && Door->PartState[Cell->Links[i].DoorPart] == 1 && Door->mode != EFlatObjectMode::FOM_Delete)
			{
				Cell->Doors.Add(Door);
			}
		}
		TArray<FOverlapResult> Overlaps;
		if (CapsuleFits(Overlaps, Cell->Location, Cell->Type != 1, true))
		{
			continue;
		}
		for (int32 i = 0; i < Overlaps.Num(); i++)
		{
			AActor* Actor = Overlaps[i].GetActor();
			if (!Actor || !Actor->IsA(AFlatObject::StaticClass()) || !Actor->IsValidLowLevel() || Actor->IsPendingKill())
			{
				continue;
			}
			AFlatObject* Object = (AFlatObject*)Actor;
			if (Object->bRemoved || !Object->FlatComponent->bAffectsPath)
			{
				continue;
			}
			AFlatDoor* Door = Object->IsA(AFlatDoor::StaticClass()) ? (AFlatDoor*)Object : nullptr;
			AFlatWindow* Window = Object->IsA(AFlatWindow::StaticClass()) ? (AFlatWindow*)Object : nullptr;
			// (not a large object and not a small static one)
			const bool bMovable = ((Object->FlatComponent->objectType - 2) & 0xfd) != 0;
			if (!Door && (!Window || (!Window->bCrashed && !Window->bBoarded)) && bMovable)
			{
				UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Object->GetComponentByClass(UPrimitiveComponent::StaticClass()));
				if (Primitive->GetCollisionResponseToChannel(ECC_FlatStatic) == ECR_Ignore)
				{
					Cell->Objects.Add(Object);
				}
			}
			if (Object->GetClass()->IsChildOf(AFlatMechanic::StaticClass()))
			{
				Cell->bSpecial = true;
			}
			if (!Door)
			{
				if (!Window)
				{
					if (!bMovable)
					{
						Cell->bBlocked = true;
					}
				}
				else
				{
					Cell->bSpecial = true;
					if (Window->bBoarded)
					{
						Cell->bBlocked = true;
					}
					if (Overlaps[i].Component.Get() == Window->glassMeshComponent)
					{
						Cell->Type = 2;
					}
				}
			}
		}
	}
}

// 0x11B370
void APathManager::BuildGrid()
{
	FHitResult FloorHit;
	// the grid covers the nav mesh bounds volumes
	GridMin = FVector(MAX_FLT, MAX_FLT, MAX_FLT);
	FVector GridMax(-MAX_FLT, -MAX_FLT, -MAX_FLT);
	for (TObjectIterator<ANavMeshBoundsVolume> It; It; ++It)
	{
		if (!It->IsActorInitialized())
		{
			continue;
		}
		FVector Origin;
		FVector Extent;
		It->GetActorBounds(false, Origin, Extent);
		for (int32 i = 0; i < 3; i++)
		{
			if (Origin[i] - Extent[i] < GridMin[i])
			{
				GridMin[i] = Origin[i] - Extent[i];
			}
			if (GridMax[i] <= Extent[i] + Origin[i] && Extent[i] + Origin[i] != GridMax[i])
			{
				GridMax[i] = Extent[i] + Origin[i];
			}
		}
	}
	GridSize.Z = (int32)((GridMax.Z - GridMin.Z) / cellSize.Z + 3.f);
	GridSize.Y = (int32)((GridMax.Y - GridMin.Y) / cellSize.Y + 1.f);
	GridSize.X = (int32)((GridMax.X - GridMin.X) / cellSize.X + 1.f);
	const int32 Total = GridSize.Z * GridSize.Y * GridSize.X;
	// probes: does a standing or a crouching capsule fit at each grid position inside a volume
	TArray<FHNProbe> Probes;
	Probes.AddUninitialized(FMath::Max(Total, 0));
	for (int32 X = 0; X < GridSize.X; X++)
	{
		for (int32 Y = 0; Y < GridSize.Y; Y++)
		{
			for (int32 Z = 0; Z < GridSize.Z; Z++)
			{
				FHNProbe& Probe = Probes[(GridSize.Y * Z + Y) * GridSize.X + X];
				Probe.Center = FVector((float)X * cellSize.X + GridMin.X + cellSize.X * 0.5f, (float)Y * cellSize.Y + GridMin.Y + cellSize.Y * 0.5f,
					(float)Z * cellSize.Z + GridMin.Z + cellSize.Z * 0.5f);
				bool bInside = false;
				for (TObjectIterator<ANavMeshBoundsVolume> It; It; ++It)
				{
					if (!It->IsActorInitialized())
					{
						continue;
					}
					FVector Origin;
					FVector Extent;
					It->GetActorBounds(false, Origin, Extent);
					if (!(Probe.Center.X < Origin.X - Extent.X || Extent.X + Origin.X <= Probe.Center.X
						|| Probe.Center.Y < Origin.Y - Extent.Y || Extent.Y + Origin.Y <= Probe.Center.Y
						|| Probe.Center.Z < Origin.Z - Extent.Z || Extent.Z + Origin.Z <= Probe.Center.Z))
					{
						bInside = true;
						break;
					}
				}
				if (bInside)
				{
					TArray<FOverlapResult> Overlaps;
					if (CapsuleFits(Overlaps, Probe.Center, true, false))
					{
						Probe.Type = 0;
					}
					else
					{
						TArray<FOverlapResult> Overlaps2;
						Probe.Type = CapsuleFits(Overlaps2, Probe.Center, false, false) ? 1 : 3;
					}
				}
				else
				{
					Probe.Type = 3;
				}
				Probe.X = X;
				Probe.Y = Y;
				Probe.Z = Z;
			}
		}
	}
	// a cell stands on the floor of every free probe above a blocked one
	for (int32 i = 0; i < Cells.Num(); i++)
	{
		if (Cells[i])
		{
			delete Cells[i];
		}
	}
	Cells.SetNum(Total);
	for (int32 i = 0; i < Cells.Num(); i++)
	{
		Cells[i] = nullptr;
	}
	for (int32 X = 0; X < GridSize.X; X++)
	{
		for (int32 Y = 0; Y < GridSize.Y; Y++)
		{
			bool bBelowBlocked = false;
			for (int32 Z = 0; Z < GridSize.Z; Z++)
			{
				const FHNProbe& Probe = Probes[(GridSize.Y * Z + Y) * GridSize.X + X];
				if (bBelowBlocked)
				{
					if (Probe.Type != 3)
					{
						bBelowBlocked = false;
						if (FloorProbe(FloorHit, Probe.Center, Probe.Type == 0))
						{
							FHNCell* Cell = new FHNCell();
							Cell->Type = Probe.Type;
							Cell->Location.X = Probe.Center.X;
							Cell->Location.Y = Probe.Center.Y;
							Cell->Location.Z = cellSize.Z * 0.5f + FloorHit.ImpactPoint.Z + 2.f;
							Cell->Index.X = Probe.X;
							Cell->Index.Y = Probe.Y;
							Cell->Index.Z = (int32)((Cell->Location.Z - GridMin.Z) / cellSize.Z);
							FHNCell*& Slot = GetCell(Cell->Index.X, Cell->Index.Y, Cell->Index.Z);
							if (Slot)
							{
								delete Slot;
							}
							Slot = Cell;
						}
					}
				}
				else if (Probe.Type == 3)
				{
					bBelowBlocked = true;
				}
			}
		}
	}
	// links to the 8 neighbors: the cell on the same level, else the first one up and down the column that is not too
	// steep
	const float MaxSlope = sinf(surfaceAngle * 3.1415927f * 0.0055555557f);
	for (int32 X = 0; X < GridSize.X; X++)
	{
		for (int32 Y = 0; Y < GridSize.Y; Y++)
		{
			for (int32 Z = 0; Z < GridSize.Z; Z++)
			{
				FHNCell* Cell = GetCell(X, Y, Z);
				if (!Cell)
				{
					continue;
				}
				const FIntVector Around[8] =
				{
					FIntVector(X - 1, Y, Z), FIntVector(X + 1, Y, Z), FIntVector(X, Y - 1, Z), FIntVector(X, Y + 1, Z),
					FIntVector(X - 1, Y - 1, Z), FIntVector(X - 1, Y + 1, Z), FIntVector(X + 1, Y + 1, Z), FIntVector(X + 1, Y - 1, Z),
				};
				TArray<FIntVector> Neighbors;
				for (int32 k = 0; k < 8; k++)
				{
					if (Around[k].X > -1 && Around[k].X < GridSize.X && Around[k].Y > -1 && Around[k].Y < GridSize.Y
						&& Around[k].Z > -1 && Around[k].Z < GridSize.Z)
					{
						Neighbors.Add(Around[k]);
					}
				}
				for (int32 k = 0; k < Neighbors.Num(); k++)
				{
					const FIntVector& N = Neighbors[k];
					FHNCell* Other = GetCell(N.X, N.Y, N.Z);
					if (Other)
					{
						const float DZ = Other->Location.Z - Cell->Location.Z;
						const float Height = FMath::Abs(DZ);
						const float Distance = FMath::Sqrt((Other->Location.Y - Cell->Location.Y) * (Other->Location.Y - Cell->Location.Y)
							+ (Other->Location.X - Cell->Location.X) * (Other->Location.X - Cell->Location.X) + DZ * DZ);
						if (!(MaxSlope < Height / Distance) || !(surfaceMaxHeight <= Height && Height != surfaceMaxHeight))
						{
							AddLink(Cell, Other, nullptr, -1);
							continue;
						}
					}
					for (int32 Dir = 0; Dir < 2; Dir++)
					{
						const int32 Step = Dir == 0 ? 1 : -1;
						int32 Z2 = Z + Step;
						if (Z2 < 0)
						{
							continue;
						}
						while (Z2 < GridSize.Z)
						{
							FHNCell* Other2 = GetCell(N.X, N.Y, Z2);
							if (Other2)
							{
								const float DZ = Other2->Location.Z - Cell->Location.Z;
								const float Height = FMath::Abs(DZ);
								const float Distance = FMath::Sqrt((Other2->Location.Y - Cell->Location.Y) * (Other2->Location.Y - Cell->Location.Y)
									+ (Other2->Location.X - Cell->Location.X) * (Other2->Location.X - Cell->Location.X) + DZ * DZ);
								if (Height / Distance <= MaxSlope || Height <= surfaceMaxHeight)
								{
									AddLink(Cell, Other2, nullptr, -1);
									break;
								}
							}
							Z2 += Step;
							if (Z2 < 0)
							{
								break;
							}
						}
					}
				}
			}
		}
	}
	// nav link proxies link their ends (window links mark both cells as windows)
	for (TObjectIterator<ANavLinkProxy> It; It; ++It)
	{
		ANavLinkProxy* Proxy = *It;
		for (int32 i = 0; i < Proxy->PointLinks.Num(); i++)
		{
			const FNavigationLink& NavLink = Proxy->PointLinks[i];
			const FVector Right = Proxy->GetTransform().TransformPosition(NavLink.Right);
			FHNCell* RightCell = FindCell(Right, NavLink.SnapRadius);
			const FVector Left = Proxy->GetTransform().TransformPosition(NavLink.Left);
			FHNCell* LeftCell = FindCell(Left, NavLink.SnapRadius);
			if (!RightCell || !LeftCell)
			{
				continue;
			}
			UClass* AreaClass = nullptr;
			if (NavLink.AreaClass)
			{
				for (UClass* Class = NavLink.AreaClass; Class; Class = Class->GetSuperClass())
				{
					if (Class == UNavArea::StaticClass())
					{
						AreaClass = NavLink.AreaClass;
						break;
					}
				}
			}
			if (AreaClass == UNavArea_Window::StaticClass())
			{
				RightCell->Type = 2;
				LeftCell->Type = 2;
			}
			bool bLinked = false;
			for (int32 k = 0; k < RightCell->Links.Num(); k++)
			{
				if (RightCell->Links[k].Cell == LeftCell)
				{
					bLinked = true;
					break;
				}
			}
			if (!bLinked && (NavLink.Direction & 0xfd) == 0)
			{
				AddLink(RightCell, LeftCell, nullptr, -1);
			}
			bLinked = false;
			for (int32 k = 0; k < LeftCell->Links.Num(); k++)
			{
				if (LeftCell->Links[k].Cell == RightCell)
				{
					bLinked = true;
					break;
				}
			}
			if (!bLinked && NavLink.Direction < 2)
			{
				AddLink(LeftCell, RightCell, nullptr, -1);
			}
		}
	}
	// doors (not the player's house door) link the cells on both sides of each wing
	for (TObjectIterator<AFlatDoor> It; It; ++It)
	{
		AFlatDoor* Door = *It;
		if (!Door->IsActorInitialized() || Door->IsA(AFlatPlayerDoor::StaticClass()))
		{
			continue;
		}
		for (int32 Part = 0; Part < (Door->doorPart2.staticMeshComponent->StaticMesh != nullptr) + 1; Part++)
		{
			FHNCell* Front;
			FHNCell* Back;
			GetDoorCells(Door, Part, Front, Back);
			if (Front && Back)
			{
				AddLink(Front, Back, Door, Part);
				AddLink(Back, Front, Door, Part);
			}
		}
	}
	// cells with fewer than three links go (in index order, once)
	for (int32 i = 0; i < Cells.Num(); i++)
	{
		FHNCell* Cell = Cells[i];
		if (!Cell || Cell->Links.Num() >= 3)
		{
			continue;
		}
		while (Cell->Links.Num() > 0)
		{
			FHNCell* Other = Cell->Links.Last().Cell;
			for (int32 k = 0; k < Other->Links.Num(); k++)
			{
				if (Other->Links[k].Cell == Cell)
				{
					Other->Links.RemoveAt(k);
					break;
				}
			}
			Cell->Links.RemoveAt(Cell->Links.Num() - 1);
		}
		delete Cell;
		Cells[i] = nullptr;
	}
	// islands of up to 100 cells go
	TArray<bool> Visited;
	Visited.AddZeroed(Cells.Num());
	for (int32 i = 0; i < Cells.Num(); i++)
	{
		if (!Cells[i] || Visited[i])
		{
			continue;
		}
		TArray<FHNCell*> Frontier;
		Frontier.Add(Cells[i]);
		TArray<FHNCell*> Island;
		Island.Add(Cells[i]);
		Visited[i] = true;
		while (true)
		{
			TArray<FHNCell*> Next;
			for (int32 f = 0; f < Frontier.Num(); f++)
			{
				FHNCell* Cell = Frontier[f];
				for (int32 k = 0; k < Cell->Links.Num(); k++)
				{
					FHNCell* Other = Cell->Links[k].Cell;
					if (Island.Contains(Other))
					{
						continue;
					}
					Island.Add(Other);
					Next.Add(Other);
					Visited[(Other->Index.Z * GridSize.Y + Other->Index.Y) * GridSize.X + Other->Index.X] = true;
				}
			}
			Frontier = Next;
			if (Island.Num() > 100)
			{
				break;
			}
			if (Frontier.Num() < 1)
			{
				for (int32 k = 0; k < Island.Num(); k++)
				{
					const int32 Found = Cells.Find(Island[k]);
					if (Found != INDEX_NONE)
					{
						delete Cells[Found];
						Cells[Found] = nullptr;
					}
				}
				break;
			}
		}
	}
	// (the original keeps one-way links to removed cells; they are dropped here so the search never follows a freed
	// cell)
	TSet<FHNCell*> Alive;
	for (int32 i = 0; i < Cells.Num(); i++)
	{
		if (Cells[i])
		{
			Alive.Add(Cells[i]);
		}
	}
	for (int32 i = 0; i < Cells.Num(); i++)
	{
		if (!Cells[i])
		{
			continue;
		}
		for (int32 k = 0; k < Cells[i]->Links.Num(); k++)
		{
			if (!Alive.Contains(Cells[i]->Links[k].Cell))
			{
				Cells[i]->Links.RemoveAt(k);
				k--;
			}
		}
	}
}

// 0x12A2A0: a wave search from From relaxing the costs of linked cells; a step costs its grid distance, x100 next to
// an obstacle, x2 out of a cell with a closed door, x1000 into a cell sharing an obstacle with the start or the
// target, and 100 into a window cell
bool APathManager::SearchCells(FHNCell* From, FHNCell* To, bool bAggressive, bool bStrict, TArray<FHNCell*>& OutCells, float& OutCost)
{
	OutCells.SetNum(0);
	if (From == To)
	{
		OutCells.Add(To);
		OutCost = 0.f;
		return true;
	}
	for (int32 i = 0; i < Cells.Num(); i++)
	{
		if (Cells[i])
		{
			Cells[i]->Parent = nullptr;
			Cells[i]->Cost = 0.f;
			Cells[i]->bStartObject = false;
			Cells[i]->bTargetObject = false;
		}
	}
	From->Cost = 0.f;
	From->bStartObject = true;
	From->bTargetObject = true;
	TArray<FHNCell*> Frontier;
	Frontier.Add(From);
	const TArray<AFlatObject*> StartObjects = From->Objects;
	To->bStartObject = true;
	To->bTargetObject = true;
	const TArray<AFlatObject*> TargetObjects = To->Objects;
	TArray<FHNCell*> Next;
	while (true)
	{
		Next.SetNum(0);
		for (int32 f = 0; f < Frontier.Num(); f++)
		{
			FHNCell* Cell = Frontier[f];
			for (int32 l = 0; l < Cell->Links.Num(); l++)
			{
				const FHNCellLink& Link = Cell->Links[l];
				FHNCell* Other = Link.Cell;
				const float DY = powf((float)(Cell->Index.Y - Other->Index.Y), 2.f);
				const float DX = powf((float)(Cell->Index.X - Other->Index.X), 2.f);
				float Step = powf(DY + DX, 0.5f);
				bool bBlocked = false;
				Other->bStartObject = false;
				Other->bTargetObject = false;
				for (int32 k = 0; k < Other->Objects.Num(); k++)
				{
					if (StartObjects.Contains(Other->Objects[k]))
					{
						Other->bStartObject = true;
						break;
					}
				}
				for (int32 k = 0; k < Other->Objects.Num(); k++)
				{
					if (TargetObjects.Contains(Other->Objects[k]))
					{
						Other->bTargetObject = true;
						break;
					}
				}
				const bool bNearObject = !((Other->Objects.Num() < 1 || (Cell->Objects.Num() < 1 && !Other->bSpecial))
					&& (Cell->Objects.Num() < 1 || !Cell->bSpecial));
				const bool bShared = Other->bStartObject || Other->bTargetObject;
				if (!bShared)
				{
					if (bNearObject)
					{
						Step = Step * 100.f;
					}
					else if (Cell->Doors.Num() > 0)
					{
						Step = Step * 2.f;
					}
				}
				else
				{
					Step = Step * 1000.f;
				}
				if (Other->Type == 2)
				{
					Step = 100.f;
				}
				const bool bAvoid = bNearObject && !bShared;
				if (!bShared)
				{
					// medium objects and windows block in a strict search
					bool bOtherBlocked = Other->bBlocked;
					for (int32 k = 0; k < Other->Objects.Num(); k++)
					{
						AFlatObject* Object = Other->Objects[k];
						if ((Object->GetClass()->IsChildOf(AFlatWindow::StaticClass()) || Object->FlatComponent->objectType == EFlatObjectType::FOT_Medium) && bStrict)
						{
							bOtherBlocked = true;
							break;
						}
					}
					bool bCellBlocked = Cell->bBlocked;
					for (int32 k = 0; k < Cell->Objects.Num(); k++)
					{
						AFlatObject* Object = Cell->Objects[k];
						if ((Object->GetClass()->IsChildOf(AFlatWindow::StaticClass()) || Object->FlatComponent->objectType == EFlatObjectType::FOT_Medium) && bStrict)
						{
							bCellBlocked = true;
							break;
						}
					}
					if (!bOtherBlocked)
					{
						bBlocked = bCellBlocked && Cell->bSpecial;
					}
					else
					{
						bBlocked = bCellBlocked || Other->bSpecial;
					}
				}
				AFlatDoor* Door = Link.Door;
				if (Other != From && (!Other->Parent || Step + Cell->Cost < Other->Cost) && !bBlocked
					&& (!Door || Door->PartState[Link.DoorPart] == 4 || Door->mode == EFlatObjectMode::FOM_Delete || !Door->linkLockChair
						|| Door->IsPointInFront(Cell->Location))
					&& (!bStrict || !bAvoid))
				{
					Other->Parent = Cell;
					Other->Cost = Step + Cell->Cost;
					Next.Add(Other);
				}
			}
		}
		Frontier = Next;
		if (Frontier.Num() == 0)
		{
			break;
		}
	}
	if (!To->Parent)
	{
		return false;
	}
	int32 Count = 0;
	for (FHNCell* Cell = To; Cell; Cell = Cell->Parent)
	{
		Count++;
	}
	OutCost = To->Cost;
	OutCells.SetNum(Count);
	int32 Index = Count;
	for (FHNCell* Cell = To; Cell; Cell = Cell->Parent)
	{
		OutCells[--Index] = Cell;
	}
	return true;
}

// 0x128C50: the cheaper of a strict search (around every obstacle) and a free one; the path ends where a closed door or
// an obstacle has to be dealt with first, which are returned as hindrances
int32 APathManager::FindPath(FHNCell* From, FHNCell* To, bool bAggressive, FHNPath& OutPath)
{
	OutPath.Points.SetNum(0);
	OutPath.Hindrances.SetNum(0);
	TArray<FHNCell*> FreeCells;
	float FreeCost = 0.f;
	const bool bFree = SearchCells(From, To, bAggressive, false, FreeCells, FreeCost);
	TArray<FHNCell*> StrictCells;
	float StrictCost = 0.f;
	const bool bStrict = SearchCells(From, To, bAggressive, true, StrictCells, StrictCost);
	if (bStrict && (!bFree || StrictCost <= FreeCost))
	{
		const int32 Num = StrictCells.Num();
		TArray<bool> Keep;
		Keep.Init(true, Num);
		for (int32 i = 0; i < Num - 1; i++)
		{
			FHNCell* Cell = StrictCells[i];
			if (Cell->bStartObject || Cell->bTargetObject)
			{
				continue;
			}
			for (int32 d = 0; d < Cell->Doors.Num(); d++)
			{
				if (!StrictCells[i + 1]->Doors.Contains(Cell->Doors[d]))
				{
					continue;
				}
				Keep[i] = false;
				bool bKnown = false;
				for (int32 h = 0; h < OutPath.Hindrances.Num(); h++)
				{
					if (OutPath.Hindrances[h].Object == Cell->Doors[d])
					{
						bKnown = true;
						break;
					}
				}
				if (bKnown)
				{
					continue;
				}
				AFlatDoor* Door = Cell->Doors[d];
				if (Door->linkLockChair)
				{
					FHNHindrance Chair;
					Chair.Object = Door->linkLockChair;
					Chair.Location = FVector::ZeroVector;
					OutPath.Hindrances.Add(Chair);
				}
				FHNHindrance DoorHindrance;
				DoorHindrance.Object = Door;
				DoorHindrance.Location = FVector::ZeroVector;
				OutPath.Hindrances.Add(DoorHindrance);
			}
		}
		if (OutPath.Hindrances.Num() > 0)
		{
			for (int32 i = 0; i < Num; i++)
			{
				if (!Keep[i])
				{
					StrictCells.SetNum(i);
					break;
				}
			}
		}
		CellsToPath(StrictCells, OutPath);
		SmoothPath(OutPath);
		return (OutPath.Hindrances.Num() > 0) + 1;
	}
	if (!bFree)
	{
		// "Path not found! Start: (...).Finish : (...)." (only shown by development builds)
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor(255, 182, 193, 255),
			FString(TEXT("\x041F\x0443\x0442\x044C \x043D\x0435 \x043D\x0430\x0439\x0434\x0435\x043D! \x0421\x0442\x0430\x0440\x0442: (")) + From->Location.ToString()
			+ TEXT(").\x0424\x0438\x043D\x0438\x0448 : (") + To->Location.ToString() + TEXT(")."));
		return 0;
	}
	const int32 Num = FreeCells.Num();
	TArray<bool> Keep;
	Keep.Init(true, Num);
	for (int32 i = 0; i < Num; i++)
	{
		FHNCell* Cell = FreeCells[i];
		if (Cell->bStartObject || Cell->bTargetObject)
		{
			continue;
		}
		if (Cell->Doors.Num() > 0)
		{
			for (int32 d = 0; d < Cell->Doors.Num(); d++)
			{
				if (i >= Num - 1 || !FreeCells[i + 1]->Doors.Contains(Cell->Doors[d]))
				{
					continue;
				}
				Keep[i] = false;
				bool bKnown = false;
				for (int32 h = 0; h < OutPath.Hindrances.Num(); h++)
				{
					if (OutPath.Hindrances[h].Object == Cell->Doors[d])
					{
						bKnown = true;
						break;
					}
				}
				if (bKnown)
				{
					continue;
				}
				AFlatDoor* Door = Cell->Doors[d];
				if (Door->linkLockChair)
				{
					FHNHindrance Chair;
					Chair.Object = Door->linkLockChair;
					Chair.Location = FVector::ZeroVector;
					OutPath.Hindrances.Add(Chair);
				}
				FHNHindrance DoorHindrance;
				DoorHindrance.Object = Door;
				DoorHindrance.Location = FVector::ZeroVector;
				OutPath.Hindrances.Add(DoorHindrance);
			}
		}
		for (int32 o = 0; o < Cell->Objects.Num(); o++)
		{
			AFlatObject* Object = Cell->Objects[o];
			bool bKnown = false;
			for (int32 h = 0; h < OutPath.Hindrances.Num(); h++)
			{
				if (OutPath.Hindrances[h].Object == Object)
				{
					bKnown = true;
					break;
				}
			}
			if (bKnown)
			{
				continue;
			}
			if (Object->FlatComponent->objectType == EFlatObjectType::FOT_Medium || Object->GetClass()->IsChildOf(AFlatWindow::StaticClass()))
			{
				FHNHindrance Hindrance;
				Hindrance.Object = Object;
				Hindrance.Location = FVector::ZeroVector;
				OutPath.Hindrances.Add(Hindrance);
			}
		}
	}
	for (int32 i = 0; i < Num; i++)
	{
		FHNCell* Cell = FreeCells[i];
		if ((Cell->Objects.Num() > 0 || !Keep[i]) && !Cell->bStartObject && !Cell->bTargetObject)
		{
			FreeCells.SetNum(i);
			break;
		}
	}
	if (FreeCells.Num() > 0)
	{
		OutPath.Points.SetNum(FreeCells.Num());
		for (int32 i = 0; i < FreeCells.Num(); i++)
		{
			const float Z = cellSize.Z * -0.5f + FreeCells[i]->Location.Z;
			OutPath.Points[i].Location = FVector(FreeCells[i]->Location.X, FreeCells[i]->Location.Y, Z);
			OutPath.Points[i].Type = FreeCells[i]->Type;
		}
		SmoothPath(OutPath);
	}
	return 2;
}

// 0x12AC70
void APathManager::CellsToPath(const TArray<FHNCell*>& InCells, FHNPath& OutPath)
{
	OutPath.Points.SetNum(InCells.Num());
	for (int32 i = 0; i < InCells.Num(); i++)
	{
		const float Z = cellSize.Z * -0.5f + InCells[i]->Location.Z;
		OutPath.Points[i].Location = FVector(InCells[i]->Location.X, InCells[i]->Location.Y, Z);
		OutPath.Points[i].Type = InCells[i]->Type;
	}
}

// 0x12AD80
void APathManager::SmoothPath(FHNPath& Path)
{
	TArray<FHNPathPoint>& Points = Path.Points;
	for (int32 i = 0; i < Points.Num() - 2; i++)
	{
		if (Points[i].Type != Points[i + 1].Type || Points[i + 1].Type != Points[i + 2].Type)
		{
			continue;
		}
		const FVector Second = (Points[i + 2].Location - Points[i + 1].Location).GetSafeNormal();
		const FVector First = (Points[i + 1].Location - Points[i].Location).GetSafeNormal();
		if (0.95f < First.Y * Second.Y + First.X * Second.X + First.Z * Second.Z)
		{
			Points.RemoveAt(i + 1);
			i--;
		}
	}
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(characterCapsuleRadius, characterCapsuleHalfHeight);
	const float HalfHeight = characterCapsuleHalfHeight;
	for (int32 i = 0; i < Points.Num() - 2; i++)
	{
		if (Points[i].Type != Points[i + 1].Type || Points[i + 1].Type != Points[i + 2].Type)
		{
			continue;
		}
		const FVector Start(Points[i].Location.X, Points[i].Location.Y, HalfHeight + Points[i].Location.Z);
		const FVector End(Points[i + 2].Location.X, Points[i + 2].Location.Y, HalfHeight + Points[i + 2].Location.Z);
		FHitResult Hit;
		if (!GetWorld()->SweepSingleByChannel(Hit, Start, End, FRotator::ZeroRotator.Quaternion(), ECC_FlatDynamic, Shape, FCollisionQueryParams()))
		{
			Points.RemoveAt(i + 1);
			i--;
		}
	}
}

// 0x129B90: a path to each use point the object can be reached from (nothing static between the point and the
// object); the first that succeeds is taken
int32 APathManager::FindPathToObject(const FVector& From, AFlatObject* Object, bool bAggressive, FHNPath& OutPath)
{
	FVector Origin;
	FVector Extent;
	Object->GetActorBounds(true, Origin, Extent);
	FHNCell* FromCell = FindCell(From, characterCapsuleRadius);
	if (!FromCell)
	{
		return 0;
	}
	const int32 PointCount = Object->FlatComponent->actionPoints.Num();
	const int32 Count = PointCount > 0 ? PointCount : 1;
	TArray<FHNPath> Paths;
	Paths.SetNum(Count);
	TArray<int32> Results;
	Results.AddZeroed(Count);
	for (int32 i = 0; i < Count; i++)
	{
		bool bClear;
		if (Object->FlatComponent->actionPoints.Num() < 1)
		{
			bClear = true;
		}
		else
		{
			FCollisionQueryParams Params;
			Params.AddIgnoredActor(Object);
			const FVector Point = Object->GetActionPointLocation(i);
			const FVector PointTop(Point.X, Point.Y, cellSize.Z + Point.Z);
			const FBox Box = Object->GetLocalBounds();
			const FVector Location = Object->GetActorLocation();
			const FVector Center(Location.X + (Box.Max.X + Box.Min.X) * 0.5f, Location.Y + (Box.Max.Y + Box.Min.Y) * 0.5f,
				Location.Z + (Box.Max.Z + Box.Min.Z) * 0.5f);
			TArray<FHitResult> Hits;
			bClear = !GetWorld()->LineTraceMultiByChannel(Hits, Center, PointTop, ECC_FlatStatic, Params);
			if (!bClear)
			{
				bClear = true;
				for (int32 h = 0; h < Hits.Num(); h++)
				{
					AActor* Actor = Hits[h].GetActor();
					if (Actor && Actor->IsA(AFlatObject::StaticClass())
						&& ((AFlatObject*)Actor)->FlatComponent->objectType == EFlatObjectType::FOT_StaticBig)
					{
						bClear = false;
					}
				}
			}
		}
		const FVector Target = Object->FlatComponent->actionPoints.Num() > 0 ? Object->GetActionPointLocation(i) : Object->GetActorLocation();
		FHNCell* ToCell = FindCell(Target, FMath::Sqrt(Extent.X * Extent.X + Extent.Y * Extent.Y) * 1.05f + characterCapsuleRadius);
		if (ToCell && bClear)
		{
			Results[i] = FindPath(FromCell, ToCell, bAggressive, Paths[i]);
		}
		else
		{
			Results[i] = 0;
		}
	}
	int32 Best = -1;
	float BestValue = 0.f;
	for (int32 i = 0; i < Count; i++)
	{
		if ((uint32)(Results[i] - 1) <= 1 && (Best < 0 || Paths[i].Value < BestValue))
		{
			BestValue = Paths[i].Value;
			Best = i;
		}
	}
	if (Best < 0)
	{
		return 0;
	}
	OutPath.Points = Paths[Best].Points;
	OutPath.Hindrances = Paths[Best].Hindrances;
	OutPath.Value = Paths[Best].Value;
	return Results[Best];
}

// 0x110450 (the original repeats the same test, so the result is always the index a capsule height below Location)
FIntVector APathManager::GetGroundIndex(const FVector& Location)
{
	FIntVector Index;
	Index.X = (int32)((Location.X - GridMin.X) / cellSize.X);
	Index.Y = (int32)((Location.Y - GridMin.Y) / cellSize.Y);
	const int32 Down = (int32)(characterCapsuleHalfHeight / cellSize.Z) + 1;
	Index.Z = (int32)((Location.Z - GridMin.Z) / cellSize.Z) - Down;
	return Index;
}

// 0x110DD0 (the original tests the address of the slot, not the cell in it, so any index inside the grid passes)
bool APathManager::HasCell(const FIntVector& Index)
{
	return Index.X > -1 && Index.X < GridSize.X && Index.Y > -1 && Index.Y < GridSize.Y && Index.Z > -1 && Index.Z < GridSize.Z;
}

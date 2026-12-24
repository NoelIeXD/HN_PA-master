// Module and global functions - port of the decompiled code (RVAs of HelloNeighbour-Win64-Shipping.exe).

#include "HelloNeighbour.h"
#include "FlatObject.h"
#include "Characters.h"
#include "Sosed.h"
#include "Behaviors.h"
#include "PathManager.h"
#include "GameActors.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, HelloNeighbour, "HelloNeighbour");

DEFINE_LOG_CATEGORY(LogHelloNeighbour);

// Hearing range of each noise category
static float GetNoiseRange(ESoundCategory::Type Category)
{
	switch (Category)
	{
	case ESoundCategory::FSC_Silent:
		return 250.f;
	case ESoundCategory::FSC_Medium:
		return 500.f;
	case ESoundCategory::FSC_Loud:
		return 1000.f;
	default:
		return 999999.f;
	}
}

// 0x12B6D0
void HN::MakeNoise(UObject* WorldContextObject, USoundBase* Sound, ESoundCategory::Type Category, bool bNoAlert, AActor* Source)
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(WorldContextObject, Sound, Source->GetActorLocation(), 1.f, 1.f, 0.f, nullptr);
	}
	if (bNoAlert)
	{
		return;
	}
	const float Range = GetNoiseRange(Category);
	ASosed* Sosed = ASosed::FindSosed();
	if (!Sosed)
	{
		return;
	}
	const FVector Location = Source->GetActorLocation();
	if (FVector::Dist(Sosed->GetActorLocation(), Location) <= Range && Sosed->Root)
	{
		Sosed->Root->OnNoise(Category, Location, Source);
	}
}

// 0x12B530
void HN::MakeNoiseAtLocation(UObject* WorldContextObject, USoundBase* Sound, ESoundCategory::Type Category, bool bNoAlert,
	const FVector& SoundLocation, const FVector& NoiseLocation)
{
	UGameplayStatics::PlaySoundAtLocation(WorldContextObject, Sound, SoundLocation, 1.f, 1.f, 0.f, nullptr);
	if (bNoAlert)
	{
		return;
	}
	const float Range = GetNoiseRange(Category);
	ASosed* Sosed = ASosed::FindSosed();
	if (!Sosed)
	{
		return;
	}
	if (FVector::Dist(Sosed->GetActorLocation(), NoiseLocation) <= Range && Sosed->Root)
	{
		Sosed->Root->OnNoise(Category, NoiseLocation, nullptr);
	}
}

// 0x1185C0
AHuman* HN::FindHuman()
{
	return FindLastInGameWorld<AHuman>();
}

// 0x118F00
ATrapper* HN::FindTrapper()
{
	return FindLastInGameWorld<ATrapper>();
}

// 0x11A790
APathManager* HN::FindPathManager()
{
	return FindLastInGameWorld<APathManager>();
}

// FUN_140118460
AEventMgr* HN::FindEventMgr()
{
	return FindLastInGameWorld<AEventMgr>();
}

// FUN_140118680
AMusic* HN::FindMusic()
{
	for (TObjectIterator<AMusic> It; It; ++It)
	{
		if (It->IsActorInitialized())
		{
			return *It;
		}
	}
	return nullptr;
}

TWeakObjectPtr<UWorld> HN::HudWorld;

// (the original reads the HUD's world unchecked; before any HUD began play GWorld stands in)
static UWorld* GetHudWorld()
{
	UWorld* World = HN::HudWorld.Get();
	return World ? World : GWorld;
}

// FUN_14012F770
float HN::GetScreenWidth()
{
	if (GetHudWorld()->WorldType == EWorldType::PIE)
	{
		return (float)GEngine->GameViewport->Viewport->GetSizeXY().X;
	}
	return (float)GEngine->GetGameUserSettings()->GetScreenResolution().X;
}

// FUN_14012F7E0
float HN::GetScreenHeight()
{
	if (GetHudWorld()->WorldType == EWorldType::PIE)
	{
		return (float)GEngine->GameViewport->Viewport->GetSizeXY().Y;
	}
	return (float)GEngine->GetGameUserSettings()->GetScreenResolution().Y;
}

// 0x118750
AFlatObject* HN::FindNearestFlatObjectWithTag(const FString& Tag, const FVector& Location)
{
	AFlatObject* Nearest = nullptr;
	float NearestDistance = -1.f;
	for (TObjectIterator<AFlatObject> It; It; ++It)
	{
		AFlatObject* Object = *It;
		if (!Object->IsActorInitialized() || Object->IsPendingKill())
		{
			continue;
		}
		if (!Object->ActorHasTag(FName(*Tag)) || Object->mode >= EFlatObjectMode::FOM_HandleSosed)
		{
			continue;
		}
		const float Distance = Dist2D(Location, Object->GetActorLocation());
		if (!Nearest || Distance < NearestDistance)
		{
			Nearest = Object;
			NearestDistance = Distance;
		}
	}
	return Nearest;
}

// 0x118C60
FVector HN::FindRoomLocation(const FString& Tag)
{
	for (TObjectIterator<AMarker> It; It; ++It)
	{
		AMarker* Marker = *It;
		if (Marker->IsActorInitialized() && !Marker->IsPendingKill() && Marker->ActorHasTag(FName(*Tag)))
		{
			return Marker->GetActorLocation();
		}
	}
	return FVector::ZeroVector;
}

// 0x112EA0
bool HN::IsPointVisibleFromEye(AActor* Target, const FVector& Point, const FVector& Eye, const FVector& Direction,
	float MaxDistance, float AngleWidth, float AngleHeight)
{
	if (FVector::Dist(Eye, Point) < MaxDistance)
	{
		FCollisionQueryParams Params;
		Params.AddIgnoredActor(Target);
		FHitResult Hit;
		if (!Target->GetWorld()->LineTraceSingleByChannel(Hit, Eye, Point, ECC_ViewHuman, Params))
		{
			const FVector ToPoint = (Point - Eye).GetSafeNormal();
			const FVector Side = FVector::CrossProduct(Direction, FVector::UpVector).GetSafeNormal();
			// left/right: the direction to the point flattened onto the ground plane
			const float Horizontal = Direction.X * ToPoint.X + Direction.Y * ToPoint.Y;
			// up/down: the direction to the point without its sideways part
			const float Vertical = FVector::DotProduct(Direction, ToPoint - Side * FVector::DotProduct(Side, ToPoint));
			// (plain acosf as in the original: FMath::Acos would clamp values that rounding pushed past 1)
			if ((PI <= AngleWidth || 0.f < Horizontal) && acosf(Horizontal) <= AngleWidth * 0.5f
				&& (PI <= AngleHeight || 0.f < Vertical) && acosf(Vertical) <= AngleHeight * 0.5f)
			{
				return true;
			}
		}
	}
	return false;
}

// FUN_1401126C0
bool HN::IsObjectVisibleFromEye(AFlatObject* Object, const FVector& Eye, const FVector& Direction, float MaxDistance,
	float AngleWidth, float AngleHeight)
{
	if (Object->mode == EFlatObjectMode::FOM_Delete)
	{
		return false;
	}
	for (int32 k = 0; k < 2; k++)
	{
		FVector Point;
		if (k == 0)
		{
			const FBox Box = Object->GetLocalBounds();
			const FVector Location = Object->GetActorLocation();
			Point = FVector((Box.Min.X + Box.Max.X) * 0.5f + Location.X, (Box.Max.Y + Box.Min.Y) * 0.5f + Location.Y,
				(Box.Max.Z + Box.Min.Z) * 0.5f + Location.Z);
		}
		else
		{
			Point = Object->PlacementCenter[1];
		}
		if (!(FMath::Sqrt((Eye.Y - Point.Y) * (Eye.Y - Point.Y) + (Eye.X - Point.X) * (Eye.X - Point.X) + (Eye.Z - Point.Z) * (Eye.Z - Point.Z)) < MaxDistance))
		{
			continue;
		}
		FHitResult Hit;
		const bool bHit = Object->GetWorld()->LineTraceSingleByChannel(Hit, Eye, Point, ECC_ViewHuman, FCollisionQueryParams());
		if (bHit && Hit.GetActor() != Object)
		{
			continue;
		}
		const FVector ToPoint = (Point - Eye).GetSafeNormal();
		const FVector Side = FVector::CrossProduct(Direction, FVector::UpVector).GetSafeNormal();
		const float SideDot = Side.X * ToPoint.X + Side.Y * ToPoint.Y + Side.Z * ToPoint.Z;
		const float Horizontal = Direction.X * ToPoint.X + Direction.Y * ToPoint.Y;
		const float Vertical = Direction.Y * (ToPoint.Y - Side.Y * SideDot) + Direction.X * (ToPoint.X - Side.X * SideDot)
			+ (ToPoint.Z - Side.Z * SideDot) * Direction.Z;
		if ((PI <= AngleWidth || 0.f < Horizontal) && acosf(Horizontal) <= AngleWidth * 0.5f
			&& (PI <= AngleHeight || 0.f < Vertical) && acosf(Vertical) <= AngleHeight * 0.5f)
		{
			return true;
		}
	}
	return false;
}

// 0x1133C0: the points are the top and the middle of the capsule, each at its center and at both sides as seen from
// the eye
float HN::GetVisibilityFromEye(AHuman* Target, const FVector& Eye, const FVector& Direction, float MaxDistance,
	float AngleWidth, float AngleHeight)
{
	if (Target->BedHideState == 3 || Target->CupboardHideState == 2)
	{
		return 0.f;
	}
	const FVector Location = Target->GetActorLocation();
	const FVector ToEye = (Eye - Location).GetSafeNormal();
	const FVector Side = FVector::CrossProduct(FVector(0.f, 0.f, 1.f), ToEye);
	const float HalfHeight = Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Radius = Target->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Up(0.f, 0.f, HalfHeight);
	const FVector Points[6] =
	{
		Location - Side * Radius + Up,
		Location + Up,
		Location + Side * Radius + Up,
		Location - Side * Radius,
		Location,
		Location + Side * Radius,
	};
	float Visibility = 0.f;
	for (int32 i = 0; i < 6; i++)
	{
		if (IsPointVisibleFromEye(Target, Points[i], Eye, Direction, MaxDistance, AngleWidth, AngleHeight))
		{
			Visibility += 0.16f;
		}
	}
	return Visibility;
}

// 0x12BBA0
void HN::ApplyRoundTags(int32 Round)
{
	const FString Prefix = FString(TEXT("round")) + FString::FromInt(Round);
	for (TObjectIterator<AFlatObject> It; It; ++It)
	{
		AFlatObject* Object = *It;
		if (!Object->IsActorInitialized())
		{
			continue;
		}
		if (Object->IsA(AFlatDoor::StaticClass()))
		{
			AFlatDoor* Door = (AFlatDoor*)Object;
			Door->bFrozen = Door->ActorHasTag(FName(*(Prefix + TEXT("_door_freeze"))));
			if (Door->ActorHasTag(FName(*(Prefix + TEXT("_door_partially_open")))))
			{
				Door->bFrozen = true;
				for (int32 i = 0; i < Door->GetPartCount(); i++)
				{
					Door->SetPartOpenAlpha(i, 0.25f);
				}
			}
			if (Door->ActorHasTag(FName(*(Prefix + TEXT("_door_open")))))
			{
				for (int32 i = 0; i < Door->GetPartCount(); i++)
				{
					Door->SetPartOpened(i);
				}
			}
		}
		if (Object->IsA(AFlatWindow::StaticClass()))
		{
			AFlatWindow* Window = (AFlatWindow*)Object;
			if (Window->ActorHasTag(FName(*(Prefix + TEXT("_window_crash")))))
			{
				Window->bCrashed = true;
				Window->glassMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Window->glassMeshComponent->SetVisibility(false, false);
				Window->FlatComponent->MarkPathDirty();
			}
			if (Window->ActorHasTag(FName(*(Prefix + TEXT("_window_board")))))
			{
				Window->bBoarded = true;
				Window->boardedMeshComponent->SetVisibility(true, false);
				Window->boardedMeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				Window->FlatComponent->MarkPathDirty();
			}
		}
		if (Object->IsA(AFlatSwitcher::StaticClass()))
		{
			AFlatSwitcher* Switcher = (AFlatSwitcher*)Object;
			if (Switcher->ActorHasTag(FName(*(Prefix + TEXT("_switcher_on")))))
			{
				Switcher->SetSwitchOn(true);
			}
			if (Switcher->ActorHasTag(FName(*(Prefix + TEXT("_switcher_off")))))
			{
				Switcher->SetSwitchOn(false);
			}
		}
		if (Object->ActorHasTag(FName(*(Prefix + TEXT("_delete")))))
		{
			Object->SetMode(EFlatObjectMode::FOM_Delete);
		}
	}
	// objects that exist only in one round
	for (int32 i = 0; i < 5; i++)
	{
		for (TObjectIterator<AFlatObject> It; It; ++It)
		{
			if (!It->IsActorInitialized())
			{
				continue;
			}
			if (It->ActorHasTag(FName(*(FString(TEXT("round")) + FString::FromInt(i) + TEXT("_exists")))) && Round != i)
			{
				It->SetMode(EFlatObjectMode::FOM_Delete);
			}
		}
	}
	// any actor can be shown or hidden per round
	for (int32 i = 0; i < 5; i++)
	{
		for (TObjectIterator<AActor> It; It; ++It)
		{
			if (!It->IsActorInitialized())
			{
				continue;
			}
			const FString RoundPrefix = FString(TEXT("round")) + FString::FromInt(i);
			if (It->ActorHasTag(FName(*(RoundPrefix + TEXT("_visible")))))
			{
				It->GetRootComponent()->SetVisibility(Round == i, true);
			}
			else if (It->ActorHasTag(FName(*(RoundPrefix + TEXT("_non_visible")))))
			{
				It->GetRootComponent()->SetVisibility(Round != i, true);
			}
		}
	}
	// blocking volumes that only block in one round
	for (int32 i = 0; i < 5; i++)
	{
		for (TObjectIterator<ABlockingVolume> It; It; ++It)
		{
			if (!It->IsActorInitialized())
			{
				continue;
			}
			if (It->ActorHasTag(FName(*(FString(TEXT("round")) + FString::FromInt(i) + TEXT("_collision")))))
			{
				UPrimitiveComponent* RootPrimitive = Cast<UPrimitiveComponent>(It->GetRootComponent());
				if (RootPrimitive)
				{
					RootPrimitive->SetCollisionEnabled(Round == i ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
				}
			}
		}
	}
}

// 0x12D440
float HN::RandomFloat(float Max)
{
	const float Fraction = (float)FMath::Rand() * (1.f / 32767.f);
	const float Remainder = FMath::Fmod(Max, 1.f);
	float Whole = 0.f;
	if (Remainder > 0.f)
	{
		if (Max >= 1.f)
		{
			Whole = (float)(FMath::Rand() % (int32)Max);
		}
		return (Whole > Max - 1.f ? Remainder : 1.f) * Fraction + Whole;
	}
	if (Max > 1.f)
	{
		Whole = (float)(FMath::Rand() % ((int32)Max - 1));
	}
	return Whole + Fraction;
}

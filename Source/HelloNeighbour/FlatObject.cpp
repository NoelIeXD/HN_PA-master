// Interactive objects - port of the decompiled code. Hex numbers are the RVAs of the original functions in
// HelloNeighbour-Win64-Shipping.exe; "FUN_" names are functions the original's symbols did not name.

#include "HelloNeighbour.h"
#include "FlatObject.h"
#include "Characters.h"
#include "Sosed.h"
#include "Behaviors.h"
#include "GameActors.h"
#include "PathManager.h"
#include "Blueprint/UserWidget.h"

// ============================================================================================ AFlatObject

// 0xFC640
AFlatObject::AFlatObject(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	HitTimer = -5.f;
	crashGlass = true;
	mode = EFlatObjectMode::FOM_Free;
	Sosed = nullptr;
	bRemoved = false;
	carrySound = nullptr;
	collisionSound = nullptr;
	handleRotation = FRotator::ZeroRotator;
	handleLocation = FVector::ZeroVector;
	bPlacedByTrapper = false;
	bLoudOnNextHit = false;
	LastLocation = FVector::ZeroVector;
	CarryNoiseTimer = 0.f;
	SightTimer = 0.f;
	for (int32 i = 0; i < 2; i++)
	{
		PlacementLocation[i] = FVector::ZeroVector;
		PlacementRotation[i] = FRotator::ZeroRotator;
		PlacementCenter[i] = FVector::ZeroVector;
		PlacementMode[i] = EFlatObjectMode::FOM_Free;
	}
	for (int32 i = 0; i < 3; i++)
	{
		VelocityHistory[i] = FVector::ZeroVector;
	}
	FlatComponent = ObjectInitializer.CreateDefaultSubobject<UFlatComponent>(this, TEXT("FlatComponent"));
	ProjectileComponent = ObjectInitializer.CreateDefaultSubobject<UProjectileMovementComponent>(this, TEXT("ProjectileComponent"));
}

// FUN_14011AA70
UPrimitiveComponent* AFlatObject::GetRootPrimitive() const
{
	return Cast<UPrimitiveComponent>(const_cast<AFlatObject*>(this)->GetComponentByClass(UPrimitiveComponent::StaticClass()));
}

// FUN_14010E810
FVector AFlatObject::GetActionPointLocation(int32 Index)
{
	if (Index < 0)
	{
		return GetActorLocation();
	}
	const FVector Location = GetActorLocation();
	const FRotator Facing(0.f, GetActorRotation().Yaw, 0.f);
	return Location + Facing.RotateVector(FlatComponent->actionPoints[Index].location);
}

// FUN_14010EBB0
int32 AFlatObject::GetNearestActionPoint(const FVector& Location)
{
	const int32 Count = FlatComponent->actionPoints.Num();
	if (Count < 1)
	{
		return -1;
	}
	TArray<FVector> Points;
	Points.Reserve(Count);
	for (int32 i = 0; i < Count; i++)
	{
		Points.Add(GetActionPointLocation(i));
	}
	int32 Nearest = -1;
	float NearestDistance = 0.f;
	for (int32 i = 0; i < Count; i++)
	{
		const float Distance = HN::Dist2D(Location, Points[i]);
		if (Nearest < 0 || Distance < NearestDistance)
		{
			NearestDistance = Distance;
			Nearest = i;
		}
	}
	return Nearest;
}

// FUN_140119E90
FBox AFlatObject::GetLocalBounds() const
{
	const UPrimitiveComponent* Prim = GetRootPrimitive();
	const FVector Extent = Prim->Bounds.BoxExtent;
	const FVector Center = Prim->Bounds.Origin - GetActorLocation();
	return FBox(Center - Extent, Center + Extent);
}

// FUN_14011A860
FVector AFlatObject::GetPeakVelocity() const
{
	int32 Index = -1;
	float Peak = 0.f;
	for (int32 i = 0; i < 3; i++)
	{
		const float Speed = VelocityHistory[i].Size();
		if (Peak < Speed)
		{
			Index = i;
			Peak = Speed;
		}
	}
	UPrimitiveComponent* Prim = GetRootPrimitive();
	const FVector Current = ProjectileComponent->UpdatedComponent == Prim ? ProjectileComponent->Velocity : Prim->GetPhysicsLinearVelocity();
	// (the original reads the field before the history when no history entry is non-zero; the current velocity is
	// returned in that case here)
	if (Index >= 0 && Current.Size() <= Peak)
	{
		return VelocityHistory[Index];
	}
	return Current;
}

// 0x10CFC0
void AFlatObject::BeginPlay()
{
	Super::BeginPlay();
	LastLocation = GetActorLocation();
	StorePlacement(0);
	FlatComponent->SetObjectType((EFlatObjectType::Type)FlatComponent->objectType.GetValue());
	SetMode(mode);
	OnActorHit.AddUniqueDynamic(this, &AFlatObject::BlupOnHit);
	GetRootPrimitive()->SetNotifyRigidBodyCollision(true);
	GetRootPrimitive()->GetBodyInstance(NAME_None, true)->SetMassScale(7.f);
	SightTimer = HN::RandomFloat(0.3f);
	if (FlatComponent->bMultiActionPoiunts)
	{
		// three use points around the object, 70 units away, facing it
		FlatComponent->actionPoints.SetNum(3);
		for (int32 i = 0; i < 3; i++)
		{
			const float Angle = (float)i * 6.2831855f * 0.33333334f;
			FActionPoint& Point = FlatComponent->actionPoints[i];
			Point.rotation = 180.f - Angle * 180.f * 0.31830987f;
			Point.location = FVector(FMath::Sin(Angle) * 70.f, FMath::Cos(Angle) * 70.f, 0.f);
		}
	}
	bPlacedByTrapper = false;
	bLoudOnNextHit = false;
	VelocityHistory[0] = FVector::ZeroVector;
	VelocityHistory[1] = FVector::ZeroVector;
	VelocityHistory[2] = FVector::ZeroVector;
}

// The original adds an object to the collision-sound list with "if (!List.Find(Object)) List.Add(Object)", which only
// appends when the object is already first in the list. The list therefore never fills; this keeps that behavior.
static void AddHitObjectAsOriginal(TArray<AFlatObject*>& List, AFlatObject* Object)
{
	if (!List.Find(Object))
	{
		List.Add(Object);
	}
}

// 0x10E170
void AFlatObject::BlupOnHit(AActor* pSelfActor, AActor* pOtherActor, FVector normalImpulse, const FHitResult& hit)
{
	AFlatObject* Self = Cast<AFlatObject>(pSelfActor);
	AFlatObject* Other = Cast<AFlatObject>(pOtherActor);
	if (Self && Self->bRemoved)
	{
		Self = nullptr;
	}
	if (Other && Other->bRemoved)
	{
		Other = nullptr;
	}
	if (mode == EFlatObjectMode::FOM_Projectile)
	{
		// a thrown object bounces off what it hit
		SetMode(EFlatObjectMode::FOM_Free);
		const float Speed = ProjectileComponent->Velocity.Size();
		GetRootPrimitive()->GetBodyInstance(NAME_None, true)->SetLinearVelocity(FVector(hit.ImpactNormal) * Speed * 0.1f, false);
		const FVector Spin = FRotator(90.f, 0.f, 0.f).RotateVector(FVector(hit.ImpactNormal) * 300.f);
		GetRootPrimitive()->GetBodyInstance(NAME_None, true)->SetAngularVelocity(Spin, true);
	}
	if (!Self)
	{
		return;
	}
	if (Self->bLoudOnNextHit)
	{
		Self->bLoudOnNextHit = false;
		HN::MakeNoise(this, nullptr, ESoundCategory::FSC_Loud, false, Self);
	}
	if (!Other)
	{
		if (pOtherActor && pOtherActor->IsA(AHuman::StaticClass()))
		{
			if (Self->mode == EFlatObjectMode::FOM_Suspend)
			{
				Self->SetMode(EFlatObjectMode::FOM_Free);
			}
			OnHitHuman((AHuman*)pOtherActor, normalImpulse, hit);
			return;
		}
		OnHitActor(pOtherActor, normalImpulse, hit);
		return;
	}
	OnHitFlatObject(Other, normalImpulse, hit);
	Other->OnHitFlatObject(Self, -normalImpulse, hit);

	const float Speed = Self->GetRootPrimitive()->GetPhysicsLinearVelocity().Size();
	if (Speed >= 100.f)
	{
		if (Self->mode == EFlatObjectMode::FOM_Suspend)
		{
			Self->SetMode(EFlatObjectMode::FOM_Free);
		}
		if (Other->mode == EFlatObjectMode::FOM_Suspend)
		{
			Other->SetMode(EFlatObjectMode::FOM_Free);
		}
	}
	if (Speed < 150.f)
	{
		return;
	}
	// collision sounds: the object with the lower index records the hit
	if (Self->collisionSound)
	{
		if (Other->collisionSound)
		{
			if (Self->HitTimer < 0.5f || Other->HitTimer < 0.5f)
			{
				return;
			}
			if (Other->GetUniqueID() < Self->GetUniqueID())
			{
				AddHitObjectAsOriginal(Self->HitObjects, Other);
			}
			else
			{
				AddHitObjectAsOriginal(Other->HitObjects, Self);
			}
			return;
		}
		if (Self->HitTimer < 0.5f)
		{
			return;
		}
		AddHitObjectAsOriginal(Self->HitObjects, Other);
		return;
	}
	if (!Other->collisionSound || Other->HitTimer < 0.5f)
	{
		return;
	}
	AddHitObjectAsOriginal(Other->HitObjects, Self);
}

// 0x1124C0
int8 AFlatObject::GetPlacementState(int32 Slot) const
{
	const FVector Location = GetActorLocation();
	const float Distance = FVector::Dist(Location, PlacementLocation[Slot]);
	int8 State;
	if (Distance > 500.f || mode != PlacementMode[Slot])
	{
		State = -1;
	}
	else
	{
		State = Distance <= 100.f ? 1 : 0;
	}
	int8 Specific = GetSpecificPlacementState(Slot);
	if (State < Specific)
	{
		Specific = State;
	}
	return Specific;
}

// 0x116830
void AFlatObject::RemoveObject()
{
	bRemoved = true;
	if (FlatComponent->PathManager && FlatComponent->GetWorld())
	{
		FlatComponent->PathManager->UpdateCells(FlatComponent->Cells);
	}
	Destroy();
}

// 0x12D510
void AFlatObject::StorePlacement(int32 Slot)
{
	for (int32 i = Slot; i < 2; i++)
	{
		PlacementLocation[i] = GetActorLocation();
		PlacementRotation[i] = GetActorRotation();
		const FBox Bounds = GetLocalBounds();
		PlacementCenter[i] = (Bounds.Min + Bounds.Max) * 0.5f + GetActorLocation();
		PlacementMode[i] = mode;
	}
	StoreSpecificPlacement(Slot);
}

// FUN_14012F2B0
void AFlatObject::RestorePlacement(int32 Slot, bool bInstant)
{
	SetMode(PlacementMode[Slot]);
	SetActorRotation(PlacementRotation[Slot]);
	SetActorLocation(PlacementLocation[Slot]);
	GetRootPrimitive()->SetPhysicsLinearVelocity(FVector::ZeroVector);
	ProjectileComponent->Velocity = FVector::ZeroVector;
	GetRootPrimitive()->ComponentVelocity = FVector::ZeroVector;
	RestoreSpecificPlacement(Slot, bInstant);
}

// 0x12FD70
void AFlatObject::SetMode(TEnumAsByte<EFlatObjectMode::Type> modeVal)
{
	const EFlatObjectMode::Type OldMode = mode;
	mode = modeVal;
	FlatComponent->SetObjectType((EFlatObjectType::Type)FlatComponent->objectType.GetValue());
	SetActorHiddenInGame(false);
	ProjectileComponent->UpdatedComponent = nullptr;
	switch (mode)
	{
	case EFlatObjectMode::FOM_HandleSosed:
	case EFlatObjectMode::FOM_HandleHuman:
		GetRootPrimitive()->SetSimulatePhysics(false);
		GetRootPrimitive()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		break;
	case EFlatObjectMode::FOM_Carry:
		CarryNoiseTimer = 0.f;
		break;
	case EFlatObjectMode::FOM_Inventory:
	case EFlatObjectMode::FOM_Delete:
		GetRootPrimitive()->SetSimulatePhysics(false);
		GetRootPrimitive()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SetActorHiddenInGame(true);
		SetActorLocation(FVector(0.f, 0.f, -10000.f));
		break;
	case EFlatObjectMode::FOM_Free:
		break;
	case EFlatObjectMode::FOM_Fixed:
	case EFlatObjectMode::FOM_Suspend:
		GetRootPrimitive()->SetSimulatePhysics(false);
		break;
	case EFlatObjectMode::FOM_Projectile:
		ProjectileComponent->UpdatedComponent = GetRootPrimitive();
		GetRootPrimitive()->SetSimulatePhysics(false);
		break;
	}
	OnModeChanged((EFlatObjectMode::Type)mode.GetValue());

	if (OldMode == EFlatObjectMode::FOM_Suspend)
	{
		// objects that were suspended above this one fall now: sweep the bounds box 4 units down and free the
		// suspended objects that overlap and are not below this one
		UPrimitiveComponent* Root = GetRootPrimitive();
		const FBoxSphereBounds Bounds = Root->Bounds;
		const FVector Start(Bounds.Origin.X, Bounds.Origin.Y, Bounds.Origin.Z - 2.f);
		const FVector End(Bounds.Origin.X, Bounds.Origin.Y, Bounds.Origin.Z + 2.f);
		TArray<FHitResult> Hits;
		TArray<AFlatObject*> ToFree;
		if (GetWorld()->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, ECC_FlatDynamic, FCollisionShape::MakeBox(Bounds.BoxExtent)))
		{
			for (const FHitResult& Hit : Hits)
			{
				AFlatObject* Above = Cast<AFlatObject>(Hit.Actor.Get());
				if (Above->mode != EFlatObjectMode::FOM_Suspend)
				{
					continue;
				}
				const FBoxSphereBounds& Mine = GetRootPrimitive()->Bounds;
				const FBoxSphereBounds& Theirs = Above->GetRootPrimitive()->Bounds;
				if (Mine.Origin.Z + Mine.BoxExtent.Z <= Theirs.Origin.Z - Theirs.BoxExtent.Z)
				{
					continue;
				}
				if (Mine.Origin.Z - Mine.BoxExtent.Z < Theirs.Origin.Z - Theirs.BoxExtent.Z - 5.f)
				{
					ToFree.Add(Above);
				}
			}
		}
		for (AFlatObject* Object : ToFree)
		{
			Object->SetMode(EFlatObjectMode::FOM_Free);
		}
	}
	// switching collision off and back on re-creates the physics state
	UPrimitiveComponent* Prim = GetRootPrimitive();
	const ECollisionEnabled::Type Collision = Prim->GetCollisionEnabled();
	Prim->SetCollisionEnabled(Collision == ECollisionEnabled::NoCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	GetRootPrimitive()->SetCollisionEnabled(Collision);
	FlatComponent->MarkPathDirty();
}

// 0x1347F0
void AFlatObject::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// dragged: carry sound and a Loud noise every half second of movement
	if (carrySound && mode == EFlatObjectMode::FOM_Carry && GetActorLocation() != LastLocation)
	{
		LastLocation = GetActorLocation();
		CarryNoiseTimer += DeltaSeconds;
		if (CarryNoiseTimer >= 0.5f)
		{
			const FVector Location = GetActorLocation();
			HN::MakeNoiseAtLocation(GetWorld(), carrySound, ESoundCategory::FSC_Loud, false, Location, Location);
			CarryNoiseTimer = 0.f;
		}
	}

	// collision sounds recorded by BlupOnHit (Medium noise)
	HitTimer += DeltaSeconds;
	if (HitObjects.Num() > 0)
	{
		HitTimer = 0.f;
		for (int32 i = 0; i < HitObjects.Num(); i++)
		{
			const FVector Location = GetActorLocation();
			HN::MakeNoiseAtLocation(GetWorld(), collisionSound, ESoundCategory::FSC_Medium, false, Location, Location);
		}
	}

	// every 0.33 s the Neighbor checks whether he sees the object (and whether it was moved)
	bool bCheck = true;
	if (!Sosed)
	{
		Sosed = ASosed::FindSosed();
		bCheck = Sosed != nullptr;
	}
	if (bCheck)
	{
		SightTimer -= DeltaSeconds;
		if (SightTimer <= 0.f)
		{
			SightTimer = FMath::Fmod(SightTimer, 0.33f);
			const FVector Location = GetActorLocation();
			const FVector SosedLocation = Sosed->GetActorLocation();
			if (HN::Dist2D(SosedLocation, Location) < Sosed->viewDistance && Sosed->CanSeeObject(this, false))
			{
				if (Sosed->Root && Sosed->bWatchObjects)
				{
					Sosed->Root->OnObjectMoved(this);
				}
			}
		}
	}

	// the last three velocities (tomatoes use the peak)
	VelocityHistory[0] = VelocityHistory[1];
	VelocityHistory[1] = VelocityHistory[2];
	UPrimitiveComponent* Prim = GetRootPrimitive();
	if (ProjectileComponent->UpdatedComponent == Prim)
	{
		VelocityHistory[2] = ProjectileComponent->Velocity;
	}
	else
	{
		VelocityHistory[2] = Prim->GetPhysicsLinearVelocity();
	}
}

// 0x14A130
void AFlatObject::SaveState(FArchive& Ar)
{
	uint8 Type = FlatComponent->objectType;
	uint8 Mode = mode;
	FVector Location = GetActorLocation();
	FRotator Rotation = GetActorRotation();
	FVector Scale = GetActorScale3D();
	Ar.Serialize(&Type, 1);
	Ar.Serialize(&Mode, 1);
	Ar << Location.X << Location.Y << Location.Z;
	Ar << Rotation.Pitch << Rotation.Yaw << Rotation.Roll;
	Ar << Scale.X << Scale.Y << Scale.Z;
}

// 0x12D780
void AFlatObject::LoadState(FArchive& Ar)
{
	uint8 Type = 0;
	uint8 Mode = 0;
	FVector Location;
	FRotator Rotation;
	FVector Scale;
	Ar.Serialize(&Type, 1);
	Ar.Serialize(&Mode, 1);
	Ar << Location.X << Location.Y << Location.Z;
	Ar << Rotation.Pitch << Rotation.Yaw << Rotation.Roll;
	Ar << Scale.X << Scale.Y << Scale.Z;
	GetRootPrimitive()->SetMobility(EComponentMobility::Movable);
	SetActorLocation(Location);
	SetActorRotation(Rotation);
	SetActorScale3D(Scale);
	FlatComponent->SetObjectType((EFlatObjectType::Type)Type);
	SetMode((EFlatObjectMode::Type)Mode);
}

// ============================================================================================ AFlatStaticMesh

// 0xFCA60
AFlatStaticMesh::AFlatStaticMesh(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	StaticMeshComponent = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, TEXT("StaticMeshComponent"));
	RootComponent = StaticMeshComponent;
}

// ============================================================================================ AFlatInteractive

// 0xFBF80
AFlatInteractive::AFlatInteractive(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bActive = false;
	bOnlyInHand = false;
	PlacementActive[0] = PlacementActive[1] = false;
}

// 0x10CDD0
void AFlatInteractive::BeginPlay()
{
	AFlatObject::BeginPlay();
	bActive = false;
	bOnlyInHand = false;
}

// 0x1238B0: objects that only work in the hand switch off when put down
void AFlatInteractive::OnModeChanged(EFlatObjectMode::Type NewMode)
{
	if (bOnlyInHand && !(NewMode == EFlatObjectMode::FOM_HandleHuman && bActive))
	{
		bActive = false;
		OnActiveChanged(false);
		return;
	}
	bActive = bActive ? true : false;
	OnActiveChanged(bActive);
}

// 0x127380
void AFlatInteractive::StoreSpecificPlacement(int32 Slot)
{
	for (int32 i = Slot; i < 2; i++)
	{
		PlacementActive[i] = bActive;
	}
}

// 0x1277F0
void AFlatInteractive::RestoreSpecificPlacement(int32 Slot, bool bInstant)
{
	bActive = PlacementActive[Slot];
	OnActiveChanged(bActive);
}

// 0x1242F0
int8 AFlatInteractive::GetSpecificPlacementState(int32 Slot) const
{
	return PlacementActive[Slot] == bActive ? 1 : -1;
}

// ============================================================================================ AFlatAlarmClock

// 0xFB810
AFlatAlarmClock::AFlatAlarmClock(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AudioComponent = ObjectInitializer.CreateDefaultSubobject<UAudioComponent>(this, TEXT("AudioComponent"));
	AudioComponent->AttachTo(RootComponent);
	ClockSound = nullptr;
	AlarmSound = nullptr;
	AlarmTimer = 0.f;
}

// 0x10C8B0
void AFlatAlarmClock::BeginPlay()
{
	AFlatObject::BeginPlay();
	bActive = false;
	bOnlyInHand = false;
	AlarmTimer = -1.f;
}

// 0x1261C0: switched on, it ticks and rings 15 seconds later
void AFlatAlarmClock::OnActiveChanged(bool bNewActive)
{
	if (bNewActive)
	{
		AlarmTimer = 15.f;
		AudioComponent->SetSound(ClockSound);
		AudioComponent->Play(0.f);
		return;
	}
	AlarmTimer = -1.f;
	AudioComponent->Stop();
}

// 0x133150
void AFlatAlarmClock::Tick(float DeltaSeconds)
{
	AFlatObject::Tick(DeltaSeconds);
	if (AlarmTimer > 0.f)
	{
		AlarmTimer -= DeltaSeconds;
		if (AlarmTimer <= 0.f)
		{
			HN::MakeNoise(this, AlarmSound, ESoundCategory::FSC_Danger, false, this);
			if (bActive)
			{
				bActive = false;
				OnActiveChanged(false);
			}
		}
	}
}

// ============================================================================================ AFlatBed

// 0xFB8B0
AFlatBed::AFlatBed(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

// FUN_140123F10: the player's use trace (Action channel) hits beds
void AFlatBed::OnObjectTypeSet()
{
	GetRootPrimitive()->SetCollisionResponseToChannel(ECC_Action, ECR_Block);
}

// ============================================================================================ AFlatBinoculars

// 0xFB8E0
AFlatBinoculars::AFlatBinoculars(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	ZoomState = 0;
	Human = nullptr;
	SavedFOV = 0.f;
	ZoomTimer = 0.f;
}

// 0x10C8E0
void AFlatBinoculars::BeginPlay()
{
	AFlatObject::BeginPlay();
	bActive = false;
	bOnlyInHand = true;
	ZoomState = 4;
	Human = nullptr;
	ZoomTimer = 0.f;
}

// 0x126220
void AFlatBinoculars::OnActiveChanged(bool bNewActive)
{
	Human = HN::FindHuman();
	if (!bNewActive)
	{
		if (ZoomState == 1 || ZoomState == 2)
		{
			ZoomState = 3;
		}
		return;
	}
	if (ZoomState == 3 || ZoomState == 4)
	{
		if (ZoomState == 4)
		{
			SavedFOV = Human->HumanController->PlayerCameraManager->GetFOVAngle();
		}
		ZoomState = 1;
	}
}

// 0x1331E0: zooms to a 10 degree field of view in 0.3 s and back
void AFlatBinoculars::Tick(float DeltaSeconds)
{
	AFlatObject::Tick(DeltaSeconds);
	if (ZoomState == 1)
	{
		ZoomTimer += DeltaSeconds;
		APlayerCameraManager* Camera = Human->HumanController->PlayerCameraManager;
		if (ZoomTimer >= 0.3f)
		{
			Camera->SetFOV(10.f);
			ZoomState = 2;
			ZoomTimer = 0.3f;
			return;
		}
		Camera->SetFOV((10.f - SavedFOV) * ZoomTimer * 3.3333333f + SavedFOV);
	}
	else if (ZoomState == 3)
	{
		ZoomTimer -= DeltaSeconds;
		APlayerCameraManager* Camera = Human->HumanController->PlayerCameraManager;
		if (ZoomTimer <= 0.f)
		{
			Camera->SetFOV(SavedFOV);
			ZoomState = 4;
			ZoomTimer = 0.f;
			return;
		}
		Camera->SetFOV((10.f - SavedFOV) * ZoomTimer * 3.3333333f + SavedFOV);
	}
}

// ============================================================================================ AFlatBread

AFlatBread::AFlatBread(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	breadSliceClass = nullptr;
}

// ============================================================================================ AFlatBulb

// 0xFB910
AFlatBulb::AFlatBulb(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	pointLightComponent = ObjectInitializer.CreateDefaultSubobject<UPointLightComponent>(this, TEXT("PointLightComponent"));
	pointLightComponent->AttachTo(Cast<UPrimitiveComponent>(GetComponentByClass(UPrimitiveComponent::StaticClass())));
	bPowered = false;
	pointLightComponent->SetVisibility(false);
}

// 0x10C920
void AFlatBulb::BeginPlay()
{
	AFlatObject::BeginPlay();
	pointLightComponent->bVisible = bPowered && mode == EFlatObjectMode::FOM_Fixed;
}

// 0x1233C0: lit only when screwed in (Fixed) and powered
void AFlatBulb::OnSwitch(int32 State)
{
	bPowered = State == 1;
	pointLightComponent->SetVisibility(State == 1 && mode == EFlatObjectMode::FOM_Fixed);
}

// 0x1237E0
void AFlatBulb::OnModeChanged(EFlatObjectMode::Type NewMode)
{
	pointLightComponent->SetVisibility(bPowered && mode == EFlatObjectMode::FOM_Fixed);
}

// ============================================================================================ AFlatBulbHolder

// 0xFBA10
AFlatBulbHolder::AFlatBulbHolder(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FlatComponent->SetObjectType(EFlatObjectType::FOT_StaticSmall);
	linkBulb = nullptr;
	bPowered = false;
}

// 0x123400
void AFlatBulbHolder::OnSwitch(int32 State)
{
	bPowered = State == 1;
	if (linkBulb)
	{
		linkBulb->OnSwitch(State == 1);
	}
}

// ============================================================================================ AFlatCamera

// 0xFBA60
AFlatCamera::AFlatCamera(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FlatComponent->objectType = EFlatObjectType::FOT_Special;
	State = 1;
	Human = nullptr;
	Trapper = nullptr;
	detectSound = nullptr;
	Direction = FVector::ZeroVector;
	Timer = 0.f;
	bDetected = false;
	PlacementActive[0] = PlacementActive[1] = false;
	TrapComponent = ObjectInitializer.CreateDefaultSubobject<UTrapComponent>(this, TEXT("TrapComponent"));
	SmokeComponent = ObjectInitializer.CreateDefaultSubobject<UParticleSystemComponent>(this, TEXT("SmokeComponent"));
	SmokeComponent->AttachTo(RootComponent);
}

// 0x10C970: the camera looks along its +90 degree yaw axis
void AFlatCamera::BeginPlay()
{
	Trapper = HN::FindTrapper();
	FRotator Rotation = GetActorRotation();
	Rotation.Yaw += 90.f;
	Setup(GetActorLocation() + Rotation.Vector() * 100.f);
	AFlatObject::BeginPlay();
}

// FUN_14010AE00
void AFlatCamera::Setup(const FVector& Target)
{
	FVector Flat(Target.X - GetActorLocation().X, Target.Y - GetActorLocation().Y, 0.f);
	const float SizeSquared = Flat.X * Flat.X + Flat.Y * Flat.Y;
	if (SizeSquared != 1.f)
	{
		Flat = SizeSquared < 1e-8f ? FVector::ZeroVector : Flat * FMath::InvSqrt(SizeSquared);
	}
	Direction = FVector(Flat.X, Flat.Y, -0.2f);
	const float DirSquared = Direction.SizeSquared();
	if (DirSquared > 1e-8f)
	{
		Direction *= FMath::InvSqrt(DirSquared);
	}
	SetMode(EFlatObjectMode::FOM_Fixed);
	bDetected = false;
	Timer = HN::RandomFloat(0.14f);
	const FRotator Look = Direction.Rotation();
	SetActorRotation(FRotator(0.f, Look.Yaw - 90.f, 0.f));
	State = 0;
	SmokeComponent->Deactivate();
}

// 0x133320: every 0.14 s looks for the player (100 m, 90 degree cone); seeing him inside the house is a Danger noise
void AFlatCamera::Tick(float DeltaSeconds)
{
	AFlatObject::Tick(DeltaSeconds);
	if (State != 0)
	{
		return;
	}
	const FBox Bounds = GetLocalBounds();
	const FVector Location = GetActorLocation();
	const FVector Eye(Location.X + Direction.X * 10.f, Location.Y + Direction.Y * 10.f, (Bounds.Max.Z + Bounds.Min.Z) * 0.5f + Location.Z + Direction.Z * 10.f);
	Timer += DeltaSeconds;
	if (Timer < 0.14f)
	{
		return;
	}
	Timer = FMath::Fmod(Timer, 0.14f);
	if (!Human)
	{
		Human = HN::FindHuman();
	}
	if (!Human)
	{
		return;
	}
	if (HN::GetVisibilityFromEye(Human, Eye, Direction, 10000.f, 1.5707964f, 1.5707964f) != 0.f)
	{
		const FVector HumanLocation = Human->GetActorLocation();
		if (Trapper->IsInsideHouseArea(HumanLocation))
		{
			if (bDetected)
			{
				return;
			}
			bDetected = true;
			HN::MakeNoiseAtLocation(GetWorld(), detectSound, ESoundCategory::FSC_Danger, false, GetActorLocation(), Human->GetActorLocation());
			Cast<UTrapComponent>(GetComponentByClass(UTrapComponent::StaticClass()))->TriggerCount++;
			return;
		}
	}
	bDetected = false;
}

// 0x127B50
void AFlatCamera::SetupSpecialCollision()
{
	FlatComponent->SetAffectsPath(false);
	UPrimitiveComponent* Prim = GetRootPrimitive();
	Prim->SetSimulatePhysics(true);
	Prim->SetMobility(EComponentMobility::Movable);
	Prim->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

// 0x125180: a thrown object breaks the camera
void AFlatCamera::OnHitFlatObject(AFlatObject* Other, const FVector& NormalImpulse, const FHitResult& Hit)
{
	UPrimitiveComponent* OtherPrim = Cast<UPrimitiveComponent>(Other->GetComponentByClass(UPrimitiveComponent::StaticClass()));
	if (OtherPrim->GetPhysicsLinearVelocity().Size() > 100.f && State == 0)
	{
		State = 1;
		SmokeComponent->Activate(false);
	}
}

// 0x127280
void AFlatCamera::StoreSpecificPlacement(int32 Slot)
{
	for (int32 i = Slot; i < 2; i++)
	{
		PlacementActive[i] = State == 0;
	}
}

// 0x1275E0
void AFlatCamera::RestoreSpecificPlacement(int32 Slot, bool bInstant)
{
	if (PlacementActive[Slot])
	{
		State = 0;
		SmokeComponent->Deactivate();
		return;
	}
	State = 1;
	SmokeComponent->Activate(false);
}

// 0x124220
int8 AFlatCamera::GetSpecificPlacementState(int32 Slot) const
{
	return PlacementActive[Slot] == (State == 0) ? 1 : -1;
}

// ============================================================================================ AFlatChair

// 0xFBB80
AFlatChair::AFlatChair(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FlatComponent->objectType = EFlatObjectType::FOT_Medium;
	linkLockDoor = nullptr;
	PlacementDoor[0] = PlacementDoor[1] = nullptr;
}

// 0x116780
void AFlatChair::RemoveObject()
{
	bRemoved = true;
	if (FlatComponent->PathManager && FlatComponent->GetWorld())
	{
		FlatComponent->PathManager->UpdateCells(FlatComponent->Cells);
	}
	Destroy();
	if (linkLockDoor)
	{
		linkLockDoor->linkLockChair = nullptr;
		linkLockDoor = nullptr;
		FlatComponent->MarkPathDirty();
	}
}

// 0x123810: picked up or knocked over, it no longer locks the door
void AFlatChair::OnModeChanged(EFlatObjectMode::Type NewMode)
{
	if (NewMode != EFlatObjectMode::FOM_Fixed)
	{
		if (linkLockDoor)
		{
			linkLockDoor->linkLockChair = nullptr;
		}
		linkLockDoor = nullptr;
	}
}

// 0x1272B0
void AFlatChair::StoreSpecificPlacement(int32 Slot)
{
	for (int32 i = Slot; i < 2; i++)
	{
		PlacementDoor[i] = linkLockDoor;
	}
}

// 0x127630
void AFlatChair::RestoreSpecificPlacement(int32 Slot, bool bInstant)
{
	if (PlacementDoor[Slot])
	{
		AFlatChair* OtherChair = PlacementDoor[Slot]->linkLockChair;
		if (OtherChair)
		{
			if (OtherChair->linkLockDoor)
			{
				OtherChair->linkLockDoor->linkLockChair = nullptr;
			}
			OtherChair->linkLockDoor = nullptr;
			OtherChair->FlatComponent->MarkPathDirty();
		}
		LockDoor(PlacementDoor[Slot]);
		return;
	}
	if (linkLockDoor)
	{
		linkLockDoor->linkLockChair = nullptr;
	}
	linkLockDoor = nullptr;
	FlatComponent->MarkPathDirty();
}

// 0x124250
int8 AFlatChair::GetSpecificPlacementState(int32 Slot) const
{
	return PlacementDoor[Slot] == linkLockDoor ? 1 : -1;
}

// FUN_140120A80: the chair leans against the door, under its handle, tilted 40 degrees
void AFlatChair::LockDoor(AFlatDoor* Door)
{
	if (linkLockDoor)
	{
		linkLockDoor->linkLockChair = nullptr;
	}
	linkLockDoor = Door;
	if (Door)
	{
		Door->linkLockChair = this;
	}
	FlatComponent->MarkPathDirty();
	const FRotator DoorRotation = Door->GetActorRotation();
	FRotator Base = DoorRotation;
	if (Door->doorPart1.bLeftSided)
	{
		Base.Yaw += 180.f;
	}
	const FVector Location = Door->GetActorLocation() + DoorRotation.RotateVector(Door->doorHandlePoint) + Base.RotateVector(FVector(0.f, 109.f, -74.f));
	SetActorLocation(Location);
	SetActorRotation(FRotator(Base.Pitch, Base.Yaw, Base.Roll - 40.f));
	SetMode(EFlatObjectMode::FOM_Fixed);
}

// ============================================================================================ AFlatTrapChair

// 0xFCCE0
AFlatTrapChair::AFlatTrapChair(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FlatComponent->objectType = EFlatObjectType::FOT_Medium;
	TrapComponent = ObjectInitializer.CreateDefaultSubobject<UTrapComponent>(this, TEXT("TrapComponent"));
}

// ============================================================================================ AFlatStand

// 0xFC820
AFlatStand::AFlatStand(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	standPart1.bClosed = standPart2.bClosed = standPart3.bClosed = standPart4.bClosed = true;
	standPart1.staticMeshComponent = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, TEXT("StandPart1StaticMesh"));
	standPart1.staticMeshComponent->AttachTo(RootComponent);
	standPart2.staticMeshComponent = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, TEXT("StandPart2StaticMesh"));
	standPart2.staticMeshComponent->AttachTo(RootComponent);
	standPart3.staticMeshComponent = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, TEXT("StandPart3StaticMesh"));
	standPart3.staticMeshComponent->AttachTo(RootComponent);
	standPart4.staticMeshComponent = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, TEXT("StandPart4StaticMesh"));
	standPart4.staticMeshComponent->AttachTo(RootComponent);
	for (int32 i = 0; i < 4; i++)
	{
		PartState[i] = 1;
		PartClosedLocation[i] = FVector::ZeroVector;
		PartClosedRotation[i] = FRotator::ZeroRotator;
		PlacementClosed[0][i] = PlacementClosed[1][i] = false;
	}
}

FStandPart& AFlatStand::GetPart(int32 Index)
{
	return Index == 0 ? standPart1 : Index == 1 ? standPart2 : Index == 2 ? standPart3 : standPart4;
}

// FUN_14011A700
int32 AFlatStand::GetPartIndex(UPrimitiveComponent* Component) const
{
	for (int32 i = 0; i < 4; i++)
	{
		const UStaticMeshComponent* Mesh = i == 0 ? standPart1.staticMeshComponent : i == 1 ? standPart2.staticMeshComponent
			: i == 2 ? standPart3.staticMeshComponent : standPart4.staticMeshComponent;
		if (Mesh == Component)
		{
			return i;
		}
	}
	return -1;
}

// FUN_14011A750: parts are counted until the first missing mesh component
int32 AFlatStand::GetPartCount() const
{
	if (!standPart1.staticMeshComponent) return 0;
	if (!standPart2.staticMeshComponent) return 1;
	if (!standPart3.staticMeshComponent) return 2;
	return standPart4.staticMeshComponent ? 4 : 3;
}

// 0x10D460
void AFlatStand::BeginPlay()
{
	InitParts();
	AFlatObject::BeginPlay();
	StorePlacement(0);
}

// FUN_140149D20
void AFlatStand::InitParts()
{
	for (int32 i = 0; i < 4; i++)
	{
		if (!GetPart(i).bClosed)
		{
			SetPartOpened(i);
		}
		else
		{
			SetPartClosed(i);
		}
	}
}

// FUN_140128920 (the first call while a part is closed records its closed transform)
void AFlatStand::SetPartOpened(int32 Index)
{
	FStandPart& Part = GetPart(Index);
	UStaticMeshComponent* Mesh = Part.staticMeshComponent;
	if (PartState[Index] == 1)
	{
		PartClosedLocation[Index] = Mesh->GetRelativeTransform().GetLocation();
		PartClosedRotation[Index] = Mesh->GetRelativeTransform().Rotator();
	}
	PartState[Index] = 0;
	Mesh->SetRelativeLocationAndRotation(Part.locationDelta + PartClosedLocation[Index], Mesh->RelativeRotation.Quaternion());
	const FRotator Opened(PartClosedRotation[Index].Pitch, Part.rotationDelta + PartClosedRotation[Index].Yaw, PartClosedRotation[Index].Roll);
	Mesh->SetRelativeLocationAndRotation(Mesh->RelativeLocation, Opened.Quaternion());
	FlatComponent->MarkPathDirty();
}

// FUN_140114040
void AFlatStand::SetPartClosed(int32 Index)
{
	UStaticMeshComponent* Mesh = GetPart(Index).staticMeshComponent;
	if (PartState[Index] == 1)
	{
		PartClosedLocation[Index] = Mesh->GetRelativeTransform().GetLocation();
		PartClosedRotation[Index] = Mesh->GetRelativeTransform().Rotator();
	}
	PartState[Index] = 1;
	Mesh->SetRelativeLocationAndRotation(PartClosedLocation[Index], Mesh->RelativeRotation.Quaternion());
	Mesh->SetRelativeLocationAndRotation(Mesh->RelativeLocation, PartClosedRotation[Index].Quaternion());
	FlatComponent->MarkPathDirty();
}

// 0x135070: drawers slide at 250 units/s, doors swing at 180 degrees/s
void AFlatStand::Tick(float DeltaSeconds)
{
	AFlatObject::Tick(DeltaSeconds);
	const float Slide = DeltaSeconds * 250.f;
	const float Turn = DeltaSeconds * 180.f;
	for (int32 i = 0; i < 4; i++)
	{
		if (PartState[i] != 3 && PartState[i] != 2)
		{
			continue;
		}
		const bool bClosing = PartState[i] == 3;
		FStandPart& Part = GetPart(i);
		UStaticMeshComponent* Mesh = Part.staticMeshComponent;
		if (Part.rotationDelta == 0.f)
		{
			const FVector Target = bClosing ? PartClosedLocation[i] : PartClosedLocation[i] + Part.locationDelta;
			const FVector Current = Mesh->GetRelativeTransform().GetLocation();
			if (Slide < (Current - Target).Size())
			{
				FVector Dir = Target - Current;
				const float SizeSquared = Dir.SizeSquared();
				if (SizeSquared != 1.f)
				{
					Dir = SizeSquared < 1e-8f ? FVector::ZeroVector : Dir * FMath::InvSqrt(SizeSquared);
				}
				Mesh->SetRelativeLocationAndRotation(Mesh->GetRelativeTransform().GetLocation() + Dir * Slide, Mesh->RelativeRotation.Quaternion());
			}
			else if (bClosing)
			{
				SetPartClosed(i);
			}
			else
			{
				SetPartOpened(i);
			}
		}
		else
		{
			const float TargetYaw = bClosing ? PartClosedRotation[i].Yaw : PartClosedRotation[i].Yaw + Part.rotationDelta;
			float Delta = FMath::Fmod(TargetYaw - Mesh->GetRelativeTransform().Rotator().Yaw + 180.f, 360.f);
			if (Delta < 0.f)
			{
				Delta += 360.f;
			}
			if (Turn < FMath::Abs(Delta - 180.f))
			{
				const float Sign = Delta - 180.f <= 0.f ? -1.f : 1.f;
				const FRotator Current = Mesh->GetRelativeTransform().Rotator();
				const FRotator Next(Current.Pitch, Sign * Turn + Current.Yaw, Current.Roll);
				Mesh->SetRelativeLocationAndRotation(Mesh->RelativeLocation, Next.Quaternion());
			}
			else if (bClosing)
			{
				SetPartClosed(i);
			}
			else
			{
				SetPartOpened(i);
			}
		}
	}
}

// 0x123D30
void AFlatStand::OnObjectTypeSet()
{
	for (int32 i = 0; i < 4; i++)
	{
		UStaticMeshComponent* Mesh = GetPart(i).staticMeshComponent;
		Mesh->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Block);
		Mesh->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Block);
		Mesh->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
		Mesh->SetCollisionResponseToChannel(ECC_Action, ECR_Block);
		Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	}
}

// 0x127430
void AFlatStand::StoreSpecificPlacement(int32 Slot)
{
	for (int32 s = Slot; s < 2; s++)
	{
		for (int32 i = 0; i < GetPartCount(); i++)
		{
			PlacementClosed[s][i] = PartState[i] == 1;
		}
	}
}

// 0x1278E0
void AFlatStand::RestoreSpecificPlacement(int32 Slot, bool bInstant)
{
	for (int32 i = 0; i < GetPartCount(); i++)
	{
		if (!PlacementClosed[Slot][i])
		{
			if (bInstant)
			{
				SetPartOpened(i);
			}
			else if (PartState[i] != 0)
			{
				PartState[i] = 2;
			}
		}
		else if (bInstant)
		{
			SetPartClosed(i);
		}
		else if (PartState[i] != 1)
		{
			PartState[i] = 3;
		}
	}
}

// 0x124390
int8 AFlatStand::GetSpecificPlacementState(int32 Slot) const
{
	for (int32 i = 0; i < GetPartCount(); i++)
	{
		if ((PartState[i] == 1) != PlacementClosed[Slot][i])
		{
			return -1;
		}
	}
	return 1;
}

// ============================================================================================ AFlatCupboard

// 0xFBBB0
AFlatCupboard::AFlatCupboard(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

// FUN_140112020
bool AFlatCupboard::IsInside(const FVector& Point) const
{
	return HN::Dist2D(GetActorLocation(), Point) <= 30.f;
}

// ============================================================================================ AFlatDoor

// 0xFBBE0
AFlatDoor::AFlatDoor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	doorType = EFlatDoorType::FDT_Left;
	doorPart1.staticMeshComponent = nullptr;
	doorPart1.bLeftSided = true;
	doorPart1.bMirror = false;
	doorPart1.bClosed = true;
	doorPart1.openAngle = 120.f;
	doorPart2.staticMeshComponent = nullptr;
	doorPart2.bLeftSided = true;
	doorPart2.bMirror = false;
	doorPart2.bClosed = true;
	doorPart2.openAngle = 120.f;
	creakSound = openSound = lockedSound = nullptr;
	doorHandlePoint = doorCenterPoint = FVector::ZeroVector;
	linkLockChair = nullptr;
	linkDoorBucket1 = linkDoorBucket2 = nullptr;
	doorPart1.staticMeshComponent = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, TEXT("Door1Component"));
	doorPart1.staticMeshComponent->AttachTo(RootComponent);
	doorPart2.staticMeshComponent = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, TEXT("Door2Component"));
	doorPart2.staticMeshComponent->AttachTo(RootComponent);
	bCanBeChaired = false;
	for (int32 i = 0; i < 2; i++)
	{
		PartState[i] = 0;
		PartBySosed[i] = false;
		PlacementClosed[0][i] = PlacementClosed[1][i] = false;
	}
	bFrozen = false;
}

// The second wing only counts when its component has a mesh
int32 AFlatDoor::GetPartCount() const
{
	return (doorPart2.staticMeshComponent->StaticMesh != nullptr) + 1;
}

// 0x10CB10
void AFlatDoor::BeginPlay()
{
	AFlatObject::BeginPlay();
	for (int32 i = 0; i < 2; i++)
	{
		UStaticMeshComponent* Mesh = GetPart(i).staticMeshComponent;
		Mesh->SetSimulatePhysics(false);
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Block);
		Mesh->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
		Mesh->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Block);
		Mesh->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
		Mesh->SetCollisionResponseToChannel(ECC_Action, ECR_Block);
		PartBySosed[i] = false;
		SetPartClosed(i);
	}
	FlatComponent->SetObjectType(EFlatObjectType::FOT_Special);
	FlatComponent->SetAffectsPath(true);
	UPrimitiveComponent* Prim = GetRootPrimitive();
	Prim->SetSimulatePhysics(false);
	Prim->SetMobility(EComponentMobility::Static);
	Prim->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_Action, ECR_Block);
	for (int32 i = 0; i < 2; i++)
	{
		if (!GetPart(i).bClosed)
		{
			SetPartOpened(i);
		}
		else
		{
			SetPartClosed(i);
		}
	}
	bFrozen = false;
	StorePlacement(0);
}

// FUN_14011A630
float AFlatDoor::GetPartOpenYaw(int32 Index) const
{
	const FDoorPart& Part = GetPart(Index);
	if (!Part.bMirror)
	{
		return Part.bLeftSided ? -Part.openAngle : Part.openAngle;
	}
	return Part.bLeftSided ? Part.openAngle + 180.f : 180.f - Part.openAngle;
}

// FUN_140113EC0
void AFlatDoor::SetPartClosed(int32 Index)
{
	PartState[Index] = 1;
	PartBySosed[Index] = false;
	UStaticMeshComponent* Mesh = GetPart(Index).staticMeshComponent;
	const FRotator Closed(0.f, GetPart(Index).bMirror ? 180.f : 0.f, 0.f);
	Mesh->SetRelativeLocationAndRotation(Mesh->RelativeLocation, Closed.Quaternion());
	FlatComponent->MarkPathDirty();
}

// FUN_140128750
void AFlatDoor::SetPartOpened(int32 Index)
{
	PartState[Index] = 4;
	PartBySosed[Index] = false;
	const FRotator Opened(0.f, GetPartOpenYaw(Index), 0.f);
	UStaticMeshComponent* Mesh = GetPart(Index).staticMeshComponent;
	Mesh->SetRelativeLocationAndRotation(Mesh->RelativeLocation, Opened.Quaternion());
	FlatComponent->MarkPathDirty();
}

// FUN_140130E30 (round tag *_door_partially_open: the wing stays "closed" but ajar)
void AFlatDoor::SetPartOpenAlpha(int32 Index, float Alpha)
{
	const float OpenYaw = GetPartOpenYaw(Index);
	const float ClosedYaw = GetPart(Index).bMirror ? 180.f : 0.f;
	const FRotator Ajar(0.f, (OpenYaw - ClosedYaw) * Alpha + ClosedYaw, 0.f);
	UStaticMeshComponent* Mesh = GetPart(Index).staticMeshComponent;
	Mesh->SetRelativeLocationAndRotation(Mesh->RelativeLocation, Ajar.Quaternion());
}

// 0x128420
void AFlatDoor::OpenPart(int32 Index, bool bBySosed)
{
	const int32 Current = PartState[Index];
	if (Current == 4)
	{
		return;
	}
	if (!bBySosed && (PartBySosed[Index] || AppliedKeys.Num() != keyCodes.Num()))
	{
		return;
	}
	if (Current == 1)
	{
		if (openSound)
		{
			const FVector Location = GetActorLocation();
			HN::MakeNoiseAtLocation(this, openSound, ESoundCategory::FSC_Medium, bBySosed, Location, Location);
		}
		if (creakSound)
		{
			const FVector Location = GetActorLocation();
			HN::MakeNoiseAtLocation(GetWorld(), creakSound, ESoundCategory::FSC_Loud, bBySosed, Location, Location);
		}
	}
	PartState[Index] = 3;
	PartBySosed[Index] = bBySosed;
	if (!bBySosed)
	{
		OnOpenedByPlayer(Index);                                   // not in the original
	}
}

// 0x133890: wings swing at 360 degrees/s
void AFlatDoor::Tick(float DeltaSeconds)
{
	AFlatObject::Tick(DeltaSeconds);
	const float Step = DeltaSeconds * 360.f;
	for (int32 i = 0; i < 2; i++)
	{
		if (PartState[i] != 3 && PartState[i] != 0)
		{
			continue;
		}
		const bool bOpening = PartState[i] == 3;
		UStaticMeshComponent* Mesh = GetPart(i).staticMeshComponent;
		const FRotator Current = Mesh->GetRelativeTransform().Rotator();
		const float Target = bOpening ? GetPartOpenYaw(i) : (GetPart(i).bMirror ? 180.f : 0.f);
		float Delta = FMath::Fmod(Target - Current.Yaw + 180.f, 360.f);
		if (Delta < 0.f)
		{
			Delta += 360.f;
		}
		const float Remaining = FMath::Abs(Delta - 180.f);
		if (Step < Remaining)
		{
			const FRotator Next(Current.Pitch, Current.Yaw + (Delta - 180.f) * Step / Remaining, Current.Roll);
			Mesh->SetRelativeLocationAndRotation(Mesh->RelativeLocation, Next.Quaternion());
		}
		else if (bOpening)
		{
			SetPartOpened(i);
		}
		else
		{
			SetPartClosed(i);
		}
	}
}

// 0x1272F0
void AFlatDoor::StoreSpecificPlacement(int32 Slot)
{
	for (int32 s = Slot; s < 2; s++)
	{
		for (int32 i = 0; i < GetPartCount(); i++)
		{
			PlacementClosed[s][i] = (uint32)PartState[i] < 3;
		}
	}
}

// 0x1276F0: slowly (the Neighbor) or at once (a new day)
void AFlatDoor::RestoreSpecificPlacement(int32 Slot, bool bInstant)
{
	for (int32 i = 0; i < GetPartCount(); i++)
	{
		if (PlacementClosed[Slot][i])
		{
			if (bInstant)
			{
				SetPartClosed(i);
			}
			else if (PartState[i] != 1)
			{
				PartState[i] = 0;
				PartBySosed[i] = true;
			}
		}
		else if (bInstant)
		{
			SetPartOpened(i);
		}
		else
		{
			OpenPart(i, true);
		}
	}
}

// 0x124280
int8 AFlatDoor::GetSpecificPlacementState(int32 Slot) const
{
	for (int32 i = 0; i < GetPartCount(); i++)
	{
		if ((PartState[i] == 1) != PlacementClosed[Slot][i])
		{
			return -1;
		}
	}
	return 1;
}

// FUN_14010BB60
bool AFlatDoor::ApplyKeyCode(const FString& Code)
{
	if (keyCodes.Find(Code) < 0)
	{
		return false;
	}
	if (AppliedKeys.Find(Code) >= 0)
	{
		return false;
	}
	AppliedKeys.Add(Code);
	OnKeyApplied(Code);
	if (ASosed* Neighbor = ASosed::FindSosed())
	{
		Neighbor->OnGameAction(FString(TEXT("apply_")) + Code);
	}
	return true;
}

// FUN_140120270
bool AFlatDoor::IsLocked() const
{
	bool bAllApplied = true;
	for (int32 i = 0; i < keyCodes.Num(); i++)
	{
		if (AppliedKeys.Find(keyCodes[i]) < 0)
		{
			bAllApplied = false;
			break;
		}
	}
	return !(linkLockChair == nullptr && bAllApplied && !bFrozen);
}

// FUN_140119B20
FVector AFlatDoor::GetOpenDirection() const
{
	float OpenYaw;
	if (!doorPart1.bMirror)
	{
		OpenYaw = doorPart1.bLeftSided ? -doorPart1.openAngle : doorPart1.openAngle;
	}
	else
	{
		OpenYaw = doorPart1.bLeftSided ? doorPart1.openAngle + 180.f : 180.f - doorPart1.openAngle;
	}
	const float ClosedYaw = doorPart1.bMirror ? 180.f : 0.f;
	float Delta = FMath::Fmod(OpenYaw - ClosedYaw + 180.f, 360.f);
	if (Delta < 0.f)
	{
		Delta += 360.f;
	}
	const float Sign = (Delta - 180.f) / FMath::Abs(Delta - 180.f);
	FRotator Rotation = GetActorRotation();
	Rotation.Yaw = ClosedYaw + 90.f + Rotation.Yaw;
	FVector Dir = Rotation.Vector();
	const float SizeSquared = Dir.SizeSquared();
	if (SizeSquared != 1.f)
	{
		Dir = SizeSquared < 1e-8f ? FVector::ZeroVector : Dir * FMath::InvSqrt(SizeSquared);
	}
	return Dir * Sign;
}

// FUN_140111E00
bool AFlatDoor::IsPointInFront(const FVector& Point) const
{
	FVector ToPoint = Point - GetActorLocation();
	const float SizeSquared = ToPoint.SizeSquared();
	if (SizeSquared != 1.f)
	{
		ToPoint = SizeSquared < 1e-8f ? FVector::ZeroVector : ToPoint * FMath::InvSqrt(SizeSquared);
	}
	return 0.f < FVector::DotProduct(ToPoint, GetOpenDirection());
}

// ============================================================================================ AFlatHiDoor

// 0xFBE20
AFlatHiDoor::AFlatHiDoor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	cover1.staticMeshComponent = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, TEXT("StaticMeshCover1Component"));
	cover1.staticMeshComponent->AttachTo(doorPart1.staticMeshComponent);
	cover1.staticMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	cover2.staticMeshComponent = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, TEXT("StaticMeshCover2Component"));
	cover2.staticMeshComponent->AttachTo(doorPart1.staticMeshComponent);
	cover2.staticMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	bShowWinScreen = false;                                        // not in the original
	winWidgetClass = nullptr;
	WinWidget = nullptr;
}

// Not in the original (bShowWinScreen): the win screen, once
void AFlatHiDoor::OnOpenedByPlayer(int32 Index)
{
	if (!bShowWinScreen || WinWidget)
	{
		return;
	}
	UClass* WidgetClass = winWidgetClass ? *winWidgetClass : LoadClass<UUserWidget>(nullptr, TEXT("/Game/bpWinWidget.bpWinWidget_C"), nullptr, LOAD_None, nullptr);
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (!WidgetClass || !Controller)
	{
		return;
	}
	WinWidget = CreateWidget<UUserWidget>(Controller, WidgetClass);
	if (WinWidget)
	{
		WinWidget->AddToViewport();
	}
}

// 0x123580: removing a cover is a Danger noise (the original passes no sound)
void AFlatHiDoor::OnKeyApplied(const FString& Code)
{
	const FVector Location = GetActorLocation();
	HN::MakeNoiseAtLocation(GetWorld(), nullptr, ESoundCategory::FSC_Danger, false, Location, Location);
	UpdateCovers();
}

// FUN_140147B30
void AFlatHiDoor::UpdateCovers()
{
	if (AppliedKeys.Find(cover1.keyCode) > -1)
	{
		cover1.staticMeshComponent->SetVisibility(false, false);
	}
	if (AppliedKeys.Find(cover2.keyCode) > -1)
	{
		cover2.staticMeshComponent->SetVisibility(false, false);
	}
}

// ============================================================================================ AFlatPlayerDoor

// 0xFC750
AFlatPlayerDoor::AFlatPlayerDoor(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

// ============================================================================================ AFlatFlashlight

// 0xFBD60
AFlatFlashlight::AFlatFlashlight(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SpotlightComponent = ObjectInitializer.CreateDefaultSubobject<USpotLightComponent>(this, TEXT("SpotlightComponent"));
	SpotlightComponent->AttachTo(RootComponent);
	SpotlightComponent->SetVisibility(false);
	FlatComponent->objectType = EFlatObjectType::FOT_Small;
	Human = nullptr;
	CachedMode = EFlatObjectMode::FOM_Free;
}

// FUN_14010CDA0
void AFlatFlashlight::BeginPlay()
{
	AFlatObject::BeginPlay();
	bActive = false;
	bOnlyInHand = false;
	Human = nullptr;
}

// FUN_140133CE0
void AFlatFlashlight::Tick(float DeltaSeconds)
{
	AFlatObject::Tick(DeltaSeconds);
	if (!Human)
	{
		Human = HN::FindHuman();
	}
}

// 0x123840
void AFlatFlashlight::OnModeChanged(EFlatObjectMode::Type NewMode)
{
	if (bOnlyInHand && !(NewMode == EFlatObjectMode::FOM_HandleHuman && bActive))
	{
		bActive = false;
	}
	OnActiveChanged(bActive);
	CachedMode = NewMode;
	UpdateLight();
}

// 0x1262B0
void AFlatFlashlight::OnActiveChanged(bool bNewActive)
{
	UpdateLight();
}

// FUN_1401478D0: in the player's hand or inventory the player's own flashlight shines; on the floor the object's
// spotlight does. The mesh casts no shadow while the player's light is used.
void AFlatFlashlight::UpdateLight()
{
	if (!bActive)
	{
		if (Human && Human->FlashlightComponent->bVisible)
		{
			Human->FlashlightComponent->SetVisibility(false);
		}
		if (SpotlightComponent->bVisible)
		{
			SpotlightComponent->SetVisibility(false);
		}
	}
	else if (CachedMode == EFlatObjectMode::FOM_HandleHuman || CachedMode == EFlatObjectMode::FOM_Inventory)
	{
		if (Human && !Human->FlashlightComponent->bVisible)
		{
			Human->FlashlightComponent->SetVisibility(true);
		}
		if (SpotlightComponent->bVisible)
		{
			SpotlightComponent->SetVisibility(false);
		}
		StaticMeshComponent->SetCastShadow(false);
		return;
	}
	else
	{
		if (Human && Human->FlashlightComponent->bVisible)
		{
			Human->FlashlightComponent->SetVisibility(false);
		}
		if (!SpotlightComponent->bVisible)
		{
			SpotlightComponent->SetVisibility(true);
		}
	}
	StaticMeshComponent->SetCastShadow(true);
}

// ============================================================================================ AFlatJingle

// 0xFBFB0
AFlatJingle::AFlatJingle(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FlatComponent->objectType = EFlatObjectType::FOT_Special;
	DingSound = nullptr;
}

// FUN_140127E30 (shared with AFlatSwitcher)
void AFlatJingle::SetupSpecialCollision()
{
	UPrimitiveComponent* Prim = GetRootPrimitive();
	Prim->SetMobility(EComponentMobility::Movable);
	Prim->SetCollisionObjectType(ECC_WorldDynamic);
	Prim->SetSimulatePhysics(false);
	FlatComponent->SetAffectsPath(false);
	Prim->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_Action, ECR_Block);
}

// FUN_140116950
void AFlatJingle::Ring()
{
	if (ASosed* Neighbor = ASosed::FindSosed())
	{
		Neighbor->OnGameAction(TEXT("Jingle"));
	}
	const FVector Point = GetActionPointLocation(GetNearestActionPoint(GetActorLocation()));
	HN::MakeNoiseAtLocation(GetWorld(), DingSound, ESoundCategory::FSC_Loud, false, Point, Point);
}

// ============================================================================================ AFlatKey

// 0xFBFE0
AFlatKey::AFlatKey(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	keyCode = TEXT("key_code");
	actionTime = 0.f;
	FlatComponent->objectType = EFlatObjectType::FOT_Small;
}

// ============================================================================================ AFlatMantrap

// 0xFC0D0
AFlatMantrap::AFlatMantrap(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Human = nullptr;
	Sosed = nullptr;
	FlatComponent->objectType = EFlatObjectType::FOT_Special;
	deactivatedStaticMesh = nullptr;
	tmpActivatedStaticMesh = nullptr;
	attackSound = nullptr;
	State = 0;
	SetByPlayer = 0;
	PlacementArmed[0] = PlacementArmed[1] = false;
	PlacementSetByPlayer[0] = PlacementSetByPlayer[1] = 0;
	TrapComponent = ObjectInitializer.CreateDefaultSubobject<UTrapComponent>(this, TEXT("TrapComponent"));
}

// 0x10CE00
void AFlatMantrap::BeginPlay()
{
	SetByPlayer = 0;
	State = 0;
	tmpActivatedStaticMesh = StaticMeshComponent->StaticMesh;
	StaticMeshComponent->SetStaticMesh(tmpActivatedStaticMesh);
	AFlatObject::BeginPlay();
}

// FUN_140111A60: the character's capsule overlaps the trap vertically and stands within 50 units
bool AFlatMantrap::IsCharacterInside(ACharacter* Character) const
{
	const UCapsuleComponent* Capsule = Character->GetCapsuleComponent();
	const float Top = Character->GetActorLocation().Z + Capsule->GetScaledCapsuleHalfHeight();
	const float Bottom = Character->GetActorLocation().Z - Capsule->GetScaledCapsuleHalfHeight();
	const FBoxSphereBounds& Bounds = GetRootPrimitive()->Bounds;
	if (Top <= Bounds.Origin.Z - Bounds.BoxExtent.Z)
	{
		return false;
	}
	if (Bottom < Bounds.BoxExtent.Z + Bounds.Origin.Z)
	{
		return HN::Dist2D(Character->GetActorLocation(), GetActorLocation()) < 50.f;
	}
	return false;
}

// 0x133D20: catches the player always, the Neighbor only in traps the player set
void AFlatMantrap::Tick(float DeltaSeconds)
{
	AFlatObject::Tick(DeltaSeconds);
	if (State != 0)
	{
		return;
	}
	if (!Sosed)
	{
		Sosed = ASosed::FindSosed();
	}
	if (!Human)
	{
		Human = HN::FindHuman();
	}
	if (Human && IsCharacterInside(Human))
	{
		Human->OnMantrap(this);
		Snap(false);
		return;
	}
	if (SetByPlayer == 1 && Sosed && IsCharacterInside(Sosed))
	{
		Sosed->OnMantrap(this);
		Snap(true);
	}
}

// FUN_14010C2F0
void AFlatMantrap::Snap(bool bBySosed)
{
	StaticMeshComponent->SetStaticMesh(deactivatedStaticMesh);
	State = 2;
	const FVector Location = GetActorLocation();
	HN::MakeNoiseAtLocation(GetWorld(), attackSound, ESoundCategory::FSC_Danger, bBySosed, Location, Location);
	if (bBySosed)
	{
		return;
	}
	Cast<UTrapComponent>(GetComponentByClass(UTrapComponent::StaticClass()))->TriggerCount++;
}

// 0x127C30
void AFlatMantrap::SetupSpecialCollision()
{
	FlatComponent->SetAffectsPath(false);
	UPrimitiveComponent* Prim = GetRootPrimitive();
	Prim->SetSimulatePhysics(true);
	Prim->SetMobility(EComponentMobility::Movable);
	Prim->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_Action, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

// 0x125260: a small or medium object thrown on it sets it off
void AFlatMantrap::OnHitFlatObject(AFlatObject* Other, const FVector& NormalImpulse, const FHitResult& Hit)
{
	if (State != 0)
	{
		return;
	}
	UPrimitiveComponent* OtherPrim = Cast<UPrimitiveComponent>(Other->GetComponentByClass(UPrimitiveComponent::StaticClass()));
	if (OtherPrim->GetPhysicsLinearVelocity().Size() > 50.f && Other->FlatComponent->objectType < EFlatObjectType::FOT_Large)
	{
		Snap(false);
		State = 1;
		StaticMeshComponent->SetStaticMesh(deactivatedStaticMesh);
	}
}

// 0x1273B0
void AFlatMantrap::StoreSpecificPlacement(int32 Slot)
{
	for (int32 i = Slot; i < 2; i++)
	{
		PlacementArmed[i] = State == 0;
		PlacementSetByPlayer[i] = SetByPlayer;
	}
}

// 0x127810
void AFlatMantrap::RestoreSpecificPlacement(int32 Slot, bool bInstant)
{
	UStaticMesh* Mesh;
	if (!PlacementArmed[Slot])
	{
		Mesh = deactivatedStaticMesh;
		State = 1;
	}
	else
	{
		Mesh = tmpActivatedStaticMesh;
		State = 0;
		SetByPlayer = PlacementSetByPlayer[Slot];
	}
	StaticMeshComponent->SetStaticMesh(Mesh);
}

// 0x124320 (a changed state counts as moved only while the owner of the trap is the same)
int8 AFlatMantrap::GetSpecificPlacementState(int32 Slot) const
{
	if (PlacementArmed[Slot] == (State == 0))
	{
		return 1;
	}
	return PlacementSetByPlayer[Slot] == SetByPlayer ? -1 : 1;
}

// ============================================================================================ AFlatMechanic

// 0xFC180
AFlatMechanic::AFlatMechanic(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	actionTime = 3.f;
	FlatComponent->objectType = EFlatObjectType::FOT_Special;
	deltaLocation = FVector::ZeroVector;
	deltaRotation = FRotator::ZeroRotator;
	State = 0;
	ClosedLocation = FVector::ZeroVector;
	ClosedRotation = FRotator::ZeroRotator;
	Alpha = 0.f;
	PlacementClosed[0] = PlacementClosed[1] = false;
}

// 0x10CE50
void AFlatMechanic::BeginPlay()
{
	AFlatObject::BeginPlay();
	ClosedLocation = GetActorLocation();
	ClosedRotation = GetActorRotation();
	State = 2;
	Alpha = 0.f;
	StorePlacement(0);
}

// 0x123430: switched on opens, switched off closes
void AFlatMechanic::OnSwitch(int32 InState)
{
	if (InState == 0)
	{
		if (State == 3 || State == 0)
		{
			State = 1;
		}
	}
	else if (InState == 1 && (State == 1 || State == 2))
	{
		State = 0;
	}
}

// FUN_140128830
void AFlatMechanic::SetOpened()
{
	SetActorLocation(ClosedLocation + deltaLocation);
	SetActorRotation(ClosedRotation + deltaRotation);
	State = 3;
	Alpha = 1.f;
	FlatComponent->MarkPathDirty();
}

// FUN_140113FC0
void AFlatMechanic::SetClosed()
{
	SetActorLocation(ClosedLocation);
	SetActorRotation(ClosedRotation);
	State = 2;
	Alpha = 0.f;
	FlatComponent->MarkPathDirty();
}

// 0x133DF0: moves over actionTime seconds; the rotation takes the short way
void AFlatMechanic::Tick(float DeltaSeconds)
{
	AFlatObject::Tick(DeltaSeconds);
	if (State == 0)
	{
		Alpha += DeltaSeconds / actionTime;
		if (Alpha >= 1.f)
		{
			SetOpened();
			return;
		}
	}
	else if (State == 1)
	{
		Alpha -= DeltaSeconds / actionTime;
		if (Alpha <= 0.f)
		{
			SetClosed();
			return;
		}
	}
	else
	{
		return;
	}
	SetActorLocation(((ClosedLocation + deltaLocation) - ClosedLocation) * Alpha + ClosedLocation);
	const FRotator Delta = ((ClosedRotation + deltaRotation) - ClosedRotation).GetNormalized();
	SetActorRotation(Delta * Alpha + ClosedRotation);
}

// 0x127D20
void AFlatMechanic::SetupSpecialCollision()
{
	UPrimitiveComponent* Prim = GetRootPrimitive();
	Prim->SetMobility(EComponentMobility::Movable);
	Prim->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Prim->SetSimulatePhysics(false);
	FlatComponent->SetAffectsPath(true);
	Prim->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_Action, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
}

// 0x127400
void AFlatMechanic::StoreSpecificPlacement(int32 Slot)
{
	for (int32 i = Slot; i < 2; i++)
	{
		PlacementClosed[i] = State == 2;
	}
}

// 0x127870
void AFlatMechanic::RestoreSpecificPlacement(int32 Slot, bool bInstant)
{
	if (PlacementClosed[Slot])
	{
		if (State == 3 || State == 0)
		{
			if (bInstant)
			{
				SetActorLocation(ClosedLocation);
				SetActorRotation(ClosedRotation);
				State = 2;
				Alpha = 0.f;
				FlatComponent->MarkPathDirty();
				return;
			}
			State = 1;
		}
		return;
	}
	if (State == 1 || State == 2)
	{
		if (bInstant)
		{
			SetActorLocation(ClosedLocation + deltaLocation);
			SetActorRotation(ClosedRotation + deltaRotation);
			State = 3;
			Alpha = 1.f;
			FlatComponent->MarkPathDirty();
			return;
		}
		State = 0;
	}
}

// 0x124360
int8 AFlatMechanic::GetSpecificPlacementState(int32 Slot) const
{
	return PlacementClosed[Slot] == (State == 2) ? 1 : -1;
}

// ============================================================================================ AFlatNumbers

// 0xFC1C0
AFlatNumbers::AFlatNumbers(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	static const TCHAR* Names[10] = { TEXT("Number1"), TEXT("Number2"), TEXT("Number3"), TEXT("Number4"), TEXT("Number5"),
		TEXT("Number6"), TEXT("Number7"), TEXT("Number8"), TEXT("Number9"), TEXT("Number10") };
	UStaticMeshComponent** Slots[10] = { &Number1, &Number2, &Number3, &Number4, &Number5, &Number6, &Number7, &Number8, &Number9, &Number10 };
	for (int32 i = 0; i < 10; i++)
	{
		*Slots[i] = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, Names[i]);
		(*Slots[i])->AttachTo(RootComponent);
		ButtonState[i] = 0;
		ButtonTimer[i] = 0.f;
	}
	LinkDoor = nullptr;
	LightMaterial = nullptr;
	TempDefaultMaterial = nullptr;
	CheckTimer = 0.f;
	bOpened = false;
}

// FUN_14011A510
UStaticMeshComponent* AFlatNumbers::GetNumber(int32 Index) const
{
	switch (Index)
	{
	case 0: return Number1;
	case 1: return Number2;
	case 2: return Number3;
	case 3: return Number4;
	case 4: return Number5;
	case 5: return Number6;
	case 6: return Number7;
	case 7: return Number8;
	case 8: return Number9;
	default: return Number10;
	}
}

// 0x10CF50
void AFlatNumbers::BeginPlay()
{
	AFlatObject::BeginPlay();
	for (int32 i = 0; i < 10; i++)
	{
		ButtonState[i] = 3;
	}
	TempDefaultMaterial = Number1->GetMaterial(0);
	CheckTimer = -1.f;
	bOpened = false;
}

// 0x123A30
void AFlatNumbers::OnObjectTypeSet()
{
	UPrimitiveComponent* Prim = GetRootPrimitive();
	Prim->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_Action, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	for (int32 i = 0; i < 10; i++)
	{
		GetNumber(i)->SetCollisionResponseToChannel(ECC_Action, ECR_Block);
	}
}

// 0x1341A0: a pressed button sinks 1 unit in 0.2 s and lights up; a 4-digit code is checked 0.2 s later
void AFlatNumbers::Tick(float DeltaSeconds)
{
	AFlatObject::Tick(DeltaSeconds);
	for (int32 i = 0; i < 10; i++)
	{
		if (ButtonState[i] == 0)
		{
			UStaticMeshComponent* Button = GetNumber(i);
			ButtonTimer[i] += DeltaSeconds;
			if (ButtonTimer[i] < 0.2f)
			{
				const FVector Offset = FMath::Lerp(FVector::ZeroVector, FVector(0.f, -1.f, 0.f), ButtonTimer[i] * 5.f);
				Button->SetRelativeLocationAndRotation(Offset, Button->RelativeRotation.Quaternion());
			}
			else
			{
				Button->SetRelativeLocationAndRotation(FVector(0.f, -1.f, 0.f), Button->RelativeRotation.Quaternion());
				Button->SetMaterial(0, LightMaterial);
				ButtonState[i] = 1;
				ButtonTimer[i] = 0.1f;
				if (i < 9)
				{
					Entered += FString::FromInt(i + 1);
				}
				else
				{
					Entered += TEXT("0");
				}
				if (Entered.Len() > 3)
				{
					CheckTimer = 0.2f;
				}
			}
		}
		if (ButtonState[i] == 2)
		{
			UStaticMeshComponent* Button = GetNumber(i);
			ButtonTimer[i] -= DeltaSeconds;
			if (ButtonTimer[i] > 0.f)
			{
				const FVector Offset = FMath::Lerp(FVector::ZeroVector, FVector(0.f, -1.f, 0.f), ButtonTimer[i] * 5.f);
				Button->SetRelativeLocationAndRotation(Offset, Button->RelativeRotation.Quaternion());
			}
			else
			{
				Button->SetRelativeLocationAndRotation(FVector::ZeroVector, Button->RelativeRotation.Quaternion());
				ButtonState[i] = 3;
			}
		}
	}
	if (CheckTimer > 0.f)
	{
		CheckTimer -= DeltaSeconds;
		if (CheckTimer <= 0.f)
		{
			CheckTimer = -1.f;
			CheckCode();
		}
	}
}

// FUN_14011A590
int32 AFlatNumbers::GetButtonIndex(UPrimitiveComponent* Component) const
{
	for (int32 i = 0; i < 10; i++)
	{
		if (Component == GetNumber(i))
		{
			return i;
		}
	}
	return -1;
}

// FUN_140113E10
void AFlatNumbers::PressButton(int32 Index)
{
	uint32 Up = 0;
	for (int32 i = 0; i < 10; i++)
	{
		if (ButtonState[i] == 3)
		{
			Up++;
		}
	}
	if (ButtonState[Index] == 3 && 6 < Up)
	{
		ButtonTimer[Index] = 0.f;
		ButtonState[Index] = 0;
	}
}

// FUN_14010ACE0: a wrong code releases the lit buttons
void AFlatNumbers::CheckCode()
{
	if (LinkDoor)
	{
		bOpened = LinkDoor->ApplyKeyCode(Entered);
	}
	Entered.Empty();
	if (!bOpened)
	{
		for (int32 i = 0; i < 10; i++)
		{
			if (ButtonState[i] == 1)
			{
				GetNumber(i)->SetMaterial(0, TempDefaultMaterial);
				ButtonState[i] = 2;
			}
		}
	}
}

// ============================================================================================ AFlatRadio

// 0xFC780
AFlatRadio::AFlatRadio(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AudioComponent = ObjectInitializer.CreateDefaultSubobject<UAudioComponent>(this, TEXT("AudioComponent"));
	AudioComponent->AttachTo(RootComponent);
	RadioSound = nullptr;
	NoiseTimer = 0.f;
}

// 0x10D430
void AFlatRadio::BeginPlay()
{
	AFlatObject::BeginPlay();
	bActive = false;
	bOnlyInHand = false;
	AudioComponent->SetSound(RadioSound);
}

// 0x1262C0
void AFlatRadio::OnActiveChanged(bool bNewActive)
{
	if (bNewActive)
	{
		AudioComponent->Play(0.f);
		NoiseTimer = 1.f;
		return;
	}
	AudioComponent->Stop();
}

// 0x134FF0: a radio left on is a Danger noise every second
void AFlatRadio::Tick(float DeltaSeconds)
{
	AFlatObject::Tick(DeltaSeconds);
	if (bActive && NoiseTimer > 0.f)
	{
		NoiseTimer -= DeltaSeconds;
		if (NoiseTimer <= 0.f)
		{
			HN::MakeNoise(this, nullptr, ESoundCategory::FSC_Danger, false, this);
			NoiseTimer = 1.f;
		}
	}
}

// ============================================================================================ AFlatSwitcher

// 0xFCAF0
AFlatSwitcher::AFlatSwitcher(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FlatComponent->objectType = EFlatObjectType::FOT_Special;
	bSwitchOn = false;
	PlacementOn[0] = PlacementOn[1] = false;
	SetSwitchOn(false);
}

// 0x10D490
void AFlatSwitcher::BeginPlay()
{
	AFlatObject::BeginPlay();
	SetSwitchOn(bSwitchOn);
	StorePlacement(0);
}

// 0x131100
void AFlatSwitcher::SetSwitchOn(bool switchOn)
{
	bSwitchOn = switchOn;
	for (int32 i = 0; i < linkEmbodys.Num(); i++)
	{
		if (linkEmbodys[i])
		{
			linkEmbodys[i]->OnSwitch(bSwitchOn ? 1 : 0);
		}
	}
}

// FUN_140127E30 (shared with AFlatJingle)
void AFlatSwitcher::SetupSpecialCollision()
{
	UPrimitiveComponent* Prim = GetRootPrimitive();
	Prim->SetMobility(EComponentMobility::Movable);
	Prim->SetCollisionObjectType(ECC_WorldDynamic);
	Prim->SetSimulatePhysics(false);
	FlatComponent->SetAffectsPath(false);
	Prim->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_Action, ECR_Block);
}

// 0x1274E0
void AFlatSwitcher::StoreSpecificPlacement(int32 Slot)
{
	for (int32 i = Slot; i < 2; i++)
	{
		PlacementOn[i] = bSwitchOn;
	}
}

// 0x1279A0
void AFlatSwitcher::RestoreSpecificPlacement(int32 Slot, bool bInstant)
{
	SetSwitchOn(PlacementOn[Slot]);
}

// 0x124410
int8 AFlatSwitcher::GetSpecificPlacementState(int32 Slot) const
{
	return PlacementOn[Slot] == bSwitchOn ? 1 : -1;
}

// ============================================================================================ AFlatTV

// 0xFCB40
AFlatTV::AFlatTV(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	materialOff = nullptr;
	materialOn = nullptr;
	bSwitchOn = false;
	Sound = nullptr;
	FlatComponent->objectType = EFlatObjectType::FOT_Medium;
	AudioComponent = ObjectInitializer.CreateDefaultSubobject<UAudioComponent>(this, TEXT("AudioComponent"));
	AudioComponent->AttachTo(RootComponent);
	PlacementOn[0] = PlacementOn[1] = false;
	NoiseTimer = 0.f;
	bNoAlert = false;
}

// FUN_140123F10
void AFlatTV::OnObjectTypeSet()
{
	GetRootPrimitive()->SetCollisionResponseToChannel(ECC_Action, ECR_Block);
}

// FUN_140131180
void AFlatTV::SetSwitchOn(bool bOn, bool bBySosed)
{
	bSwitchOn = bOn;
	bNoAlert = bBySosed;
	if (bOn)
	{
		StaticMeshComponent->SetMaterial(0, materialOn);
		AudioComponent->SetSound(Sound);
		AudioComponent->Play(0.f);
		NoiseTimer = 1.f;
		return;
	}
	StaticMeshComponent->SetMaterial(0, materialOff);
	AudioComponent->Stop();
}

// 0x135900: a TV left on is a Danger noise every second (silent for the Neighbor when he switched it on)
void AFlatTV::Tick(float DeltaSeconds)
{
	AFlatObject::Tick(DeltaSeconds);
	if (bSwitchOn && NoiseTimer > 0.f)
	{
		NoiseTimer -= DeltaSeconds;
		if (NoiseTimer <= 0.f)
		{
			HN::MakeNoise(this, nullptr, ESoundCategory::FSC_Danger, bNoAlert, this);
			NoiseTimer = 1.f;
		}
	}
}

// 0x127510
void AFlatTV::StoreSpecificPlacement(int32 Slot)
{
	for (int32 i = Slot; i < 2; i++)
	{
		PlacementOn[i] = bSwitchOn;
	}
}

// 0x1279B0
void AFlatTV::RestoreSpecificPlacement(int32 Slot, bool bInstant)
{
	SetSwitchOn(PlacementOn[Slot], true);
}

// 0x124440
int8 AFlatTV::GetSpecificPlacementState(int32 Slot) const
{
	return PlacementOn[Slot] == bSwitchOn ? 1 : -1;
}

// ============================================================================================ AFlatTomato

// 0xFCC10
AFlatTomato::AFlatTomato(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FlatComponent->objectType = EFlatObjectType::FOT_Small;
	collisionParticles = nullptr;
	TrashMesh = nullptr;
	TmpFreshMesh = nullptr;
	bTrash = false;
}

// 0x10D4C0
void AFlatTomato::BeginPlay()
{
	AFlatObject::BeginPlay();
	bTrash = false;
	TmpFreshMesh = StaticMeshComponent->StaticMesh;
}

// 0x123900: only a flying tomato hits pawns
void AFlatTomato::OnModeChanged(EFlatObjectMode::Type NewMode)
{
	GetRootPrimitive()->SetCollisionResponseToChannel(ECC_Pawn, NewMode == EFlatObjectMode::FOM_Projectile ? ECR_Block : ECR_Ignore);
}

// 0x123F70
void AFlatTomato::OnObjectTypeSet()
{
	GetRootPrimitive()->SetCollisionResponseToChannel(ECC_Pawn, mode == EFlatObjectMode::FOM_Projectile ? ECR_Block : ECR_Ignore);
}

// 0x125360
void AFlatTomato::OnHitActor(AActor* Other, const FVector& NormalImpulse, const FHitResult& Hit)
{
	if (GetRootPrimitive()->GetPhysicsLinearVelocity().Size() >= 100.f)
	{
		UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), collisionParticles, FVector(Hit.ImpactPoint), FRotator::ZeroRotator, true);
		SetMode(EFlatObjectMode::FOM_Delete);
	}
}

// 0x125C60: splashes the player's view
void AFlatTomato::OnHitHuman(AHuman* InHuman, const FVector& NormalImpulse, const FHitResult& Hit)
{
	if (GetRootPrimitive()->GetPhysicsLinearVelocity().Size() >= 100.f)
	{
		InHuman->ScreenFxParams[0] = 1.f;
		InHuman->ScreenFxParams[1] = 0.7f;
		InHuman->bScreenFxSettled = false;
		InHuman->ScreenFxState = 1;
		InHuman->ScreenFxTime = 3.f;
		InHuman->ScreenFxParams[3] = 0.25f;
		InHuman->ScreenFxParams[2] = 0.7f;
		SetMode(EFlatObjectMode::FOM_Delete);
	}
}

// 0x125480: on furniture or a window it splats and stays as trash (with a use point for cleaning it, on the floor
// below); against anything else it bursts
void AFlatTomato::OnHitFlatObject(AFlatObject* Other, const FVector& NormalImpulse, const FHitResult& Hit)
{
	if (GetPeakVelocity().Size() < 400.f || bTrash)
	{
		return;
	}
	if (Other->FlatComponent->objectType == EFlatObjectType::FOT_StaticBig || Other->IsA(AFlatWindow::StaticClass()))
	{
		FVector Dir(Hit.ImpactNormal.X, Hit.ImpactNormal.Y, 0.f);
		const float SizeSquared = Dir.X * Dir.X + Dir.Y * Dir.Y;
		if (SizeSquared > 1e-8f)
		{
			Dir *= FMath::InvSqrt(SizeSquared);
		}
		const FVector Location = GetActorLocation();
		const FVector Start = Location + Dir * 100.f;
		const FVector End(Start.X, Start.Y, Start.Z - 1000.f);
		FHitResult Floor;
		if (GetWorld()->LineTraceSingleByChannel(Floor, Start, End, ECC_FlatStatic, FCollisionQueryParams()))
		{
			const FVector Relative = Floor.Location - GetActorLocation();
			const FQuat Inverse = FRotator(0.f, GetActorRotation().Yaw, 0.f).Quaternion().Inverse();
			FlatComponent->actionPoints.SetNum(1);
			FlatComponent->actionPoints[0].location = Inverse.RotateVector(Relative);
			FlatComponent->actionPoints[0].rotation = (-Dir).Rotation().Yaw;
		}
		if (!bTrash)
		{
			bTrash = true;
			StaticMeshComponent->SetStaticMesh(TrashMesh);
		}
		SetMode(EFlatObjectMode::FOM_Fixed);
		return;
	}
	UGameplayStatics::SpawnEmitterAtLocation(GetWorld(), collisionParticles, FVector(Hit.ImpactPoint), FRotator::ZeroRotator, true);
	SetMode(EFlatObjectMode::FOM_Delete);
}

// 0x1279D0
void AFlatTomato::RestoreSpecificPlacement(int32 Slot, bool bInstant)
{
	if (bTrash)
	{
		bTrash = false;
		StaticMeshComponent->SetStaticMesh(TmpFreshMesh);
	}
}

// ============================================================================================ AFlatTrapBucket

// 0xFCC40
AFlatTrapBucket::AFlatTrapBucket(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FlatComponent->objectType = EFlatObjectType::FOT_Medium;
	TrapComponent = ObjectInitializer.CreateDefaultSubobject<UTrapComponent>(this, TEXT("TrapComponent"));
	linkDoor = nullptr;
	linkDoorPartIndex = 0;
	PlacementDoor[0] = PlacementDoor[1] = nullptr;
	PlacementPart[0] = PlacementPart[1] = 0;
}

// 0x116890
void AFlatTrapBucket::RemoveObject()
{
	bRemoved = true;
	if (FlatComponent->PathManager && FlatComponent->GetWorld())
	{
		FlatComponent->PathManager->UpdateCells(FlatComponent->Cells);
	}
	Destroy();
	if (linkDoor && !linkDoor->IsPendingKill() && linkDoor->IsValidLowLevel())
	{
		if (linkDoorPartIndex == 0)
		{
			linkDoor->linkDoorBucket1 = nullptr;
		}
		else
		{
			linkDoor->linkDoorBucket2 = nullptr;
		}
	}
}

// FUN_14010B180: upside down on top of the door, 20 units to the side the wing opens to
void AFlatTrapBucket::AttachToDoor(AFlatDoor* Door, int32 Part)
{
	if (linkDoor)
	{
		if (linkDoorPartIndex == 0)
		{
			linkDoor->linkDoorBucket1 = nullptr;
		}
		else
		{
			linkDoor->linkDoorBucket2 = nullptr;
		}
	}
	linkDoor = Door;
	linkDoorPartIndex = Part;
	if (Door)
	{
		if (Part == 0)
		{
			Door->linkDoorBucket1 = this;
		}
		else
		{
			Door->linkDoorBucket2 = this;
		}
	}
	Door->SetPartClosed(Part);
	FVector Location = Door->GetActorLocation() + Door->GetActorRotation().RotateVector(Door->doorHandlePoint);
	const FBoxSphereBounds& Bounds = Cast<UPrimitiveComponent>(Door->GetComponentByClass(UPrimitiveComponent::StaticClass()))->Bounds;
	Location.Z = Bounds.BoxExtent.Z + Bounds.Origin.Z;
	Location += Door->GetOpenDirection() * 20.f;
	SetActorLocation(Location);
	SetActorRotation(FRotator(0.f, 0.f, 180.f));
	SetMode(EFlatObjectMode::FOM_Fixed);
}

// FUN_14010C550
void AFlatTrapBucket::FallOn(AHuman* InHuman)
{
	const int32 Part = linkDoorPartIndex;
	if (linkDoor)
	{
		if (Part == 0)
		{
			linkDoor->linkDoorBucket1 = nullptr;
		}
		else
		{
			linkDoor->linkDoorBucket2 = nullptr;
		}
	}
	linkDoorPartIndex = Part;
	linkDoor = nullptr;
	SetMode(EFlatObjectMode::FOM_Free);
	if (!InHuman)
	{
		return;
	}
	InHuman->bScreenFxSettled = false;
	InHuman->ScreenFxState = 0;
	InHuman->ScreenFxTime = 3.f;
	InHuman->ScreenFxParams[3] = 0.25f;
	InHuman->ScreenFxParams[0] = 1.f;
	InHuman->ScreenFxParams[1] = 1.f;
	InHuman->ScreenFxParams[2] = 1.f;
	Cast<UTrapComponent>(GetComponentByClass(UTrapComponent::StaticClass()))->TriggerCount++;
}

// 0x127540
void AFlatTrapBucket::StoreSpecificPlacement(int32 Slot)
{
	for (int32 i = Slot; i < 2; i++)
	{
		PlacementDoor[i] = linkDoor;
		PlacementPart[i] = linkDoorPartIndex;
	}
}

// 0x127A00
void AFlatTrapBucket::RestoreSpecificPlacement(int32 Slot, bool bInstant)
{
	AFlatDoor* StoredDoor = PlacementDoor[Slot];
	if (!StoredDoor)
	{
		if (linkDoor)
		{
			if (linkDoorPartIndex == 0)
			{
				linkDoor->linkDoorBucket1 = nullptr;
			}
			else
			{
				linkDoor->linkDoorBucket2 = nullptr;
			}
			linkDoor = nullptr;
		}
		return;
	}
	if (linkDoor == StoredDoor)
	{
		return;
	}
	if (linkDoor)
	{
		if (linkDoorPartIndex == 0)
		{
			linkDoor->linkDoorBucket1 = nullptr;
		}
		else
		{
			linkDoor->linkDoorBucket2 = nullptr;
		}
	}
	linkDoor = StoredDoor;
	linkDoorPartIndex = PlacementPart[Slot];
	if (linkDoorPartIndex == 0)
	{
		StoredDoor->linkDoorBucket1 = this;
	}
	else
	{
		StoredDoor->linkDoorBucket2 = this;
	}
}

// 0x124470
int8 AFlatTrapBucket::GetSpecificPlacementState(int32 Slot) const
{
	return PlacementDoor[Slot] == linkDoor && PlacementPart[Slot] == linkDoorPartIndex ? 1 : -1;
}

// ============================================================================================ AFlatUltraviolet

// 0xFCD80
AFlatUltraviolet::AFlatUltraviolet(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PointLightComponent = ObjectInitializer.CreateDefaultSubobject<UPointLightComponent>(this, TEXT("PointLightComponent"));
	PointLightComponent->AttachTo(RootComponent);
	PointLightComponent->SetVisibility(false);
	FlatComponent->objectType = EFlatObjectType::FOT_Small;
	Human = nullptr;
	CachedMode = EFlatObjectMode::FOM_Free;
}

// FUN_14010CDA0
void AFlatUltraviolet::BeginPlay()
{
	AFlatObject::BeginPlay();
	bActive = false;
	bOnlyInHand = false;
	Human = nullptr;
}

// FUN_140133CE0
void AFlatUltraviolet::Tick(float DeltaSeconds)
{
	AFlatObject::Tick(DeltaSeconds);
	if (!Human)
	{
		Human = HN::FindHuman();
	}
}

// 0x1239C0
void AFlatUltraviolet::OnModeChanged(EFlatObjectMode::Type NewMode)
{
	if (bOnlyInHand && !(NewMode == EFlatObjectMode::FOM_HandleHuman && bActive))
	{
		bActive = false;
	}
	OnActiveChanged(bActive);
	CachedMode = NewMode;
	UpdateLight();
}

// 0x126300
void AFlatUltraviolet::OnActiveChanged(bool bNewActive)
{
	UpdateLight();
}

// FUN_140147A00 (same as the flashlight, with the player's ultraviolet light)
void AFlatUltraviolet::UpdateLight()
{
	if (!bActive)
	{
		if (Human && Human->UltravioletComponent->bVisible)
		{
			Human->UltravioletComponent->SetVisibility(false);
		}
		if (PointLightComponent->bVisible)
		{
			PointLightComponent->SetVisibility(false);
		}
	}
	else if (CachedMode == EFlatObjectMode::FOM_HandleHuman || CachedMode == EFlatObjectMode::FOM_Inventory)
	{
		if (Human && !Human->UltravioletComponent->bVisible)
		{
			Human->UltravioletComponent->SetVisibility(true);
		}
		if (PointLightComponent->bVisible)
		{
			PointLightComponent->SetVisibility(false);
		}
		StaticMeshComponent->SetCastShadow(false);
		return;
	}
	else
	{
		if (Human && Human->UltravioletComponent->bVisible)
		{
			Human->UltravioletComponent->SetVisibility(false);
		}
		if (!PointLightComponent->bVisible)
		{
			PointLightComponent->SetVisibility(true);
		}
	}
	StaticMeshComponent->SetCastShadow(true);
}

// ============================================================================================ AFlatWindow

// 0xFCE40
AFlatWindow::AFlatWindow(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FlatComponent->objectType = EFlatObjectType::FOT_Special;
	crashSound = nullptr;
	windowCenterPoint = FVector::ZeroVector;
	windowDebrisClass = nullptr;
	boardedMeshComponent = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, TEXT("BoardedMeshComponent"));
	boardedMeshComponent->AttachTo(StaticMeshComponent);
	boardedMeshComponent->SetVisibility(false);
	boardedMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	glassMeshComponent = ObjectInitializer.CreateDefaultSubobject<UStaticMeshComponent>(this, TEXT("GlassMeshComponent"));
	glassMeshComponent->AttachTo(StaticMeshComponent);
	glassMeshComponent->GetBodyInstance(NAME_None, true)->bNotifyRigidBodyCollision = true;
	RepairCounter = 0;
	bBoarded = false;
	bCrashed = false;
	bSilentCrash = false;
	PlacementCrashed[0] = PlacementCrashed[1] = false;
	PlacementBoarded[0] = PlacementBoarded[1] = false;
}

// 0x10D4F0
void AFlatWindow::BeginPlay()
{
	AFlatObject::BeginPlay();
	bSilentCrash = false;
}

// 0x124030
void AFlatWindow::OnObjectTypeSet()
{
	FlatComponent->SetAffectsPath(true);
	UPrimitiveComponent* Prim = GetRootPrimitive();
	Prim->SetSimulatePhysics(false);
	Prim->SetMobility(EComponentMobility::Static);
	Prim->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
	glassMeshComponent->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Block);
	glassMeshComponent->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
	glassMeshComponent->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
	glassMeshComponent->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Ignore);
	glassMeshComponent->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
	glassMeshComponent->SetCollisionResponseToChannel(ECC_Pawn, Prim->GetCollisionResponseToChannel(ECC_Pawn));
	boardedMeshComponent->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Block);
	boardedMeshComponent->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
	boardedMeshComponent->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
	boardedMeshComponent->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Block);
	boardedMeshComponent->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
	boardedMeshComponent->SetCollisionResponseToChannel(ECC_Pawn, Prim->GetCollisionResponseToChannel(ECC_Pawn));
}

// 0x125D80: an object that breaks glass crashes the window (Danger noise unless bSilentCrash) and spawns the shards
void AFlatWindow::OnHitFlatObject(AFlatObject* Other, const FVector& NormalImpulse, const FHitResult& Hit)
{
	if (bCrashed || !Other->crashGlass)
	{
		return;
	}
	bCrashed = true;
	glassMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	glassMeshComponent->SetVisibility(false);
	FlatComponent->MarkPathDirty();
	if (crashSound)
	{
		const FVector Location = GetActorLocation();
		HN::MakeNoiseAtLocation(GetWorld(), crashSound, ESoundCategory::FSC_Danger, bSilentCrash, Location, Location);
	}
	RepairCounter = 0;
	bSilentCrash = false;
	const FVector GlassLocation = glassMeshComponent->GetComponentLocation();
	const FRotator GlassRotation = glassMeshComponent->GetComponentRotation();
	FActorSpawnParameters Params;
	AWindowDebris* Debris = windowDebrisClass
		? Cast<AWindowDebris>(GetWorld()->SpawnActor(windowDebrisClass, &GlassLocation, &GlassRotation, Params)) : nullptr;
	if (!Debris)
	{
		return;
	}
	FVector DebrisOrigin, DebrisExtent;
	Debris->GetActorBounds(true, DebrisOrigin, DebrisExtent);
	UPrimitiveComponent* OtherPrim = Other->GetRootPrimitive();
	const float Speed = OtherPrim->GetBodyInstance(NAME_None, true)->GetUnrealWorldVelocity().Size();
	const float Mass = OtherPrim->GetBodyInstance(NAME_None, true)->GetBodyMass();
	Debris->GetDestructibleComponent()->ApplyDamage(100000.f, DebrisOrigin, NormalImpulse, Mass * Speed);
}

// FUN_1401145A0
void AFlatWindow::Crash(const FVector& ImpulseDirection)
{
	if (bCrashed)
	{
		return;
	}
	bCrashed = true;
	glassMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	glassMeshComponent->SetVisibility(false);
	FlatComponent->MarkPathDirty();
	if (crashSound)
	{
		const FVector Location = GetActorLocation();
		HN::MakeNoiseAtLocation(GetWorld(), crashSound, ESoundCategory::FSC_Danger, bSilentCrash, Location, Location);
	}
	RepairCounter = 0;
	bSilentCrash = false;
	const FVector GlassLocation = glassMeshComponent->GetComponentLocation();
	const FRotator GlassRotation = glassMeshComponent->GetComponentRotation();
	FActorSpawnParameters Params;
	AWindowDebris* Debris = windowDebrisClass
		? Cast<AWindowDebris>(GetWorld()->SpawnActor(windowDebrisClass, &GlassLocation, &GlassRotation, Params)) : nullptr;
	if (!Debris)
	{
		return;
	}
	FVector DebrisOrigin, DebrisExtent;
	Debris->GetActorBounds(true, DebrisOrigin, DebrisExtent);
	Debris->GetDestructibleComponent()->ApplyDamage(100000.f, DebrisOrigin, ImpulseDirection, 10000.f);
}

// FUN_14012FB20
void AFlatWindow::SetBoarded(bool bBoard)
{
	bBoarded = bBoard;
	if (!bBoard)
	{
		boardedMeshComponent->SetVisibility(false);
		boardedMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	else
	{
		boardedMeshComponent->SetVisibility(true);
		boardedMeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	}
	FlatComponent->MarkPathDirty();
}

// FUN_14012FB90
void AFlatWindow::SetCrashed(bool bCrash)
{
	bCrashed = bCrash;
	glassMeshComponent->SetCollisionEnabled(bCrash ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
	glassMeshComponent->SetVisibility(!bCrash);
	FlatComponent->MarkPathDirty();
}

// 0x1275A0
void AFlatWindow::StoreSpecificPlacement(int32 Slot)
{
	for (int32 i = Slot; i < 2; i++)
	{
		PlacementCrashed[i] = bCrashed;
		PlacementBoarded[i] = bBoarded;
	}
}

// 0x127B10
void AFlatWindow::RestoreSpecificPlacement(int32 Slot, bool bInstant)
{
	SetBoarded(PlacementBoarded[Slot]);
	SetCrashed(PlacementCrashed[Slot]);
}

// 0x1244A0
int8 AFlatWindow::GetSpecificPlacementState(int32 Slot) const
{
	if (PlacementCrashed[Slot] != bCrashed)
	{
		return -1;
	}
	return PlacementBoarded[Slot] != bBoarded ? -1 : 1;
}

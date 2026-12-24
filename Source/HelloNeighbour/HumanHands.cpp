// The player's hands and inventory - port of the decompiled code (RVAs of HelloNeighbour-Win64-Shipping.exe)

#include "HelloNeighbour.h"
#include "FlatComponents.h"
#include "FlatObject.h"
#include "Characters.h"
#include "GameActors.h"

// ============================================================================================ UInventoryComponent

// FUN_140119AB0: at most three objects are stored (the fourth is in the hand)
int32 UInventoryComponent::GetFreeSlot() const
{
	int32 Count = 0;
	for (int32 i = 0; i < Items.Num(); i++)
	{
		if (Items[i])
		{
			Count++;
		}
	}
	if (Count < 3)
	{
		for (int32 i = 0; i < Items.Num(); i++)
		{
			if (!Items[i])
			{
				return i;
			}
		}
	}
	return -1;
}

// ============================================================================================ ULeftHandleComponent

// FUN_14011ADC0
void ULeftHandleComponent::TakeObject(AFlatObject* InObject)
{
	DropObject(false, -1);
	Object = InObject;
	InObject->SetMode(EFlatObjectMode::FOM_HandleHuman);
	State = 1;
	BobPhase = 0.f;
	HN::FindEventMgr()->AddTakeEvent(Human->GetActorLocation());
}

// FUN_140116E20
void ULeftHandleComponent::DropObject(bool bToInventory, int32 Slot)
{
	if (!Object)
	{
		return;
	}
	HN::FindEventMgr()->AddDropEvent(Human->GetActorLocation());
	if (bToInventory)
	{
		// sinks out of view, then goes into the slot (TickComponent states 5 and 6)
		State = 5;
		HeightOffset = 5.f;
		Distance = 5.f;
		InventorySlot = Slot;
		return;
	}
	AFlatChair* Chair = Cast<AFlatChair>(Object);
	APlayerCameraManager* Camera = Human->HumanController->PlayerCameraManager;
	const FVector CameraLocation = Camera->GetCameraLocation();
	const FVector CameraDirection = Camera->GetCameraRotation().Vector();
	FHitResult Hit;
	if (Chair)
	{
		// a chair dropped on the side a closed door opens to is wedged under its handle
		const FVector End = CameraLocation + CameraDirection * Human->activeDistance;
		if (Human->TraceUse(Hit, CameraLocation, End, ECC_FlatDynamic))
		{
			AActor* HitActor = Hit.Actor.Get();
			if (HitActor && HitActor->IsA(AFlatDoor::StaticClass()))
			{
				AFlatDoor* Door = (AFlatDoor*)HitActor;
				if (Door->IsPointInFront(CameraLocation) && !Door->linkLockChair)
				{
					int32 Part = 0;
					while (Part < Door->GetPartCount() && Door->PartState[Part] == 1)
					{
						Part++;
					}
					if (Door->GetPartCount() <= Part)
					{
						Chair->LockDoor(Door);
						Object = nullptr;
						State = 0;
						return;
					}
				}
			}
		}
	}
	const FRotator Rotation = Object->GetActorRotation();
	Object->SetActorRotation(FRotator(0.f, Rotation.Yaw - Object->handleRotation.Yaw, 0.f));
	Object->GetRootPrimitive()->UpdateBounds();
	Object->SetMode(EFlatObjectMode::FOM_Free);
	Object->GetRootPrimitive()->SetPhysicsLinearVelocity(FVector::ZeroVector);
	FVector ViewLocation;
	FRotator ViewRotation;
	Human->GetController()->GetActorEyesViewPoint(ViewLocation, ViewRotation);
	if (180.f < ViewRotation.Pitch && ViewRotation.Pitch < 300.f)
	{
		ViewRotation.Pitch = 300.f;
	}
	FHitResult SurfaceHit;
	FVector BoundsOrigin;
	FVector BoundsExtent;
	Object->GetActorBounds(true, BoundsOrigin, BoundsExtent);
	const FVector BoundsOffset = BoundsOrigin - Object->GetTargetLocation(nullptr);
	FCollisionQueryParams Params;
	Params.AddIgnoredActor(Object);
	FVector Position;
	// put it on a floor or against a wall in reach (FlatDynamic first, then FlatStatic)
	for (int32 i = 0; i < 2; i++)
	{
		const FVector End = ViewLocation + ViewRotation.Vector() * Human->activeDistance;
		if (GetWorld()->LineTraceSingleByChannel(SurfaceHit, ViewLocation, End, i != 0 ? ECC_FlatStatic : ECC_FlatDynamic, Params))
		{
			const FVector Normal = SurfaceHit.ImpactNormal;
			const FVector Point = SurfaceHit.ImpactPoint;
			if (0.75f < Normal.Z)
			{
				Object->SetActorLocation(FVector(Point.X - BoundsOffset.X, Point.Y - BoundsOffset.Y, (Point.Z - BoundsOffset.Z) + BoundsExtent.Z));
				State = 0;
				Object = nullptr;
				return;
			}
			if (0.75f < FMath::Abs(Normal.Y))
			{
				Object->SetActorLocation(FVector(Point.X - BoundsOffset.X, (Point.Y - BoundsOffset.Y) + BoundsExtent.Y, Point.Z - BoundsOffset.Z));
				State = 0;
				Object = nullptr;
				return;
			}
			if (0.75f < FMath::Abs(Normal.X))
			{
				Object->SetActorLocation(FVector((Point.X - BoundsOffset.X) + BoundsExtent.X, Point.Y - BoundsOffset.Y, Point.Z - BoundsOffset.Z));
				State = 0;
				Object = nullptr;
				return;
			}
		}
	}
	// else it is swept along the view to the holding distance
	UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Object->GetComponentByClass(UPrimitiveComponent::StaticClass()));
	const FRotator ObjectRotation = Object->GetActorRotation();
	const FVector End = ViewLocation + ViewRotation.Vector() * Human->passiveDistance;
	const FCollisionShape Shape = Primitive->GetCollisionShape(0.f);
	if (GetWorld()->SweepSingleByChannel(SurfaceHit, ViewLocation, End, ObjectRotation.Quaternion(), ECC_FlatObject, Shape, Params))
	{
		Position = SurfaceHit.Location;
	}
	else
	{
		Position = ViewLocation + ViewRotation.Vector() * Human->passiveDistance;
	}
	Object->SetActorLocation(Position);
	State = 0;
	Object = nullptr;
}

// FUN_140145120: 1 flies to the view, 2 rises into the hand, 3 settles with a wave, 4 held (bobbing with the steps),
// 5 and 6 sink into the inventory
void ULeftHandleComponent::TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Human->bJumped)
	{
		BobPhase = FMath::Sqrt(Human->LastDelta.X * Human->LastDelta.X + Human->LastDelta.Y * Human->LastDelta.Y) * 0.017453292f + BobPhase;
	}
	if (State == 1)
	{
		UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Object->GetComponentByClass(UPrimitiveComponent::StaticClass()));
		const FBox Box = Primitive->Bounds.GetBox();
		const FVector BoxMin = Box.GetCenter() - Box.GetExtent();
		const FVector BoxMax = Box.GetCenter() + Box.GetExtent();
		const FVector Location = Object->GetActorLocation();
		const FVector RelativeMin = BoxMin - Location;
		const FVector RelativeMax = BoxMax - Object->GetActorLocation();
		FVector ViewLocation;
		FRotator ViewRotation;
		Human->GetController()->GetActorEyesViewPoint(ViewLocation, ViewRotation);
		const float Distance0 = Human->passiveDistance;
		const FVector Up = Human->GetController()->GetActorUpVector();
		const float Speed = DeltaTime * 2000.f;
		const FVector Target(
			(ViewLocation.X - Distance0 * Up.X * 0.64f) - (RelativeMax.X + RelativeMin.X) * 0.5f,
			(ViewLocation.Y - Distance0 * Up.Y * 0.64f) - (RelativeMax.Y + RelativeMin.Y) * 0.5f,
			(ViewLocation.Z - Distance0 * Up.Z * 0.64f) - (RelativeMax.Z + RelativeMin.Z) * 0.5f);
		const FVector ToTarget = Target - Object->GetActorLocation();
		if (ToTarget.Size() <= Speed)
		{
			Object->SetActorLocation(Target);
			HeightOffset = 0.f;
			State = 2;
			Distance = Human->passiveDistance * 0.32f;
			return;
		}
		Object->SetActorLocation(Object->GetActorLocation() + ToTarget.GetSafeNormal() * Speed);
		return;
	}
	if ((uint32)(State - 2) > 4)
	{
		return;
	}
	FVector ViewLocation;
	FRotator ViewRotation;
	Human->GetController()->GetActorEyesViewPoint(ViewLocation, ViewRotation);
	if (Object->FlatComponent->objectType != EFlatObjectType::FOT_Small)
	{
		// bigger objects follow the view less far up and down
		if (180.f < ViewRotation.Pitch)
		{
			if (ViewRotation.Pitch < 330.f)
			{
				ViewRotation.Pitch = 330.f - FMath::Pow(330.f - ViewRotation.Pitch, 0.85f);
			}
		}
		else if (30.f < ViewRotation.Pitch)
		{
			ViewRotation.Pitch = FMath::Pow(ViewRotation.Pitch - 30.f, 0.85f) + 30.f;
		}
	}
	Object->SetActorRotation((ViewRotation.Quaternion() * Object->handleRotation.Quaternion()).Rotator());
	UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Object->GetComponentByClass(UPrimitiveComponent::StaticClass()));
	const FBox Box = Primitive->Bounds.GetBox();
	const float Top = (Box.GetCenter().Z + Box.GetExtent().Z) - Object->GetActorLocation().Z;
	const float Height = FMath::Sin(BobPhase) * 2.f + (keepHeight - Top) + FMath::Sin(WavePhase) * WaveAmplitude + HeightOffset;
	const FVector Up = Human->GetController()->GetActorUpVector();
	const FVector Base = ViewLocation + ViewRotation.Vector() * Human->passiveDistance;
	const FVector Handle = ViewRotation.RotateVector(Object->handleLocation);
	const FVector Target = Base + Handle + Up * Height;
	if (State == 2)
	{
		if (Distance <= DeltaTime * 800.f)
		{
			Object->SetActorLocation(Target);
			WavePhase = 0.f;
			WaveAmplitude = 20.f;
			State = 3;
			return;
		}
		Distance = Distance - DeltaTime * 800.f;
		Object->SetActorLocation(Target - Human->GetController()->GetActorUpVector() * Distance);
		return;
	}
	if (State == 3)
	{
		WavePhase = DeltaTime * 18.849556f + WavePhase;
		if (WaveAmplitude <= DeltaTime * 80.f)
		{
			WavePhase = 0.f;
			WaveAmplitude = 0.f;
			State = 4;
		}
		else
		{
			WaveAmplitude = WaveAmplitude - DeltaTime * 80.f;
		}
		Object->SetActorLocation(Target);
		return;
	}
	if (State == 4)
	{
		Object->SetActorLocation(Target);
		return;
	}
	const float Speed = (State == 5 ? 200.f : 400.f) * DeltaTime;
	if (FMath::Abs(Distance) <= Speed)
	{
		Object->SetActorLocation(Target);
		if (State == 5)
		{
			Distance = Human->passiveDistance * -0.64f - HeightOffset;
			State = 6;
			HeightOffset = Human->passiveDistance * -0.64f;
			return;
		}
		Human->inventoryComponent->Items[InventorySlot] = Object;
		Object->SetMode(EFlatObjectMode::FOM_Inventory);
		Object = nullptr;
		State = 0;
		return;
	}
	Distance = Distance + (0.f <= Distance ? -Speed : Speed);
	Object->SetActorLocation(Target - Human->GetController()->GetActorUpVector() * Distance);
}

// ============================================================================================ URightHandleComponent

// FUN_140145E90: a dragged object follows the player; where it would collide with something blocking (a step higher
// than 3 units) it tries to slide along the movement axes, and if that fails the player is pulled back to it
void URightHandleComponent::TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Object)
	{
		return;
	}
	FVector BoundsOrigin;
	FVector BoundsExtent;
	Object->GetActorBounds(true, BoundsOrigin, BoundsExtent);
	FComponentQueryParams Params;
	Params.AddIgnoredActor(Object);
	Params.AddIgnoredActors(IgnoredActors);
	TArray<FVector> Offsets;
	Offsets.Add(FVector::ZeroVector);
	Offsets.Add(FVector(-Human->MoveDirection.X, -0.f, -0.f));
	Offsets.Add(FVector(-0.f, -Human->MoveDirection.Y, -0.f));
	for (int32 i = 0; i < 3; i++)
	{
		const FVector Position = Human->GetActorLocation() + HoldOffset + Offsets[i];
		UPrimitiveComponent* Primitive = Cast<UPrimitiveComponent>(Object->GetComponentByClass(UPrimitiveComponent::StaticClass()));
		const FRotator Rotation = Primitive->GetComponentRotation();
		const FVector Above(Position.X, Position.Y, Position.Z + 5.f);
		TArray<FHitResult> Hits;
		float MaxStep = 0.f;
		if (GetWorld()->ComponentSweepMulti(Hits, Primitive, Above, Position, Rotation.Quaternion(), Params) && Hits.Num() > 0)
		{
			for (int32 j = 0; j < Hits.Num(); j++)
			{
				AActor* HitActor = Hits[j].Actor.Get();
				if (!HitActor || !HitActor->GetClass()->IsChildOf(AFlatObject::StaticClass()))
				{
					continue;
				}
				if (HitActor->GetComponentsCollisionResponseToChannel(ECC_FlatStatic) == ECR_Block)
				{
					const float RootZ = Primitive->GetComponentLocation().Z;
					if (MaxStep <= FMath::Abs(Hits[j].Location.Z - RootZ))
					{
						MaxStep = FMath::Abs(Hits[j].Location.Z - Primitive->GetComponentLocation().Z);
					}
				}
			}
		}
		if (MaxStep <= 3.f)
		{
			Object->SetActorLocation(Position);
			return;
		}
	}
	Human->SetActorLocation(Object->GetActorLocation() - HoldOffset);
}

// Characters - port of the decompiled code (RVAs of HelloNeighbour-Win64-Shipping.exe). The hand components are in
// HumanHands.cpp.

#include "HelloNeighbour.h"
#include "Characters.h"
#include "FlatObject.h"
#include "Sosed.h"
#include "PathManager.h"
#include "GameActors.h"
#include "GameModes.h"

// ============================================================================================ ACharacterEx

// 0xFB450
ACharacterEx::ACharacterEx(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	SpawnLocation = GetActorLocation();
	LastLocation = GetActorLocation();
	LastDelta = FVector::ZeroVector;
	StillFrames = 0;
	StepDistance = 0.f;
	bJumped = false;
	stepLength = 230.f;
	CrouchState = 0;
	LastStepLocation = GetActorLocation();
	StandEyeHeight = BaseEyeHeight;
	StandHalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	CrouchEyeHeight = (StandHalfHeight - GetCharacterMovement()->CrouchedHalfHeight) + CrouchedEyeHeight;
}

// 0x10C8A0
void ACharacterEx::BeginPlay()
{
	Super::BeginPlay();
}

// 0x131C70
void ACharacterEx::SetupPlayerInputComponent(UInputComponent* InInputComponent)
{
	Super::SetupPlayerInputComponent(InInputComponent);
}

// 0x1204A0
void ACharacterEx::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	bJumped = false;
}

// 0x11AB00
float ACharacterEx::GetSpeed()
{
	if (StillFrames < 2)
	{
		const float Sign = FVector::DotProduct(LastDelta, GetActorRotation().Vector()) <= 0.f ? -1.f : 1.f;
		return Sign * GetCharacterMovement()->MaxWalkSpeed;
	}
	return 0.f;
}

// 0x120250
bool ACharacterEx::IsJumped()
{
	return bJumped;
}

// 0x120320
bool ACharacterEx::IsMoving()
{
	return StillFrames < 2;
}

// 0x132B00: footsteps on objects (their FlatComponent's stepSound) and the eye height of crouching
void ACharacterEx::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	LastDelta = LastLocation - GetActorLocation();
	LastLocation = GetActorLocation();
	if (FMath::Sqrt(LastDelta.X * LastDelta.X + LastDelta.Y * LastDelta.Y) <= 1.f)
	{
		StillFrames++;
	}
	else
	{
		StillFrames = 0;
	}
	if ((uint32)(CrouchState - 2) > 1)
	{
		StepDistance += HN::Dist2D(GetActorLocation(), LastStepLocation);
		LastStepLocation = GetActorLocation();
		if (stepLength <= StepDistance)
		{
			StepDistance = FMath::Fmod(StepDistance, stepLength);
			FHitResult Hit;
			const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const FVector Location = GetActorLocation();
			const FVector Below(Location.X, Location.Y, Location.Z - HalfHeight * 1.5f);
			if (GetWorld()->LineTraceSingleByChannel(Hit, GetActorLocation(), Below, ECC_FlatObject, FCollisionQueryParams()))
			{
				AActor* HitActor = Hit.GetActor();
				if (HitActor && HitActor->IsA(AFlatObject::StaticClass()))
				{
					PlayStepSound(((AFlatObject*)HitActor)->FlatComponent->stepSound);
				}
			}
		}
	}
	float Target;
	if (CrouchState == 3)
	{
		Target = CrouchEyeHeight;
		if (FMath::Abs(BaseEyeHeight - Target) <= DeltaSeconds * 100.f)
		{
			BaseEyeHeight = Target;
			CrouchState = 2;
			return;
		}
	}
	else if (CrouchState == 1)
	{
		Target = StandEyeHeight;
		if (FMath::Abs(BaseEyeHeight - Target) <= DeltaSeconds * 100.f)
		{
			BaseEyeHeight = Target;
			CrouchState = 0;
			return;
		}
	}
	else
	{
		return;
	}
	float Step = DeltaSeconds * 100.f;
	if (Target <= BaseEyeHeight)
	{
		Step = -Step;
	}
	BaseEyeHeight = Step + BaseEyeHeight;
}

// ============================================================================================ AHuman

// 0xFD420
AHuman::AHuman(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	leftHandleComponent = ObjectInitializer.CreateDefaultSubobject<ULeftHandleComponent>(this, TEXT("LeftHandleComponent"));
	AddOwnedComponent(leftHandleComponent);
	rightHandleComponent = ObjectInitializer.CreateDefaultSubobject<URightHandleComponent>(this, TEXT("RightHandleComponent"));
	// (the original passes the left hand component again here)
	AddOwnedComponent(leftHandleComponent);
	inventoryComponent = ObjectInitializer.CreateDefaultSubobject<UInventoryComponent>(this, TEXT("InventoryComponent"));
	AddOwnedComponent(inventoryComponent);
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	HumanController = nullptr;
	MoveForward = 0;
	MoveRight = 0;
	bSprintKey = false;
	bSprinting = false;
	MoveScaleA = 0.f;
	MoveScaleB = 0.f;
	GetCharacterMovement()->MaxStepHeight = 50.f;
	GetCharacterMovement()->SetWalkableFloorAngle(65.f);
	activeDistance = 220.f;
	passiveDistance = 170.f;
	bCanDragFurniture = false;                                     // not in the original
	MoveDirection = FVector::ZeroVector;
	PushSpeed(600.f);
	FlashlightComponent = ObjectInitializer.CreateDefaultSubobject<USpotLightComponent>(this, TEXT("FlashlightComponent"));
	FlashlightComponent->AttachTo(RootComponent);
	FlashlightComponent->bAbsoluteRotation = true;
	FlashlightComponent->SetCastShadows(false);
	FlashlightComponent->SetVisibility(false, false);
	UltravioletComponent = ObjectInitializer.CreateDefaultSubobject<UPointLightComponent>(this, TEXT("UltravioletComponent"));
	UltravioletComponent->AttachTo(RootComponent);
	UltravioletComponent->SetCastShadows(false);
	UltravioletComponent->SetVisibility(false, false);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Sosed, ECR_Overlap);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Block);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
	GetMesh()->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Block);
	GetMesh()->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Ignore);
	bL1Held = false;
	bR2Held = false;
	InventorySlot = -1;
	CaughtState = 0;
	MantrapCaught = nullptr;
	bScreenFxSettled = true;
	ScreenFxState = 2;
	Sosed = nullptr;
	BedHideState = 0;
	HideBed = nullptr;
	CupboardHideState = 0;
	HideCupboard = nullptr;
	ShakeState = 0;

	HUD = nullptr;
	PostVolume = nullptr;
	BlendVolume = nullptr;
	StartRotation = FRotator::ZeroRotator;
	StartEyeHeight = 0.f;
	bShowKeyNames = false;
	bCanSleep = false;
	MoveDirectionA = MoveDirectionB = FVector::ZeroVector;
	SprintEyeHeight = SprintPhase = 0.f;
	L1HoldTime = 0.f;
	bR1Held = bR2Tap = false;
	CaughtRotation = FRotator::ZeroRotator;
	CaughtTimer = 0.f;
	ScreenFxTime = 0.f;
	ScreenFxParams[0] = ScreenFxParams[1] = ScreenFxParams[2] = ScreenFxParams[3] = 0.f;
	ShakePhase = ShakeAmplitude = 0.f;
	ShakeRotation = FRotator::ZeroRotator;
	BedStart = BedTarget = FVector::ZeroVector;
	BedEyeTarget = BedEyeStart = BedTimer = 0.f;
	CupboardTimer = 0.f;
	CupboardStart = CupboardTarget = FVector::ZeroVector;
	KeyActionState = 0;
	KeyActionTimer = KeyActionTime = 0.f;
	KeyActionKey = nullptr;
	KeyActionDoor = nullptr;
	KeyActionLocation = FVector::ZeroVector;
	PeekState = 0;
	PeekStart = PeekTarget = FVector::ZeroVector;
	PeekStartRotation = PeekTargetRotation = FRotator::ZeroRotator;
	PeekTimer = 0.f;
}

// 0x10D680
void AHuman::BeginPlay()
{
	Super::BeginPlay();
	HUD = Cast<AGameplayHUD>(UGameplayStatics::GetPlayerController(this, 0)->GetHUD());
	HUD->Inventory->InventoryComponent = inventoryComponent;
	// the first post process volume carries the player's post process material
	for (TObjectIterator<APostProcessVolume> It; It; ++It)
	{
		if (!It->IsActorInitialized())
		{
			continue;
		}
		BlendVolume = *It;
		postProcessMaterial = UMaterialInstanceDynamic::Create(postProcessMaterialSrc, nullptr);
		if (BlendVolume->Settings.Blendables.Num() < 1)
		{
			BlendVolume->Settings.Blendables.Add(postProcessMaterial);
		}
		else
		{
			BlendVolume->Settings.Blendables[0] = postProcessMaterial;
		}
		break;
	}
	// the volume tagged post_volume follows the player
	PostVolume = nullptr;
	for (TObjectIterator<APostProcessVolume> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->ActorHasTag(TEXT("post_volume")))
		{
			PostVolume = *It;
		}
	}
	PostVolume->AttachRootComponentTo(RootComponent, NAME_None, EAttachLocation::SnapToTarget, false);
	const FRotator Rotation = GetActorRotation();
	bShowKeyNames = false;
	bCanSleep = true;
	PeekState = 0;
	StartRotation = Rotation;
	StartEyeHeight = BaseEyeHeight;
}

// FUN_14012D2D0
void AHuman::PushSpeed(float Speed)
{
	SpeedStack.Add(Speed);
	GetCharacterMovement()->MaxWalkSpeed = Speed;
}

// FUN_14012B9E0 (removes every entry with that speed)
void AHuman::PopSpeed(float Speed)
{
	SpeedStack.Remove(Speed);
	GetCharacterMovement()->MaxWalkSpeed = SpeedStack[SpeedStack.Num() - 1];
}

// 0x127F20: Medium noise standing or sprinting, Silent crouched
void AHuman::PlayStepSound(USoundCue* Sound)
{
	const bool bMedium = bSprinting ? true : (uint32)(CrouchState - 2) > 1;
	if (!Sound)
	{
		Sound = stepSound;
	}
	const FVector Location = GetActorLocation();
	HN::MakeNoiseAtLocation(GetWorld(), Sound, bMedium ? ESoundCategory::FSC_Medium : ESoundCategory::FSC_Silent, false, Location, Location);
}

// 0x116600
void AHuman::CrouchDown()
{
	if ((uint32)CrouchState < 2)
	{
		CrouchState = 3;
		const float CrouchedHalfHeight = GetCharacterMovement()->CrouchedHalfHeight;
		UCapsuleComponent* Capsule = GetCapsuleComponent();
		Capsule->SetCapsuleSize(Capsule->GetUnscaledCapsuleRadius(), CrouchedHalfHeight, true);
		BaseEyeHeight = (StandHalfHeight - GetCharacterMovement()->CrouchedHalfHeight) + BaseEyeHeight;
	}
}

// 0x147440
void AHuman::StandUp()
{
	if ((uint32)(CrouchState - 2) < 2)
	{
		const float HalfHeight = StandHalfHeight;
		CrouchState = 1;
		UCapsuleComponent* Capsule = GetCapsuleComponent();
		Capsule->SetCapsuleSize(Capsule->GetUnscaledCapsuleRadius(), HalfHeight, true);
		BaseEyeHeight = BaseEyeHeight - (StandHalfHeight - GetCharacterMovement()->CrouchedHalfHeight);
	}
}

// 0x11F1F0
void AHuman::ToggleCrouch()
{
	LetGoDraggedObject();                                          // not in the original (bCanDragFurniture)
	if (BedHideState != 0)
	{
		return;
	}
	if ((uint32)(CrouchState - 2) < 2)
	{
		StandUp();
		PopSpeed(300.f);
		return;
	}
	CrouchDown();
	PushSpeed(300.f);
}

// 0x116680
void AHuman::Caught()
{
	CaughtState = 1;
	CaughtRotation = GetController()->GetControlRotation();
	BlendVolume = nullptr;
	CaughtTimer = 0.f;
	HUD->bShowGui = false;
	HN::FindEventMgr()->AddCaughtEvent(GetActorLocation());
	HN::FindMusic()->OnCaught();
}

// FUN_14012FC10: the camera shakes; pressing jump 4 times within 4 seconds gets the player out (InputJump)
void AHuman::OnMantrap(AFlatMantrap* Mantrap)
{
	MantrapCaught = Mantrap;
	JumpPressTimes.SetNum(0, true);
	ShakeState = 1;
	ShakePhase = 0.f;
	ShakeAmplitude = 8.f;
	ShakeRotation = GetController()->GetControlRotation();
	HN::FindEventMgr()->AddMantrapEvent(GetActorLocation());
}

// 0x112270
bool AHuman::CanSeeLocation(const FVector& Location)
{
	FVector2D Screen;
	if (HumanController->ProjectWorldLocationToScreen(Location, Screen) && 0.f <= Screen.X && Screen.X < HN::GetScreenWidth()
		&& 0.f <= Screen.Y && Screen.Y < HN::GetScreenHeight())
	{
		FCollisionQueryParams Params;
		Params.AddIgnoredActor(this);
		Params.AddIgnoredActor(Sosed);
		FHitResult Hit;
		const FVector CameraLocation = HumanController->PlayerCameraManager->GetCameraLocation();
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Location, CameraLocation, ECC_Visibility, Params))
		{
			return true;
		}
	}
	return false;
}

// FUN_140146DE0
bool AHuman::TraceUse(FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel Channel)
{
	FCollisionQueryParams Params;
	if (leftHandleComponent->Object)
	{
		Params.AddIgnoredActor(leftHandleComponent->Object);
	}
	Params.AddIgnoredActor(this);
	if (Channel == ECC_FlatObject)
	{
		// small objects on the reserve channel count when nothing blocks the way back to the eye
		FHitResult ReserveHit;
		if (GetWorld()->LineTraceSingleByChannel(ReserveHit, Start, End, ECC_FlatObjectReserve, Params))
		{
			FCollisionQueryParams BackParams = Params;
			BackParams.AddIgnoredActor(ReserveHit.GetActor());
			FHitResult BackHit;
			const FVector ImpactPoint = ReserveHit.ImpactPoint;
			const FVector Back = (Start - ImpactPoint).GetSafeNormal() * 10.f + ImpactPoint;
			if (!GetWorld()->LineTraceSingleByChannel(BackHit, Back, Start, ECC_FlatObject, BackParams))
			{
				OutHit = ReserveHit;
				return true;
			}
		}
	}
	TArray<FHitResult> Hits;
	if (GetWorld()->LineTraceMultiByChannel(Hits, Start, End, Channel, Params))
	{
		for (int32 i = 0; i < Hits.Num(); i++)
		{
			AActor* HitActor = Hits[i].GetActor();
			if (HitActor && HitActor->IsA(AFlatObject::StaticClass())
				&& (uint8)(((AFlatObject*)HitActor)->FlatComponent->objectType - EFlatObjectType::FOT_StaticBig) > 1)
			{
				OutHit = Hits[i];
				return true;
			}
		}
		OutHit = Hits[0];
		return true;
	}
	return false;
}

// FUN_1401466C0: steps into the cupboard, 12 units in front of its center
bool AHuman::HideInCupboard(AFlatCupboard* Cupboard)
{
	if (CupboardHideState != 0)
	{
		return false;
	}
	HideCupboard = Cupboard;
	CupboardStart = GetActorLocation();
	FRotator Rotation = HideCupboard->GetActorRotation();
	Rotation.Yaw += 90.f;
	const FVector Forward = Rotation.Vector();
	const FVector Location = Cupboard->GetActorLocation();
	CupboardHideState = 1;
	CupboardTimer = 0.f;
	CupboardTarget = FVector(Location.X + Forward.X * 12.f, Location.Y + Forward.Y * 12.f, CupboardStart.Z);
	GetCharacterMovement()->Deactivate();
	ATrapper* Trapper = HN::FindTrapper();
	for (int32 i = 0; i < Trapper->Entries.Num(); i++)
	{
		if (Trapper->Entries[i].Cupboard == HideCupboard)
		{
			Trapper->Entries[i].VisitCount++;
			break;
		}
	}
	return true;
}

// FUN_1401474C0: only when the player stands on the bed's floor level
bool AHuman::HideUnderBed(AFlatBed* Bed)
{
	if (BedHideState != 0)
	{
		return false;
	}
	const FVector Location = GetActorLocation();
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector BedLocation = Bed->GetActorLocation();
	if (!(Location.Z - HalfHeight < BedLocation.Z + 20.f))
	{
		return false;
	}
	BedHideState = 1;
	HideBed = Bed;
	BedTimer = 0.f;
	BedStart = GetActorLocation();
	BedEyeStart = BaseEyeHeight;
	const FVector Under = HideBed->GetActorLocation();
	BedTarget = FVector(Under.X, Under.Y, BedStart.Z);
	BedEyeTarget = 11.f - (GetActorLocation().Z - Bed->GetActorLocation().Z);
	GetCharacterMovement()->Deactivate();
	ATrapper* Trapper = HN::FindTrapper();
	for (int32 i = 0; i < Trapper->Entries.Num(); i++)
	{
		if (Trapper->Entries[i].Bed == HideBed)
		{
			Trapper->Entries[i].VisitCount++;
			break;
		}
	}
	return true;
}

// 0x11F250
void AHuman::Use()
{
	LetGoDraggedObject();                                          // not in the original (bCanDragFurniture)
	APlayerCameraManager* Camera = HumanController->PlayerCameraManager;
	const FVector Direction = Camera->GetCameraRotation().Vector();
	const FVector Start = Camera->GetCameraLocation();
	FHitResult Hit;
	if (BedHideState != 0 || CupboardHideState != 0)
	{
		if (BedHideState == 3)
		{
			BedHideState = 4;
			BedTimer = 0.f;
			return;
		}
		if (CupboardHideState != 2)
		{
			return;
		}
		// inside the cupboard: using its doors opens them and steps out
		const FVector End = Direction.GetSafeNormal() * activeDistance + Start;
		if (!TraceUse(Hit, Start, End, ECC_Action))
		{
			return;
		}
		AFlatCupboard* Cupboard = Cast<AFlatCupboard>(Hit.GetActor());
		if (Cupboard != HideCupboard)
		{
			return;
		}
		for (int32 i = 0; i < 4; i++)
		{
			if (HideCupboard->PartState[i] != 0)
			{
				HideCupboard->PartState[i] = 2;
			}
		}
		if (CupboardHideState == 2)
		{
			CupboardHideState = 0;
			HideCupboard = nullptr;
			GetCharacterMovement()->Activate(false);
		}
		return;
	}
	const FVector End = Start + Direction.GetSafeNormal() * activeDistance;
	if (!TraceUse(Hit, Start, End, ECC_Action))
	{
		return;
	}
	AActor* HitActor = Hit.Actor.Get();
	if (!HitActor || !HitActor->GetClass()->IsChildOf(AFlatObject::StaticClass()))
	{
		return;
	}
	if (HitActor->ActorHasTag(TEXT("player_bed")) && bCanSleep)
	{
		// sleeping in the own bed ends the day
		Cast<AModeGameplay>(GetWorld()->GetAuthGameMode())->NextPhase();
		return;
	}
	UClass* HitClass = HitActor->GetClass();
	if (HitClass->IsChildOf(AFlatTV::StaticClass()))
	{
		AFlatTV* TV = Cast<AFlatTV>(Hit.GetActor());
		TV->SetSwitchOn(!TV->bSwitchOn, false);
		return;
	}
	if (HitClass->IsChildOf(AFlatCupboard::StaticClass()))
	{
		AFlatCupboard* Cupboard = Cast<AFlatCupboard>(Hit.GetActor());
		if (Cupboard->PartState[0] != 0)
		{
			for (int32 i = 0; i < 4; i++)
			{
				if (Cupboard->PartState[i] != 0)
				{
					Cupboard->PartState[i] = 2;
				}
			}
			return;
		}
		// open: closing the doors while standing inside hides the player
		for (int32 i = 0; i < 4; i++)
		{
			if (Cupboard->PartState[i] != 1)
			{
				Cupboard->PartState[i] = 3;
			}
		}
		if (Cupboard->IsInside(GetActorLocation()))
		{
			HideInCupboard(Cupboard);
		}
		return;
	}
	if (HitClass->IsChildOf(AFlatBed::StaticClass()))
	{
		HideUnderBed(Cast<AFlatBed>(Hit.GetActor()));
		return;
	}
	if (HitClass->IsChildOf(AFlatSwitcher::StaticClass()))
	{
		AFlatSwitcher* Switcher = Cast<AFlatSwitcher>(Hit.Actor.Get());
		Switcher->SetSwitchOn(!Switcher->bSwitchOn);
		return;
	}
	if (HitClass->IsChildOf(AFlatStand::StaticClass()))
	{
		AFlatStand* Stand = Cast<AFlatStand>(Hit.Actor.Get());
		const int32 Index = Stand->GetPartIndex(Hit.Component.Get());
		if (Index > -1)
		{
			Stand->PartState[Index] = (Stand->PartState[Index] != 1) + 2;
		}
		return;
	}
	if (HitClass->IsChildOf(AFlatDoor::StaticClass()))
	{
		AFlatDoor* Door = Cast<AFlatDoor>(Hit.Actor.Get());
		UPrimitiveComponent* Component = Hit.Component.Get();
		int32 Part = 0;
		while ((Part == 0 ? Door->doorPart1.staticMeshComponent : Door->doorPart2.staticMeshComponent) != Component)
		{
			if (++Part > 1)
			{
				return;
			}
		}
		const int32 State = Door->PartState[Part];
		if (State == 4)
		{
			if (!Door->PartBySosed[Part])
			{
				Door->PartState[Part] = 0;
				Door->PartBySosed[Part] = false;
			}
			Door->bFrozen = false;
			return;
		}
		if (State != 1)
		{
			return;
		}
		if (Door->IsLocked())
		{
			if (Door->lockedSound)
			{
				HN::MakeNoise(GetWorld(), Door->lockedSound, ESoundCategory::FSC_Silent, false, Door);
			}
			return;
		}
		Door->OpenPart(Part, false);
		AFlatTrapBucket* Bucket = Part == 0 ? Door->linkDoorBucket1 : Door->linkDoorBucket2;
		if (Bucket)
		{
			Bucket->FallOn(this);
		}
		return;
	}
	if (HitClass->IsChildOf(AFlatMantrap::StaticClass()))
	{
		// an armed trap closes on the hand; a sprung one is armed again (and then catches the Neighbor)
		AFlatMantrap* Mantrap = Cast<AFlatMantrap>(Hit.Actor.Get());
		if (!MantrapCaught)
		{
			if (Mantrap->State == 0)
			{
				OnMantrap(Mantrap);
				Mantrap->Snap(false);
			}
			else if (Mantrap->State != 2)
			{
				Mantrap->SetByPlayer = 1;
				Mantrap->State = 0;
				Mantrap->StaticMeshComponent->SetStaticMesh(Mantrap->tmpActivatedStaticMesh);
			}
		}
		return;
	}
	if (HitClass->IsChildOf(AFlatNumbers::StaticClass()))
	{
		AFlatNumbers* Numbers = Cast<AFlatNumbers>(Hit.Actor.Get());
		const int32 Index = Numbers->GetButtonIndex(Hit.GetComponent());
		if (Index > -1)
		{
			Numbers->PressButton(Index);
		}
		return;
	}
	if (HitClass->IsChildOf(AFlatJingle::StaticClass()))
	{
		Cast<AFlatJingle>(Hit.Actor.Get())->Ring();
	}
}

// FUN_14012DAA0
void AHuman::ResetForNextPhase()
{
	if ((uint32)(CrouchState - 2) < 2)
	{
		const float HalfHeight = StandHalfHeight;
		BaseEyeHeight = StandEyeHeight;
		UCapsuleComponent* Capsule = GetCapsuleComponent();
		Capsule->SetCapsuleSize(Capsule->GetUnscaledCapsuleRadius(), HalfHeight, true);
		CrouchState = 0;
		PopSpeed(300.f);
	}
	bScreenFxSettled = true;
	ScreenFxState = 2;
	PostVolume->Settings.DepthOfFieldFocalDistance = 0.f;
	PostVolume->Settings.DepthOfFieldScale = 0.f;
	PostVolume->Settings.ColorGamma = FVector(1.f, 1.f, 1.f);
	MantrapCaught = nullptr;
	if (postProcessMaterial)
	{
		postProcessMaterial->SetScalarParameterValue(TEXT("Light"), 1.f);
	}
	for (TObjectIterator<APlayerStart> It; It; ++It)
	{
		if (It->IsActorInitialized())
		{
			SetActorLocation(It->GetActorLocation());
			SetActorRotation(It->GetActorRotation());
			break;
		}
	}
	GetController()->SetControlRotation(StartRotation);
	HUD->bShowGui = true;
	BaseEyeHeight = StartEyeHeight;
	if (CaughtState == 3)
	{
		// caught: everything carried goes to a random place (or back where it was)
		for (int32 i = 0; i < inventoryComponent->Items.Num(); i++)
		{
			AFlatObject* Item = inventoryComponent->Items[i];
			if (!Item)
			{
				continue;
			}
			for (int32 j = 0; j < inventoryComponent->Items.Num(); j++)
			{
				if (inventoryComponent->Items[j] == Item)
				{
					inventoryComponent->Items[j] = nullptr;
					Item->SetMode(EFlatObjectMode::FOM_Free);
					break;
				}
			}
			if (!HN::FindTrapper()->PlaceAtRandPlace(Item))
			{
				Item->RestorePlacement(0, false);
			}
		}
		AFlatObject* LeftObject = leftHandleComponent->Object;
		if (LeftObject)
		{
			leftHandleComponent->DropObject(false, -1);
			if (!HN::FindTrapper()->PlaceAtRandPlace(LeftObject))
			{
				LeftObject->RestorePlacement(0, false);
			}
		}
		AFlatObject* RightObject = rightHandleComponent->Object;
		if (RightObject)
		{
			RightObject->SetMode(EFlatObjectMode::FOM_Free);
			GetCharacterMovement()->MaxWalkSpeed = rightHandleComponent->SavedMaxWalkSpeed;
			GetCapsuleComponent()->IgnoreActorWhenMoving(RightObject, false);   // not in the original: see StartDrag
			rightHandleComponent->Object = nullptr;
			rightHandleComponent->IgnoredActors.SetNum(0, true);
			if (!HN::FindTrapper()->PlaceAtRandPlace(RightObject))
			{
				RightObject->RestorePlacement(0, false);
			}
		}
	}
	CaughtState = 0;
	GetCharacterMovement()->Activate(false);
	CupboardHideState = 0;
	HideCupboard = nullptr;
	BedHideState = 0;
	HideBed = nullptr;
}

// ---------------------------------------------------------------------------------------------- input

// 0x131300
void AHuman::SetupPlayerInputComponent(UInputComponent* InInputComponent)
{
	Super::SetupPlayerInputComponent(InInputComponent);
	InInputComponent->BindAxis(TEXT("InputTurnX"), this, &AHuman::InputTurnX);
	InInputComponent->BindAxis(TEXT("InputTurnY"), this, &AHuman::InputTurnY);
	InInputComponent->BindAxis(TEXT("InputMoveAxisX"), this, &AHuman::InputMoveAxisX);
	InInputComponent->BindAxis(TEXT("InputMoveAxisY"), this, &AHuman::InputMoveAxisY);
	InInputComponent->BindAction(TEXT("InputJump"), IE_Pressed, this, &AHuman::InputJump);
	InInputComponent->BindAction(TEXT("InputMoveFront"), IE_Pressed, this, &AHuman::InputMoveFrontPressed);
	InInputComponent->BindAction(TEXT("InputMoveFront"), IE_Released, this, &AHuman::InputMoveFrontReleased);
	InInputComponent->BindAction(TEXT("InputMoveBack"), IE_Pressed, this, &AHuman::InputMoveBackPressed);
	InInputComponent->BindAction(TEXT("InputMoveBack"), IE_Released, this, &AHuman::InputMoveBackReleased);
	InInputComponent->BindAction(TEXT("InputMoveRight"), IE_Pressed, this, &AHuman::InputMoveRightPressed);
	InInputComponent->BindAction(TEXT("InputMoveRight"), IE_Released, this, &AHuman::InputMoveRightReleased);
	InInputComponent->BindAction(TEXT("InputMoveLeft"), IE_Pressed, this, &AHuman::InputMoveLeftPressed);
	InInputComponent->BindAction(TEXT("InputMoveLeft"), IE_Released, this, &AHuman::InputMoveLeftReleased);
	InInputComponent->BindAction(TEXT("InputL1"), IE_Pressed, this, &AHuman::InputL1Pressed);
	InInputComponent->BindAction(TEXT("InputL1"), IE_Released, this, &AHuman::InputL1Released);
	InInputComponent->BindAction(TEXT("InputL2"), IE_Pressed, this, &AHuman::InputL2Pressed);
	InInputComponent->BindAction(TEXT("InputL2"), IE_Released, this, &AHuman::InputL2Released);
	InInputComponent->BindAction(TEXT("InputCrossUp"), IE_Pressed, this, &AHuman::InputCrossUp);
	InInputComponent->BindAction(TEXT("InputCrossDown"), IE_Pressed, this, &AHuman::InputCrossDown);
	InInputComponent->BindAction(TEXT("InputCrossRight"), IE_Pressed, this, &AHuman::InputCrossRight);
	InInputComponent->BindAction(TEXT("InputCrossLeft"), IE_Pressed, this, &AHuman::InputCrossLeft);
	InInputComponent->BindAction(TEXT("InputSquare"), IE_Pressed, this, &AHuman::Use);
	InInputComponent->BindAction(TEXT("InputR2"), IE_Pressed, this, &AHuman::InputR2Pressed);
	InInputComponent->BindAction(TEXT("InputR2"), IE_Released, this, &AHuman::InputR2Released);
	InInputComponent->BindAction(TEXT("InputR1"), IE_Pressed, this, &AHuman::InputR1Pressed);
	InInputComponent->BindAction(TEXT("InputR1"), IE_Released, this, &AHuman::InputR1Released);
	InInputComponent->BindAction(TEXT("InputL3"), IE_Pressed, this, &AHuman::InputL3Pressed);
	InInputComponent->BindAction(TEXT("InputL3"), IE_Released, this, &AHuman::InputL3Released);
	InInputComponent->BindAction(TEXT("InputR3"), IE_Pressed, this, &AHuman::ToggleCrouch);
	InInputComponent->BindAction(TEXT("InputC"), IE_Pressed, this, &AHuman::InputPeekLeft);
	InInputComponent->BindAction(TEXT("InputC"), IE_Released, this, &AHuman::InputPeekReleased);
	InInputComponent->BindAction(TEXT("InputZ"), IE_Pressed, this, &AHuman::InputPeekRight);
	InInputComponent->BindAction(TEXT("InputZ"), IE_Released, this, &AHuman::InputPeekReleased);
}

// FUN_14011FF00: the flashlight points where the player looks
void AHuman::InputTurnX(float Value)
{
	if (CaughtState == 0)
	{
		HumanController->AddYawInput(Value);
		FVector ViewLocation;
		FRotator ViewRotation;
		GetController()->GetActorEyesViewPoint(ViewLocation, ViewRotation);
		FlashlightComponent->SetWorldRotation(ViewRotation.Quaternion());
	}
}

// FUN_14011FF90
void AHuman::InputTurnY(float Value)
{
	if (CaughtState == 0)
	{
		HumanController->AddPitchInput(Value);
		FVector ViewLocation;
		FRotator ViewRotation;
		GetController()->GetActorEyesViewPoint(ViewLocation, ViewRotation);
		FlashlightComponent->SetWorldRotation(ViewRotation.Quaternion());
	}
}

// FUN_14011E4B0: the stick's X axis moves sideways
void AHuman::InputMoveAxisX(float Value)
{
	const FVector Forward = GetViewRotation().Vector();
	MoveScaleA = Value;
	MoveDirectionA = FVector(-Forward.Y, Forward.X, 0.f);
}

// FUN_14011E540
void AHuman::InputMoveAxisY(float Value)
{
	const FVector Forward = GetViewRotation().Vector();
	MoveScaleB = Value;
	MoveDirectionB = FVector(Forward.X, Forward.Y, 0.f);
}

// FUN_14011D960: jump, or work free of a mantrap by pressing jump 4 times within 4 seconds
void AHuman::InputJump()
{
	LetGoDraggedObject();                                          // not in the original (bCanDragFurniture)
	if (!MantrapCaught)
	{
		bJumped = true;
		Jump();
		return;
	}
	JumpPressTimes.Add(GetWorld()->TimeSeconds);
	if (JumpPressTimes.Num() > 15)
	{
		JumpPressTimes.RemoveAt(0);
	}
	if (JumpPressTimes.Num() > 3)
	{
		const int32 Count = JumpPressTimes.Num() - 4;
		for (int32 i = 0; i < Count; i++)
		{
			if (JumpPressTimes[i + 3] - JumpPressTimes[i] <= 4.f)
			{
				JumpPressTimes.RemoveAt(0, JumpPressTimes.Num());
				AFlatMantrap* Mantrap = MantrapCaught;
				Mantrap->State = 1;
				Mantrap->StaticMeshComponent->SetStaticMesh(Mantrap->deactivatedStaticMesh);
				MantrapCaught = nullptr;
				return;
			}
		}
	}
}

// 0x11FE30
void AHuman::InputMoveFrontPressed()
{
	if (MoveForward == 0)
	{
		MoveForward = 1;
	}
}

// 0x11D8E0
void AHuman::InputMoveFrontReleased()
{
	if (MoveForward > 0)
	{
		MoveForward = 0;
	}
}

// 0x11FDE0: with the inventory open the movement keys pick a slot
void AHuman::InputMoveBackPressed()
{
	FHudInventory* Panel = HUD->Inventory;
	if (!Panel->bVisible)
	{
		if (MoveForward == 0)
		{
			MoveForward = -1;
		}
	}
	else if (Panel->State == 0 && Panel->Items[3])
	{
		Panel->State = 1;
		Panel->Direction = 3;
	}
}

// 0x11D8C0
void AHuman::InputMoveBackReleased()
{
	if (MoveForward < 0)
	{
		MoveForward = 0;
	}
}

// 0x11FEA0
void AHuman::InputMoveRightPressed()
{
	FHudInventory* Panel = HUD->Inventory;
	if (!Panel->bVisible)
	{
		if (MoveRight == 0)
		{
			MoveRight = 1;
		}
	}
	else if (Panel->State == 0 && Panel->Items[2])
	{
		Panel->State = 1;
		Panel->Direction = 2;
	}
}

// 0x11D920
void AHuman::InputMoveRightReleased()
{
	if (MoveRight > 0)
	{
		MoveRight = 0;
	}
}

// 0x11FE50
void AHuman::InputMoveLeftPressed()
{
	FHudInventory* Panel = HUD->Inventory;
	if (!Panel->bVisible)
	{
		if (MoveRight == 0)
		{
			MoveRight = -1;
		}
	}
	else if (Panel->State == 0 && Panel->Items[1])
	{
		Panel->State = 1;
		Panel->Direction = 1;
	}
}

// 0x11D900
void AHuman::InputMoveLeftReleased()
{
	if (MoveRight < 0)
	{
		MoveRight = 0;
	}
}

// 0x11DC00: holding L1 opens the inventory (Tick)
void AHuman::InputL1Pressed()
{
	bL1Held = true;
	L1HoldTime = 0.f;
}

// 0x11DB80: a short press puts the small object in the hand back into the inventory
void AHuman::InputL1Released()
{
	bL1Held = false;
	if (0.35f < L1HoldTime)
	{
		FHudInventory* Panel = HUD->Inventory;
		if (Panel->bVisible)
		{
			Panel->Close();
		}
		return;
	}
	AFlatObject* Object = leftHandleComponent->Object;
	if (Object && Object->FlatComponent->objectType == EFlatObjectType::FOT_Small)
	{
		leftHandleComponent->DropObject(true, InventorySlot);
	}
}

// FUN_14011DC80: takes the object in front of the player into the left hand; what was in the hand goes into the
// inventory. An armed mantrap closes on the hand instead.
void AHuman::InputL2Pressed()
{
	APlayerCameraManager* Camera = HumanController->PlayerCameraManager;
	const FVector Direction = Camera->GetCameraRotation().Vector();
	const FVector Start = Camera->GetCameraLocation();
	FHitResult Hit;
	const FVector End = Start + Direction.GetSafeNormal() * activeDistance;
	if (!TraceUse(Hit, Start, End, ECC_FlatObject))
	{
		return;
	}
	AActor* HitActor = Hit.Actor.Get();
	if (!HitActor || !HitActor->GetClass()->IsChildOf(AFlatObject::StaticClass()))
	{
		return;
	}
	AFlatObject* Object = Cast<AFlatObject>(HitActor);
	AFlatMantrap* ArmedMantrap = nullptr;
	bool bTake = true;
	if (Object->IsA(AFlatMantrap::StaticClass()))
	{
		ArmedMantrap = (AFlatMantrap*)Object;
		bTake = ArmedMantrap->State == 1;
	}
	else if (Object->FlatComponent->objectType > EFlatObjectType::FOT_Medium)
	{
		// not in the original: large furniture is dragged while L2 is held (bCanDragFurniture)
		if (bCanDragFurniture && Object->FlatComponent->objectType == EFlatObjectType::FOT_Large && !Object->IsA(AFlatMechanic::StaticClass()))
		{
			StartDrag(Object);
		}
		return;
	}
	if (bTake && inventoryComponent->GetFreeSlot() >= 0)
	{
		if (AFlatKey* Key = Cast<AFlatKey>(Hit.GetActor()))
		{
			if (Key->keyCode == TEXT("tool"))
			{
				if (ASosed* Neighbor = ASosed::FindSosed())
				{
					Neighbor->OnGameAction(TEXT("take_tool"));
				}
			}
			if (Key->keyCode == TEXT("key"))
			{
				if (ASosed* Neighbor = ASosed::FindSosed())
				{
					Neighbor->OnGameAction(TEXT("take_key"));
				}
			}
		}
		AActor* Taken = Hit.GetActor();
		if (Taken && Taken->IsA(AFlatUltraviolet::StaticClass()))
		{
			if (ASosed* Neighbor = ASosed::FindSosed())
			{
				Neighbor->OnGameAction(TEXT("take_ultraviolet"));
			}
		}
		AFlatObject* Held = leftHandleComponent->Object;
		if (Held)
		{
			leftHandleComponent->DropObject(false, -1);
			inventoryComponent->Items[InventorySlot] = Held;
			Held->SetMode(EFlatObjectMode::FOM_Inventory);
		}
		leftHandleComponent->TakeObject(Object);
		// the next free inventory slot
		TArray<AFlatObject*>& Items = inventoryComponent->Items;
		int32 Free = -1;
		int32 Count = 0;
		for (int32 i = 0; i < Items.Num(); i++)
		{
			if (Items[i])
			{
				Count++;
			}
		}
		if (Items.Num() < 1 || Count < 3)
		{
			for (int32 i = 0; i < Items.Num(); i++)
			{
				if (!Items[i])
				{
					Free = i;
					break;
				}
			}
		}
		InventorySlot = Free;
		if (InventorySlot < 0)
		{
			for (int32 i = 0; i < Items.Num(); i++)
			{
				if (!Items[i])
				{
					InventorySlot = i;
					break;
				}
			}
		}
		if (Object->IsA(AFlatTrapBucket::StaticClass()))
		{
			AFlatTrapBucket* Bucket = (AFlatTrapBucket*)Object;
			if (Bucket->linkDoor)
			{
				if (Bucket->linkDoorPartIndex == 0)
				{
					Bucket->linkDoor->linkDoorBucket1 = nullptr;
				}
				else
				{
					Bucket->linkDoor->linkDoorBucket2 = nullptr;
				}
			}
			Bucket->linkDoor = nullptr;
			Bucket->linkDoorPartIndex = 0;
		}
		if (Object->IsA(AFlatChair::StaticClass()))
		{
			ATrapper* Trapper = HN::FindTrapper();
			for (int32 i = 0; i < Trapper->Entries.Num(); i++)
			{
				if (Trapper->Entries[i].Trap == Object)
				{
					Trapper->Entries[i].Probability = 0.f;
					Trapper->Entries[i].VisitCount = 0;
					Trapper->Entries[i].Trap = nullptr;
					break;
				}
			}
		}
	}
	if (ArmedMantrap && ArmedMantrap->State == 0 && !MantrapCaught)
	{
		OnMantrap(ArmedMantrap);
		ArmedMantrap->Snap(false);
	}
}

// FUN_14011DC20: lets go of the dragged object
void AHuman::InputL2Released()
{
	URightHandleComponent* Hand = rightHandleComponent;
	if (Hand->Object)
	{
		Hand->Object->SetMode(EFlatObjectMode::FOM_Free);
		Hand->Human->GetCharacterMovement()->MaxWalkSpeed = Hand->SavedMaxWalkSpeed;
		GetCapsuleComponent()->IgnoreActorWhenMoving(Hand->Object, false);   // not in the original: see StartDrag
		Hand->Object = nullptr;
		Hand->IgnoredActors.SetNum(0, true);
	}
}

// Not in the original (bCanDragFurniture). Sets up what URightHandleComponent::TickComponent and InputL2Released
// work with: the object keeps its offset to the player, the walk speed is the hand's carrySpeed until it is let go,
// and the object is in the FOM_Carry mode (in which AFlatObject::Tick makes its carry noise). The player's capsule
// passes through it meanwhile, so it can be pushed as well as pulled.
void AHuman::StartDrag(AFlatObject* Object)
{
	URightHandleComponent* Hand = rightHandleComponent;
	if (Hand->Object || CaughtState != 0 || BedHideState != 0 || CupboardHideState != 0 || MantrapCaught || CrouchState != 0
		|| GetCharacterMovement()->IsFalling())
	{
		return;
	}
	if (Object->mode != EFlatObjectMode::FOM_Free && Object->mode != EFlatObjectMode::FOM_Fixed && Object->mode != EFlatObjectMode::FOM_Suspend)
	{
		return;
	}
	Hand->Object = Object;
	Hand->HoldOffset = Object->GetActorLocation() - GetActorLocation();
	Hand->IgnoredActors.SetNum(0, true);
	Hand->SavedMaxWalkSpeed = GetCharacterMovement()->MaxWalkSpeed;
	GetCharacterMovement()->MaxWalkSpeed = Hand->carrySpeed;
	Object->SetMode(EFlatObjectMode::FOM_Carry);
	GetCapsuleComponent()->IgnoreActorWhenMoving(Object, true);
}

// Not in the original (bCanDragFurniture)
void AHuman::LetGoDraggedObject()
{
	if (rightHandleComponent->Object)
	{
		InputL2Released();
	}
}

// FUN_14011D830: the d-pad opens the inventory and picks a slot
void AHuman::InputCrossUp()
{
	HUD->Inventory->Open();
	FHudInventory* Panel = HUD->Inventory;
	if (Panel->State == 0 && Panel->Items[0])
	{
		Panel->State = 1;
		Panel->Direction = 0;
		return;
	}
	if (Panel->bVisible)
	{
		Panel->Close();
	}
}

// FUN_14011D6B0
void AHuman::InputCrossDown()
{
	HUD->Inventory->Open();
	FHudInventory* Panel = HUD->Inventory;
	if (Panel->State == 0 && Panel->Items[3])
	{
		Panel->State = 1;
		Panel->Direction = 3;
		return;
	}
	if (Panel->bVisible)
	{
		Panel->Close();
	}
}

// FUN_14011D7B0
void AHuman::InputCrossRight()
{
	HUD->Inventory->Open();
	FHudInventory* Panel = HUD->Inventory;
	if (Panel->State == 0 && Panel->Items[2])
	{
		Panel->State = 1;
		Panel->Direction = 2;
		return;
	}
	if (Panel->bVisible)
	{
		Panel->Close();
	}
}

// FUN_14011D730
void AHuman::InputCrossLeft()
{
	HUD->Inventory->Open();
	FHudInventory* Panel = HUD->Inventory;
	if (Panel->State == 0 && Panel->Items[1])
	{
		Panel->State = 1;
		Panel->Direction = 1;
		return;
	}
	if (Panel->bVisible)
	{
		Panel->Close();
	}
}

// 0x11F1E0
void AHuman::InputR2Pressed()
{
	bR2Held = true;
	bR2Tap = true;
}

// FUN_14011F030: a tap of R2 takes the last inventory item into the hand
void AHuman::InputR2Released()
{
	bR2Held = false;
	if (!bR2Tap)
	{
		return;
	}
	leftHandleComponent->DropObject(false, -1);
	TArray<AFlatObject*>& Items = inventoryComponent->Items;
	int32 Last = Items.Num() - 1;
	while (Last > -1 && !Items[Last])
	{
		Last--;
	}
	if (Last < 0)
	{
		return;
	}
	AFlatObject* Item = Items[Last];
	if (!Item)
	{
		return;
	}
	InventorySlot = Items.Find(Item);
	for (int32 i = 0; i < Items.Num(); i++)
	{
		if (Items[i] == Item)
		{
			Items[i] = nullptr;
			Item->SetMode(EFlatObjectMode::FOM_Free);
			break;
		}
	}
	Item->SetActorLocation(GetActorLocation());
	leftHandleComponent->TakeObject(Item);
}

// FUN_14011E5B0: R1 throws (R2 held), switches the held flashlight/radio..., removes boards with the tool, applies a
// key to a door or screws a bulb into a holder
void AHuman::InputR1Pressed()
{
	bR1Held = true;
	bR2Tap = false;
	if (bR2Held)
	{
		AFlatObject* Object = leftHandleComponent->Object;
		if (!Object)
		{
			return;
		}
		leftHandleComponent->DropObject(false, -1);
		FVector ViewLocation;
		FRotator ViewRotation;
		GetController()->GetActorEyesViewPoint(ViewLocation, ViewRotation);
		Object->GetRootPrimitive()->SetPhysicsLinearVelocity(FVector::ZeroVector);
		if (Object->FlatComponent->objectType == EFlatObjectType::FOT_Small)
		{
			const FVector Velocity = ViewRotation.Vector() * 1200.f + GetVelocity() * 0.5f;
			Object->ProjectileComponent->Velocity = Velocity;
			Object->SetMode(EFlatObjectMode::FOM_Projectile);
		}
		else
		{
			const FVector Velocity = ViewRotation.Vector() * 400.f + GetVelocity() * 0.5f;
			Object->GetRootPrimitive()->SetPhysicsLinearVelocity(Velocity);
		}
		Object->bLoudOnNextHit = true;
		// the next inventory item comes into the hand
		TArray<AFlatObject*>& Items = inventoryComponent->Items;
		int32 Last = Items.Num() - 1;
		while (Last > -1 && !Items[Last])
		{
			Last--;
		}
		if (Last < 0)
		{
			return;
		}
		AFlatObject* Item = Items[Last];
		if (!Item)
		{
			return;
		}
		InventorySlot = Items.Find(Item);
		for (int32 i = 0; i < Items.Num(); i++)
		{
			if (Items[i] == Item)
			{
				Items[i] = nullptr;
				Item->SetMode(EFlatObjectMode::FOM_Free);
				break;
			}
		}
		Item->SetActorLocation(GetActorLocation());
		leftHandleComponent->TakeObject(Item);
		return;
	}
	AFlatObject* Held = leftHandleComponent->Object;
	if (Held && Held->IsA(AFlatInteractive::StaticClass()))
	{
		AFlatInteractive* Interactive = (AFlatInteractive*)Held;
		Interactive->bActive = !Interactive->bActive;
		Interactive->OnActiveChanged(Interactive->bActive);
		return;
	}
	APlayerCameraManager* Camera = HumanController->PlayerCameraManager;
	const FVector Direction = Camera->GetCameraRotation().Vector();
	const FVector Start = Camera->GetCameraLocation();
	FHitResult Hit;
	const FVector End = Start + Direction.GetSafeNormal() * activeDistance;
	if (!TraceUse(Hit, Start, End, ECC_FlatObject))
	{
		return;
	}
	AActor* HitActor = Hit.Actor.Get();
	if (!HitActor)
	{
		return;
	}
	UClass* HitClass = HitActor->GetClass();
	if (HitClass->IsChildOf(AFlatWindow::StaticClass()))
	{
		// the tool takes the boards off a window
		AFlatKey* Key = Cast<AFlatKey>(leftHandleComponent->Object);
		if (!Key || Key->keyCode != TEXT("tool"))
		{
			return;
		}
		AFlatWindow* Window = Cast<AFlatWindow>(Hit.GetActor());
		if (!Window->bBoarded)
		{
			return;
		}
		Window->bBoarded = false;
		Window->boardedMeshComponent->SetVisibility(false, false);
		Window->boardedMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Window->FlatComponent->MarkPathDirty();
		return;
	}
	if (HitClass->IsChildOf(AFlatDoor::StaticClass()))
	{
		AFlatDoor* Door = Cast<AFlatDoor>(Hit.Actor.Get());
		AFlatKey* Key = Cast<AFlatKey>(leftHandleComponent->Object);
		if (!Key || !Door->IsLocked())
		{
			return;
		}
		if (Key->actionTime <= 0.f)
		{
			Door->ApplyKeyCode(Key->keyCode);
			return;
		}
		if (Door->AppliedKeys.Find(Key->keyCode) > -1)
		{
			return;
		}
		// a key that takes time: R1 has to be held next to the door (Tick)
		KeyActionState = 1;
		KeyActionTimer = 0.f;
		KeyActionKey = Key;
		KeyActionDoor = Door;
		KeyActionTime = Key->actionTime;
		KeyActionLocation = GetActorLocation();
		HUD->ProgressValue = 0.f;
		return;
	}
	if (!HitClass->IsChildOf(AFlatBulbHolder::StaticClass()))
	{
		return;
	}
	AFlatObject* Object = leftHandleComponent->Object;
	if (!Object || !Object->GetClass()->IsChildOf(AFlatBulb::StaticClass()))
	{
		return;
	}
	AFlatBulb* Bulb = Cast<AFlatBulb>(leftHandleComponent->Object);
	leftHandleComponent->DropObject(false, -1);
	Bulb->SetActorRotation(FRotator::ZeroRotator);
	Bulb->SetActorLocation(Hit.Actor.Get()->GetActorLocation());
	Bulb->SetMode(EFlatObjectMode::FOM_Fixed);
	AFlatBulbHolder* Holder = Cast<AFlatBulbHolder>(Hit.GetActor());
	Holder->linkBulb = Bulb;
	if (Bulb)
	{
		Bulb->OnSwitch(Holder->bPowered);
	}
}

// 0x11E5A0
void AHuman::InputR1Released()
{
	bR1Held = false;
}

// 0x11FDD0
void AHuman::InputL3Pressed()
{
	bSprintKey = true;
}

// 0x11D8B0
void AHuman::InputL3Released()
{
	bSprintKey = false;
}

// FUN_140120F70: leans 50 units to the left, the camera rolls 15 degrees
void AHuman::InputPeekLeft()
{
	if (PeekState != 0)
	{
		return;
	}
	PeekState = 1;
	PeekStart = GetActorLocation();
	const FVector Forward = GetControlRotation().Vector();
	const FVector Side = FVector::CrossProduct(Forward, FVector(0.f, 0.f, 1.f));
	PeekTarget = GetActorLocation() - Side * 50.f;
	PeekStartRotation = GetControlRotation();
	const FRotator Rotation = GetControlRotation();
	PeekTimer = 0.f;
	PeekTargetRotation = FRotator(Rotation.Pitch, Rotation.Yaw, Rotation.Roll + 15.f);
}

// FUN_140120D20: the same to the right
void AHuman::InputPeekRight()
{
	if (PeekState != 0)
	{
		return;
	}
	PeekState = 3;
	PeekStart = GetActorLocation();
	const FVector Forward = GetControlRotation().Vector();
	const FVector Side = FVector::CrossProduct(Forward, FVector(0.f, 0.f, 1.f));
	PeekTarget = Side * 50.f + GetActorLocation();
	PeekStartRotation = GetControlRotation();
	const FRotator Rotation = GetControlRotation();
	PeekTimer = 0.f;
	PeekTargetRotation = FRotator(Rotation.Pitch, Rotation.Yaw, Rotation.Roll - 15.f);
}

// FUN_14011D940
void AHuman::InputPeekReleased()
{
	if (PeekState != 0)
	{
		PeekState = 5;
	}
}

// ---------------------------------------------------------------------------------------------- tick

// Keys that only work while playing in the editor; they act when released
static bool DebugKeyReleased(APlayerController* Controller, const FKey& Key, bool& bWasDown)
{
	if (Controller->IsInputKeyDown(Key))
	{
		bWasDown = true;
		return false;
	}
	if (!bWasDown)
	{
		return false;
	}
	bWasDown = false;
	return true;
}

// 0x1360F0
void AHuman::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// keyboard movement overrides the stick axes
	if (MoveForward != 0)
	{
		FVector Forward = GetViewRotation().Vector();
		Forward.Z = 0.f;
		if (MoveForward < 0)
		{
			Forward = -Forward;
		}
		MoveDirectionA = Forward;
		MoveScaleA = 1.f;
	}
	if (MoveRight != 0)
	{
		const FVector Forward = GetViewRotation().Vector();
		FVector Side(-Forward.Y, Forward.X, 0.f);
		if (MoveRight < 0)
		{
			Side = -Side;
		}
		MoveDirectionB = Side;
		MoveScaleB = 1.f;
	}
	MoveDirection = (MoveDirectionA * MoveScaleA + MoveDirectionB * MoveScaleB).GetSafeNormal();
	if (CaughtState == 0 && !MantrapCaught && CupboardHideState == 0 && BedHideState == 0 && PeekState == 0)
	{
		AddMovementInput(MoveDirectionA, MoveScaleA, true);
		AddMovementInput(MoveDirectionB, MoveScaleB, true);
	}

	// sprinting (L3 while walking forward): 1200 speed, the head bobs and rolls
	bool bStopSprint = !bSprintKey;
	if (bSprintKey)
	{
		if (StillFrames < 2 && MoveForward == 1 && MoveRight == 0 && (uint32)(CrouchState - 2) > 1 && !bSprinting)
		{
			bSprinting = true;
			SprintPhase = 0.f;
			SprintEyeHeight = BaseEyeHeight;
			PushSpeed(1200.f);
		}
		else
		{
			bStopSprint = !bSprintKey || StillFrames > 1 || MoveForward != 1 || MoveRight != 0 || (uint32)(CrouchState - 2) < 2;
		}
	}
	if (bStopSprint && bSprinting)
	{
		BaseEyeHeight = SprintEyeHeight;
		bSprintKey = false;
		bSprinting = false;
		PopSpeed(1200.f);
		FRotator Rotation = GetController()->GetControlRotation();
		Rotation.Roll = 0.f;
		GetController()->SetControlRotation(Rotation);
	}
	else if (!bStopSprint && bSprinting)
	{
		SprintPhase = LastDelta.Size() * 0.017453292f + SprintPhase;
		BaseEyeHeight = FMath::Sin(SprintPhase) * 10.f + SprintEyeHeight;
		FRotator Rotation = GetController()->GetControlRotation();
		Rotation.Roll = FMath::Sin(SprintPhase * 0.5f);
		GetController()->SetControlRotation(Rotation);
	}
	MoveScaleA = 0.f;
	MoveScaleB = 0.f;

	// an inventory slot was chosen: its item comes into the hand
	if (CaughtState == 0)
	{
		FHudInventory* Panel = HUD->Inventory;
		if (Panel->State == 2)
		{
			AFlatObject* Held = leftHandleComponent->Object;
			if (Held)
			{
				leftHandleComponent->DropObject(false, -1);
				inventoryComponent->Items[InventorySlot] = Held;
				Held->SetMode(EFlatObjectMode::FOM_Inventory);
			}
			InventorySlot = Panel->Direction;
			AFlatObject* Chosen = Panel->Items[Panel->Direction];
			if (Panel->bVisible)
			{
				Panel->Close();
			}
			for (int32 i = 0; i < inventoryComponent->Items.Num(); i++)
			{
				if (inventoryComponent->Items[i] == Chosen)
				{
					inventoryComponent->Items[i] = nullptr;
					Chosen->SetMode(EFlatObjectMode::FOM_Free);
					break;
				}
			}
			Chosen->SetActorLocation(GetActorLocation());
			leftHandleComponent->TakeObject(Chosen);
		}
		if (bL1Held)
		{
			L1HoldTime = DeltaSeconds + L1HoldTime;
			if (0.35f < L1HoldTime)
			{
				HUD->Inventory->Open();
			}
		}
	}

	// the body faces away from the view (the mesh is turned around)
	FVector ViewLocation;
	FRotator ViewRotation;
	HumanController->GetActorEyesViewPoint(ViewLocation, ViewRotation);
	SetActorRotation(FRotator(0.f, ViewRotation.Yaw + 180.f, 0.f));

	// caught: the camera turns to the Neighbor within a quarter second, then the screen goes dark
	if (CaughtState == 1)
	{
		FRotator LookRotation = FRotator::ZeroRotator;
		if (!Sosed)
		{
			Sosed = ASosed::FindSosed();
		}
		if (Sosed)
		{
			const FVector ToSosed = (Sosed->GetActorLocation() - GetActorLocation()).GetSafeNormal();
			LookRotation = ToSosed.Rotation();
		}
		CaughtTimer = DeltaSeconds * 4.f + CaughtTimer;
		if (1.f <= CaughtTimer)
		{
			CaughtTimer = 1.f;
			CaughtState = 2;
		}
		const FRotator Delta = (LookRotation - CaughtRotation).GetNormalized();
		GetController()->SetControlRotation(Delta * CaughtTimer + CaughtRotation);
	}
	else if (CaughtState == 2)
	{
		float Light = 0.f;
		postProcessMaterial->GetScalarParameterValue(TEXT("Light"), Light);
		Light = Light - DeltaSeconds;
		if (Light < 0.f)
		{
			Light = 0.f;
		}
		postProcessMaterial->SetScalarParameterValue(TEXT("Light"), Light);
		if (Light <= 0.f)
		{
			CaughtState = 3;
		}
	}
	// (the original compares the oldest press with the current time the wrong way round, so this never removes one)
	if (MantrapCaught && JumpPressTimes.Num() != 0 && 4.f <= JumpPressTimes[0] - GetWorld()->TimeSeconds)
	{
		JumpPressTimes.RemoveAt(0);
	}

	// screen effects of a hit (tomato, bucket): the post volume's ColorGamma moves to the target at 0.5 per second and
	// its DepthOfFieldScale at 1 per second; after ScreenFxTime they return to normal
	if (!bScreenFxSettled)
	{
		FPostProcessSettings& Settings = PostVolume->Settings;
		const float TargetScale = ScreenFxParams[3];
		bScreenFxSettled = true;
		if (TargetScale != Settings.DepthOfFieldScale)
		{
			bScreenFxSettled = false;
			if (DeltaSeconds < FMath::Abs(Settings.DepthOfFieldScale - TargetScale))
			{
				Settings.DepthOfFieldScale = FMath::Sign(TargetScale - Settings.DepthOfFieldScale) * DeltaSeconds + Settings.DepthOfFieldScale;
			}
			else
			{
				Settings.DepthOfFieldScale = TargetScale;
			}
		}
		for (int32 i = 0; i < 3; i++)
		{
			float& Current = Settings.ColorGamma[i];
			const float Target = ScreenFxParams[i];
			if (Target != Current)
			{
				bScreenFxSettled = false;
				if (DeltaSeconds * 0.5f < FMath::Abs(Current - Target))
				{
					Current = FMath::Sign(Target - Current) * 0.5f * DeltaSeconds + Current;
				}
				else
				{
					Current = Target;
				}
			}
		}
	}
	else if (ScreenFxState != 2)
	{
		ScreenFxTime = ScreenFxTime - DeltaSeconds;
		if (ScreenFxTime <= 0.f)
		{
			bScreenFxSettled = false;
			ScreenFxState = 2;
			ScreenFxTime = -1.f;
			ScreenFxParams[0] = 1.f;
			ScreenFxParams[1] = 1.f;
			ScreenFxParams[2] = 1.f;
			ScreenFxParams[3] = 0.f;
		}
	}

	// peeking around a corner (states 2 and 4 hold the pose)
	bool bPeekMoves = false;
	if (PeekState == 1 || PeekState == 3)
	{
		bPeekMoves = true;
		PeekTimer = DeltaSeconds + PeekTimer;
		if (0.25f <= PeekTimer)
		{
			PeekTimer = 0.25f;
			PeekState = PeekState == 3 ? 4 : 2;
		}
	}
	else if (PeekState == 5)
	{
		bPeekMoves = true;
		PeekTimer = PeekTimer - DeltaSeconds;
		if (PeekTimer <= 0.f)
		{
			PeekTimer = 0.f;
			PeekState = 0;
		}
	}
	if (bPeekMoves)
	{
		const float Alpha = PeekTimer * 4.f;
		SetActorLocation(PeekStart + (PeekTarget - PeekStart) * Alpha);
		const FRotator Delta = (PeekTargetRotation - PeekStartRotation).GetNormalized();
		GetController()->SetControlRotation(Delta * Alpha + PeekStartRotation);
	}

	// caught in a mantrap: the camera shakes
	if (ShakeState == 1)
	{
		ShakePhase = DeltaSeconds * 3.1415927f * 32.f + ShakePhase;
		ShakeAmplitude = ShakeAmplitude - DeltaSeconds * 30.f;
		if (ShakeAmplitude < 0.f)
		{
			ShakeAmplitude = 0.f;
			ShakeState = 0;
		}
		const FRotator Rotation(ShakeRotation.Pitch, ShakeRotation.Yaw, FMath::Sin(ShakePhase) * ShakeAmplitude + ShakeRotation.Roll);
		GetController()->SetControlRotation(Rotation);
	}

	// hiding under a bed: eye down, crawl under, (Use) crawl out, eye up
	if (BedHideState == 1)
	{
		BedTimer = DeltaSeconds * 2.f + BedTimer;
		if (BedTimer < 1.f)
		{
			BaseEyeHeight = (BedEyeTarget - BedEyeStart) * BedTimer + BedEyeStart;
		}
		else
		{
			BedHideState = 2;
			BedTimer = 0.f;
			BaseEyeHeight = BedEyeTarget;
		}
	}
	else if (BedHideState == 2)
	{
		BedTimer = DeltaSeconds * 2.f + BedTimer;
		if (BedTimer < 1.f)
		{
			SetActorLocation(BedStart + (BedTarget - BedStart) * BedTimer);
		}
		else
		{
			BedHideState = 3;
			SetActorLocation(BedTarget);
		}
	}
	else if (BedHideState == 4)
	{
		BedTimer = DeltaSeconds * 2.f + BedTimer;
		if (BedTimer < 1.f)
		{
			SetActorLocation(BedTarget + (BedStart - BedTarget) * BedTimer);
		}
		else
		{
			BedHideState = 5;
			BedTimer = 0.f;
			SetActorLocation(BedStart);
		}
	}
	else if (BedHideState == 5)
	{
		BedTimer = DeltaSeconds * 2.f + BedTimer;
		if (BedTimer < 1.f)
		{
			BaseEyeHeight = (BedEyeStart - BedEyeTarget) * BedTimer + BedEyeTarget;
		}
		else
		{
			BedHideState = 0;
			BaseEyeHeight = BedEyeStart;
			HideBed = nullptr;
			GetCharacterMovement()->Activate(false);
		}
	}

	// hiding in a cupboard: step in, then only small moves along the cupboard's axis
	if (CupboardHideState == 1)
	{
		CupboardTimer = DeltaSeconds * 4.f + CupboardTimer;
		if (CupboardTimer < 1.f)
		{
			SetActorLocation((CupboardTarget - CupboardStart) * CupboardTimer + CupboardStart);
		}
		else
		{
			CupboardHideState = 2;
			SetActorLocation(CupboardTarget);
		}
	}
	else if (CupboardHideState == 2)
	{
		const FVector Forward = HideCupboard->GetActorRotation().Vector();
		const float Along = FVector::DotProduct(Forward, MoveDirection);
		const FVector Previous = GetActorLocation();
		SetActorLocation(Previous + Forward * Along * 5.f * DeltaSeconds);
		if (5.f <= FVector::Dist(GetActorLocation(), CupboardTarget))
		{
			SetActorLocation(Previous);
		}
	}

	// a key that needs time: R1 held and standing still
	if (KeyActionState != 0)
	{
		bool bCancel = !bR1Held || 10.f <= FVector::Dist(KeyActionLocation, GetActorLocation());
		if (!bCancel)
		{
			KeyActionTimer = DeltaSeconds + KeyActionTimer;
			if (KeyActionTimer < KeyActionTime)
			{
				HUD->ProgressValue = KeyActionTimer / KeyActionTime;
			}
			else if (KeyActionState == 1)
			{
				Cast<AFlatDoor>(KeyActionDoor)->ApplyKeyCode(Cast<AFlatKey>(KeyActionKey)->keyCode);
				bCancel = true;
			}
		}
		if (bCancel)
		{
			KeyActionState = 0;
			HUD->ProgressValue = -1.f;
		}
	}

	// debug: the names of the keys
	if (bShowKeyNames)
	{
		for (TObjectIterator<AFlatKey> It; It; ++It)
		{
			if (It->IsActorInitialized())
			{
				DrawDebugString(GetWorld(), It->GetActorLocation(), It->GetName(), nullptr, FColor::Green, 0.1f);
			}
		}
	}

	// keys: Escape quits a standalone game; while playing in the editor O spawns the Neighbor, 0/9 save/load the level
	// state, 8 places the traps, H/B/P switch the Neighbor's debug views, M the debug map, K the trapper's debug, L gets
	// the player caught and U shows the key names
	static bool bEscapeDown = false;
	static bool bSpawnDown = false, bSaveDown = false, bLoadDown = false, bTrapsDown = false, bHeadDown = false;
	static bool bMapDown = false, bTrapperDown = false, bBehaviorsDown = false, bPathDown = false, bCaughtDown = false;
	static bool bKeyNamesDown = false;
	if (GetWorld()->WorldType != EWorldType::PIE)
	{
		if (DebugKeyReleased(HumanController, EKeys::Escape, bEscapeDown))
		{
			FPlatformMisc::RequestExit(false);
		}
		return;
	}
	if (DebugKeyReleased(HumanController, EKeys::O, bSpawnDown))
	{
		if (!ASosed::FindSosed())
		{
			ASosed* NewSosed = GetWorld()->SpawnActor<ASosed>(ASosed::StaticClass(), FActorSpawnParameters());
			NewSosed->RestartScript();
			NewSosed->SpawnDefaultController();
		}
	}
	if (DebugKeyReleased(HumanController, EKeys::Zero, bSaveDown))
	{
		Cast<AModeGameplay>(GetWorld()->GetAuthGameMode())->SaveLevelState(FPaths::GameSavedDir() + TEXT("/worked_dir/map.dat"));
		GEngine->AddOnScreenDebugMessage(-1, 1.f, FColor::Green, TEXT("Saved"));
	}
	if (DebugKeyReleased(HumanController, EKeys::Nine, bLoadDown))
	{
		Cast<AModeGameplay>(GetWorld()->GetAuthGameMode())->LoadLevelState(FPaths::GameSavedDir() + TEXT("/worked_dir/map.dat"));
		GEngine->AddOnScreenDebugMessage(-1, 1.f, FColor::Green, TEXT("Loaded"));
	}
	if (DebugKeyReleased(HumanController, EKeys::Eight, bTrapsDown))
	{
		HN::FindTrapper()->PlaceTraps();
		GEngine->AddOnScreenDebugMessage(-1, 1.f, FColor::Green, TEXT("Calced"));
	}
	if (DebugKeyReleased(HumanController, EKeys::H, bHeadDown))
	{
		if (ASosed* Neighbor = ASosed::FindSosed())
		{
			Neighbor->bDebugHead = !Neighbor->bDebugHead;
		}
	}
	if (DebugKeyReleased(HumanController, EKeys::M, bMapDown))
	{
		HUD->bDebugMap = !HUD->bDebugMap;
		if (HUD->bDebugMap)
		{
			if (!HUD->Human)
			{
				HUD->Human = HN::FindHuman();
			}
			if (!HUD->Sosed)
			{
				HUD->Sosed = ASosed::FindSosed();
			}
		}
	}
	if (DebugKeyReleased(HumanController, EKeys::K, bTrapperDown))
	{
		const bool bDebug = HN::FindTrapper()->bDebug;
		HN::FindTrapper()->bDebug = !bDebug;
	}
	if (DebugKeyReleased(HumanController, EKeys::B, bBehaviorsDown))
	{
		if (ASosed* Neighbor = ASosed::FindSosed())
		{
			Neighbor->bDebugBehaviors = !Neighbor->bDebugBehaviors;
		}
	}
	if (DebugKeyReleased(HumanController, EKeys::P, bPathDown))
	{
		if (HN::FindPathManager())
		{
			const bool bShow = HN::FindPathManager()->showPaths;
			HN::FindPathManager()->showPaths = !bShow;
		}
		if (ASosed::FindSosed())
		{
			if (!HN::FindPathManager())
			{
				const bool bDebug = ASosed::FindSosed()->bDebugPath;
				ASosed::FindSosed()->bDebugPath = !bDebug;
			}
			else
			{
				ASosed::FindSosed()->bDebugPath = HN::FindPathManager()->showPaths;
			}
		}
	}
	if (DebugKeyReleased(HumanController, EKeys::L, bCaughtDown))
	{
		if (CaughtState == 0 && bCanSleep)
		{
			Caught();
		}
	}
	if (DebugKeyReleased(HumanController, EKeys::U, bKeyNamesDown))
	{
		bShowKeyNames = !bShowKeyNames;
	}
}

// ============================================================================================ AHumanController

// 0xFD8C0
AHumanController::AHumanController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

// 0x12BB40
void AHumanController::Possess(APawn* InPawn)
{
	Super::Possess(InPawn);
	if (AHuman* Human = Cast<AHuman>(InPawn))
	{
		Human->HumanController = this;
	}
}

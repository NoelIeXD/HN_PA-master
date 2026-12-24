// The Neighbor and his controllers - port of the decompiled code (RVAs of HelloNeighbour-Win64-Shipping.exe)

#include "HelloNeighbour.h"
#include "Sosed.h"
#include "Behaviors.h"
#include "FlatObject.h"
#include "PathManager.h"
#include "GameModes.h"
#include "GameActors.h"

// ============================================================================================ ASosed

// 0xFE710
ASosed::ASosed(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	GetCharacterMovement()->MaxWalkSpeedCrouched = 200.f;
	GetCharacterMovement()->MaxStepHeight = 50.f;
	GetCharacterMovement()->SetWalkableFloorAngle(75.f);
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
	{
		ConstructorHelpers::FObjectFinder<USkeletalMesh> Finder(TEXT("SkeletalMesh'/Game/sosed/animations/neighbour_lowpoly.neighbour_lowpoly'"));
		GetMesh()->SetSkeletalMesh(Finder.Object);
	}
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -95.f), GetMesh()->RelativeRotation.Quaternion());
	GetMesh()->SetRelativeLocationAndRotation(GetMesh()->RelativeLocation, FRotator(0.f, -90.f, 0.f).Quaternion());
	AIControllerClass = ASosedAIController::StaticClass();
	{
		ConstructorHelpers::FObjectFinder<UClass> Finder(TEXT("AnimBlueprintGeneratedClass'/Game/sosed/NewAnimBlueprint.NewAnimBlueprint_C'"));
		standartBlueprint = Finder.Object;
	}
#define HN_ANIMATION(Member, Path) { ConstructorHelpers::FObjectFinder<UAnimationAsset> Finder(TEXT(Path)); Member = Finder.Object; }
	HN_ANIMATION(animationWindow, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_WindowJump_part_1.neighbour_lowpoly_Anim_rig_WindowJump_part_1'");
	HN_ANIMATION(animationWindow2, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_WindowJump_part_2.neighbour_lowpoly_Anim_rig_WindowJump_part_2'");
	HN_ANIMATION(animationCleaning, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_Window_cleanin.neighbour_lowpoly_Anim_rig_Window_cleanin'");
	HN_ANIMATION(animationCooking, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_Kitchen_cook.neighbour_lowpoly_Anim_rig_Kitchen_cook'");
	HN_ANIMATION(animationSitdown, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_sit_down.neighbour_lowpoly_Anim_rig_sit_down'");
	HN_ANIMATION(animationBedStart, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_bed_in.neighbour_lowpoly_Anim_rig_bed_in'");
	HN_ANIMATION(animationBedEnd, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_bed_out.neighbour_lowpoly_Anim_rig_bed_out'");
	HN_ANIMATION(animationDoorFrontRight, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_open_door_inward_r_h.neighbour_lowpoly_Anim_rig_open_door_inward_r_h'");
	HN_ANIMATION(animationDoorBackRight, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_open_door_outward_r_h.neighbour_lowpoly_Anim_rig_open_door_outward_r_h'");
	HN_ANIMATION(animationDoorFrontLeft, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_open_door_inward_l_h.neighbour_lowpoly_Anim_rig_open_door_inward_l_h'");
	HN_ANIMATION(animationDoorBackLeft, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_open_door_outward_l_h.neighbour_lowpoly_Anim_rig_open_door_outward_l_h'");
	HN_ANIMATION(animationDoorFrontDouble, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_open_double_door_inward.neighbour_lowpoly_Anim_rig_open_double_door_inward'");
	HN_ANIMATION(animationDoorBackDouble, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_open_double_door_outward.neighbour_lowpoly_Anim_rig_open_double_door_outward'");
	HN_ANIMATION(animationTraining1, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_training_naklons.neighbour_lowpoly_Anim_rig_training_naklons'");
	HN_ANIMATION(animationTraining2, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_training_run.neighbour_lowpoly_Anim_rig_training_run'");
	HN_ANIMATION(animationTVStart, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_TV_start.neighbour_lowpoly_Anim_rig_TV_start'");
	HN_ANIMATION(animationTVSit, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_TV_watch_main.neighbour_lowpoly_Anim_rig_TV_watch_main'");
	HN_ANIMATION(animationTVRandom1, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_TV_watch_random_1.neighbour_lowpoly_Anim_rig_TV_watch_random_1'");
	HN_ANIMATION(animationTVRandom2, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_TV_watch_random_2.neighbour_lowpoly_Anim_rig_TV_watch_random_2'");
	HN_ANIMATION(animationTVRandom3, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_TV_watch_random_3.neighbour_lowpoly_Anim_rig_TV_watch_random_3'");
	HN_ANIMATION(animationStandup, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_stand_up.neighbour_lowpoly_Anim_rig_stand_up'");
	HN_ANIMATION(animationMantrap, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_trap.neighbour_lowpoly_Anim_rig_trap'");
	HN_ANIMATION(animationJumpStart, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_JumpStart.neighbour_lowpoly_Anim_rig_JumpStart'");
	HN_ANIMATION(animationJumpLoop, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_JumpLoop.neighbour_lowpoly_Anim_rig_JumpLoop'");
	HN_ANIMATION(animationJumpEnd, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_JumpEnd.neighbour_lowpoly_Anim_rig_JumpEnd'");
	HN_ANIMATION(animationChoke, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_choke.neighbour_lowpoly_Anim_rig_choke'");
	HN_ANIMATION(animationBedLookStart, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_look_under_bed_start.neighbour_lowpoly_Anim_rig_look_under_bed_start'");
	HN_ANIMATION(animationBedLookTake, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_look_under_bed_found.neighbour_lowpoly_Anim_rig_look_under_bed_found'");
	HN_ANIMATION(animationBedLook, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_look_under_bed_not_found.neighbour_lowpoly_Anim_rig_look_under_bed_not_found'");
	HN_ANIMATION(animationPourFlower, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_watering_flowers.neighbour_lowpoly_Anim_rig_watering_flowers'");
	HN_ANIMATION(animationBathIn, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_bath_in.neighbour_lowpoly_Anim_rig_bath_in'");
	HN_ANIMATION(animationBathOut, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_bath_out.neighbour_lowpoly_Anim_rig_bath_out'");
	HN_ANIMATION(animationBathWash, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_bath.neighbour_lowpoly_Anim_rig_bath'");
	HN_ANIMATION(animationBathOpen, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_bath_water_on_off.neighbour_lowpoly_Anim_rig_bath_water_on_off'");
	HN_ANIMATION(animationCleanFloorStart, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_wash_floor_start.neighbour_lowpoly_Anim_rig_wash_floor_start'");
	HN_ANIMATION(animationCleanFloorMove, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_wash_floor_move.neighbour_lowpoly_Anim_rig_wash_floor_move'");
	HN_ANIMATION(animationCleanFloorAction, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_wash_floor.neighbour_lowpoly_Anim_rig_wash_floor'");
	HN_ANIMATION(animationDreamLookStart, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_giant_look_start.neighbour_lowpoly_Anim_rig_giant_look_start'");
	HN_ANIMATION(animationDreamLook, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_giant_look.neighbour_lowpoly_Anim_rig_giant_look'");
	HN_ANIMATION(animationDreamSearch, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_giant_search.neighbour_lowpoly_Anim_rig_giant_search'");
	HN_ANIMATION(animationDreamGrab, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_giant_grab_ver2.neighbour_lowpoly_Anim_rig_giant_grab_ver2'");
	HN_ANIMATION(animationWashHands, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_wash_hands.neighbour_lowpoly_Anim_rig_wash_hands'");
	HN_ANIMATION(animationCarStart, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_car_repair_start.neighbour_lowpoly_Anim_rig_car_repair_start'");
	HN_ANIMATION(animationCarLoop, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_car_repair.neighbour_lowpoly_Anim_rig_car_repair'");
	HN_ANIMATION(animationCarEnd, "AnimAsset'/Game/sosed/animations/neighbour_lowpoly_Anim_rig_car_repair_end.neighbour_lowpoly_Anim_rig_car_repair_end'");
#undef HN_ANIMATION
	{
		ConstructorHelpers::FObjectFinder<USoundCue> Finder(TEXT("SoundCue'/Game/sounds/step_1_Cue.step_1_Cue'"));
		stepSound = Finder.Object;
	}
	{
		ConstructorHelpers::FObjectFinder<USoundCue> Finder(TEXT("SoundCue'/Game/music/dream_Cue.dream_Cue'"));
		DreamSound = Finder.Object;
	}
	stepLength = 230.f;
	const ECollisionChannel Ignored[6] = { ECC_FlatDynamic, ECC_FlatStatic, ECC_Sosed, ECC_ViewHuman, ECC_FlatObject, ECC_WorldDynamic };
	for (int32 i = 0; i < 6; i++)
	{
		GetCapsuleComponent()->SetCollisionResponseToChannel(Ignored[i], ECR_Ignore);
	}
	GetCapsuleComponent()->SetCollisionObjectType(ECC_Sosed);
	for (int32 i = 0; i < 6; i++)
	{
		GetMesh()->SetCollisionResponseToChannel(Ignored[i], ECR_Ignore);
	}
	GetMesh()->SetCollisionObjectType(ECC_Sosed);
	Cast<UCharacterMovementComponent>(GetCharacterMovement())->SetMovementMode(MOVE_Flying);
	RootSerial = 0;
	bTearingDown = false;
	Root = nullptr;
	QueuedRoot = nullptr;
	TargetYaw = 0.f;
	LookAroundState = 0;
	HeadRotation = GetActorRotation();
	LastHeadRotation = HeadRotation;
	DetectionState = 0;
	DetectionTime = 0.f;
	viewDistance = 15000.f;
	viewAngleWidth = 100.f;
	viewAngleHeight = 80.f;
	LookRotation = FRotator::ZeroRotator;
	bDebugBehaviors = false;
	bDebugHead = false;
	bDebugPath = false;
	slowSpeed = 150.f;
	warningSpeed = 300.f;
	runSpeed = 600.f;
	ResetAnimation();
	RightHandObject = nullptr;
	LeftHandObject = nullptr;
	Suspicion = 0.f;
	bWatchObjects = true;
	bIntroDone = false;
	bKeyApplied = false;
	bToolApplied = false;
	Human = nullptr;
	Mode = ESosedMode::ESM_Script;
	bAggressive = false;
	bDoorWatch = false;
	Round = 0;
	bScriptPuppet = false;                                         // not in the original
	PushSpeed(slowSpeed);
}

// 0x10C850
void ASosed::BeginDestroy()
{
	Super::BeginDestroy();
	bTearingDown = true;
	DestroyRoot();
	if (QueuedRoot)
	{
		delete QueuedRoot;
		QueuedRoot = nullptr;
	}
}

void ASosed::DestroyRoot()
{
	if (Root)
	{
		delete Root;
	}
	Root = nullptr;
	RootSerial++;
}

// 0x10DB00
void ASosed::BeginPlay()
{
	Super::BeginPlay();
	bIntroDone = false;
	bKeyApplied = false;
	bToolApplied = false;
	Human = HN::FindHuman();
	bDoorWatch = true;
	if (bScriptPuppet)
	{
		// not in the original: a controller's own Neighbor only runs what the controller gives him
		bDoorWatch = false;
		SetRoot(new FBehavior(this, TEXT("Test")));
		return;
	}
	StartRoundScript();
}

// 0x139570: doors he opens are remembered and closed behind him, he attacks the player within 1.2 m, the behavior tree
// runs, he turns toward TargetYaw at half his walk speed in degrees per second, and the detection of the player rises
// from noticing (any visibility) to seeing (above 0.64 or after a second)
void ASosed::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds * 2.f);
	if (bDoorWatch)
	{
		TArray<FOverlapResult> Overlaps;
		const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const FCollisionShape Shape = FCollisionShape::MakeBox(FVector(Half, Half, Half));
		GetWorld()->OverlapMultiByChannel(Overlaps, GetActorLocation(), GetActorRotation().Quaternion(), ECC_EngineTraceChannel5, Shape,
			FCollisionQueryParams::DefaultQueryParam, FCollisionResponseParams::DefaultResponseParam);
		for (int32 i = 0; i < Overlaps.Num(); i++)
		{
			AActor* Actor = Overlaps[i].GetActor();
			if (!Actor || !Actor->IsA(AFlatDoor::StaticClass()))
			{
				continue;
			}
			AFlatDoor* Door = (AFlatDoor*)Actor;
			for (int32 Part = 0; Part < (Door->doorPart2.staticMeshComponent->StaticMesh != nullptr) + 1; Part++)
			{
				if ((uint32)(Door->PartState[Part] - 3) < 3)
				{
					RememberDoor(Door);
					break;
				}
			}
		}
	}
	LastHeadRotation = HeadRotation;
	if (bDebugHead)
	{
		DrawHeadDebug(GetLookRotation(), -1.f);
	}
	// (the original assumes the player exists; a controller's own Neighbor - not in the original - leaves him alone)
	if (Mode != ESosedMode::ESM_Attack && Human && !bScriptPuppet)
	{
		const FVector Location = GetActorLocation();
		const FVector HumanLocation = Human->GetActorLocation();
		if (FMath::Sqrt((HumanLocation.Y - Location.Y) * (HumanLocation.Y - Location.Y) + (HumanLocation.X - Location.X) * (HumanLocation.X - Location.X)) <= 120.f)
		{
			StartAttack();
		}
	}
	if (QueuedRoot && (!Root || Root->CanBeInterrupted()))
	{
		DestroyRoot();
		Root = QueuedRoot;
		QueuedRoot = nullptr;
	}
	if (Root)
	{
		if (!Root->bFinished)
		{
			if (bDebugBehaviors)
			{
				GEngine->AddOnScreenDebugMessage(-1, -1.f, FColor(0, 255, 0, 255), FString(TEXT("Behaviors: ")) + Root->GetDebugPath());
			}
			Root->Update(DeltaSeconds);
		}
		else
		{
			DestroyRoot();
		}
	}
	const float Yaw = GetActorRotation().Yaw;
	float Turn = fmodf(TargetYaw - Yaw + 180.f, 360.f);
	if (Turn < 0.f)
	{
		Turn = Turn + 360.f;
	}
	Turn = Turn - 180.f;
	if (Turn != 0.f)
	{
		FRotator Rotation = GetActorRotation();
		float Step = GetCharacterMovement()->MaxWalkSpeed * 0.5f * DeltaSeconds;
		if (Step < FMath::Abs(Turn))
		{
			if (Turn <= 0.f)
			{
				Step = -Step;
			}
			Rotation.Yaw = Rotation.Yaw + Step;
		}
		else
		{
			Rotation.Yaw = TargetYaw;
		}
		SetActorRotation(Rotation);
	}
	HeadRotation = GetActorRotation();
	if (DetectionState == 0)
	{
		if (bWatchObjects)
		{
			const float Visibility = GetHumanVisibility(Human, false);
			if (Visibility <= 0.64f)
			{
				if (0.f < Visibility)
				{
					DetectionState = 1;
					DetectionTime = 0.f;
				}
			}
			else
			{
				DetectionState = 2;
			}
		}
	}
	else if (DetectionState == 1)
	{
		DetectionTime = DeltaSeconds + DetectionTime;
		const float Visibility = GetHumanVisibility(Human, false);
		if (0.f < Visibility && bWatchObjects)
		{
			if (1.f < DetectionTime || 0.64f < Visibility)
			{
				DetectionState = 2;
			}
		}
		else
		{
			DetectionState = 0;
		}
	}
	else if (DetectionState == 2)
	{
		const float Visibility = GetHumanVisibility(Human, false);
		if (!(0.f < Visibility && bWatchObjects))
		{
			DetectionState = 0;
		}
	}
	if (!bDoorWatch)
	{
		RememberedDoors.SetNum(0);
		return;
	}
	for (int32 i = 0; i < RememberedDoors.Num(); i++)
	{
		FSosedDoor& Entry = RememberedDoors[i];
		if (!Entry.bPassed)
		{
			Entry.bPassed = Entry.Door->IsPointInFront(GetActorLocation()) != Entry.bFront;
			Entry.LastLocation = GetActorLocation();
		}
		else
		{
			const FVector Location = GetActorLocation();
			const float DY = Entry.LastLocation.Y - Location.Y;
			const float DX = Entry.LastLocation.X - Location.X;
			if (70.f < FMath::Sqrt(DY * DY + DX * DX))
			{
				AFlatDoor* Door = Entry.Door;
				for (int32 Part = 0; Part < (Door->doorPart2.staticMeshComponent->StaticMesh != nullptr) + 1; Part++)
				{
					if (Door->PartState[Part] != 1)
					{
						Door->PartState[Part] = 0;
						Door->PartBySosed[Part] = true;
					}
				}
				Door->StorePlacement(1);
				RememberedDoors.RemoveAt(i);
				i--;
			}
		}
	}
}

// 0x10B680
void ASosed::RememberDoor(AFlatDoor* Door)
{
	if (!bDoorWatch)
	{
		return;
	}
	for (int32 i = 0; i < RememberedDoors.Num(); i++)
	{
		if (RememberedDoors[i].Door == Door)
		{
			return;
		}
	}
	FSosedDoor Entry;
	Entry.Door = Door;
	Entry.LastLocation = FVector::ZeroVector;
	Entry.bPassed = false;
	Entry.bFront = Door->IsPointInFront(GetActorLocation());
	RememberedDoors.Add(Entry);
}

// 0x112DC0
bool ASosed::CanSeeObject(AFlatObject* Object, bool bFullCone)
{
	float AngleHeight;
	float AngleWidth;
	if (!bFullCone)
	{
		AngleHeight = viewAngleHeight * 3.1415927f * 0.0055555557f;
		AngleWidth = viewAngleWidth * 3.1415927f * 0.0055555557f;
	}
	else
	{
		AngleHeight = 6.2831855f;
		AngleWidth = 6.2831855f;
	}
	const FVector Direction = GetLookRotation().Vector();
	return HN::IsObjectVisibleFromEye(Object, GetHeadLocation(), Direction, viewDistance, AngleWidth, AngleHeight);
}

// 0x113D30
float ASosed::GetHumanVisibility(AHuman* Target, bool bFullCone)
{
	float AngleHeight;
	float AngleWidth;
	if (!bFullCone)
	{
		AngleHeight = viewAngleHeight * 3.1415927f * 0.0055555557f;
		AngleWidth = viewAngleWidth * 3.1415927f * 0.0055555557f;
	}
	else
	{
		AngleHeight = 6.2831855f;
		AngleWidth = 6.2831855f;
	}
	// (the original assumes the player exists)
	if (!Target)
	{
		return 0.f;
	}
	const FVector Direction = GetLookRotation().Vector();
	return HN::GetVisibilityFromEye(Target, GetHeadLocation(), Direction, viewDistance, AngleWidth, AngleHeight);
}

// 0x118E40
ASosed* ASosed::FindSosed()
{
	// HN::FindLastInGameWorld, without a controller's own Neighbor (not in the original): he is not the game's Neighbor
	ASosed* Found = nullptr;
	for (TObjectIterator<ASosed> It; It; ++It)
	{
		UWorld* World = It->GetWorld();
		if (World && World->IsGameWorld() && !It->bScriptPuppet)
		{
			Found = *It;
		}
	}
	return Found;
}

// 0x119DD0
AHuman* ASosed::GetHuman()
{
	return Human;
}

// 0x11A440
TEnumAsByte<ESosedMode::Type> ASosed::GetMode()
{
	return Mode;
}

// 0x11AFF0
FVector ASosed::GetHeadLocation() const
{
	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Location = GetActorLocation();
	return FVector(Location.X, Location.Y, Location.Z + HalfHeight);
}

// 0x11B0F0: at the player while attacking, else a meter ahead of the head socket in the look direction
FVector ASosed::HeadGetTarget()
{
	if (LookAroundState < 1)
	{
		if (Mode == ESosedMode::ESM_Attack)
		{
			const float HalfHeight = Human->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			const FVector Location = Human->GetActorLocation();
			return FVector(Location.X, Location.Y, Location.Z + HalfHeight);
		}
		const FVector Direction = GetActorRotation().Vector();
		const FVector Head = GetMesh()->GetBoneLocation(FName(TEXT("head")));
		return FVector(Direction.X * 100.f + Head.X, Direction.Y * 100.f + Head.Y, Direction.Z * 100.f + Head.Z);
	}
	const FVector Direction = LookRotation.Vector();
	const FVector Head = GetMesh()->GetBoneLocation(FName(TEXT("head")));
	return FVector(Direction.X * 100.f + Head.X, Direction.Y * 100.f + Head.Y, Direction.Z * 100.f + Head.Z);
}

// 0x120310
bool ASosed::IsLookaround()
{
	return 0 < LookAroundState;
}

// 0x122F50
void ASosed::StartAttack()
{
	DestroyRoot();
	FBehavior* Behavior = new FBehAttack(this);
	DestroyRoot();
	Root = Behavior;
	Mode = ESosedMode::ESM_Attack;
	bAggressive = true;
}

// 0x122FD0
void ASosed::StartHunt()
{
	DestroyRoot();
	FBehavior* Behavior = new FBehHunt(this);
	DestroyRoot();
	Root = Behavior;
	Mode = ESosedMode::ESM_Hunt;
	bAggressive = true;
}

// 0x123050
void ASosed::StartIdle()
{
	DestroyRoot();
	FBehavior* Behavior = new FBehIdle(this);
	DestroyRoot();
	Root = Behavior;
	Mode = ESosedMode::ESM_Idle;
	bAggressive = false;
}

// 0x1230D0: rounds alternate every 8 days; the dream is day 8
void ASosed::StartRoundScript()
{
	DestroyRoot();
	AModeGameplay* ModeGameplay = Cast<AModeGameplay>(GetWorld()->GetAuthGameMode());
	// (the original assumes the gameplay mode)
	if (ModeGameplay && ModeGameplay->Phase == 8)
	{
		Round = 4;
		FBehavior* Behavior = new FBehDream(this);
		DestroyRoot();
		Root = Behavior;
	}
	else if (!bIntroDone)
	{
		Round = 0;
		FBehavior* Behavior = new FBehRound0(this);
		DestroyRoot();
		Root = Behavior;
	}
	else if (bKeyApplied && bToolApplied)
	{
		Round = 3;
		HN::ApplyRoundTags(3);
		StartIdle();
	}
	else
	{
		AModeGameplay* Mode2 = Cast<AModeGameplay>(GetWorld()->GetAuthGameMode());
		if (!bKeyApplied && ((Mode2 ? Mode2->Phase : 0) / 8) % 2 == 0)
		{
			Round = 1;
			SetRoot(new FBehRound1(this));
		}
		else
		{
			Round = 2;
			SetRoot(new FBehRound2(this));
		}
	}
	Mode = ESosedMode::ESM_Script;
	bAggressive = false;
}

// 0x124710
void ASosed::OnGameAction(FString action)
{
	if (action == TEXT("apply_key"))
	{
		bKeyApplied = true;
	}
	else if (action == TEXT("apply_tool"))
	{
		bToolApplied = true;
	}
	if (Root)
	{
		Root->OnGameAction(action);
	}
}

// 0x128020
void ASosed::PlayStepSound(USoundCue* Sound)
{
	if (!Sound)
	{
		Sound = stepSound;
	}
	UGameplayStatics::PlaySoundAtLocation(GetWorld(), Sound, GetActorLocation(), 1.f, 1.f, 0.f, nullptr);
}

// 0x12D370
void ASosed::PushSpeed(float Speed)
{
	SpeedStack.Add(Speed);
	GetCharacterMovement()->MaxWalkSpeed = SpeedStack[SpeedStack.Num() - 1];
}

// 0x12BA50
void ASosed::PopSpeed()
{
	// (the pushes and pops of the behaviors are balanced; an empty stack would corrupt the original's array)
	if (SpeedStack.Num() < 1)
	{
		return;
	}
	SpeedStack.RemoveAt(SpeedStack.Num() - 1);
	if (SpeedStack.Num() > 0)
	{
		GetCharacterMovement()->MaxWalkSpeed = SpeedStack[SpeedStack.Num() - 1];
	}
}

// 0x12E060
void ASosed::RestartScript()
{
	DestroyRoot();
	LookAroundState = 0;
	HeadRotation = GetActorRotation();
	LastHeadRotation = HeadRotation;
	DetectionState = 0;
	Suspicion = 0.f;
	if (RightHandObject)
	{
		RightHandObject->DetachRootComponentFromParent(true);
		RightHandObject->SetMode(EFlatObjectMode::FOM_Free);
		RightHandObject = nullptr;
	}
	if (LeftHandObject)
	{
		LeftHandObject->DetachRootComponentFromParent(true);
		LeftHandObject->SetMode(EFlatObjectMode::FOM_Free);
		LeftHandObject = nullptr;
	}
	RememberedDoors.SetNum(0);
	FVector Start(-567.f, 455.f, 140.f);
	for (TObjectIterator<AMarker> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->ActorHasTag(FName(TEXT("sosed_start"))))
		{
			Start = It->GetActorLocation();
		}
	}
	SetActorLocation(Start, false, nullptr);
	SetActorRotation(FRotator::ZeroRotator);
	GetMesh()->SetAnimInstanceClass(standartBlueprint);
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->InitializeAnimScriptInstance(true);
	StartRoundScript();
}

// 0x12FAD0
void ASosed::SetRoot(FBehavior* NewRoot)
{
	DestroyRoot();
	Root = NewRoot;
}

// 0x12FD10
void ASosed::OnMantrap(AFlatMantrap* Mantrap)
{
	FBehavior* Behavior = new FBehMantrap(this, Mantrap);
	DestroyRoot();
	Root = Behavior;
}

// 0x132080
void ASosed::ResetAnimation()
{
	GetMesh()->SetAnimInstanceClass(standartBlueprint);
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationBlueprint);
	GetMesh()->InitializeAnimScriptInstance(true);
}

// 0x1312C0
void ASosed::SetTargetYaw(float Yaw)
{
	TargetYaw = Yaw;
	SetActorRotation(FRotator(0.f, Yaw, 0.f));
}

// 0x132540
void ASosed::TakeLeft(AFlatObject* Object)
{
	if (LeftHandObject)
	{
		LeftHandObject->DetachRootComponentFromParent(true);
		LeftHandObject->SetMode(EFlatObjectMode::FOM_Free);
		LeftHandObject = nullptr;
	}
	LeftHandObject = Object;
	Object->SetMode(EFlatObjectMode::FOM_HandleSosed);
	Object->AttachRootComponentTo(GetMesh(), FName(*LeftHandObject->FlatComponent->LeftSocket), EAttachLocation::SnapToTarget, false);
}

// 0x132600
void ASosed::TakeRight(AFlatObject* Object)
{
	if (RightHandObject)
	{
		RightHandObject->DetachRootComponentFromParent(true);
		RightHandObject->SetMode(EFlatObjectMode::FOM_Free);
		RightHandObject = nullptr;
	}
	RightHandObject = Object;
	Object->SetMode(EFlatObjectMode::FOM_HandleSosed);
	Object->AttachRootComponentTo(GetMesh(), FName(*RightHandObject->FlatComponent->RightSocket), EAttachLocation::SnapToTarget, false);
}

// 0x1177D0
void ASosed::DropLeft(AFlatObject* Object)
{
	if (LeftHandObject && (Object == LeftHandObject || !Object))
	{
		LeftHandObject->DetachRootComponentFromParent(true);
		LeftHandObject->SetMode(EFlatObjectMode::FOM_Free);
		LeftHandObject = nullptr;
	}
}

// 0x117820
void ASosed::DropRight(AFlatObject* Object)
{
	if (RightHandObject && (Object == RightHandObject || !Object))
	{
		RightHandObject->DetachRootComponentFromParent(true);
		RightHandObject->SetMode(EFlatObjectMode::FOM_Free);
		RightHandObject = nullptr;
	}
}

// 0x11AEC0
void ASosed::DrawHeadDebug(const FRotator& Rotation, float LifeTime)
{
	if (!bWatchObjects)
	{
		return;
	}
	const float AngleWidth = viewAngleWidth * 3.1415927f * 0.0055555557f * 0.5f;
	const float AngleHeight = viewAngleHeight * 3.1415927f * 0.0055555557f * 0.5f;
	DrawDebugCone(GetWorld(), GetHeadLocation(), Rotation.Vector(), viewDistance, AngleWidth, AngleHeight, 15, FColor(0, 255, 0, 255), false, LifeTime, 0);
}

// ============================================================================================ ASosedAIController

// 0xFFD80: the Neighbor follows paths with his own path following component
ASosedAIController::ASosedAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<USosedPathComponent>(TEXT("PathFollowingComponent")))
{
}

// ============================================================================================ ASosedController

// 0xFFE30
ASosedController::ASosedController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	Sosed = nullptr;
	bOwnNeighbor = false;                                          // not in the original
}

// 0x10DB40
void ASosedController::BeginPlay()
{
	Super::BeginPlay();
	Sosed = nullptr;
}

// Not in the original: its own Neighbor goes with it
void ASosedController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Sosed && Sosed->bScriptPuppet && !Sosed->IsPendingKill())
	{
		if (AController* Controller = Sosed->GetController())
		{
			Controller->Destroy();
		}
		Sosed->Destroy();
	}
	Sosed = nullptr;
	Super::EndPlay(EndPlayReason);
}

// Not in the original (see the header)
void ASosedController::LookAround(float duration)
{
	if (!Sosed || !Sosed->Root)
	{
		return;
	}
	Sosed->Root->SetChild(new FBehLookAround(Sosed, duration));
}

// 0x1232C0 (the original assumes the Neighbor was found)
void ASosedController::MoveToLocation(const FVector& location)
{
	if (!Sosed || !Sosed->Root)
	{
		return;
	}
	FBehavior* Behavior = new FBehComplexMove(Sosed, location);
	Sosed->Root->SetChild(Behavior);
}

// 0x123330
void ASosedController::MoveToObject(AFlatObject* pObject)
{
	if (!Sosed || !Sosed->Root)
	{
		return;
	}
	FBehavior* Behavior = new FBehComplexMove(Sosed, pObject);
	Sosed->Root->SetChild(Behavior);
}

// 0x12B450
void ASosedController::PlayAnim(UAnimationAsset* animation, bool autoDefault)
{
	if (!Sosed)
	{
		return;
	}
	if (animation)
	{
		if (!Sosed->Root)
		{
			return;
		}
		FBehavior* Behavior = new FBehAnim(Sosed, animation, 1, autoDefault);
		Sosed->Root->SetChild(Behavior);
		return;
	}
	Sosed->ResetAnimation();
}

// LAB_140167200
void ASosedController::PopSpeed()
{
	if (Sosed)
	{
		Sosed->PopSpeed();
	}
}

// 0x12D430
void ASosedController::PushSpeed(float speed)
{
	if (Sosed)
	{
		Sosed->PushSpeed(speed);
	}
}

// 0x131050
void ASosedController::SetSosedLocation(const FVector& location)
{
	if (Sosed)
	{
		Sosed->SetActorLocation(location, false, nullptr);
	}
}

// 0x131070
void ASosedController::SetSosedRotation(float rotationYaw)
{
	if (Sosed)
	{
		Sosed->TargetYaw = rotationYaw;
		Sosed->SetActorRotation(FRotator(0.f, rotationYaw, 0.f));
	}
}

// 0x13A2B0: takes over the Neighbor once the grid is built (his behavior becomes an empty "Test" root whose child the
// Blueprint sets), and calls OnActionFinish whenever the child behavior is done
void ASosedController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Sosed && bOwnNeighbor)
	{
		// not in the original: a Neighbor of its own, here, once the grid is built (his root is "Test", see BeginPlay)
		APathManager* PathManager = HN::FindPathManager();
		if (!PathManager || PathManager->BuildStep < 4)
		{
			return;
		}
		ASosed* Puppet = GetWorld()->SpawnActorDeferred<ASosed>(ASosed::StaticClass(), GetActorLocation(), FRotator(0.f, GetActorRotation().Yaw, 0.f), nullptr, nullptr, true);
		if (!Puppet)
		{
			return;
		}
		Puppet->bScriptPuppet = true;
		Puppet->FinishSpawning(FTransform(FRotator(0.f, GetActorRotation().Yaw, 0.f), GetActorLocation()));
		Puppet->TargetYaw = GetActorRotation().Yaw;
		Puppet->SpawnDefaultController();
		Sosed = Puppet;
	}
	else if (!Sosed)
	{
		ASosed* Found = ASosed::FindSosed();
		if (!Found)
		{
			return;
		}
		APathManager* PathManager = HN::FindPathManager();
		if (!PathManager || PathManager->BuildStep < 4)
		{
			return;
		}
		Sosed = Found;
		Found->DestroyRoot();
		Found->SetRoot(new FBehavior(Found, TEXT("Test")));
	}
	else
	{
		if (!Sosed->Root)
		{
			return;
		}
		FBehavior* Child = Sosed->Root->Child;
		if (!Child || !Child->bFinished)
		{
			return;
		}
		delete Child;
		Sosed->Root->Child = nullptr;
	}
	OnActionFinish();
}
